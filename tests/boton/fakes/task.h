#include "FreeRTOS.h"
#define taskSCHEDULER_NOT_STARTED 1
#define taskSCHEDULER_SUSPENDED 0
TickType_t xTaskGetTickCount(void);
TickType_t xTaskGetTickCountFromISR(void);
BaseType_t xTaskGetSchedulerState(void);
