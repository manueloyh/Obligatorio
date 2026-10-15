#include "uart_driver.h"
#include "port_uart_driver.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stddef.h>
#include <string.h>

typedef struct { uint16_t longitud; uint8_t datos[UART_TX_MAX]; } trama_t;
struct uart_driver {
    QueueHandle_t cola;
    SemaphoreHandle_t fin;
    bool listo;
    volatile bool activa;
    volatile bool correcto;
};
static struct uart_driver s_uart;
volatile uart_tx_diag_t uart_tx_diag;

static void tarea_tx(void *argument)
{
    (void)argument;
    trama_t trama; /* Permanece viva hasta completar o cancelar TX. */
    for (;;) {
        if (xQueueReceive(s_uart.cola, &trama, pdMS_TO_TICKS(1000U)) != pdTRUE)
            continue;
        uart_tx_diag.pila_libre_min_palabras = uxTaskGetStackHighWaterMark(NULL);
        taskENTER_CRITICAL();
        port_uart_cancelar_tx();
        (void)xSemaphoreTake(s_uart.fin, 0U);
        s_uart.correcto = false;
        s_uart.activa = true;
        bool iniciado = port_uart_iniciar_tx(trama.datos, trama.longitud);
        if (!iniciado) s_uart.activa = false;
        taskEXIT_CRITICAL();
        bool terminado = iniciado &&
            xSemaphoreTake(s_uart.fin, pdMS_TO_TICKS(250U)) == pdTRUE;
        taskENTER_CRITICAL();
        bool correcto = terminado && s_uart.correcto;
        s_uart.activa = false;
        port_uart_cancelar_tx();
        (void)xSemaphoreTake(s_uart.fin, 0U);
        taskEXIT_CRITICAL();
        if (correcto) uart_tx_diag.enviadas++;
        else uart_tx_diag.fallos_tx++;
    }
}

uart_driver_t *uart_instancia(void) { return &s_uart; }

uart_status_t uart_init(uart_driver_t *dev)
{
    if (dev != &s_uart) return UART_ERR_PARAM;
    if (dev->listo) return UART_ERR_STATE;
    dev->cola = xQueueCreate(4U, sizeof(trama_t));
    dev->fin = xSemaphoreCreateBinary();
    if (dev->cola == NULL || dev->fin == NULL || !port_uart_init()) goto fallo;
    if (xTaskCreate(tarea_tx, "uart_tx", 256U, NULL, tskIDLE_PRIORITY + 2U,
                    NULL) != pdPASS) goto fallo;
    dev->listo = true;
    return UART_OK;
fallo:
    if (dev->cola != NULL) vQueueDelete(dev->cola);
    if (dev->fin != NULL) vSemaphoreDelete(dev->fin);
    dev->cola = NULL;
    dev->fin = NULL;
    return UART_ERR_STATE;
}

uart_status_t uart_enviar(uart_driver_t *dev, const uint8_t *datos,
                          uint16_t longitud, uint32_t timeout_ms)
{
    if (dev != &s_uart || datos == NULL || longitud == 0U ||
        longitud > UART_TX_MAX || timeout_ms > 1000U) return UART_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return UART_ERR_STATE;
    trama_t trama = {0};
    trama.longitud = longitud;
    memcpy(trama.datos, datos, longitud);
    BaseType_t aceptada = xQueueSend(dev->cola, &trama, pdMS_TO_TICKS(timeout_ms));
    taskENTER_CRITICAL();
    if (aceptada == pdTRUE) uart_tx_diag.encoladas++;
    else uart_tx_diag.cola_llena++;
    taskEXIT_CRITICAL();
    return aceptada == pdTRUE ? UART_OK : UART_ERR_COLA;
}

void uart_fin_tx_desde_isr(bool correcto)
{
    BaseType_t despertar = pdFALSE;
    if (s_uart.activa) {
        s_uart.correcto = correcto;
        s_uart.activa = false;
        (void)xSemaphoreGiveFromISR(s_uart.fin, &despertar);
    }
    portYIELD_FROM_ISR(despertar);
}
