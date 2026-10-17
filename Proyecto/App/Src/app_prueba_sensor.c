#include "app_prueba_sensor.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>
#include "app_pruebas_config.h"
#if APP_PRUEBA_CON_UART
#include "app_prueba_uart.h"
#endif

volatile app_sensor_diag_t app_sensor_prueba = {
    .resultado_init = US015_ERR_STATE,
    .ultimo_estado = US015_ERR_STATE
};
static us015_t *s_sensor;

static bool comprobar(us015_status_t recibido, us015_status_t esperado)
{
    if (recibido != esperado) {
        app_sensor_prueba.fallos_contrato++;
        return false;
    }
    app_sensor_prueba.comprobaciones_ok++;
    return true;
}

bool app_prueba_sensor_init(void)
{
    s_sensor = us015_instancia();
    us015_medicion_t dato;
    if (!comprobar(us015_leer(NULL, &dato, 200U), US015_ERR_PARAM) ||
        !comprobar(us015_leer(s_sensor, NULL, 200U), US015_ERR_PARAM) ||
        !comprobar(us015_leer(s_sensor, &dato, 0U), US015_ERR_PARAM) ||
        !comprobar(us015_leer(s_sensor, &dato, 200U), US015_ERR_STATE)) return false;
    app_sensor_prueba.resultado_init = us015_init(s_sensor);
    if (!comprobar(app_sensor_prueba.resultado_init, US015_OK)) return false;
    app_sensor_prueba.sensor_inicializado = true;
    return comprobar(us015_init(s_sensor), US015_ERR_STATE);
}

void app_prueba_sensor_task(void *argument)
{
    (void)argument;
    app_sensor_prueba.tarea_iniciada = true;
    vTaskDelay(pdMS_TO_TICKS(100U));
    TickType_t referencia = xTaskGetTickCount();
    bool error_anterior = false;
    for (;;) {
        us015_medicion_t dato;
        app_sensor_prueba.inicio_tick = xTaskGetTickCount();
        us015_status_t estado = us015_leer(s_sensor, &dato, 200U);
        app_sensor_prueba.fin_tick = xTaskGetTickCount();
        app_sensor_prueba.intentos++;
        app_sensor_prueba.ultimo_estado = estado;
        app_sensor_prueba.ultima_valida = estado == US015_OK;
        if (estado == US015_OK) {
            app_sensor_prueba.validas++;
            if (error_anterior) app_sensor_prueba.recuperaciones++;
            app_sensor_prueba.ultima_medicion_valida = dato;
            app_sensor_prueba.tiene_ultima_valida = true;
        } else {
            if (estado == US015_ERR_SIN_ECO || estado == US015_ERR_ECO_INCOMPLETO)
                app_sensor_prueba.sin_eco++;
            else app_sensor_prueba.otros_errores++;
            /* Conserva el ultimo dato valido; no publica cero como distancia. */
        }
#if APP_PRUEBA_CON_UART
        us015_diagnostico_t diagnostico;
        bool tiene_diagnostico = us015_obtener_diagnostico(s_sensor, &diagnostico) == US015_OK;
        app_prueba_uart_sensor(estado, estado == US015_OK ? &dato : NULL,
                               tiene_diagnostico ? &diagnostico : NULL);
#endif
        error_anterior = estado != US015_OK;
        app_sensor_prueba.pila_libre_min_palabras = uxTaskGetStackHighWaterMark(NULL);
        vTaskDelayUntil(&referencia, pdMS_TO_TICKS(3000U));
    }
}
