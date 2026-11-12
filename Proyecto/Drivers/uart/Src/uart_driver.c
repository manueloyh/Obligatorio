/* Driver UART sin tareas internas. App posee RX/TX y los productores.
 * TX: copia completa -> unico consumidor -> IT -> semaforo de fin.
 * RX: ISR -> byte/secuencia copiados -> consumidor -> discontinuidad.
 * El driver no conoce comandos ni modifica estado de Control. */
#include "uart_driver.h"
#include "port_uart_driver.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stddef.h>
#include <string.h>

/* Elementos privados: el byte RX incluye secuencia en la cola para detectar
 * huecos, pero la API entrega solo byte y bool de discontinuidad. El padding
 * explica tamanos98/8 del ELF; no son campos extras transmitidos por cable. */
typedef struct { uint16_t longitud; uint8_t datos[UART_TX_MAX]; } trama_t;
typedef struct { uint32_t secuencia; uint8_t byte; } byte_rx_t;
/* fin es binario para TX; lector es mutex de RX. procesando_tx impide
 * consumidores TX simultaneos. activa/correcto/rx_activa se coordinan con ISR
 * en regiones criticas breves, no mediante las fotos de uart_diag. */
struct uart_driver {
    QueueHandle_t tx, rx;
    SemaphoreHandle_t fin, lector;
    bool listo;
    bool procesando_tx;
    volatile bool activa, correcto, rx_activa;
    uint32_t recibida;
    volatile uint32_t secuencia;
};
static struct uart_driver s_uart;
volatile uart_diag_t uart_diag;

/* 128 bytes 8N1 a 4800 baudios ocupan unos 267 ms de cable. */
#define UART_TX_FIN_MS 350U

/* Solo desde la tarea TX: consume UNA trama. Reservar el rol de consumidor
 * antes de esperar evita que otra llamada lo tome en paralelo. Cola vacia
 * devuelve TIMEOUT normal; una trama retirada se consume aun si TX falla.
 * espera_cola_ms limita la cola; el fin IT tiene un presupuesto separado. */
uart_status_t uart_procesar_tx(uart_driver_t *dev, uint32_t espera_cola_ms)
{
    if (dev != &s_uart || espera_cola_ms > 1000U) return UART_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return UART_ERR_STATE;
    taskENTER_CRITICAL();
    bool ocupado = dev->procesando_tx;
    if (!ocupado) dev->procesando_tx = true;
    taskEXIT_CRITICAL();
    if (ocupado) return UART_ERR_OCUPADO;

    trama_t trama; /* Buffer propio vivo hasta terminar o abortar la TX. */
    if (xQueueReceive(dev->tx, &trama, pdMS_TO_TICKS(espera_cola_ms)) != pdTRUE) {
        taskENTER_CRITICAL();
        dev->procesando_tx = false;
        taskEXIT_CRITICAL();
        return UART_TIMEOUT;
    }
    uart_diag.pila_tx_libre_min_palabras = uxTaskGetStackHighWaterMark(NULL);
    /* Atomico frente al callback: cancelar TX previa, drenar un fin viejo y
     * publicar activa antes de iniciar. El port conserva RX y su vector.
     * No esperar hardware con interrupciones enmascaradas. */
    taskENTER_CRITICAL();
    port_uart_cancelar_tx();
    (void)xSemaphoreTake(s_uart.fin, 0U);
    s_uart.correcto = false;
    s_uart.activa = true;
    bool iniciado = port_uart_iniciar_tx(trama.datos, trama.longitud);
    if (!iniciado) s_uart.activa = false;
    taskEXIT_CRITICAL();
    /* La ISR da el semaforo; si iniciar fallo, cerrar sin esperar. */
    bool terminado = iniciado &&
        xSemaphoreTake(s_uart.fin, pdMS_TO_TICKS(UART_TX_FIN_MS)) == pdTRUE;
    taskENTER_CRITICAL();
    /* Tanto timeout como exito cierran el prestamo del buffer local al HAL.
     * activa=false hace ignorar un callback de fin tardio de esta TX. */
    bool correcto = terminado && s_uart.correcto;
    s_uart.activa = false;
    /* Abort solo TX: RX comparte el vector y debe seguir habilitada. */
    port_uart_cancelar_tx();
    (void)xSemaphoreTake(s_uart.fin, 0U);
    taskEXIT_CRITICAL();
    if (correcto) uart_diag.enviadas++;
    else uart_diag.fallos_tx++;
    taskENTER_CRITICAL();
    dev->procesando_tx = false;
    taskEXIT_CRITICAL();
    return correcto ? UART_OK : UART_ERR_TX;
}

/* Una instancia estatica compartida a traves de operaciones con contrato. */
uart_driver_t *uart_instancia(void) { return &s_uart; }

/* Antes del scheduler: crear colas y sincronizacion, validar USART2 en port.
 * No habilitar RX aqui: aun no puede despertar una tarea mediante FromISR.
 * Un fallo elimina objetos creados y deja listo=false. No crea la tarea TX. */
