#include "FreeRTOS.h"
typedef void *QueueHandle_t;
QueueHandle_t xQueueCreate(UBaseType_t len, UBaseType_t size);
BaseType_t xQueueSend(QueueHandle_t h, const void *data, TickType_t wait);
BaseType_t xQueueSendFromISR(QueueHandle_t h, const void *data, BaseType_t *wake);
BaseType_t xQueueReceive(QueueHandle_t h, void *data, TickType_t wait);
BaseType_t xQueueReset(QueueHandle_t h);
void vQueueDelete(QueueHandle_t h);
