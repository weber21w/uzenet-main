/* Only used by the host concurrency test. ESP target uses the real RTOS. */
#pragma once
#include <pthread.h>
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
typedef pthread_mutex_t *SemaphoreHandle_t;
typedef void *TaskHandle_t;
typedef uint8_t StackType_t; /* Match the pinned ESP8266 port. */
static unsigned mock_stack_free=1024,mock_stack_queries;
static unsigned uxTaskGetStackHighWaterMark(TaskHandle_t task){
    assert(task==(void *)1);mock_stack_queries++;return mock_stack_free;
}
typedef unsigned TickType_t;
#define portMAX_DELAY 0xffffffffU
#define pdTRUE 1
#define pdPASS 1
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(x) (x)
static SemaphoreHandle_t xSemaphoreCreateMutex(void) {
    SemaphoreHandle_t m=malloc(sizeof(*m));
    if(m)pthread_mutex_init(m,0);
    return m;
}
static int xSemaphoreTake(SemaphoreHandle_t m,unsigned timeout) {
    (void)timeout;return !pthread_mutex_lock(m);
}
static void xSemaphoreGive(SemaphoreHandle_t m) {pthread_mutex_unlock(m);}
static void vTaskDelay(unsigned ticks) {
    struct timespec t={0,(long)(ticks?ticks:1)*1000000L};nanosleep(&t,0);
}
static int xTaskCreate(void (*fn)(void *),const char *name,unsigned stack,
    void *arg,unsigned priority,TaskHandle_t *out) {
    (void)fn;(void)name;(void)stack;(void)arg;(void)priority;
    *out=(void *)1;return pdPASS; /* Worker tested through its shared helpers. */
}
#ifndef UN_TEST_TASK_NOTIFY
#define UN_TEST_TASK_NOTIFY(h) ((void)(h))
#endif
static void xTaskNotifyGive(TaskHandle_t h) {UN_TEST_TASK_NOTIFY(h);}
static unsigned ulTaskNotifyTake(int clear,unsigned timeout) {(void)clear;(void)timeout;return 0;}
static unsigned mock_ticks,mock_tick_step;
static unsigned xTaskGetTickCount(void) {unsigned now=mock_ticks;mock_ticks+=mock_tick_step;return now;}
