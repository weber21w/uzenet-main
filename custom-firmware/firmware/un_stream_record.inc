/* Bounded observations of legacy transparent streaming. No allocation, packet
 * inspection, network writes or UART locks. Previous boot is frozen for the
 * existing AT+UNDIAG pages1..3; the remaining failure/close pages stay intact. */
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(CONFIG_UN_RUNTIME_TRACE) && !defined(CONFIG_UN_NETWORK_BENCH) && !defined(CONFIG_UN_FAULT_INJECTION) && !defined(UN_DIAG_HOST_TEST)
#include "un_stream_record.h"
extern void un_heap_largest_blocks(uint32_t *,uint32_t *);
extern unsigned un_uart_tx_headroom(unsigned);
static RTC_NOINIT_ATTR volatile UnStreamRecord un_stream_records[2];
static uint32_t un_stream_previous[UN_STREAM_WORDS],un_stream_live[UN_STREAM_WORDS];
static uint32_t un_stream_sequence,un_stream_last,un_stream_at;
static bool un_stream_active;
static uint32_t un_stream_ms(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
static void un_stream_commit(void){
    int latest=un_stream_latest(un_stream_records);
    if(!++un_stream_sequence)++un_stream_sequence;
    un_stream_store(un_stream_records+(latest==0?1:0),un_stream_sequence,un_stream_live);
}
static void un_stream_init(void){
    if(esp_reset_reason()==ESP_RST_POWERON)un_stream_records[0].sequence=un_stream_records[1].sequence=0;
    int latest=un_stream_latest(un_stream_records);
    memset(un_stream_previous,0,sizeof un_stream_previous);un_stream_sequence=0;
    if(latest>=0){
        for(unsigned i=0;i<UN_STREAM_WORDS;i++)un_stream_previous[i]=un_stream_records[latest].data[i];
        un_stream_sequence=un_stream_records[latest].sequence;
    }
    memset(un_stream_live,0,sizeof un_stream_live);
    un_stream_live[0]=UN_STREAM_MAGIC;un_stream_live[1]=UN_BUILD_ID;un_stream_live[2]=un_boot_record.boots;
    for(unsigned i=4;i<8;i++)un_stream_live[i]=UINT32_MAX;
    un_stream_live[17]=UINT32_MAX;
    un_stream_active=false;un_stream_last=un_stream_ms();
}
static void un_stream_enable(void){
    if(!un_stream_active){un_stream_at=un_stream_last=un_stream_ms();un_stream_active=true;}
}
static uint32_t un_stream_write_begin(void){return un_stream_active?un_stream_ms()+1u:0u;}
static void un_stream_write_end(int requested,int done,uint32_t start){
    if(!un_stream_active)return;
    uint32_t elapsed=start?un_stream_ms()-(start-1u):0;
    taskENTER_CRITICAL();
    if(requested>0 && (uint32_t)requested>un_stream_live[8])un_stream_live[8]=(uint32_t)requested;
    if(elapsed>un_stream_live[9])un_stream_live[9]=elapsed;
    if(done>0)un_stream_live[10]+=(uint32_t)done;
    taskEXIT_CRITICAL();
}
static void un_stream_io(unsigned operation,int result){
    if(!un_stream_active || operation!=3u || result<=0)return;
    taskENTER_CRITICAL();un_stream_live[11]+=(uint32_t)result;un_stream_live[12]++;taskEXIT_CRITICAL();
}
static void un_stream_fault(unsigned slot){
    if(!un_stream_active || slot>3u)return;
    taskENTER_CRITICAL();
    unsigned shift=slot*8u;
    if(((un_stream_live[13]>>shift)&255u)!=255u)un_stream_live[13]+=1u<<shift;
    un_stream_commit();taskEXIT_CRITICAL();
}
static void un_stream_tick(void){
    uint32_t now=un_stream_ms(),gap=now-un_stream_last;
    if(!un_stream_active || gap<1000u)return;
    un_stream_last=now;
    uint32_t largest8,largest32;
    uint32_t began=(uint32_t)un_diag_time_us();
    un_heap_largest_blocks(&largest8,&largest32);
    uint32_t work=(uint32_t)un_diag_time_us()-began;
    uint32_t free8=heap_caps_get_free_size(MALLOC_CAP_8BIT),free32=heap_caps_get_free_size(MALLOC_CAP_32BIT);
    size_t rx=0;(void)uart_get_buffered_data_len(esp_at_uart_port,&rx);
    unsigned tx=un_uart_tx_headroom(esp_at_uart_port);
    wifi_ap_record_t ap;uint32_t wifi=0;
    if(esp_wifi_sta_get_ap_info(&ap)==ESP_OK){
        /* BSSID is reduced to a non-secret16-bit tag to spot AP changes. */
        uint32_t tag=0;for(unsigned i=0;i<6;i++)tag=(tag*33u)^ap.bssid[i];
        wifi=(uint8_t)ap.rssi|((uint32_t)ap.primary<<8)|((tag&65535u)<<16);
    }
    taskENTER_CRITICAL();
    uint32_t values[4]={free8,largest8,free32,largest32};
    for(unsigned i=0;i<4;i++)if(values[i]<un_stream_live[4+i])un_stream_live[4+i]=values[i];
    un_stream_live[3]=now-un_stream_at;
    unsigned old_gap=un_stream_live[14]&65535u,old_work=un_stream_live[14]>>16;
    if(gap>65535u)gap=65535u;
    if(work>65535u)work=65535u;
    un_stream_live[14]=(gap>old_gap?gap:old_gap)|((work>old_work?work:old_work)<<16);
    un_stream_live[15]=wifi;
    if(rx>un_stream_live[16])un_stream_live[16]=rx;
    if(tx<un_stream_live[17])un_stream_live[17]=tx;
    un_stream_commit();taskEXIT_CRITICAL();
}
#define UN_STREAM_RECORD_ENABLED 1
#else
static inline void un_stream_init(void){}
static inline void un_stream_enable(void){}
static inline uint32_t un_stream_write_begin(void){return 0;}
static inline void un_stream_write_end(int requested,int done,uint32_t start){(void)requested;(void)done;(void)start;}
static inline void un_stream_io(unsigned operation,int result){(void)operation;(void)result;}
static inline void un_stream_fault(unsigned slot){(void)slot;}
static inline void un_stream_tick(void){}
#endif
