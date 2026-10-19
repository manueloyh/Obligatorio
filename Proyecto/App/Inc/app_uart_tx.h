#ifndef APP_UART_TX_H
#define APP_UART_TX_H
/* argument: instancia UART ya inicializada. Un solo consumidor por dispositivo. */
void app_uart_tx_task(void *argument);
#endif
