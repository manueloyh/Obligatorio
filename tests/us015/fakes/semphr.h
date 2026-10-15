#include "FreeRTOS.h"
typedef void *SemaphoreHandle_t;
SemaphoreHandle_t xSemaphoreCreateMutex(void);
SemaphoreHandle_t xSemaphoreCreateBinary(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t h, TickType_t wait);
BaseType_t xSemaphoreGive(SemaphoreHandle_t h);
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t h, BaseType_t *wake);
void vSemaphoreDelete(SemaphoreHandle_t h);
