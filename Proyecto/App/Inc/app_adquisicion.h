#ifndef APP_ADQUISICION_H
#define APP_ADQUISICION_H

#include "FreeRTOS.h"
#include "queue.h"
#include "app_control.h"

/* Interno de App. Una vez, antes del scheduler; cola de eventos ya creada. */
bool app_adquisicion_init(QueueHandle_t eventos);
/* Solo tareas Periódica/Botón. Asigna orden de solicitud, lee y copia evento.
 * true significa evento publicado, aunque su resultado sea un error del sensor.
 * Encolado con espera maxima de20ms, adicional al presupuesto del sensor.
 * false: no se publico (init/parametro/cola llena al vencer la espera).
 * Control ordena por intento; ningun mutex adicional envuelve al sensor. */
bool app_adquisicion_ejecutar(app_origen_t origen);

/* Lee sin publicar; salida por valor, tambien ante error del sensor. */
bool app_adquisicion_leer(app_origen_t origen, app_evento_medicion_t *salida);
#endif
