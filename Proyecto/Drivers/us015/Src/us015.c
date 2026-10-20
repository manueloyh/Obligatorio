/* Driver de adquisicion usado tambien con HC-SR04. No conoce tareas de App
 * ni UART: recibe una llamada bloqueante y entrega estado/medida.
 * Mutex = exclusividad entre lectores; cola eco = fin con datos desde ISR.
 * Son recursos distintos: el mutex no se entrega desde la interrupcion. */
#include "us015.h"
#include "port_us015.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include <stddef.h>

#define INTERVALO_MINIMO_MS 100U
#define ESPERA_ECO_MS   100U
#define DISTANCIA_MIN_MM 20U
#define DISTANCIA_MAX_MM 4000U

/* Privado para que App no pueda rearmar, cambiar avisos ni saltar el mutex.
 * numero cuenta disparos reales; el ID de solicitud de App es independiente.
 * ultimo_disparo solo se actualiza cuando el port emitio un TRIG. */
struct us015 {
    SemaphoreHandle_t mutex;
    QueueHandle_t eco;
    bool listo;
    bool disparado;
    TickType_t ultimo_disparo;
    uint32_t numero;
};
static struct us015 s_sensor;

/* Un solo reloj de presupuesto para mutex, separacion y espera. Restar
 * unsigned tolera la vuelta del tick durante estos plazos acotados. */
static TickType_t restante(TickType_t inicio, TickType_t presupuesto)
{
    TickType_t usado = xTaskGetTickCount() - inicio;
    return usado < presupuesto ? presupuesto - usado : 0U;
}

/* Instancia estatica unica; no se reserva memoria del objeto en cada lectura. */
us015_t *us015_instancia(void) { return &s_sensor; }

/* Una vez, antes del scheduler y con GPIO/timers preparados por Core.
 * Crea recursos RTOS, configura el port y publica listo al final. Ante fallo
 * elimina los recursos que alcanzo a crear; no deja una instancia utilizable. */
us015_status_t us015_init(us015_t *dev)
{
    if (dev != &s_sensor) return US015_ERR_PARAM;
    if (dev->listo) return US015_ERR_STATE;
    dev->mutex = xSemaphoreCreateMutex();
    dev->eco = xQueueCreate(1U, sizeof(port_eco_t));
    if (dev->mutex == NULL || dev->eco == NULL || !port_us015_init()) {
        if (dev->mutex != NULL) vSemaphoreDelete(dev->mutex);
        if (dev->eco != NULL) vQueueDelete(dev->eco);
        dev->mutex = NULL;
        dev->eco = NULL;
        return US015_ERR_STATE;
    }
    dev->listo = true;
    return US015_OK;
}

/* Contexto tarea. App usa200ms; la API admite1..1000ms. La espera de mutex
 * consume ese mismo presupuesto, no inicia otro al obtenerlo. Tras adquirir
 * el mutex todas las salidas pasan por cerrar, incluso ECHO alto o timeout.
 * Solo escribe resultado al validar la captura y su distancia. */
