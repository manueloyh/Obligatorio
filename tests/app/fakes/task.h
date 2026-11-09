#ifndef APP_TEST_TASK_H
#define APP_TEST_TASK_H
#include "../../us015/fakes/task.h"
typedef void *TaskHandle_t;
void vTaskDelayUntil(TickType_t *referencia, TickType_t periodo);
void vTaskSuspend(TaskHandle_t tarea);
typedef enum { eSetValueWithoutOverwrite } eNotifyAction;
BaseType_t xTaskNotify(TaskHandle_t tarea, uint32_t valor, eNotifyAction accion);
BaseType_t xTaskNotifyWait(uint32_t entrada, uint32_t salida, uint32_t *valor, TickType_t espera);
#endif
