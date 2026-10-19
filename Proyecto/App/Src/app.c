#include "app.h"
#include "app_integracion.h"
#include "FreeRTOS.h"

volatile app_error_t app_rtos_error;
volatile uint32_t app_heap_libre_tras_init_bytes;

bool app_init(void)
{
    /* Arranque unico: las seis tareas se crean antes del scheduler. */
    if (!app_integracion_init()) return false;
    /* Foto de init; no es el minimo de heap durante la ejecucion. */
    app_heap_libre_tras_init_bytes = (uint32_t)xPortGetFreeHeapSize();
    return true;
}
