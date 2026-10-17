#ifndef APP_PRUEBA_UART_H
#define APP_PRUEBA_UART_H
#include <stdbool.h>
#include <stdint.h>
#include "us015.h"
typedef struct {
    bool inicializada, tarea_iniciada, rx_habilitada;
    uint32_t comandos_ok, errores_linea, errores_comando, fallos_envio;
    uint32_t eventos_descartados, pila_libre_min_palabras, heap_libre_min_bytes;
} app_uart_diag_t;
extern volatile app_uart_diag_t app_uart_prueba;
bool app_prueba_uart_init(void);
void app_prueba_uart_task(void *argument);
/* Copia eventos por cola; no lee diagnosticos globales de otras tareas. */
void app_prueba_uart_sensor(us015_status_t estado, const us015_medicion_t *dato,
                            const us015_diagnostico_t *diagnostico);
void app_prueba_uart_boton(uint32_t numero);
#endif
