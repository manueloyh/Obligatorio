#include "app.h"
#include "app_pruebas_config.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>

volatile app_error_t app_rtos_error;
volatile uint32_t app_heap_libre_tras_init_bytes;
TaskHandle_t app_led_task_handle;
TaskHandle_t app_sensor_task_handle;
TaskHandle_t app_boton_task_handle;
TaskHandle_t app_uart_task_handle;
#if APP_MODO_INTEGRACION
#include "app_integracion.h"
#endif
#if APP_PRUEBA_CON_UART
#include "app_prueba_uart.h"
#include "app_uart_tx.h"
#include "uart_driver.h"
#endif

#if APP_PRUEBA_CON_LED
#include "app_prueba_led.h"
#endif
#if APP_PRUEBA_CON_SENSOR
#include "app_prueba_sensor.h"
#endif

#if APP_PRUEBA_CON_BOTON
#include "app_prueba_boton.h"
#endif

bool app_init(void)
{
    /* Inicializar una vez, antes de que arranque el scheduler. */
#if APP_MODO_INTEGRACION
    if (!app_integracion_init()) return false;
#endif
#if APP_PRUEBA_CON_UART
    if (!app_prueba_uart_init()) return false;
    /* Ensayos anteriores: mismo consumidor, ahora propiedad de App. */
    if (xTaskCreate(app_uart_tx_task, "uart_tx", 256U, uart_instancia(),
                    tskIDLE_PRIORITY + 2U, NULL) != pdPASS) return false;
#endif
#if APP_PRUEBA_CON_BOTON
    if (!app_prueba_boton_init()) return false;
#endif
#if APP_PRUEBA_CON_LED
    if (!app_prueba_led_init()) return false;
#endif
#if APP_PRUEBA_CON_SENSOR
    if (!app_prueba_sensor_init()) return false;
#endif

#if APP_PRUEBA_CON_LED
    if (xTaskCreate(app_prueba_led_task, "prueba_led", 256U, NULL,
                    tskIDLE_PRIORITY + 1U, &app_led_task_handle) != pdPASS) {
        app_led_prueba.fallos++;
        app_led_prueba.fase = PRUEBA_LED_ERROR;
        return false;
    }
#endif
#if APP_PRUEBA_CON_SENSOR
    if (xTaskCreate(app_prueba_sensor_task, "prueba_us015", 512U, NULL,
                    tskIDLE_PRIORITY + 1U, &app_sensor_task_handle) != pdPASS) {
        return false;
    }
#endif
#if APP_PRUEBA_CON_BOTON
    if (xTaskCreate(app_prueba_boton_task, "prueba_boton", 256U, NULL,
                    tskIDLE_PRIORITY + 1U, &app_boton_task_handle) != pdPASS) {
        app_boton_prueba.fallos++;
        return false;
    }
#endif
#if APP_PRUEBA_CON_UART
    if (xTaskCreate(app_prueba_uart_task, "prueba_uart", 512U, NULL,
                    tskIDLE_PRIORITY + 1U, &app_uart_task_handle) != pdPASS) return false;
#endif
    /* Diagnostico del arranque; no es el heap libre actualizado en vivo. */
    app_heap_libre_tras_init_bytes = (uint32_t)xPortGetFreeHeapSize();
    return true;
}
