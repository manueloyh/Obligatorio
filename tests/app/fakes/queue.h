#ifndef APP_TEST_QUEUE_H
#define APP_TEST_QUEUE_H
#include "../../us015/fakes/queue.h"
BaseType_t xQueueOverwrite(QueueHandle_t cola, const void *dato);
#endif
