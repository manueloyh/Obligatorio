#ifndef APP_ADQUISICION_H
#define APP_ADQUISICION_H

#include "FreeRTOS.h"
#include "queue.h"
#include "app_control.h"

/* Interno de App. Una vez, antes del scheduler; cola de eventos ya creada. */
bool app_adquisicion_init(QueueHandle_t eventos);
/* Solo tareas Periódica/Botón. Asigna orden de solicitud, lee y copia evento.
 * Encolado sin espera. false: no se publico (init/parametro/cola llena).
 * Control ordena por intento; ningun mutex adicional envuelve al sensor. */
bool app_adquisicion_ejecutar(app_origen_t origen);

#endif
