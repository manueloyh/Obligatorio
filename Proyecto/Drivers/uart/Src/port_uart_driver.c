#include "port_uart_driver.h"
#include "stm32f1xx_hal.h"

/* Recurso de plataforma generado por CubeMX, como en Clase 6, slide36. */
extern UART_HandleTypeDef huart2;
static uint8_t s_byte;

bool port_uart_init(void)
{
    if (huart2.Instance != USART2 || huart2.gState != HAL_UART_STATE_READY ||
        huart2.RxState != HAL_UART_STATE_READY || huart2.Init.BaudRate != 9600U ||
        huart2.Init.WordLength != UART_WORDLENGTH_8B ||
        huart2.Init.StopBits != UART_STOPBITS_1 || huart2.Init.Parity != UART_PARITY_NONE ||
        huart2.Init.Mode != UART_MODE_TX_RX || huart2.Init.HwFlowCtl != UART_HWCONTROL_NONE ||
        huart2.hdmarx != NULL || huart2.hdmatx != NULL) return false;
    HAL_NVIC_DisableIRQ(USART2_IRQn);
    HAL_NVIC_SetPriority(USART2_IRQn, 5U, 0U);
    HAL_NVIC_ClearPendingIRQ(USART2_IRQn);
    return true;
}

bool port_uart_activar_rx(void)
{
    /* Desde tarea y dentro de seccion critica: colas y scheduler ya existen. */
    (void)HAL_UART_AbortReceive(&huart2);
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    bool ok = HAL_UART_Receive_IT(&huart2, &s_byte, 1U) == HAL_OK;
    /* TX tambien usa este vector; no deshabilitarlo ante error de RX. */
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    return ok;
}

bool port_uart_iniciar_tx(const uint8_t *datos, uint16_t longitud)
{
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    return HAL_UART_Transmit_IT(&huart2, datos, longitud) == HAL_OK;
}

void port_uart_cancelar_tx(void)
{
    /* Sin DMA: deshabilita TXE/TC y restaura el handle sin sondear.
     * No borrar el pending del vector compartido: podria corresponder a RX. */
    (void)HAL_UART_AbortTransmit(&huart2);
}
void port_uart_irq(void) { HAL_UART_IRQHandler(&huart2); }

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) uart_fin_tx_desde_isr(true);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart2) return;
    /* HAL puede avisar RxCplt antes de ErrorCallback con un byte corrupto. */
    if (huart->ErrorCode != HAL_UART_ERROR_NONE) return;
    uart_byte_desde_isr(s_byte);
    if (HAL_UART_Receive_IT(&huart2, &s_byte, 1U) != HAL_OK)
        uart_error_rx_desde_isr(true);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart2) return;
    /* Errores PE/FE/NE/ORE son de RX: no fallar una TX sana. */
    (void)HAL_UART_AbortReceive(&huart2);
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    bool ok = HAL_UART_Receive_IT(&huart2, &s_byte, 1U) == HAL_OK;
    uart_error_rx_desde_isr(!ok);
}
