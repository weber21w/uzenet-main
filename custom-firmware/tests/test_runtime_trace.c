#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "un_runtime_trace.h"
#define RTC_NOINIT_ATTR
#define ESP_RST_POWERON 1
#define UN_BUILD_ID 123u
#define portTICK_PERIOD_MS 1u
static uint32_t clock_ms,reset_reason;
static uint32_t heap_free=28000,heap_min=5000;
static uint32_t esp_get_free_heap_size(void){return heap_free;}
static uint32_t esp_get_minimum_free_heap_size(void){return heap_min;}
static uint32_t xTaskGetTickCount(void){return clock_ms;}
static unsigned esp_reset_reason(void){return reset_reason;}
static struct {uint32_t boots;} un_boot_record={4};
static struct {uint32_t disconnects,reason;} un_wifi_diag={2,7};
static const unsigned esp_at_uart_port=0;
#define UART_STATUS(p) (1u+(p))
#define UART_CONF1(p) (2u+(p))
#define UART_INT_ENA(p) (3u+(p))
#define UART_INT_RAW(p) (4u+(p))
#define READ_PERI_REG(p) ((p)*100u)
#include "../firmware/un_runtime_trace.inc"
int main(void){
    UnRuntimeRecord records[2]={0};
    uint32_t data[UN_RUNTIME_WORDS]={UN_RUNTIME_MAGIC,123,4,1000};
    assert(un_runtime_latest(records)==-1);
    un_runtime_store(records,1,data);
    assert(un_runtime_valid(records) && un_runtime_latest(records)==0);
    UnRuntimeRecord next={0};un_runtime_store(&next,2,data);
    /* Every interrupted word store must leave the older committed snapshot. */
    for(unsigned count=0;count<UN_RUNTIME_WORDS+1;count++){
        records[1]=next;records[1].sequence=0;
        for(unsigned i=count;i<UN_RUNTIME_WORDS;i++)records[1].data[i]^=1;
        assert(un_runtime_latest(records)==0);
    }
    records[1]=next;assert(un_runtime_latest(records)==1);
    for(unsigned i=0;i<UN_RUNTIME_WORDS;i++){
        records[1]=next;records[1].data[i]^=1;
        assert(!un_runtime_valid(records+1) && un_runtime_latest(records)==0);
    }
    un_runtime_store(records,UINT32_MAX,data);un_runtime_store(records+1,1,data);
    assert(un_runtime_latest(records)==1);
    reset_reason=ESP_RST_POWERON;UN_RT_INIT();
    assert(un_runtime_latest(un_rt_records)==-1);
    clock_ms=500;UN_RT_TICK();assert(un_runtime_latest(un_rt_records)==-1);
    UN_RT_ENABLE();UN_RT_STAGE(UN_RT_WRITE,3);UN_RT_CALL(UN_RT_WRITE);
    UN_RT_BYTES(UN_RT_WRITE,42);UN_RT_BYTES(UN_RT_WRITE,-1);
    UN_RT_CALL(UN_RT_READ);UN_RT_BYTES(UN_RT_READ,9);
    UN_RT_CALL(UN_RT_NOTIFY);UN_RT_BYTES(UN_RT_NOTIFY,12);
    clock_ms=700;UN_RT_TICK();
    int latest=un_runtime_latest(un_rt_records);assert(latest>=0);
    assert(un_rt_records[latest].data[6]==3 && un_rt_records[latest].data[11]==4);
    assert(un_rt_records[latest].data[7]==100 && un_rt_records[latest].data[10]==400);
    assert(un_rt_records[latest].data[12]==1 && un_rt_records[latest].data[13]==42);
    assert(un_rt_records[latest].data[14]==1 && un_rt_records[latest].data[15]==9);
    assert(un_rt_records[latest].data[16]==1 && un_rt_records[latest].data[17]==12);
    assert(un_rt_records[latest].data[18]==28000 && un_rt_records[latest].data[19]==5000);
    assert(un_rt_records[latest].data[20]==28000 && un_rt_records[latest].data[23]==200);
    clock_ms=750;UN_RT_WIFI(false);clock_ms=800;UN_RT_WIFI(true);
    heap_free=4096;clock_ms=1100;UN_RT_TICK();
    latest=un_runtime_latest(un_rt_records);
    assert(un_rt_records[latest].data[18]==4096 && un_rt_records[latest].data[20]==4096);
    assert(un_rt_records[latest].data[21]==750 && un_rt_records[latest].data[22]==800);
    assert(un_rt_records[latest].data[23]==400);
    heap_free=27000;clock_ms=1300;UN_RT_TICK();
    latest=un_runtime_latest(un_rt_records);
    assert(un_rt_records[latest].data[18]==27000 && un_rt_records[latest].data[20]==4096);
    /* Hardware reset retains the failure, while quiet startup cannot erase it. */
    reset_reason=2;UN_RT_INIT();assert(un_rt_previous[13]==42 && un_rt_previous[20]==4096 && un_rt_previous[23]==400);
    clock_ms=5000;UN_RT_TICK();assert(un_rt_previous[13]==42);
    UN_RT_ENABLE();UN_RT_STAGE(UN_RT_WAIT,3);clock_ms=10000;UN_RT_TICK();
    latest=un_runtime_latest(un_rt_records);
    assert(un_rt_records[latest].data[11]==(63u<<6));
    UN_RT_STAGE(UN_RT_WAIT,0);
    puts("PASS: torn snapshots, checksum rejection, sequence wrap, numeric callback/UART sampling and reset retention");
    records[1]=next;records[1].check^=1;assert(un_runtime_latest(records)==0);
    records[1]=next;records[1].sequence^=4;assert(un_runtime_latest(records)==0);
    un_runtime_store(records,UINT32_MAX,data);
    un_runtime_store(records+1,1,data);assert(un_runtime_latest(records)==1);
    memset(records,0,sizeof records);assert(un_runtime_latest(records)==-1);
    puts("PASS: RTC snapshots survive torn writes, corruption and sequence wrap");
}
