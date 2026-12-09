#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "un_failure_record.h"
#define RTC_NOINIT_ATTR
#define ESP_RST_POWERON 1
#define UN_BUILD_ID 123u
#define portTICK_PERIOD_MS 1u
static uint32_t clock_ms,reset_reason;
static unsigned critical_depth;
#define taskENTER_CRITICAL() (++critical_depth)
#define taskEXIT_CRITICAL() do {assert(critical_depth);--critical_depth;} while(0)
static uint32_t xTaskGetTickCount(void){return clock_ms;}
static unsigned esp_reset_reason(void){return reset_reason;}
static struct {uint32_t boots;} un_boot_record={1};
static struct {uint32_t disconnects,connections;} un_wifi_diag;
#include "../firmware/un_failure_record.inc"
static void reboot(unsigned reason){
    reset_reason=reason;++un_boot_record.boots;clock_ms=0;
    un_wifi_diag.disconnects=un_wifi_diag.connections=0;un_failure_init();
}
int main(void){
    UnFailureRecord r[2]={0};uint32_t words[UN_FAILURE_WORDS]={UN_FAILURE_MAGIC,123};
    assert(sizeof r==208 && un_failure_latest(r)==-1);
    un_failure_store(r,1,words);UnFailureRecord next={0};un_failure_store(&next,2,words);
    for(unsigned i=0;i<UN_FAILURE_WORDS;i++){
        r[1]=next;r[1].data[i]^=1;
        assert(un_failure_latest(r)==0);
        r[1]=next;r[1].sequence=0;
        assert(un_failure_latest(r)==0);
    }
    r[1]=next;assert(un_failure_latest(r)==1);
    un_failure_store(r,UINT32_MAX,words);un_failure_store(r+1,1,words);
    assert(un_failure_latest(r)==1);
    reboot(ESP_RST_POWERON);assert(!un_failure_previous[0]);
    clock_ms=100;un_failure_allocation(1,2300,1000,2000,800);
    clock_ms=110;un_failure_tls(-1,0x8010,0x7f00,0,3,1);
    reboot(2);
    assert((un_failure_previous[2]&12u)==8u);
    assert(un_failure_previous[UN_FAILURE_TLS+2]==1 && un_failure_previous[UN_FAILURE_TLS+3]==2300);
    assert(un_failure_previous[UN_FAILURE_TLS+4]==1000 && un_failure_previous[UN_FAILURE_TLS+5]==2000);
    clock_ms=100;un_failure_allocation(2,45,0,100,80);
    clock_ms=1200;un_failure_tls(-1,0x8010,0x2700,8,3,12);
    reboot(2);assert((un_failure_previous[2]&12u)==4u);
    assert(un_failure_previous[UN_FAILURE_TLS+5]==8);
    reboot(ESP_RST_POWERON);assert(!un_failure_previous[0]);
    clock_ms=100;un_failure_wifi(true,0);un_wifi_diag.connections=1;
    clock_ms=200;un_net_io_mark(3,100,0);
    clock_ms=400;un_net_io_mark(4,20,0);
    clock_ms=1000;un_failure_tick();
    clock_ms=4000;un_failure_tick(); /* Silence is retained, too. */
    reboot(2);
    assert(un_failure_previous[UN_FAILURE_IO+1]==4000);
    assert(un_failure_previous[UN_FAILURE_IO+2]==200 && un_failure_previous[UN_FAILURE_IO+3]==400);
    uint32_t previous[UN_FAILURE_WORDS];memcpy(previous,un_failure_previous,sizeof previous);
    clock_ms=20;un_wifi_diag.disconnects++;un_failure_wifi(false,201);
    clock_ms=100;un_net_io_mark(3,50,0);clock_ms=1100;un_failure_tick();
    assert(!memcmp(previous,un_failure_previous,sizeof previous)); /* Frozen after boot. */
    clock_ms=2000;un_failure_wifi(true,0);un_wifi_diag.connections++;
    clock_ms=3000;un_wifi_diag.disconnects++;un_failure_wifi(false,200);
    clock_ms=3050;un_net_io_mark(3,-0x50,104);
    clock_ms=3100;un_failure_tls(-1,0x8010,0x2700,8,3,12);
    reboot(2);
    assert(un_failure_previous[2]==7);
    assert(un_failure_previous[UN_FAILURE_WIFI+2]==200 && un_failure_previous[UN_FAILURE_WIFI+5]==1);
    assert(un_failure_previous[UN_FAILURE_IO+4]==3050);
    assert(un_failure_previous[UN_FAILURE_IO+5]==0x03ffffb0u && un_failure_previous[UN_FAILURE_IO+6]==104);
    assert(un_failure_previous[UN_FAILURE_TLS+4]==0x2700 && un_failure_previous[UN_FAILURE_TLS+5]==8);
    /* Reset-time join failures cannot replace the established-link cause. */
    clock_ms=50;un_failure_wifi(false,201);clock_ms=100;un_failure_wifi(false,205);
    reboot(2);assert(un_failure_previous[UN_FAILURE_WIFI+2]==200);
    uint32_t sequence=un_failure_sequence;
    un_net_io_mark(1,-1,EAGAIN);un_net_io_mark(2,-1,EINTR);
    assert(un_failure_sequence==sequence);
    clock_ms=100;un_net_io_mark(3,0,0); /* Peer EOF commits immediately. */
    assert(un_failure_sequence!=sequence);
    /* Successful I/O does not erase an earlier fatal error in the same boot. */
    clock_ms=200;un_net_io_mark(3,20,0);clock_ms=1000;un_failure_tick();
    reboot(2);assert(un_failure_previous[UN_FAILURE_IO+5]==0x03000000);
    assert(un_failure_previous[UN_FAILURE_IO+2]==200);
    clock_ms=250;un_net_io_mark(5,-1,ENOMEM);
    reboot(2);assert(un_failure_previous[UN_FAILURE_IO+5]==0x05ffffffu);
    assert(un_failure_previous[UN_FAILURE_IO+6]==ENOMEM);
    clock_ms=300;un_net_io_mark(6,0,0);
    reboot(2);assert(un_failure_previous[UN_FAILURE_IO+5]==0x06000000u);
    int pcb;
    clock_ms=400;un_tcp_abort_mark(&pcb,0x40212345);
    un_tcp_reset_mark(&pcb,0x40254321,4,100,200,34567);un_tcp_abort_mark(NULL,0);
    clock_ms=450;un_tcp_reset_mark(NULL,0x40299999,255,110,210,34567);
    clock_ms=500;un_failure_allocation(1,2300,100,200,50);
    un_failure_tls(-1,0x8010,0x7f00,0,3,1);
    reboot(2);assert((un_failure_previous[2]&28u)==16u);
    assert(un_failure_previous[UN_FAILURE_TLS+2]==0x40212345);
    assert(un_failure_previous[UN_FAILURE_TLS+3]==4 && un_failure_previous[UN_FAILURE_TLS+4]==100);
    assert(un_failure_previous[UN_FAILURE_TLS+6]==((34567u<<16)|1));
    /* Teardown provenance is separate from NFR1's packet/error evidence. */
    assert(sizeof un_close_records==112);
    clock_ms=100;un_net_io_mark(4,-0x7f00,0);
    clock_ms=120;un_close_request_mark(1,3,0x40211111,0x40222222,0x40233333,0x100003);
    clock_ms=125;un_close_request_mark(3,3,0x40244444,0,0,2);
    clock_ms=130;un_close_request_mark(2,3,0x40255555,0,0,0);
    reboot(2);
    assert(un_close_previous[0]==UN_CLOSE_MAGIC && un_close_previous[3]==120);
    assert(un_close_previous[4]==0x10003 && un_close_previous[5]==0x40211111);
    assert(un_close_previous[6]==0x40222222 && un_close_previous[7]==0x40233333);
    assert(un_close_previous[8]==0x100003 && un_close_previous[9]==100);
    assert(un_close_previous[10]==0x04ff8100 && !un_close_previous[11]);
    uint32_t frozen_close[UN_CLOSE_WORDS];memcpy(frozen_close,un_close_previous,sizeof frozen_close);
    clock_ms=10;un_close_request_mark(3,4,0x40244444,0,0,2);
    assert(!memcmp(frozen_close,un_close_previous,sizeof frozen_close));
    reboot(2);assert(un_close_previous[4]==0x30004 && !un_close_previous[10]);
    uint32_t close_sequence=un_close_sequence;
    un_close_request_mark(1,-1,0,0,0,0);un_close_request_mark(4,1,0,0,0,0);
    assert(un_close_sequence==close_sequence);
    /* TLS nesting protection expires and does not cover another descriptor. */
    clock_ms=100;un_close_request_mark(1,3,1,2,3,0);
    clock_ms=200;un_close_request_mark(2,4,4,5,6,0);
    reboot(2);assert(un_close_previous[4]==0x20004);
    clock_ms=100;un_close_request_mark(1,3,1,2,3,0);
    clock_ms=1100;un_close_request_mark(2,3,4,5,6,0);
    reboot(2);assert(un_close_previous[4]==0x20003);
    clock_ms=100;un_wifi_diag.connections++;un_failure_wifi(true,0);
    un_close_request_mark(1,3,1,2,3,0);
    reboot(2);assert((un_close_previous[4]>>28)==3);
    clock_ms=100;un_failure_wifi(true,0);un_wifi_diag.connections++;
    clock_ms=200;un_wifi_diag.disconnects++;un_failure_wifi(false,200);
    un_close_request_mark(1,3,1,2,3,0);
    reboot(2);assert((un_close_previous[4]>>28)==2);
    assert(((un_close_previous[4]>>20)&255)==200);
    UnCloseRecord c[2]={0},next_close={0};
    un_close_store(c,UINT32_MAX,frozen_close);un_close_store(c+1,1,frozen_close);
    assert(un_close_latest(c)==1);
    next_close=c[1];
    for(unsigned i=0;i<UN_CLOSE_WORDS;i++){
        c[1]=next_close;c[1].data[i]^=1;assert(un_close_latest(c)==0);
    }
    reboot(ESP_RST_POWERON);assert(!un_close_previous[0]);
    /* Invalid RTC data is rejected. Sequence rollover remains usable. */
    clock_ms=100;un_net_io_mark(3,1,0);clock_ms=1100;un_failure_tick();
    clock_ms=1200;un_heap_failure_mark(0x4022fb18,2988);
    clock_ms=1201;un_close_request_mark(1,55,1,2,0,0);
    reboot(2);
    assert(un_failure_previous[UN_FAILURE_IO+5]==0x0722fb18);
    assert(un_failure_previous[UN_FAILURE_IO+6]==2988);
    assert(un_close_previous[10]==0x0722fb18 && un_close_previous[11]==2988);
    sequence=un_failure_sequence;un_heap_failure_mark(0x2000,2988);un_heap_failure_mark(0x40200000,0);
    assert(sequence==un_failure_sequence);
    int latest=un_failure_latest(un_failure_records);un_failure_records[latest].check^=1;
    assert(un_failure_latest(un_failure_records)!=latest);
    /* A source upgrade reports the old build once, then starts a clean
     * current-build record rather than relabeling old events as new ones. */
    words[1]=122;words[2]=1;words[UN_FAILURE_WIFI+2]=200;
    un_failure_store(un_failure_records,100,words);
    un_failure_records[1].sequence=0;
    reboot(2);assert(un_failure_previous[1]==122 && !un_failure_live[2]);
    clock_ms=5000;un_failure_tick();assert(un_failure_previous[1]==122);
    un_failure_wifi(false,201);
    reboot(2);assert(un_failure_previous[1]==UN_BUILD_ID && un_failure_previous[UN_FAILURE_WIFI+2]==201);
    reboot(ESP_RST_POWERON);assert(!un_failure_previous[0]);
    clock_ms=UINT32_MAX-100;un_net_io_mark(1,10,0);un_failure_last_tick=clock_ms;
    clock_ms=900;un_failure_tick();assert(un_failure_live[UN_FAILURE_IO+1]==900);
    assert(!critical_depth);
    puts("PASS: retained WiFi/socket/TLS causes, silence timestamps, reset loops, torn RTC writes, power loss, sequence/time wrap and transient exclusions");
    return 0;
}