uart_status_t uart_init(uart_driver_t *dev)
{
    if (dev != &s_uart) return UART_ERR_PARAM;
    if (dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
        return UART_ERR_STATE;
    dev->tx = xQueueCreate(UART_TX_COLA, sizeof(trama_t));
    dev->rx = xQueueCreate(UART_RX_COLA, sizeof(byte_rx_t));
    dev->fin = xSemaphoreCreateBinary();
    dev->lector = xSemaphoreCreateMutex();
    if (!dev->tx || !dev->rx || !dev->fin || !dev->lector || !port_uart_init())
        goto fallo;
    dev->listo = true;
    return UART_OK;
fallo:
    if (dev->tx) vQueueDelete(dev->tx);
    if (dev->rx) vQueueDelete(dev->rx);
    if (dev->fin) vSemaphoreDelete(dev->fin);
    if (dev->lector) vSemaphoreDelete(dev->lector);
    dev->tx = dev->rx = NULL;
    dev->fin = dev->lector = NULL;
    return UART_ERR_STATE;
}

/* Desde RX con scheduler activo. Repetir es inocuo mientras rx_activa=true;
 * si un callback informo fallo de rearme, vuelve a pedirlo al port.
 * La critica evita recibir bytes contra una activacion a medio actualizar. */
uart_status_t uart_activar_rx(uart_driver_t *dev)
{
    if (dev != &s_uart) return UART_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return UART_ERR_STATE;
    taskENTER_CRITICAL();
    if (!dev->rx_activa) dev->rx_activa = port_uart_activar_rx();
    bool activa = dev->rx_activa;
    taskEXIT_CRITICAL();
    return activa ? UART_OK : UART_ERR_STATE;
}

/* Desde productores de tarea. Copia bytes antes de encolar: al retornar,
 * el llamador puede reutilizar su buffer. App pide timeout0, aunque la API
 * permite hasta1000ms. OK solo garantiza copia en cola, no entrega remota.
 * La region critica de contadores no envuelve la espera de xQueueSend. */
uart_status_t uart_enviar(uart_driver_t *dev, const uint8_t *datos,
                          uint16_t longitud, uint32_t timeout_ms)
{
    if (dev != &s_uart || !datos || !longitud || longitud > UART_TX_MAX ||
        timeout_ms > 1000U) return UART_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return UART_ERR_STATE;
    trama_t trama = {0};
    trama.longitud = longitud;
    memcpy(trama.datos, datos, longitud);
    BaseType_t aceptada = xQueueSend(dev->tx, &trama, pdMS_TO_TICKS(timeout_ms));
    taskENTER_CRITICAL();
    if (aceptada == pdTRUE) uart_diag.encoladas++;
    else uart_diag.cola_llena++;
    taskEXIT_CRITICAL();
    return aceptada == pdTRUE ? UART_OK : UART_ERR_COLA;
}

/* Un lector habitual; el mutex serializa usos concurrentes de la API.
 * Mutex y cola comparten un presupuesto, no dos timeouts completos.
 * Salida intacta salvo OK. El salto de secuencia marca dano del flujo,
 * no identifica que linea/comando lo causo: la App debe descartar hasta LF/CR. */
uart_status_t uart_recibir(uart_driver_t *dev, uart_rx_t *dato, uint32_t timeout_ms)
{
    if (dev != &s_uart || !dato || timeout_ms > 1000U) return UART_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return UART_ERR_STATE;
    TickType_t inicio = xTaskGetTickCount();
    TickType_t presupuesto = pdMS_TO_TICKS(timeout_ms);
    if (xSemaphoreTake(dev->lector, presupuesto) != pdTRUE) return UART_ERR_OCUPADO;
    TickType_t usado = xTaskGetTickCount() - inicio;
    TickType_t restante = usado < presupuesto ? presupuesto - usado : 0U;
    byte_rx_t recibido;
    uart_status_t estado = UART_TIMEOUT;
    if (xQueueReceive(dev->rx, &recibido, restante) == pdTRUE) {
        dato->byte = recibido.byte;
        dato->discontinuidad = recibido.secuencia != dev->recibida + 1U;
        dev->recibida = recibido.secuencia;
        estado = UART_OK;
    }
    (void)xSemaphoreGive(dev->lector);
    return estado;
}

/* Callback de fin: entregar solo si hay TX vigente. El semaforo despierta
 * al consumidor; no iniciar la proxima trama desde esta interrupcion. */
void uart_fin_tx_desde_isr(bool correcto)
{
    BaseType_t despertar = pdFALSE;
    if (s_uart.listo && s_uart.activa) {
        s_uart.correcto = correcto;
        s_uart.activa = false;
        (void)xSemaphoreGiveFromISR(s_uart.fin, &despertar);
    }
    portYIELD_FROM_ISR(despertar);
}

/* Callback RX: avanzar secuencia incluso si la cola esta llena. De ese modo
 * el proximo byte aceptado revela el hueco. Sin esperas ni parser; solicitar
 * cambio de contexto si se desbloqueo una tarea de mayor prioridad. */
void uart_byte_desde_isr(uint8_t dato)
{
    BaseType_t despertar = pdFALSE;
    if (s_uart.listo && s_uart.rx_activa) {
        byte_rx_t evento = {.secuencia = ++s_uart.secuencia, .byte = dato};
        uart_diag.bytes_rx++;
        if (xQueueSendFromISR(s_uart.rx, &evento, &despertar) != pdTRUE)
            uart_diag.descartados_rx++;
    }
    portYIELD_FROM_ISR(despertar);
}

/* El error consume una posicion de secuencia sin inventar un byte valido.
 * Si no pudo rearmarse, la tarea RX lo reintentara al ver rx_activa=false.
 * No altera una TX sana ni despierta fin TX por un problema solo de RX. */
void uart_error_rx_desde_isr(bool fallo_rearme)
{
    if (!s_uart.listo || !s_uart.rx_activa) return;
    ++s_uart.secuencia; /* El siguiente byte informa la discontinuidad. */
    uart_diag.errores_rx++;
    if (fallo_rearme) {
        uart_diag.fallos_rearme_rx++;
        s_uart.rx_activa = false;
    }
}
