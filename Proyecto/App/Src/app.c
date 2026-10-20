/* Entrada unica desde Core. App no inicializa reloj ni pines: Core y los
 * ports preparan plataforma; app_integracion conecta las seis tareas. */
#include "app.h"
#include "app_integracion.h"
#include "FreeRTOS.h"

/* Los hooks de FreeRTOS escriben el error; ninguna tarea lo usa como canal.
 * El heap es una foto de init, anterior a la eliminacion de defaultTask. */
volatile app_error_t app_rtos_error;
volatile uint32_t app_heap_libre_tras_init_bytes;

/* Devuelve false para que main entre en Error_Handler. No inicia scheduler
 * ni imprime diagnosticos: solo construye la aplicacion y toma la foto. */
bool app_init(void)
{
    /* Arranque unico: las seis tareas se crean antes del scheduler. */
    if (!app_integracion_init()) return false;
    /* Foto de init; no es el minimo de heap durante la ejecucion. */
    app_heap_libre_tras_init_bytes = (uint32_t)xPortGetFreeHeapSize();
    return true;
}
