#include "app_prueba_sensor.h"
#include "uart_driver.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

volatile app_sensor_diag_t app_sensor_prueba = {
    .resultado_init = US015_ERR_STATE,
    .ultimo_estado = US015_ERR_STATE
};
static us015_t *s_sensor;
static uart_driver_t *s_uart;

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
    s_uart = uart_instancia();
    us015_medicion_t dato;
    if (!comprobar(us015_leer(NULL, &dato, 200U), US015_ERR_PARAM) ||
        !comprobar(us015_leer(s_sensor, NULL, 200U), US015_ERR_PARAM) ||
        !comprobar(us015_leer(s_sensor, &dato, 0U), US015_ERR_PARAM) ||
        !comprobar(us015_leer(s_sensor, &dato, 200U), US015_ERR_STATE)) return false;
    app_sensor_prueba.resultado_init = us015_init(s_sensor);
    if (!comprobar(app_sensor_prueba.resultado_init, US015_OK)) return false;
    app_sensor_prueba.sensor_inicializado = true;
    if (!comprobar(us015_init(s_sensor), US015_ERR_STATE)) return false;
    app_sensor_prueba.uart_inicializada = uart_init(s_uart) == UART_OK;
    return app_sensor_prueba.uart_inicializada;
}

static const char *nombre_error(us015_status_t estado)
{
    switch (estado) {
    case US015_ERR_SIN_ECO: return "SIN_ECO";
    case US015_ERR_ECO_INCOMPLETO: return "ECO_INCOMPLETO";
    case US015_ERR_ECHO_ALTO: return "ECHO_ALTO";
    case US015_ERR_RANGO: return "FUERA_RANGO";
    case US015_ERR_OCUPADO: return "OCUPADO";
    case US015_ERR_CAPTURA: return "CAPTURA";
    case US015_ERR_PARAM: return "PARAMETRO";
    default: return "ESTADO";
    }
}

static void enviar(const char *linea, size_t longitud)
{
    if (longitud == 0U || longitud > UART_TX_MAX ||
        uart_enviar(s_uart, (const uint8_t *)linea, (uint16_t)longitud, 20U) != UART_OK)
        app_sensor_prueba.fallos_serial++;
}

void app_prueba_sensor_task(void *argument)
{
    (void)argument;
    app_sensor_prueba.tarea_iniciada = true;
    const char *banner = "TEST,US015,distancia_mm,pulso_us,9600,8N1\r\n";
    enviar(banner, strlen(banner));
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
        char linea[UART_TX_MAX];
        int longitud;
        if (estado == US015_OK) {
            app_sensor_prueba.validas++;
            if (error_anterior) app_sensor_prueba.recuperaciones++;
            app_sensor_prueba.ultima_medicion_valida = dato;
            app_sensor_prueba.tiene_ultima_valida = true;
            longitud = snprintf(linea, sizeof(linea), "TEST,MEAS,%lu,%lu,%lu\r\n",
                (unsigned long)dato.numero, (unsigned long)dato.distancia_mm,
                (unsigned long)dato.pulso_us);
        } else {
            if (estado == US015_ERR_SIN_ECO || estado == US015_ERR_ECO_INCOMPLETO)
                app_sensor_prueba.sin_eco++;
            else app_sensor_prueba.otros_errores++;
            longitud = snprintf(linea, sizeof(linea), "TEST,ERR,%lu,%s\r\n",
                (unsigned long)app_sensor_prueba.intentos, nombre_error(estado));
            /* Conserva el ultimo dato valido; no publica cero como distancia. */
        }
        error_anterior = estado != US015_OK;
        if (longitud > 0 && (size_t)longitud < sizeof(linea))
            enviar(linea, (size_t)longitud);
        else app_sensor_prueba.fallos_serial++;
        app_sensor_prueba.pila_libre_min_palabras = uxTaskGetStackHighWaterMark(NULL);
        vTaskDelayUntil(&referencia, pdMS_TO_TICKS(3000U));
    }
}
