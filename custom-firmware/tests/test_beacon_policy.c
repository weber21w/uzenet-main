#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define CONFIG_UN_BEACON_INACTIVE_SECONDS 15
#define ESP_OK 0
#define WIFI_PS_NONE 0
#define WIFI_IF_STA 0
static int critical,locks,ps_result,get_result,set_result,set_calls;
static uint16_t actual_inactivity=6;
static uint32_t clock_ms;
#define portTICK_PERIOD_MS 1u
static uint32_t xTaskGetTickCount(void){return clock_ms;}
#define taskENTER_CRITICAL() (++critical)
#define taskEXIT_CRITICAL() (--critical)
static void esp_sleep_lock(void){assert(!critical);locks++;}
static int esp_wifi_set_ps(int ps){assert(!critical && ps==WIFI_PS_NONE);return ps_result;}
static int esp_wifi_get_inactive_time(int interface,uint16_t *seconds){
    assert(!critical && interface==WIFI_IF_STA);*seconds=actual_inactivity;return get_result;
}
static int esp_wifi_set_inactive_time(int interface,uint16_t seconds){
    assert(!critical && interface==WIFI_IF_STA && seconds==15);set_calls++;
    if(set_result==ESP_OK)actual_inactivity=seconds;
    return set_result;
}
#include "un_network_policy.h"
int main(void){
    /* Init/event contexts must never enter blocking Wi-Fi IPC. */
    ps_result=get_result=set_result=-1;un_network_init();
    clock_ms=1000;un_network_beacon_service();
    assert(locks==1 && actual_inactivity==6 && !set_calls && un_network_failures==1);
    un_network_beacon_ready(1);assert(!set_calls);
    un_network_beacon_service();assert(set_calls==1 && un_network_failures==2);
    clock_ms=1500;un_network_beacon_service();assert(set_calls==1);
    ps_result=set_result=ESP_OK;clock_ms=2000;un_network_beacon_service();
    assert(actual_inactivity==15 && set_calls==2 && un_network_failures==2);
    get_result=ESP_OK;un_network_init();un_network_apply();
    assert(locks==1 && set_calls==2 && un_network_applications==3);
    clock_ms=3000;un_network_beacon_service();assert(set_calls==2);
    /* Stop disables IPC until another station-start event. */
    un_network_beacon_ready(0);actual_inactivity=6;un_network_apply();
    clock_ms=4000;un_network_beacon_service();assert(set_calls==2);
    un_network_beacon_ready(1);clock_ms=5000;un_network_beacon_service();
    assert(actual_inactivity==15 && set_calls==3 && !critical);
    puts("PASS: beacon IPC deferred until station-start and worker service; init/events never call IPC, retries bounded and matching settings not rewritten");
}
