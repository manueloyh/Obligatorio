#ifndef APP_INTEGRACION_H
#define APP_INTEGRACION_H

#include "app_control.h"

/* Fotos para debugger. Ninguna tarea las lee como canal de comunicación. */
typedef struct {
    bool inicializada;
    app_control_estado_t control;
    uint32_t fallos_periodica;
    uint32_t fallos_boton;
    uint32_t fallos_control;
    uint32_t fallos_led;
    uint32_t pulsaciones;
    uint32_t pila_periodica;
    uint32_t pila_boton;
    uint32_t pila_control;
    uint32_t pila_led;
} app_integracion_diag_t;

extern volatile app_integracion_diag_t app_integracion_diag;
/* Etapa local: cuatro tareas. Protocolo y tareas UART finales aún pendientes.
 * Una sola llamada antes del scheduler. Un fallo de init es fatal al arranque. */
bool app_integracion_init(void);

#endif
