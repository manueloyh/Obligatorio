#ifndef APP_UART_TX_H
#define APP_UART_TX_H
/* Entrada de tarea creada por app_integracion. argument: instancia UART ya
 * inicializada. Un solo consumidor por dispositivo; espera una trama y fin
 * por IT a traves del driver, sin acceder directamente al port ni a HAL. */
void app_uart_tx_task(void *argument);
#endif
