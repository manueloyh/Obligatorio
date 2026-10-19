#ifndef SERIAL_PRUEBA_H
#define SERIAL_PRUEBA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define SERIAL_LINEA_MAX 63U
#define SERIAL_ENTRE_BYTES_MS 1000U
typedef enum {
    SERIAL_NADA, SERIAL_LISTA, SERIAL_INVALIDA, SERIAL_LARGA,
    SERIAL_PERDIDA, SERIAL_INCOMPLETA
} serial_linea_resultado_t;
typedef struct {
    char texto[SERIAL_LINEA_MAX + 1U];
    uint32_t ultimo_ms;
    uint16_t longitud;
    bool descartar, omitir_lf;
} serial_linea_t;
typedef struct {
    uint32_t configuracion; /* SOLO ensayo, no es configuracion del sistema. */
    uint32_t comandos_ok;
    uint32_t sensor_estado, distancia_mm;
    bool ultima_valida, tiene_valida;
} serial_prueba_estado_t;
serial_linea_resultado_t serial_linea_byte(serial_linea_t *linea, uint8_t byte,
                                          bool perdida, uint32_t ahora_ms);
serial_linea_resultado_t serial_linea_expirar(serial_linea_t *linea, uint32_t ahora_ms);
/* Framing compartido con App final; el ensayo conserva su plazo de1000ms. */
serial_linea_resultado_t serial_linea_expirar_con_plazo(serial_linea_t *linea,
                                                      uint32_t ahora_ms, uint32_t plazo_ms);
/* Devuelve true para comando valido. Una respuesta siempre cabe en UART_TX_MAX. */
bool serial_prueba_responder(serial_prueba_estado_t *estado, const char *linea,
                            char *respuesta, size_t capacidad);
#endif
