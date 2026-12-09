/* Compile the actual development-only RTC/trial implementation with a mock SDK. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "un_rx_filter.h"
#define RTC_NOINIT_ATTR
#define UN_BUILD_ID 0x12345678u
#define CONFIG_UN_NETWORK_BENCH_PROFILE -1
#define CONFIG_UN_NETWORK_BENCH_SECONDS 300
#define ESP_RST_POWERON 1
#define ESP_OK 0
#define WIFI_EVENT_STA_START 1
#define WIFI_EVENT_STA_STOP 2
#define WIFI_IF_STA 0
#define WIFI_STORAGE_RAM 0
#define WIFI_PROTOCOL_11B 1
#define WIFI_PROTOCOL_11G 2
#define WIFI_BW_HT20 0
#define portTICK_PERIOD_MS 1
static uint32_t ticks;static int reason=ESP_RST_POWERON,restarts,delay_ticks,critical,storage_calls,protocol_calls,bandwidth_calls,inactive_calls,set_error,mock_protocol=7;
typedef int wifi_bandwidth_t;
typedef struct {int qos_enable,ampdu_rx_enable,rx_ba_win,rx_max_single_pkt_len,rx_pkt_num;} wifi_init_config_t;
static struct {uint32_t disconnects,connections;uint16_t reason;} un_wifi_diag;
#define taskENTER_CRITICAL() (++critical)
#define taskEXIT_CRITICAL() do {assert(critical);--critical;}while(0)
static uint32_t xTaskGetTickCount(void){return ticks;}
static int esp_reset_reason(void){return reason;}
static uint32_t esp_get_free_heap_size(void){return 20000;}
static void esp_restart(void){++restarts;}
static void vTaskDelay(int n){delay_ticks+=n;}
static int esp_wifi_set_storage(int v){assert(v==WIFI_STORAGE_RAM);++storage_calls;return set_error;}
static int esp_wifi_set_protocol(int i,int v){assert(i==0&&(v==3||v==7));++protocol_calls;if(!set_error)mock_protocol=v;return set_error;}
static int esp_wifi_set_bandwidth(int i,int v){assert(i==0&&v==0);++bandwidth_calls;return set_error;}
static int esp_wifi_set_inactive_time(int i,int v){assert(i==0&&v==15);++inactive_calls;return set_error;}
static int esp_wifi_get_protocol(int i,uint8_t *v){assert(i==0);*v=(uint8_t)mock_protocol;return set_error;}
static int esp_wifi_get_bandwidth(int i,wifi_bandwidth_t *v){assert(i==0);*v=0;return set_error;}
#include "../firmware/un_network_bench.inc"
static void boot(int reset){
 reason=reset;un_nb_initialized=un_nb_started=un_nb_apply_pending=false;
 un_nb_at=un_nb_held=un_nb_last_disconnects=un_nb_last_connects=un_nb_last_filtered=0;
 memset(&un_nb,0,sizeof un_nb);memset(&un_wifi_diag,0,sizeof un_wifi_diag);ticks=0;un_nb_init();
}
static void tick(uint32_t delta){ticks+=delta;un_nb_tick();assert(!critical);}
int main(void){
 _Static_assert(sizeof(UnNetworkBenchRecord)==92,"RTC record layout");
 _Static_assert(sizeof(un_nb_rtc)+228<=512,"RTC capacity");
 boot(ESP_RST_POWERON);assert(un_nb.profile==0&&un_nb.boots==1);
 assert(un_rx_filter_get_mask()==1);assert(un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID)>=0);
 /* No progress while OTA is still restoring the AVR. Failed writes do not arm. */
 tick(300000);assert(!restarts&&!un_nb.wall_ms);un_nb_uart_end(ticks,-1);tick(1000);assert(!un_nb.wall_ms);
 un_nb_uart_end(ticks,100);tick(1000);assert(un_nb.wall_ms==1000&&un_nb.active_ms==1000);
 un_nb.metrics[UN_NB_FILTERED]=12;un_nb_checkpoint();boot(2);assert(un_nb.boots==2&&un_nb.metrics[UN_NB_FILTERED]==12);
 tick(2000);assert(un_nb.wall_ms==3000&&un_nb.active_ms==1000); /* resume wall clock, not active until UART */
 un_nb_uart_end(ticks,10);tick(1000);assert(un_nb.active_ms==2000);
 /* Checksum, wrong build, corrupt/torn journal, sequence wrap. */
 UnNetworkBenchRecord saved[2];memcpy(saved,(const void*)un_nb_rtc,sizeof saved);
 int latest=un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID);un_nb_rtc[latest].check^=1;
 assert(un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID)==1-latest);
 memcpy((void*)un_nb_rtc,saved,sizeof saved);assert(un_nb_latest(un_nb_rtc,0)==-1);
 for(unsigned at=0;at<sizeof(UnNetworkBenchRecord)/4;at++){
  memcpy((void*)un_nb_rtc,saved,sizeof saved);un_nb_rtc[latest].sequence=0;
  ((volatile uint32_t*)(un_nb_rtc+latest))[at]^=0x10;
  assert(un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID)==1-latest);
 }
 memcpy((void*)un_nb_rtc,saved,sizeof saved);
 UnNetworkBenchRecord r=un_nb;r.sequence=UINT32_MAX;un_nb_store(0,&r);r.sequence=1;un_nb_store(1,&r);
 assert(un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID)==1);
 un_nb.sequence=0;un_nb_checkpoint();assert(un_nb.sequence==1);
 /* Driver ownership metrics and UART fairness. */
 uint32_t born=un_network_bench_rx(100,1);ticks+=7;un_network_bench_free(born,1);
 assert(un_nb.metrics[UN_NB_RX_PEAK]==1&&un_nb.metrics[UN_NB_RX_HOLD]==7&&!un_nb_held);
 un_network_bench_alloc_fail(0);un_network_bench_alloc_fail(1);assert(un_nb.metrics[UN_NB_ALLOC_FAIL]==1&&un_nb.metrics[UN_NB_COPY_FAIL]==1);
 un_nb.profile=UN_NB_UART;assert(un_nb_uart_amount(1000)==256&&un_nb_uart_amount(12)==12);
 un_nb_uart_end(ticks,1);assert(delay_ticks==1);
 /* Every profile applies only its intended driver setting; no persistent writes. */
 for(unsigned p=0;p<UN_NB_COUNT;p++){
  un_nb.profile=p;wifi_init_config_t cfg={0};un_network_bench_config(&cfg);
  assert(cfg.qos_enable==(p==UN_NB_QOS||p==UN_NB_AMPDU));assert(cfg.ampdu_rx_enable==(p==UN_NB_AMPDU));
  assert(un_network_bench_copy()==(p==UN_NB_COPY));
  int a=protocol_calls,b=bandwidth_calls,c=inactive_calls,d=storage_calls;
  un_nb_wifi(WIFI_EVENT_STA_START);un_nb_apply();un_nb_apply();
  assert(storage_calls==d+1&&protocol_calls==a+(p==UN_NB_BG)&&bandwidth_calls==b+(p==UN_NB_HT20)&&inactive_calls==c+(p==UN_NB_BEACON));
  un_nb_wifi(WIFI_EVENT_STA_STOP);assert(!un_nb_started);
 }
 set_error=1;un_nb_wifi(WIFI_EVENT_STA_START);un_nb_apply();assert(un_nb.flags&2);set_error=0;
 /* Complete result survives the deliberate restart and pages agree. */
 un_nb.profile=UN_NB_BASELINE;un_nb.active_ms=299000;un_nb.wall_ms=299000;un_nb.flags=24;tick(1000);
 assert(restarts==1&&un_nb.profile==UN_NB_DISCOVERY);boot(2);assert(un_nb.profile==UN_NB_DISCOVERY&&un_rx_filter_get_mask()==0x1f);
 uint8_t out[24];assert(un_nb_page(5,out)&&out[0]==0x31&&out[4]==0);assert(!un_nb_page(4,out));
 un_nb.flags=16;un_nb.wall_ms=419000;tick(1000);assert(restarts==2);assert(un_nb_rtc[2].flags&4);
 boot(2);assert(un_nb.profile==UN_NB_GROUP&&un_rx_filter_get_mask()==0xff);
 un_nb.boots=8;tick(1000);assert(restarts==3);
 un_nb.profile=UN_NB_BEACON;un_nb_finish();boot(2);assert(un_nb.profile==UN_NB_COUNT);tick(1000000);assert(restarts==4);
 boot(ESP_RST_POWERON);assert(un_nb.profile==UN_NB_BASELINE&&!un_nb_valid(un_nb_rtc+2,UN_NB_MAGIC^UN_BUILD_ID));
 /* Driver init can crash before the worker starts. Eight early boots advance. */
 for(int i=0;i<7;i++)boot(2);
 assert(un_nb.profile==UN_NB_DISCOVERY&&un_nb.boots==1);
 assert(un_nb_rtc[2].profile==UN_NB_BASELINE&&un_nb_rtc[2].boots==8);
 assert((un_nb_rtc[2].flags&37u)==37u);

 puts("PASS: RTC layout, corrupt/torn journals, wrap, boot recovery, traffic arming, trial bounds, telemetry, all profiles and volatile-only configuration");
 return 0;
}
