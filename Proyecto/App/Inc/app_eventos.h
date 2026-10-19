#ifndef APP_EVENTOS_H
#define APP_EVENTOS_H
#include "app_control.h"

typedef enum { APP_EVENTO_SENSOR, APP_CMD_ESTADO, APP_CMD_UMBRALES } app_evento_tipo_t;
typedef struct {
    app_evento_tipo_t tipo;
    union {
        app_evento_medicion_t sensor;
        struct { uint32_t u1_mm, u2_mm; } umbrales;
    } datos;
} app_evento_t;
#endif
