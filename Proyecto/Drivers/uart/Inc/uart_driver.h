#ifndef UART_DRIVER_H
#define UART_DRIVER_H
#include <stdint.h>

#define UART_TX_MAX 96U
typedef enum { UART_OK = 0, UART_ERR_PARAM, UART_ERR_STATE, UART_ERR_COLA } uart_status_t;
typedef struct uart_driver uart_driver_t;
typedef struct {
    uint32_t encoladas;
    uint32_t enviadas;
    uint32_t fallos_tx;
    uint32_t cola_llena;
    uint32_t pila_libre_min_palabras;
} uart_tx_diag_t;
extern volatile uart_tx_diag_t uart_tx_diag;

uart_driver_t *uart_instancia(void);
/* Solo TX en esta etapa. Crea cola y tarea unica antes del scheduler. */
uart_status_t uart_init(uart_driver_t *dev);
/* Copia la trama a la cola. OK significa aceptada, no confirmacion remota.
 * Solo tareas; timeout de cola 0..1000 ms. No requiere terminador NUL. */
uart_status_t uart_enviar(uart_driver_t *dev, const uint8_t *datos,
                          uint16_t longitud, uint32_t timeout_ms);
#endif
