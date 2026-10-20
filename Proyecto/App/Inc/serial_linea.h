#ifndef SERIAL_LINEA_H
#define SERIAL_LINEA_H
#include <stdbool.h>
#include <stdint.h>
#define SERIAL_LINEA_MAX 63U
#define SERIAL_ENTRE_BYTES_MS 200U
typedef enum {
    SERIAL_NADA, SERIAL_LISTA, SERIAL_INVALIDA, SERIAL_LARGA,
    SERIAL_PERDIDA, SERIAL_INCOMPLETA
} serial_linea_resultado_t;
/* Estado local de RX: iniciar con ceros. texto es util ante SERIAL_LISTA;
 * descartar impide ejecutar restos danados; omitir_lf unifica CRLF.
 * No se comparte esta estructura con Control: se copia el comando parseado. */
typedef struct {
    char texto[SERIAL_LINEA_MAX + 1U];
    uint32_t ultimo_ms;
    uint16_t longitud;
    bool descartar, omitir_lf;
} serial_linea_t;
/* ASCII imprimible, CR/LF/CRLF. perdida viene de la secuencia del driver.
 * No edita texto con retrocesos. Una linea vacia se ignora. */
serial_linea_resultado_t serial_linea_byte(serial_linea_t *linea, uint8_t byte,
                                          bool perdida, uint32_t ahora_ms);
/* Llamar antes de incorporar el byte para invalidar una parcial vencida;
 * ahora_ms es tiempo observado por tarea, no instante fisico de recepcion. */
serial_linea_resultado_t serial_linea_expirar(serial_linea_t *linea, uint32_t ahora_ms);
#endif
