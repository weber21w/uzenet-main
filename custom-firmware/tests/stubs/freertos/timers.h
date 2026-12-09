#pragma once
typedef void *TimerHandle_t;
static TimerHandle_t xTimerCreate(const char *name,unsigned period,int reload,
    void *id,void (*fn)(TimerHandle_t)) {
    (void)name;(void)period;(void)reload;(void)id;(void)fn;return (void *)1;
}
static int mock_timer_start_result=pdPASS;
static int xTimerStart(TimerHandle_t timer,unsigned wait) {(void)timer;(void)wait;return mock_timer_start_result;}
