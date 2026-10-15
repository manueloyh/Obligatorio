#include "app_prueba_boton.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>
#include "app_pruebas_config.h"
#if APP_PRUEBA_CON_UART
#include "app_prueba_uart.h"
#endif

volatile app_boton_diag_t app_boton_prueba = {.ultimo_estado = BOTON_ERR_STATE};
static boton_t *s_boton;
static bool comprobar(boton_status_t actual, boton_status_t esperado)
{
    if (actual != esperado) {
        app_boton_prueba.fallos++;
        return false;
    }
    app_boton_prueba.comprobaciones_ok++;
    return true;
}

bool app_prueba_boton_init(void)
{
    s_boton = boton_instancia();
    boton_evento_t evento;
    if (!comprobar(boton_init(NULL), BOTON_ERR_PARAM) ||
        !comprobar(boton_esperar_pulsacion(NULL, &evento, 100U), BOTON_ERR_PARAM) ||
        !comprobar(boton_esperar_pulsacion(s_boton, NULL, 100U), BOTON_ERR_PARAM) ||
        !comprobar(boton_esperar_pulsacion(s_boton, &evento, 0U), BOTON_ERR_PARAM) ||
        !comprobar(boton_esperar_pulsacion(s_boton, &evento, 1001U), BOTON_ERR_PARAM) ||
        !comprobar(boton_esperar_pulsacion(s_boton, &evento, 100U), BOTON_ERR_STATE) ||
        !comprobar(boton_init(s_boton), BOTON_OK) ||
        !comprobar(boton_init(s_boton), BOTON_ERR_STATE)) return false;
    app_boton_prueba.inicializado = true;
    return true;
}

void app_prueba_boton_task(void *argument)
{
    (void)argument;
    app_boton_prueba.tarea_iniciada = true;
    for (;;) {
        boton_evento_t evento;
        boton_status_t estado = boton_esperar_pulsacion(s_boton, &evento, 1000U);
        app_boton_prueba.ultimo_estado = estado;
        if (estado == BOTON_OK) {
            app_boton_prueba.pulsaciones++;
            app_boton_prueba.ultimo_evento = evento;
#if APP_PRUEBA_CON_UART
            app_prueba_uart_boton(evento.numero);
#endif
        } else if (estado == BOTON_TIMEOUT) {
            app_boton_prueba.esperas_sin_pulsacion++;
        } else {
            app_boton_prueba.fallos++;
            vTaskSuspend(NULL);
        }
        app_boton_prueba.pila_libre_min_palabras = uxTaskGetStackHighWaterMark(NULL);
    }
}
