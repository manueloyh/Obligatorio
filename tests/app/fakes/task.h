#ifndef APP_TEST_TASK_H
#define APP_TEST_TASK_H
#include "../../us015/fakes/task.h"
typedef void *TaskHandle_t;
void vTaskDelayUntil(TickType_t *referencia, TickType_t periodo);
void vTaskSuspend(TaskHandle_t tarea);
#endif
