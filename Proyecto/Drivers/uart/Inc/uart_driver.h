#ifndef UART_DRIVER_H
#define UART_DRIVER_H
#include <stdbool.h>
#include <stdint.h>
#define UART_TX_MAX 128U
#define UART_TX_COLA 4U
#define UART_RX_COLA 64U
/* Estados internos de API, no codigos numericos del protocolo de texto.
 * ERR_COLA indica que no se encolo la trama; ERR_TX que una trama consumida
 * no completo su transmision. TIMEOUT de cola vacia es normal en TX/RX. */
typedef enum {
    UART_OK = 0, UART_ERR_PARAM, UART_ERR_STATE, UART_ERR_COLA,
    UART_TIMEOUT, UART_ERR_OCUPADO, UART_ERR_TX
} uart_status_t;
typedef struct uart_driver uart_driver_t;
/* Una discontinuidad obliga al consumidor a descartar hasta fin de linea. */
typedef struct { uint8_t byte; bool discontinuidad; } uart_rx_t;
/* Solo debugger. enviadas es fin confirmado por periférico, no ACK remoto.
 * pila_tx_libre_min_palabras se actualiza al tomar una trama en TX; una
 * siguiente transmision refresca la huella de caminos anteriores. */
typedef struct {
    uint32_t encoladas, cola_llena, enviadas, fallos_tx;
    uint32_t bytes_rx, descartados_rx, errores_rx, fallos_rearme_rx;
    uint32_t pila_tx_libre_min_palabras;
} uart_diag_t;
extern volatile uart_diag_t uart_diag;
uart_driver_t *uart_instancia(void);
/* Una vez, antes del scheduler. Crea objetos y port; no crea tareas ni arma RX. */
uart_status_t uart_init(uart_driver_t *dev);
/* Desde tarea: habilita RX; puede repetirse para recuperar un rearme fallido. */
uart_status_t uart_activar_rx(uart_driver_t *dev);
/* Copia 1..128 bytes. OK significa encolado, NO entrega confirmada en la PC.
 * Timeout de cola 0..1000 ms; cada TX tiene presupuesto interno de 250 ms. */
uart_status_t uart_enviar(uart_driver_t *dev, const uint8_t *datos,
                          uint16_t longitud, uint32_t timeout_ms);
/* Solo desde la unica tarea TX creada por App. Consume UNA trama copiada.
 * espera_cola_ms=0..1000 limita solo la espera de cola. Luego TX espera hasta
 * 250ms adicionales por fin IT. UART_TIMEOUT: no habia trama (normal).
 * UART_OK: TX confirmada por el periferico, no ACK remoto. UART_ERR_TX:
 * inicio/fin/timeout de TX fallido, trama consumida sin reintento automatico.
 * Un segundo consumidor concurrente recibe UART_ERR_OCUPADO. Conserva RX. */
uart_status_t uart_procesar_tx(uart_driver_t *dev, uint32_t espera_cola_ms);
/* Un consumidor habitual. Presupuesto 0..1000 ms, incluye mutex y cola.
 * Salida intacta en error/timeout. No interpretar bytes en ISR. */
uart_status_t uart_recibir(uart_driver_t *dev, uart_rx_t *dato, uint32_t timeout_ms);
#endif
