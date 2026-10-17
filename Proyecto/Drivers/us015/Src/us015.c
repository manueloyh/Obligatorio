#include "us015.h"
#include "port_us015.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include <stddef.h>

#define RECUPERACION_MS 100U
#define ESPERA_ECO_MS   100U
#define DISTANCIA_MIN_MM 20U
#define DISTANCIA_MAX_MM 4000U

struct us015 {
    SemaphoreHandle_t mutex;
    QueueHandle_t eco;
    bool listo;
    bool disparado;
    bool requiere_rearme;
    uint32_t duracion_ms;
    TickType_t ultimo_disparo;
    uint32_t numero;
};
static struct us015 s_sensor;

static TickType_t restante(TickType_t inicio, TickType_t presupuesto)
{
    TickType_t usado = xTaskGetTickCount() - inicio;
    return usado < presupuesto ? presupuesto - usado : 0U;
}

us015_t *us015_instancia(void) { return &s_sensor; }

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
    if (dev->disparado) {
        TickType_t usado = xTaskGetTickCount() - dev->ultimo_disparo;
        TickType_t intervalo = pdMS_TO_TICKS(RECUPERACION_MS);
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
    if (dev->requiere_rearme) {
        bool listo = port_us015_recuperar();
        if (!listo) {
            taskEXIT_CRITICAL();
            estado = US015_ERR_CAPTURA;
            goto cerrar;
        }
        dev->requiere_rearme = false;
    }
    if (restante(inicio, presupuesto) == 0U) {
        taskEXIT_CRITICAL();
        goto cerrar;
    }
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

cerrar:
    taskENTER_CRITICAL();
    port_us015_cancelar();
    xQueueReset(dev->eco); /* Descarta avisos tardios antes de liberar el recurso. */
    /* Un nivel externo alto o un eco ausente/largo no demuestran estado
     * corrupto del timer. No resetear perifericos por esos resultados. */
    if (estado == US015_ERR_CAPTURA) dev->requiere_rearme = true;
    dev->duracion_ms = (uint32_t)(xTaskGetTickCount() - inicio) * portTICK_PERIOD_MS;
    taskEXIT_CRITICAL();
    xSemaphoreGive(dev->mutex);
    return estado;
}

void us015_fin_desde_isr(const port_eco_t *eco)
{
    BaseType_t despertar = pdFALSE;
    if (s_sensor.listo)
        (void)xQueueSendFromISR(s_sensor.eco, eco, &despertar);
    portYIELD_FROM_ISR(despertar);
}

/* Interfaz explicita de observacion: App no depende del header del port. */
us015_status_t us015_obtener_diagnostico(us015_t *dev, us015_diagnostico_t *out)
{
    if (dev != &s_sensor || out == NULL) return US015_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return US015_ERR_STATE;
    if (xSemaphoreTake(dev->mutex, 0U) != pdTRUE) return US015_ERR_OCUPADO;
    static const char *const motivos[] = {
        "INACTIVO", "ESPERA_SUBIDA", "ESPERA_BAJADA", "OK", "SIN_ECO",
        "DESBORDE", "SOBRECAPTURA", "PULSO_YA_BAJO", "ORDEN", "ECHO_ALTO",
        "LISTO", "ERROR_INIT"
    };
    taskENTER_CRITICAL();
    unsigned razon = (unsigned)port_us015_diag.razon;
    port_us015_pines_t pines = port_us015_leer_pines();
    *out = (us015_diagnostico_t){
        .motivo = razon < sizeof(motivos) / sizeof(motivos[0]) ? motivos[razon] : "DESCONOCIDO",
        .inicio_us = port_us015_diag.inicio_us, .fin_us = port_us015_diag.fin_us,
        .pulso_us = port_us015_diag.pulso_us, .flags = port_us015_diag.flags,
        .echo_en_irq = port_us015_diag.echo_en_irq,
        .echo_ahora = pines.echo,
        .trig_ahora = pines.trig,
        .echo_config = pines.echo_cfg,
        .trig_config = pines.trig_cfg,
        .remap = pines.remap,
        .capturas_ok = port_us015_diag.capturas_ok,
        .desbordes_con_subida = port_us015_diag.desbordes_con_subida,
        .sin_eco = port_us015_diag.sin_eco,
        .rechazos_echo_alto = port_us015_diag.rechazos_echo_alto,
        .duracion_ms = dev->duracion_ms,
        .rearmes = port_us015_diag.rearmes,
        .fallos_rearme = port_us015_diag.fallos_rearme
    };
    taskEXIT_CRITICAL();
    xSemaphoreGive(dev->mutex);
    return US015_OK;
}
