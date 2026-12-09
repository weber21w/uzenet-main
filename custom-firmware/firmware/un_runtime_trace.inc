/* Optional numeric RTC trace. No packets, keys, certificates, SSIDs or hostnames.
 * Timer sampling takes no bridge or UART-driver locks. */
#include "un_runtime_trace.h"
enum {UN_RT_WRITE,UN_RT_WAIT,UN_RT_READ,UN_RT_AVAILABLE,UN_RT_NOTIFY,UN_RT_WORKER,UN_RT_COUNT};
static RTC_NOINIT_ATTR volatile UnRuntimeRecord un_rt_records[2];
static uint32_t un_rt_previous[UN_RUNTIME_WORDS],un_rt_sequence,un_rt_last;
static volatile uint32_t un_rt_stage[UN_RT_COUNT],un_rt_since[UN_RT_COUNT],un_rt_counts[6];
static volatile bool un_rt_active;
static uint32_t un_rt_stream_min,un_rt_max_gap,un_rt_disconnect_at,un_rt_connect_at;
static uint32_t un_rt_ms(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
static void un_rt_mark(unsigned kind,uint32_t stage){
    if(un_rt_stage[kind]!=stage){un_rt_since[kind]=un_rt_ms();un_rt_stage[kind]=stage;}
}
static void un_rt_call(unsigned kind){
    if(kind==UN_RT_WRITE)un_rt_counts[0]++;
    else if(kind==UN_RT_READ)un_rt_counts[2]++;
    else if(kind==UN_RT_NOTIFY)un_rt_counts[4]++;
}
static void un_rt_bytes(unsigned kind,int32_t n){
    if(n<=0)return;
    if(kind==UN_RT_WRITE)un_rt_counts[1]+=(uint32_t)n;
    else if(kind==UN_RT_READ)un_rt_counts[3]+=(uint32_t)n;
    else if(kind==UN_RT_NOTIFY)un_rt_counts[5]+=(uint32_t)n;
}
static void un_rt_wifi(bool connected){
    if(connected)un_rt_connect_at=un_rt_ms();
    else un_rt_disconnect_at=un_rt_ms();
}
static void un_rt_enable(void){
    if(un_rt_active)return;
    un_rt_last=un_rt_ms();un_rt_stream_min=esp_get_free_heap_size();un_rt_active=true;
}
static void un_rt_init(void){
    if(esp_reset_reason()==ESP_RST_POWERON)un_rt_records[0].sequence=un_rt_records[1].sequence=0;
    int latest=un_runtime_latest(un_rt_records);
    memset(un_rt_previous,0,sizeof un_rt_previous);
    if(latest>=0){
        for(unsigned i=0;i<UN_RUNTIME_WORDS;i++)un_rt_previous[i]=un_rt_records[latest].data[i];
        un_rt_sequence=un_rt_records[latest].sequence;
    }
    un_rt_active=false;un_rt_last=un_rt_ms();
    un_rt_stream_min=UINT32_MAX;un_rt_max_gap=un_rt_disconnect_at=un_rt_connect_at=0;
    for(unsigned i=0;i<UN_RT_COUNT;i++)un_rt_stage[i]=un_rt_since[i]=0;
    for(unsigned i=0;i<6;i++)un_rt_counts[i]=0;
}
static void un_rt_tick(void){
    uint32_t now=un_rt_ms();
    if(!un_rt_active || (uint32_t)(now-un_rt_last)<200)return;
    uint32_t gap=now-un_rt_last;
    if(gap>un_rt_max_gap)un_rt_max_gap=gap;
    un_rt_last=now;
    uint32_t free_heap=esp_get_free_heap_size();
    if(free_heap<un_rt_stream_min)un_rt_stream_min=free_heap;
    uint32_t data[UN_RUNTIME_WORDS]={UN_RUNTIME_MAGIC,UN_BUILD_ID,un_boot_record.boots,now,
        un_wifi_diag.disconnects,un_wifi_diag.reason};
    for(unsigned i=0;i<UN_RT_COUNT;i++){
        uint32_t stage=un_rt_stage[i],age=stage?(uint32_t)(now-un_rt_since[i])/(i==UN_RT_WORKER?250:50):0;
        uint32_t limit=i==UN_RT_WORKER?3:63;
        if(age>limit)age=limit;
        data[6]|=(stage&15)<<(4*i);data[11]|=age<<(6*i);
    }
    data[7]=READ_PERI_REG(UART_STATUS(esp_at_uart_port));
    data[8]=READ_PERI_REG(UART_CONF1(esp_at_uart_port));
    data[9]=READ_PERI_REG(UART_INT_ENA(esp_at_uart_port));
    data[10]=READ_PERI_REG(UART_INT_RAW(esp_at_uart_port));
    for(unsigned i=0;i<6;i++)data[12+i]=un_rt_counts[i];
    data[18]=free_heap;data[19]=esp_get_minimum_free_heap_size();
    data[20]=un_rt_stream_min;data[21]=un_rt_disconnect_at;
    data[22]=un_rt_connect_at;data[23]=un_rt_max_gap;
    int latest=un_runtime_latest(un_rt_records);
    if(!++un_rt_sequence)++un_rt_sequence;
    un_runtime_store(un_rt_records+(latest==0?1:0),un_rt_sequence,data);
}
#define UN_RT_STAGE(kind,stage) un_rt_mark(kind,stage)
#define UN_RT_CALL(kind) un_rt_call(kind)
#define UN_RT_BYTES(kind,n) un_rt_bytes(kind,n)
#define UN_RT_ENABLE() un_rt_enable()
#define UN_RT_WIFI(connected) un_rt_wifi(connected)
#define UN_RT_INIT() un_rt_init()
#define UN_RT_TICK() un_rt_tick()
