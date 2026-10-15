#ifndef PORT_UART_DRIVER_H
#define PORT_UART_DRIVER_H
#include <stdbool.h>
#include <stdint.h>

bool port_uart_init(void);
bool port_uart_iniciar_tx(const uint8_t *datos, uint16_t longitud);
void port_uart_cancelar_tx(void);
void port_uart_irq(void);
void uart_fin_tx_desde_isr(bool correcto);
#endif
