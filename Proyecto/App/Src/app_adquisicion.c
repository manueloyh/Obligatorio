#include "app_adquisicion.h"
#include "app_eventos.h"
#include "task.h"
#include <stddef.h>

#define PRESUPUESTO_SENSOR_MS 200U

static QueueHandle_t s_eventos;
static us015_t *s_sensor;
static uint32_t s_siguiente_intento;

bool app_adquisicion_init(QueueHandle_t eventos)
{
    if (eventos == NULL || s_sensor != NULL) return false;
    us015_t *sensor = us015_instancia();
    if (us015_init(sensor) != US015_OK) return false;
    s_sensor = sensor;
    s_eventos = eventos;
    return true;
}

bool app_adquisicion_ejecutar(app_origen_t origen)
{
    if (s_sensor == NULL ||
        (origen != APP_ORIGEN_PERIODICA && origen != APP_ORIGEN_BOTON))
        return false;
    app_evento_medicion_t evento = {.origen = origen};
    /* Breve seccion critica SOLO para asignar el orden de solicitud.
     * El driver conserva su mutex, timeout y captura sin cambios. */
    taskENTER_CRITICAL();
    evento.intento = ++s_siguiente_intento;
    taskEXIT_CRITICAL();
    evento.resultado = us015_leer(s_sensor, &evento.medicion,
                                 PRESUPUESTO_SENSOR_MS);
    evento.fin_tick = (uint32_t)xTaskGetTickCount();
    if (evento.resultado != US015_OK)
        evento.medicion = (us015_medicion_t){0};

    /* El driver ya libero el sensor. Si la cola esta llena, ceder CPU hasta
     * 20ms para que Control libere lugar; vencido el plazo, contar descarte. */
    app_evento_t mensaje = {.tipo = APP_EVENTO_SENSOR, .datos.sensor = evento};
    return xQueueSend(s_eventos, &mensaje,
                     pdMS_TO_TICKS(APP_EVENTOS_ESPERA_PUBLICAR_MS)) == pdTRUE;
}
