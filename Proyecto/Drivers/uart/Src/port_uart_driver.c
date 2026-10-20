/* Adaptacion USART2 STM32. Core/MSP configura PA2/PA3 y crea huart2.
 * Este port arma IT y traduce callbacks HAL a avisos del driver.
 * No conoce comandos ni crea colas. RX/TX comparten vector USART2_IRQn. */
#include "port_uart_driver.h"
#include "stm32f1xx_hal.h"

/* Recurso de plataforma generado por CubeMX, como en Clase 6, slide36. */
extern UART_HandleTypeDef huart2;
/* HAL recibe de forma asincrona: el destino debe vivir entre interrupciones,
 * por eso no es una variable local de activar_rx. Cada fin copia su byte. */
static uint8_t s_byte;

/* Comprobar el contrato generado (9600/8N1, full-duplex, sin DMA) en vez de
 * reconfigurarlo silenciosamente. IRQ inicialmente deshabilitada: RX se arma
 * desde tarea despues del scheduler. Prioridad5 es apta para FromISR. */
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

/* Rearme desde tarea dentro de critica del driver. Limpiar ORE/recepcion
 * anterior y pedir un byte IT. Aunque RX falle, el vector se mantiene porque
 * TX tambien lo necesita. No usar un buffer local cuya vida termine aqui. */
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

/* IT usa el buffer prestado por uart_procesar_tx hasta fin/cancelacion.
 * La llamada solo inicia: no espera a que todos los bits salgan al cable. */
bool port_uart_iniciar_tx(const uint8_t *datos, uint16_t longitud)
{
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    return HAL_UART_Transmit_IT(&huart2, datos, longitud) == HAL_OK;
}

/* Cerrar exclusivamente el lado transmisor antes de devolver su buffer. */
void port_uart_cancelar_tx(void)
{
    /* Sin DMA: deshabilita TXE/TC y restaura el handle sin sondear.
     * No borrar el pending del vector compartido: podria corresponder a RX. */
    (void)HAL_UART_AbortTransmit(&huart2);
}
/* Core llama desde USART2_IRQHandler; HAL atiende flags y deriva callbacks. */
void port_uart_irq(void) { HAL_UART_IRQHandler(&huart2); }

/* Contexto ISR: filtrar instancia y avisar fin al driver, sin esperar. */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) uart_fin_tx_desde_isr(true);
}

/* En cada byte correcto: copiar al driver y rearmar inmediatamente. Un error
 * de rearme se informa para que la tarea lo pueda reintentar despues. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart2) return;
    /* HAL puede avisar RxCplt antes de ErrorCallback con un byte corrupto. */
    if (huart->ErrorCode != HAL_UART_ERROR_NONE) return;
    uart_byte_desde_isr(s_byte);
    if (HAL_UART_Receive_IT(&huart2, &s_byte, 1U) != HAL_OK)
        uart_error_rx_desde_isr(true);
}

/* Contexto ISR. Invalidar continuidad y recuperar solo RX; abortar todo el
 * UART aca tambien destruiria una transmision que no tenia error. */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart2) return;
    /* Errores PE/FE/NE/ORE son de RX: no fallar una TX sana. */
    (void)HAL_UART_AbortReceive(&huart2);
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    bool ok = HAL_UART_Receive_IT(&huart2, &s_byte, 1U) == HAL_OK;
    uart_error_rx_desde_isr(!ok);
}
