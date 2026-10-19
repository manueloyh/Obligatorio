#include "app_uart_tx.h"
#include "uart_driver.h"
#include "FreeRTOS.h"
#include "task.h"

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
