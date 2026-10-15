#ifndef APP_H
#define APP_H
#include <stdbool.h>
#include <stdint.h>
typedef enum { APP_ERROR_NINGUNO, APP_ERROR_MEMORIA, APP_ERROR_PILA } app_error_t;
extern volatile app_error_t app_rtos_error;
/* Foto del heap libre al terminar app_init, antes de iniciar el scheduler. */
extern volatile uint32_t app_heap_libre_tras_init_bytes;
bool app_init(void);
#endif
