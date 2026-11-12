#ifndef APP_INTEGRACION_H
#define APP_INTEGRACION_H

#include "app_control.h"

/* Fotos para debugger. Ninguna tarea las lee como canal de comunicación.
 * pila_* son minimos libres historicos en PALABRAS de4bytes, actualizados
 * cuando esa tarea pasa por su punto de muestreo; cero puede ser sin foto.
 * heap_minimo_bytes es minimo historico copiado, no heap libre instantaneo.
 * Distintas tareas escriben campos distintos: la estructura no es una foto
 * atomica de todo el sistema. volatile no aporta sincronizacion por si solo. */
typedef struct {
    bool inicializada;
    app_control_estado_t control;
    uint32_t fallos_periodica;
    uint32_t fallos_mailbox_w;
    uint32_t fallos_boton;
    uint32_t fallos_control;
    uint32_t fallos_led;
    uint32_t pulsaciones;
    uint32_t pila_periodica;
    uint32_t pila_boton;
    uint32_t pila_control;
    uint32_t pila_led;
    uint32_t pila_uart_rx;
    uint32_t comandos_procesados;
    uint32_t errores_config;
    uint32_t errores_linea;
    uint32_t errores_comando;
    uint32_t eventos_descartados_rx;
    uint32_t fallos_envio_control;
    uint32_t fallos_envio_rx;
    uint32_t heap_minimo_bytes;
    bool rx_habilitada;
} app_integracion_diag_t;

extern volatile app_integracion_diag_t app_integracion_diag;
/* Crea la aplicacion final de seis tareas. Una llamada antes del scheduler.
 * Un fallo de init es fatal al arranque. */
bool app_integracion_init(void);

#endif
