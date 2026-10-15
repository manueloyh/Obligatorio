#include "FreeRTOS.h"
TickType_t xTaskGetTickCount(void);
BaseType_t xTaskGetSchedulerState(void);
void vTaskDelay(TickType_t ticks);
UBaseType_t uxTaskGetStackHighWaterMark(void *task);
BaseType_t xTaskCreate(void (*fn)(void *), const char *name, uint16_t stack,
                       void *arg, UBaseType_t priority, void *handle);