us015_status_t us015_leer(us015_t *dev, us015_medicion_t *resultado,
                          uint32_t timeout_ms)
{
    if (dev != &s_sensor || resultado == NULL || timeout_ms == 0U ||
        timeout_ms > 1000U) return US015_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return US015_ERR_STATE;

    TickType_t inicio = xTaskGetTickCount();
    TickType_t presupuesto = pdMS_TO_TICKS(timeout_ms);
    if (presupuesto == 0U) presupuesto = 1U;
    if (xSemaphoreTake(dev->mutex, presupuesto) != pdTRUE)
        return US015_ERR_OCUPADO;

    us015_status_t estado = US015_ERR_OCUPADO;
    /* Evitar ecos de disparos demasiado cercanos, tambien entre lectores
     * diferentes. Se conserva exclusividad mientras vTaskDelay libera CPU.
     * Si el intervalo consumiria todo el tiempo, rechaza como OCUPADO. */
    if (dev->disparado) {
        TickType_t usado = xTaskGetTickCount() - dev->ultimo_disparo;
        TickType_t intervalo = pdMS_TO_TICKS(INTERVALO_MINIMO_MS);
        if (usado < intervalo) {
            TickType_t espera = intervalo - usado;
            if (espera >= restante(inicio, presupuesto)) goto cerrar;
            vTaskDelay(espera); /* Conserva mutex, libera CPU. */
        }
    }
    if (restante(inicio, presupuesto) == 0U) goto cerrar;
    /* El port comprueba ECHO y registra el rechazo sin emitir TRIG.
     * No salir antes aqui: dejaba razon=INACTIVO aunque init habia pasado. */
    taskENTER_CRITICAL();
    port_us015_cancelar();
    xQueueReset(dev->eco);
    TickType_t tick_disparo = xTaskGetTickCount();
    port_inicio_t inicio_captura = port_us015_iniciar();
    if (inicio_captura == PORT_INICIO_OK) {
        dev->ultimo_disparo = tick_disparo; /* Solo si hubo TRIG real. */
        dev->disparado = true;
        dev->numero++;
    }
    taskEXIT_CRITICAL();
    if (inicio_captura != PORT_INICIO_OK) {
        estado = inicio_captura == PORT_INICIO_ECHO_ALTO
            ? US015_ERR_ECHO_ALTO : US015_ERR_CAPTURA;
        goto cerrar;
    }

    /* El port ya esta armado: ahora la tarea duerme esperando el resultado
     * de ISR. El aviso se limita a100ms y al remanente, lo que sea menor.
     * TIM1 puede terminar antes por su desborde absoluto de65,536ms. */
    TickType_t espera = restante(inicio, presupuesto);
    TickType_t limite_eco = pdMS_TO_TICKS(ESPERA_ECO_MS);
    if (espera > limite_eco) espera = limite_eco;
    port_eco_t eco;
    if (xQueueReceive(dev->eco, &eco, espera) != pdTRUE) {
        taskENTER_CRITICAL();
        bool hubo_subida = port_us015_hubo_subida();
        port_us015_cancelar();
        taskEXIT_CRITICAL();
        estado = hubo_subida ? US015_ERR_ECO_INCOMPLETO : US015_ERR_SIN_ECO;
        goto cerrar;
    }
    /* El port clasifica lo observado por el timer; aqui se traduce al
     * contrato publico. Ningun error permite usar pulso_us como distancia. */
    if (eco.estado != PORT_ECO_OK) {
        if (eco.estado == PORT_ECO_AUSENTE) estado = US015_ERR_SIN_ECO;
        else if (eco.estado == PORT_ECO_DESBORDE) estado = US015_ERR_RANGO;
        else estado = US015_ERR_CAPTURA;
        goto cerrar;
    }
    /* c=340 m/s, viaje ida/vuelta. Enteros con redondeo, sin float. */
    uint32_t distancia = (eco.pulso_us * 17U + 50U) / 100U;
    if (distancia < DISTANCIA_MIN_MM || distancia > DISTANCIA_MAX_MM) {
        estado = US015_ERR_RANGO;
        goto cerrar;
    }
    *resultado = (us015_medicion_t){distancia, eco.pulso_us, dev->numero,
                                  (uint32_t)xTaskGetTickCount()};
    estado = US015_OK;

/* Cierre antes de liberar: no debe pasar un aviso de esta transaccion al
 * proximo lector. La region critica cubre limpieza, nunca la espera ECHO. */
cerrar:
    taskENTER_CRITICAL();
    port_us015_cancelar();
    xQueueReset(dev->eco); /* Descarta avisos tardios antes de liberar el recurso. */
    taskEXIT_CRITICAL();
    xSemaphoreGive(dev->mutex);
    return estado;
}

/* Llamada por el port al terminar captura/desborde. Copia un dato minimo,
 * no convierte unidades ni espera espacio. El lector se despierta si estaba
 * bloqueado; portYIELD_FROM_ISR solicita ejecutar la tarea que corresponda. */
void us015_fin_desde_isr(const port_eco_t *eco)
{
    BaseType_t despertar = pdFALSE;
    if (s_sensor.listo)
        (void)xQueueSendFromISR(s_sensor.eco, eco, &despertar);
    portYIELD_FROM_ISR(despertar);
}
