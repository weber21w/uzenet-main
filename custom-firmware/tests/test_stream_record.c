#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define CONFIG_IDF_TARGET_ESP8266 1
#define RTC_NOINIT_ATTR
#define ESP_RST_POWERON 1
#define UN_BUILD_ID 321u
#define portTICK_PERIOD_MS 1u
#define MALLOC_CAP_8BIT 4u
#define MALLOC_CAP_32BIT 2u
#define ESP_OK 0
static uint32_t clock_ms,reset_reason=1,probe_work=25;
static unsigned critical_depth;
#define taskENTER_CRITICAL() (++critical_depth)
#define taskEXIT_CRITICAL() do {assert(critical_depth);--critical_depth;} while(0)
static struct {uint32_t boots;} un_boot_record={1};
static uint32_t xTaskGetTickCount(void){return clock_ms;}
static unsigned esp_reset_reason(void){return reset_reason;}
static uint32_t un_diag_time_us(void){static unsigned part;return clock_ms*1000+(part++&1u?probe_work:0);}
static uint32_t free8=9000,free32=15000,large8=4000,large32=8000,txfree=1000,rxcount=15;
void un_heap_largest_blocks(uint32_t *a,uint32_t *b){assert(!critical_depth);*a=large8;*b=large32;}
void un_uart_tx_headroom_unused(void){}
unsigned un_uart_tx_headroom(unsigned port){assert(port==0);return txfree;}
static unsigned heap_caps_get_free_size(unsigned cap){return cap==MALLOC_CAP_8BIT?free8:free32;}
static unsigned esp_at_uart_port;
static int uart_get_buffered_data_len(unsigned port,size_t *n){assert(!port);*n=rxcount;return 0;}
typedef struct {int8_t rssi;uint8_t primary,bssid[6];} wifi_ap_record_t;
static int esp_wifi_sta_get_ap_info(wifi_ap_record_t *p){p->rssi=-48;p->primary=6;memset(p->bssid,1,6);return 0;}
#include "../firmware/un_stream_record.inc"
static void reboot(unsigned reason){reset_reason=reason;++un_boot_record.boots;clock_ms=0;un_stream_init();}
int main(void){
    assert(sizeof un_stream_records==160); /* Total standard RTC500/512. */
    un_stream_init();assert(!un_stream_previous[0]);
    clock_ms=1200;un_stream_tick();assert(!un_stream_records[0].sequence);
    un_stream_enable();uint32_t start=un_stream_write_begin();
    clock_ms+=15;un_stream_write_end(1460,1460,start);
    un_stream_io(3,1460);un_stream_io(3,-1);un_stream_io(4,20);
    clock_ms+=1000;un_stream_tick();
    assert(un_stream_live[4]==9000 && un_stream_live[5]==4000 && un_stream_live[6]==15000 && un_stream_live[7]==8000);
    assert(un_stream_live[8]==1460 && un_stream_live[9]==15 && un_stream_live[10]==1460 && un_stream_live[11]==1460 && un_stream_live[12]==1);
    assert(un_stream_live[16]==15 && un_stream_live[17]==1000 && (un_stream_live[14]>>16)==25);
    free8=6000;large8=500;free32=20000;txfree=0;rxcount=2048;
    clock_ms+=1000;un_stream_tick();assert(un_stream_live[4]==6000 && un_stream_live[5]==500 && un_stream_live[6]==15000);
    for(unsigned slot=0;slot<4;slot++)for(unsigned i=0;i<300;i++)un_stream_fault(slot);
    assert(un_stream_live[13]==UINT32_MAX);
    uint32_t old[18];memcpy(old,un_stream_live,sizeof old);reboot(2);
    assert(!memcmp(old,un_stream_previous,sizeof old));
    un_stream_enable();clock_ms=2000;un_stream_tick();assert(!memcmp(old,un_stream_previous,sizeof old));
    UnStreamRecord r[2]={0};uint32_t v[18]={UN_STREAM_MAGIC};
    un_stream_store(r,1,v);UnStreamRecord next={0};un_stream_store(&next,2,v);
    for(unsigned i=0;i<18;i++){r[1]=next;r[1].data[i]^=1;assert(un_stream_latest(r)==0);}
    r[1]=next;r[1].sequence=0;assert(un_stream_latest(r)==0);
    un_stream_store(r,UINT32_MAX,v);un_stream_store(r+1,1,v);assert(un_stream_latest(r)==1);
    reboot(ESP_RST_POWERON);assert(!un_stream_previous[0]);assert(!critical_depth);
    puts("PASS: stream heap/burst/queue minima and maxima, immutable previous boot, saturation, torn writes, sequence wrap and cold reset");
}
