#ifndef APP_EVENTOS_H
#define APP_EVENTOS_H
#include "app_control.h"

/* Maximo bloqueo al publicar desde tarea. Si hay lugar, no espera.
 * Politica compartida por lectores de sensor y UART RX; nunca desde ISR. */
#define APP_EVENTOS_ESPERA_PUBLICAR_MS 20U

typedef enum { APP_EVENTO_SENSOR, APP_CMD_ESTADO, APP_CMD_UMBRALES, APP_CMD_MEDIR, APP_EVENTO_RX_LISTA } app_evento_tipo_t;
/* Sobre copiado por valor: tipo indica que miembro de la union es valido.
 * SENSOR lleva resultado y origen; UMBRALES lleva ambos valores; ESTADO no
 * usa datos. No contiene punteros a buffers locales ni referencias a HAL. */
typedef struct {
    app_evento_tipo_t tipo;
    uint32_t request_id; /* 0: comando antiguo o evento espontaneo. */
    union {
        app_evento_medicion_t sensor;
        struct { uint32_t u1_mm, u2_mm; } umbrales;
    } datos;
} app_evento_t;
#endif
