#include <stdint.h>
#define pdTRUE 1
#define portMAX_DELAY UINT32_MAX
#define portTICK_PERIOD_MS 1
#ifndef HANDOFF_STUB_TYPES
#define HANDOFF_STUB_TYPES
typedef uint32_t TickType_t;
typedef void *SemaphoreHandle_t;
#endif
