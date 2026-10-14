#include "app.h"
#include "app_prueba_led.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>

/* Global solo para observar eTaskGetState() en el debugger. */
TaskHandle_t app_led_task_handle;

bool app_init(void)
{
    if (!app_prueba_led_init()) return false;
    if (xTaskCreate(app_prueba_led_task, "prueba_led", 256U, NULL,
                    tskIDLE_PRIORITY + 1U, &app_led_task_handle) != pdPASS) {
        app_led_prueba.fallos++;
        app_led_prueba.fase = PRUEBA_LED_ERROR;
        return false;
    }
    return true;
}
