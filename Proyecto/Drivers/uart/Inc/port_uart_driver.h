#ifndef PORT_UART_DRIVER_H
#define PORT_UART_DRIVER_H
#include <stdbool.h>
#include <stdint.h>
/* Interfaz interna: Core crea huart2; el .c valida configuracion y usa HAL.
 * init antes del scheduler. activar_rx/iniciar_tx/cancelar_tx desde driver
 * en sus regiones criticas; irq desde el vector USART2 de Core. Los buffers
 * prestados a IT deben seguir vivos hasta finalizacion o cancelacion. */
bool port_uart_init(void);
bool port_uart_activar_rx(void);
bool port_uart_iniciar_tx(const uint8_t *datos, uint16_t longitud);
void port_uart_cancelar_tx(void);
void port_uart_irq(void);
/* Interfaz interna port -> driver. Solo desde ISR posterior al scheduler. */
void uart_fin_tx_desde_isr(bool correcto);
void uart_byte_desde_isr(uint8_t dato);
void uart_error_rx_desde_isr(bool fallo_rearme);
#endif
