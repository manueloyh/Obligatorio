#include "../../us015/fakes/FreeRTOS.h"
#define portMAX_DELAY ((TickType_t)0xffffffffU)
#define portTICK_PERIOD_MS 1U
size_t xPortGetMinimumEverFreeHeapSize(void);
