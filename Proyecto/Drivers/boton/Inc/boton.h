#ifndef BOTON_H
#define BOTON_H
#include <stdint.h>

typedef enum { BOTON_OK = 0, BOTON_ERR_PARAM, BOTON_ERR_STATE,
               BOTON_TIMEOUT, BOTON_ERR_OCUPADO } boton_status_t;
/* Objeto opaco: App recibe pulsaciones, no flancos ni recursos EXTI/RTOS. */
typedef struct boton boton_t;
typedef struct { uint32_t numero; uint32_t tick_confirmacion; } boton_evento_t;

/* numero cuenta presiones confirmadas; tick_confirmacion no es el instante
 * del primer rebote sino de la confirmacion estable por el consumidor. */
boton_t *boton_instancia(void);
/* Una vez, antes del scheduler. Si arranca apretado no cuenta esa pulsacion. */
boton_status_t boton_init(boton_t *dev);
/* Solo tareas. Un consumidor habitual; mutex serializa llamadas concurrentes.
 * Presupuesto total 1..1000 ms, incluida espera del mutex y antirrebote.
 * Entrega una vez por presion estable (30 ms); necesita liberacion estable
 * antes de aceptar otra. Sin auto-repeticion. Salida intacta ante error/timeout.
 * Consumir continuamente: no conserva un historial de pulsaciones pasadas. */
boton_status_t boton_esperar_pulsacion(boton_t *dev, boton_evento_t *evento,
                                      uint32_t timeout_ms);
#endif
