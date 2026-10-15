#ifndef APP_PRUEBA_BOTON_H
#define APP_PRUEBA_BOTON_H
#include <stdbool.h>
#include <stdint.h>
#include "boton.h"
typedef struct {
    uint32_t comprobaciones_ok;
    uint32_t fallos;
    uint32_t pulsaciones;
    uint32_t esperas_sin_pulsacion;
    uint32_t pila_libre_min_palabras;
    bool inicializado;
    bool tarea_iniciada;
    boton_status_t ultimo_estado;
    boton_evento_t ultimo_evento;
} app_boton_diag_t;
extern volatile app_boton_diag_t app_boton_prueba;
bool app_prueba_boton_init(void);
void app_prueba_boton_task(void *argument);
#endif
