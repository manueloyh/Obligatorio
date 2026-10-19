#include "app_integracion.h"
#include "app_adquisicion.h"
#include "boton.h"
#include "led.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stddef.h>

/* Capacidad de trabajo de esta etapa local, pendiente del detalle final. */
#define EVENTOS_CAPACIDAD_LOCAL 4U
#define PERIODO_MS 3000U

volatile app_integracion_diag_t app_integracion_diag;
static QueueHandle_t s_eventos;
static QueueHandle_t s_led_orden;
static boton_t *s_boton;
static led_t *s_led;
static TaskHandle_t s_periodica_handle, s_boton_handle;
static TaskHandle_t s_control_handle, s_led_handle;

static void tarea_periodica(void *argument)
{
    (void)argument;
    TickType_t calendario = xTaskGetTickCount();
    for (;;) {
        if (!app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA))
            app_integracion_diag.fallos_periodica++;
        app_integracion_diag.pila_periodica = uxTaskGetStackHighWaterMark(NULL);
        /* Solo esta tarea modifica su calendario; el botón no lo reinicia. */
        vTaskDelayUntil(&calendario, pdMS_TO_TICKS(PERIODO_MS));
    }
}

static void tarea_boton(void *argument)
{
    (void)argument;
    for (;;) {
        boton_evento_t pulsacion;
        boton_status_t resultado = boton_esperar_pulsacion(s_boton, &pulsacion, 1000U);
        if (resultado == BOTON_OK) {
            app_integracion_diag.pulsaciones++;
            if (!app_adquisicion_ejecutar(APP_ORIGEN_BOTON))
                app_integracion_diag.fallos_boton++;
        } else if (resultado != BOTON_TIMEOUT) {
            app_integracion_diag.fallos_boton++;
            vTaskSuspend(NULL);
        }
        app_integracion_diag.pila_boton = uxTaskGetStackHighWaterMark(NULL);
    }
}

static void tarea_control(void *argument)
{
    (void)argument;
    app_control_estado_t estado;
    app_control_iniciar(&estado);
    app_integracion_diag.control = estado;
    for (;;) {
        app_evento_medicion_t evento;
        if (xQueueReceive(s_eventos, &evento, portMAX_DELAY) == pdTRUE) {
            if (app_control_procesar(&estado, &evento)) {
                if (xQueueOverwrite(s_led_orden, &estado.led) != pdPASS)
                    app_integracion_diag.fallos_control++;
            }
            app_integracion_diag.control = estado;
        }
        app_integracion_diag.pila_control = uxTaskGetStackHighWaterMark(NULL);
    }
}

static void aplicar_led(led_status_t resultado)
{
    if (resultado != LED_OK) {
        app_integracion_diag.fallos_led++;
        (void)led_apagar(s_led);
        vTaskSuspend(NULL);
    }
}

static void tarea_led(void *argument)
{
    (void)argument;
    app_orden_led_t orden = {0};
    TickType_t referencia = xTaskGetTickCount();
    aplicar_led(led_apagar(s_led));
    for (;;) {
        TickType_t semiperiodo = pdMS_TO_TICKS(orden.semiperiodo_ms);
        TickType_t transcurrido = xTaskGetTickCount() - referencia;
        TickType_t espera = semiperiodo == 0U ? portMAX_DELAY :
            (transcurrido < semiperiodo ? semiperiodo - transcurrido : 0U);
        app_orden_led_t nueva;
        if (xQueueReceive(s_led_orden, &nueva, espera) == pdTRUE) {
            if (nueva.semiperiodo_ms != orden.semiperiodo_ms) {
                orden = nueva;
                aplicar_led(orden.semiperiodo_ms == 0U ?
                            led_apagar(s_led) : led_prender(s_led));
                referencia = xTaskGetTickCount();
            }
        } else if (semiperiodo != 0U) {
            aplicar_led(led_toggle(s_led));
            referencia = xTaskGetTickCount();
        }
        app_integracion_diag.pila_led = uxTaskGetStackHighWaterMark(NULL);
    }
}

bool app_integracion_init(void)
{
    if (s_eventos != NULL) return false;
    s_eventos = xQueueCreate(EVENTOS_CAPACIDAD_LOCAL, sizeof(app_evento_medicion_t));
    s_led_orden = xQueueCreate(1U, sizeof(app_orden_led_t));
    if (s_eventos == NULL || s_led_orden == NULL) return false;
    s_led = led_instancia();
    s_boton = boton_instancia();
    if (led_init(s_led) != LED_OK || boton_init(s_boton) != BOTON_OK ||
        !app_adquisicion_init(s_eventos)) return false;

    /* Prioridades de tareas acordadas. Las IRQ conservan prioridad 5. */
    if (xTaskCreate(tarea_periodica, "periodica", 512U, NULL,
                    tskIDLE_PRIORITY + 2U, &s_periodica_handle) != pdPASS ||
        xTaskCreate(tarea_boton, "boton", 512U, NULL,
                    tskIDLE_PRIORITY + 3U, &s_boton_handle) != pdPASS ||
        xTaskCreate(tarea_control, "control", 384U, NULL,
                    tskIDLE_PRIORITY + 1U, &s_control_handle) != pdPASS ||
        xTaskCreate(tarea_led, "led", 256U, NULL,
                    tskIDLE_PRIORITY + 2U, &s_led_handle) != pdPASS) return false;
    app_integracion_diag.inicializada = true;
    return true;
}
