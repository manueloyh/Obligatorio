#include "app_prueba_led.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>

volatile prueba_led_diag_t app_led_prueba;
static led_t *s_led;

static bool comprobar(led_status_t observado, led_status_t esperado)
{
    app_led_prueba.ultimo_resultado = observado;
    if (observado != esperado) {
        app_led_prueba.fallos++;
        app_led_prueba.fase = PRUEBA_LED_ERROR;
        return false;
    }
    app_led_prueba.comprobaciones_ok++;
    return true;
}

bool app_prueba_led_init(void)
{
    s_led = led_instancia();
    /* Contrato publico: NULL, operaciones antes de init y doble init. */
    return comprobar(led_init(NULL), LED_ERR_PARAM)
        && comprobar(led_prender(NULL), LED_ERR_PARAM)
        && comprobar(led_apagar(NULL), LED_ERR_PARAM)
        && comprobar(led_toggle(NULL), LED_ERR_PARAM)
        && comprobar(led_prender(s_led), LED_ERR_STATE)
        && comprobar(led_apagar(s_led), LED_ERR_STATE)
        && comprobar(led_toggle(s_led), LED_ERR_STATE)
        && comprobar(led_init(s_led), LED_OK)
        && comprobar(led_init(s_led), LED_ERR_STATE);
}

static void aplicar(led_status_t resultado)
{
    app_led_prueba.ultimo_resultado = resultado;
    if (resultado != LED_OK) {
        app_led_prueba.fallos++;
        app_led_prueba.fase = PRUEBA_LED_ERROR;
        (void)led_apagar(s_led);
        vTaskSuspend(NULL);
    }
}

static void fase(prueba_led_fase_t nueva)
{
    app_led_prueba.fase = nueva;
    app_led_prueba.ultimo_tick = (uint32_t)xTaskGetTickCount();
    app_led_prueba.pila_libre_min_palabras =
        (uint32_t)uxTaskGetStackHighWaterMark(NULL);
}

void app_prueba_led_task(void *argument)
{
    (void)argument;
    for (;;) {
        fase(PRUEBA_LED_ENCENDIDO);
        aplicar(led_prender(s_led));
        vTaskDelay(pdMS_TO_TICKS(2000U));

        fase(PRUEBA_LED_APAGADO);
        aplicar(led_apagar(s_led));
        vTaskDelay(pdMS_TO_TICKS(2000U));

        fase(PRUEBA_LED_ALTERNANDO);
        TickType_t referencia = xTaskGetTickCount();
        for (uint32_t i = 0U; i < 6U; ++i) {
            aplicar(led_toggle(s_led));
            app_led_prueba.alternancias++;
            vTaskDelayUntil(&referencia, pdMS_TO_TICKS(500U));
        }

        fase(PRUEBA_LED_PAUSA);
        aplicar(led_apagar(s_led));
        vTaskDelay(pdMS_TO_TICKS(2000U));
        app_led_prueba.ciclos++;
    }
}
