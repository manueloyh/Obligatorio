#ifndef APP_EVENTOS_H
#define APP_EVENTOS_H
#include "app_control.h"

/* Maximo bloqueo al publicar desde tarea. Si hay lugar, no espera.
 * Politica compartida por lectores de sensor y UART RX; nunca desde ISR. */
#define APP_EVENTOS_ESPERA_PUBLICAR_MS 20U

typedef enum { APP_EVENTO_SENSOR, APP_CMD_ESTADO, APP_CMD_UMBRALES } app_evento_tipo_t;
typedef struct {
    app_evento_tipo_t tipo;
    union {
        app_evento_medicion_t sensor;
        struct { uint32_t u1_mm, u2_mm; } umbrales;
    } datos;
} app_evento_t;
#endif
