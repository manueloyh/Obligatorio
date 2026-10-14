#ifndef APP_PRUEBA_LED_H
#define APP_PRUEBA_LED_H
#include <stdbool.h>
#include <stdint.h>
#include "led.h"

typedef enum {
    PRUEBA_LED_INICIO = 0,
    PRUEBA_LED_ENCENDIDO,
    PRUEBA_LED_APAGADO,
    PRUEBA_LED_ALTERNANDO,
    PRUEBA_LED_PAUSA,
    PRUEBA_LED_ERROR
} prueba_led_fase_t;

typedef struct {
    uint32_t comprobaciones_ok;
    uint32_t fallos;
    uint32_t ciclos;
    uint32_t alternancias;
    uint32_t ultimo_tick;
    uint32_t pila_libre_min_palabras;
    prueba_led_fase_t fase;
    led_status_t ultimo_resultado;
} prueba_led_diag_t;

/* Diagnostico de prueba para el debugger; no comunica datos entre tareas. */
extern volatile prueba_led_diag_t app_led_prueba;

bool app_prueba_led_init(void);
void app_prueba_led_task(void *argument);
#endif
