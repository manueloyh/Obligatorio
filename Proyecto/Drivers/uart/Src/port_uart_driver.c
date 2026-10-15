#include "port_uart_driver.h"
#include "main.h"

/* UART2 PA2/PA3, 9600/8N1 configurada por CubeMX. */
extern UART_HandleTypeDef huart2;

bool port_uart_init(void)
{
    if (huart2.Instance != USART2 || huart2.gState != HAL_UART_STATE_READY)
        return false;
    HAL_NVIC_SetPriority(USART2_IRQn, 5U, 0U);
    HAL_NVIC_ClearPendingIRQ(USART2_IRQn);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    return true;
}

bool port_uart_iniciar_tx(const uint8_t *datos, uint16_t longitud)
{
    return HAL_UART_Transmit_IT(&huart2, datos, longitud) == HAL_OK;
}

void port_uart_cancelar_tx(void)
{
    /* Sin DMA: AbortTransmit solo deshabilita IRQ y restaura el handle.
     * No espera al envio de bytes ni sondea banderas en un bucle. */
    (void)HAL_UART_AbortTransmit(&huart2);
    HAL_NVIC_ClearPendingIRQ(USART2_IRQn);
}

void port_uart_irq(void) { HAL_UART_IRQHandler(&huart2); }

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) uart_fin_tx_desde_isr(true);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) uart_fin_tx_desde_isr(false);
}
