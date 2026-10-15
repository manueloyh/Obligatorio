#ifndef APP_PRUEBA_SENSOR_H
#define APP_PRUEBA_SENSOR_H
#include <stdbool.h>
#include <stdint.h>
#include "us015.h"

typedef struct {
    uint32_t comprobaciones_ok;
    uint32_t fallos_contrato;
    uint32_t intentos;
    uint32_t validas;
    uint32_t sin_eco;
    uint32_t otros_errores;
    uint32_t recuperaciones;
    uint32_t fallos_serial;
    uint32_t pila_libre_min_palabras;
    uint32_t inicio_tick;
    uint32_t fin_tick;
    /* Estos campos separan arranque, tarea y resultado de medicion. */
    us015_status_t resultado_init;
    bool sensor_inicializado;
    bool uart_inicializada;
    bool tarea_iniciada;
    us015_status_t ultimo_estado;
    bool ultima_valida;
    bool tiene_ultima_valida;
    us015_medicion_t ultima_medicion_valida;
} app_sensor_diag_t;
extern volatile app_sensor_diag_t app_sensor_prueba;
bool app_prueba_sensor_init(void);
void app_prueba_sensor_task(void *argument);
#endif
