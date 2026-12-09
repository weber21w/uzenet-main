#include <assert.h>
#include <stdint.h>
#include <stdio.h>
static int critical,locks,driver_calls,driver_result,actual_ps=1;
#define ESP_OK 0
#define WIFI_PS_NONE 0
#define taskENTER_CRITICAL() (++critical)
#define taskEXIT_CRITICAL() (--critical)
static void esp_sleep_lock(void){assert(!critical);++locks;}
static int esp_wifi_set_ps(int ps){
    assert(!critical);assert(ps==WIFI_PS_NONE);++driver_calls;
    if(!driver_result)actual_ps=ps;
    return driver_result;
}
#include "un_network_policy.h"
int main(void){
    /* Driver may not be ready at bridge startup. Keep CPU awake regardless,
     * retry on subsequent lifecycle events, never leak additional locks. */
    driver_result=-1;un_network_init();
    assert(locks==1 && un_network_awake && actual_ps==1);
    assert(un_network_applications==1 && un_network_failures==1);
    driver_result=0;un_network_apply();assert(actual_ps==0);
    actual_ps=1;un_network_apply();assert(actual_ps==0);
    un_network_init();assert(locks==1 && driver_calls==4);
    assert(un_network_applications==4 && un_network_failures==1 && !critical);
    puts("PASS: awake policy retries driver failure, overrides restored modem sleep, holds one lifetime lock, keeps driver calls outside critical sections");
}
