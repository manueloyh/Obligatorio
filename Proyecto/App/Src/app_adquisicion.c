/* Camino comun de las dos lectoras. La aplicacion etiqueta/publica;
 * el driver es quien serializa las transacciones y espera al hardware. */
#include "app_adquisicion.h"
#include "app_eventos.h"
#include "task.h"
#include <stddef.h>

#define PRESUPUESTO_SENSOR_MS 200U

static QueueHandle_t s_eventos;
static us015_t *s_sensor;
static uint32_t s_siguiente_intento;

/* Arranque previo al scheduler: recibe la cola ya creada por integracion.
 * Solo conserva la instancia si el driver termino correctamente su init. */
bool app_adquisicion_init(QueueHandle_t eventos)
{
    if (eventos == NULL || s_sensor != NULL) return false;
    us015_t *sensor = us015_instancia();
    if (us015_init(sensor) != US015_OK) return false;
    s_sensor = sensor;
    s_eventos = eventos;
    return true;
}

/* Solo desde Periodica/Boton. Devuelve si el evento pudo publicarse, NO si
 * el sensor midio bien: un SIN_ECO publicado tambien devuelve true.
 * El ID se asigna antes del mutex del driver e incluye intentos sin TRIG;
 * puede llegar fuera de orden y puede dar vuelta a0. Control lo compara.
 * fin_tick marca retorno del driver; medicion.tick es la marca de la valida.
 * No se conserva un puntero al evento local: xQueueSend copia su contenido. */
bool app_adquisicion_leer(app_origen_t origen, app_evento_medicion_t *salida)
{
    if (salida == NULL || s_sensor == NULL ||
        (origen != APP_ORIGEN_PERIODICA && origen != APP_ORIGEN_BOTON && origen != APP_ORIGEN_WEB))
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
    /* El driver no modifica salida ante error. App deja explicito que no
     * hay medida util en este evento; Control se guia por resultado. */
    if (evento.resultado != US015_OK)
        evento.medicion = (us015_medicion_t){0};

    *salida = evento;
    return true;
}

bool app_adquisicion_ejecutar(app_origen_t origen)
{
    if (origen != APP_ORIGEN_PERIODICA && origen != APP_ORIGEN_BOTON) return false;
    app_evento_medicion_t evento;
    if (!app_adquisicion_leer(origen, &evento)) return false;
    app_evento_t mensaje = {.tipo = APP_EVENTO_SENSOR, .datos.sensor = evento};
    return xQueueSend(s_eventos, &mensaje,
        pdMS_TO_TICKS(APP_EVENTOS_ESPERA_PUBLICAR_MS)) == pdTRUE;
}
