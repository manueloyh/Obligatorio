/* Sexta tarea: la App posee el bucle y el driver resuelve una operacion.
 * El argumento es la instancia inicializada antes del scheduler. */
#include "app_uart_tx.h"
#include "uart_driver.h"
#include "FreeRTOS.h"
#include "task.h"

/* Prioridad1/pila256. Hasta1000ms esperando una trama; despues, el driver
 * puede esperar250ms de fin IT. UART_TIMEOUT solo indica cola vacia.
 * UART_ERR_TX ya consume/cancela esa trama; no se retransmite. Los errores
 * de contrato agregan una cesion de20ms para no formar un bucle ocupado. */
void app_uart_tx_task(void *argument)
{
    uart_driver_t *uart = argument;
    for (;;) {
        uart_status_t estado = uart_procesar_tx(uart, 1000U);
        /* Cola vacia es normal. TX fallida ya fue cancelada/contada por driver.
         * Errores de contrato no deben crear un bucle que monopolice CPU. */
        if (estado != UART_OK && estado != UART_TIMEOUT && estado != UART_ERR_TX)
            vTaskDelay(pdMS_TO_TICKS(20U));
    }
}
