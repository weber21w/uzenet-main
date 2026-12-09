/* Development-only controlled comparisons. No NVS or credentials are changed.
 * Two RTC journal slots plus one completed-result slot consume276 bytes;
 * the existing diagnostics use228, keeping totalRTC at504 of512 bytes. */
#include "un_network_bench.h"
#include "un_rx_filter.h"
static RTC_NOINIT_ATTR volatile UnNetworkBenchRecord un_nb_rtc[3];
static UnNetworkBenchRecord un_nb;
static uint32_t un_nb_at,un_nb_held,un_nb_last_disconnects,un_nb_last_connects,un_nb_last_filtered;
static bool un_nb_initialized,un_nb_started,un_nb_apply_pending;
static uint32_t un_nb_ms(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
static void un_nb_store(unsigned slot,const UnNetworkBenchRecord *record){
    UnNetworkBenchRecord copy=*record;
    copy.magic=UN_NB_MAGIC^UN_BUILD_ID;copy.check=un_nb_check(&copy);
    un_nb_rtc[slot].sequence=0;
    const uint32_t *p=(const uint32_t *)&copy;
    volatile uint32_t *q=(volatile uint32_t *)(un_nb_rtc+slot);
    for(unsigned i=0;i<sizeof(copy)/4u;++i)if(i!=1u)q[i]=p[i];
    un_nb_rtc[slot].sequence=copy.sequence;
}
static void un_nb_checkpoint(void){
    UnNetworkBenchRecord copy;
    taskENTER_CRITICAL();copy=un_nb;if(!copy.sequence)copy.sequence=un_nb.sequence=1;taskEXIT_CRITICAL();
    int latest=un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID);
    un_nb_store(latest==0?1:0,&copy);
}
/* Advance before Wi-Fi initialization too: a driver-init boot loop never
 * reaches the normal worker's timeout check. Retain its failed result. */
static void un_nb_advance(uint32_t extra_flags){
    UnNetworkBenchRecord completed;
    taskENTER_CRITICAL();completed=un_nb;taskEXIT_CRITICAL();
    completed.flags|=1u|extra_flags;un_nb_store(2,&completed);
    memset(&un_nb,0,sizeof un_nb);un_nb.sequence=completed.sequence+1;
#if CONFIG_UN_NETWORK_BENCH_SACK_HT
    un_nb.profile=completed.profile==UN_NB_BASELINE?UN_NB_HT20:
                  completed.profile==UN_NB_HT20?UN_NB_BG:
                  completed.profile==UN_NB_BG?UN_NB_QOS:
                  completed.profile==UN_NB_QOS?UN_NB_AMPDU:UN_NB_COUNT;
#elif CONFIG_UN_NETWORK_BENCH_PROFILE >= 0
    un_nb.profile=UN_NB_COUNT;
#else
    un_nb.profile=completed.profile+1;
#endif
    un_nb.metrics[UN_NB_MIN_HEAP]=UINT32_MAX;un_nb_checkpoint();
}
static void un_nb_init(void){
    if(un_nb_initialized)return;
    un_nb_initialized=true;
    int latest=esp_reset_reason()==ESP_RST_POWERON?-1:un_nb_latest(un_nb_rtc,UN_NB_MAGIC^UN_BUILD_ID);
    if(latest>=0)un_nb=*(const UnNetworkBenchRecord *)(un_nb_rtc+latest);
    else{
        un_nb_rtc[0].sequence=un_nb_rtc[1].sequence=0;
        memset(&un_nb,0,sizeof un_nb);un_nb.sequence=1;
#if CONFIG_UN_NETWORK_BENCH_PROFILE >= 0
        un_nb.profile=CONFIG_UN_NETWORK_BENCH_PROFILE;
#endif
        un_nb.metrics[UN_NB_MIN_HEAP]=UINT32_MAX;un_nb_rtc[2].sequence=0;
    }
    ++un_nb.boots;++un_nb.sequence;un_nb.flags&=~8u;
    if(un_nb.profile<UN_NB_COUNT && un_nb.boots>=8u){
        un_nb_advance(4u|32u);++un_nb.boots;++un_nb.sequence;
    }
    un_nb_at=un_nb_ms();un_nb_checkpoint();
    un_rx_filter_set_mask(un_nb.profile==UN_NB_DISCOVERY?0x1fu:un_nb.profile==UN_NB_GROUP?0xffu:1u);
}
static unsigned un_nb_profile(void){un_nb_init();return un_nb.profile;}
/* Called before the SDK allocates driver buffers. */
void un_network_bench_config(void *pointer){
    wifi_init_config_t *cfg=pointer;
    unsigned p=un_nb_profile();
    if(p==UN_NB_QOS || p==UN_NB_AMPDU
#if CONFIG_UN_NETWORK_BENCH_SACK_HT
       || p==UN_NB_BG
#endif
    )cfg->qos_enable=1;
#if CONFIG_UN_NETWORK_BENCH_SACK_HT
    if(p==UN_NB_HT20 || p==UN_NB_BG || p==UN_NB_QOS || p==UN_NB_AMPDU)
        cfg->rx_pkt_num=4; /* Supported minimum; preserve the16 hardware buffers. */
#endif
    if(p==UN_NB_AMPDU){cfg->ampdu_rx_enable=1;cfg->rx_ba_win=4;cfg->rx_max_single_pkt_len=1600;}
    un_nb.metrics[UN_NB_APPLIED]=((uint32_t)cfg->qos_enable<<16)|((uint32_t)cfg->ampdu_rx_enable<<17);
}
int un_network_bench_copy(void){return un_nb_profile()==UN_NB_COPY;}
uint32_t un_network_bench_rx(uint16_t length,int driver_buffer){
    uint32_t now=un_nb_ms();
    taskENTER_CRITICAL();
    ++un_nb.metrics[UN_NB_RX_PACKETS];un_nb.metrics[UN_NB_RX_BYTES]+=length;
    if(driver_buffer && ++un_nb_held>un_nb.metrics[UN_NB_RX_PEAK])un_nb.metrics[UN_NB_RX_PEAK]=un_nb_held;
    taskEXIT_CRITICAL();return now;
}
void un_network_bench_free(uint32_t born,int driver_buffer){
    uint32_t elapsed=un_nb_ms()-born;
    taskENTER_CRITICAL();
    if(driver_buffer){
        if(un_nb_held)--un_nb_held;
        if(elapsed>un_nb.metrics[UN_NB_RX_HOLD])un_nb.metrics[UN_NB_RX_HOLD]=elapsed;
    }
    taskEXIT_CRITICAL();
}
void un_network_bench_alloc_fail(int copy){
    taskENTER_CRITICAL();++un_nb.metrics[copy?UN_NB_COPY_FAIL:UN_NB_ALLOC_FAIL];taskEXIT_CRITICAL();
}
static int32_t un_nb_uart_amount(int32_t n){return un_nb.profile==UN_NB_UART && n>256?256:n;}
static void un_nb_uart_end(uint32_t start,int32_t bytes){
    uint32_t elapsed=un_nb_ms()-start;
    taskENTER_CRITICAL();++un_nb.metrics[UN_NB_UART_CALLS];
    if(bytes>0)un_nb.metrics[UN_NB_UART_BYTES]+=(uint32_t)bytes;
    if(elapsed>un_nb.metrics[UN_NB_UART_MAX])un_nb.metrics[UN_NB_UART_MAX]=elapsed;
    un_nb.metrics[UN_NB_UART_TIME]+=elapsed;if(bytes>0)un_nb.flags|=24u;
    taskEXIT_CRITICAL();
    if(un_nb.profile==UN_NB_UART && bytes>0)vTaskDelay(1);
}
static void un_nb_wifi(unsigned event){
    if(event==WIFI_EVENT_STA_START){un_nb_started=true;un_nb_apply_pending=true;}
    if(event==WIFI_EVENT_STA_STOP)un_nb_started=false;
}
static void un_nb_apply(void){
    if(!un_nb_started || !un_nb_apply_pending)return;
    un_nb_apply_pending=false;
    unsigned profile=un_nb.profile;int error=0;uint8_t protocol=0;wifi_bandwidth_t bandwidth=WIFI_BW_HT20;
    error|=esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK;
#if CONFIG_UN_NETWORK_BENCH_SACK_HT
    if(profile==UN_NB_QOS || profile==UN_NB_AMPDU || profile==UN_NB_BG){
        uint8_t desired=WIFI_PROTOCOL_11B|WIFI_PROTOCOL_11G;
        if(profile!=UN_NB_BG)desired|=WIFI_PROTOCOL_11N;
        error|=esp_wifi_get_protocol(WIFI_IF_STA,&protocol)!=ESP_OK;
        if(protocol!=desired)error|=esp_wifi_set_protocol(WIFI_IF_STA,desired)!=ESP_OK;
    }
#else
    if(profile==UN_NB_BG)error|=esp_wifi_set_protocol(WIFI_IF_STA,WIFI_PROTOCOL_11B|WIFI_PROTOCOL_11G)!=ESP_OK;
#endif
    if(profile==UN_NB_HT20)error|=esp_wifi_set_bandwidth(WIFI_IF_STA,WIFI_BW_HT20)!=ESP_OK;
    if(profile==UN_NB_BEACON)error|=esp_wifi_set_inactive_time(WIFI_IF_STA,15)!=ESP_OK;
    error|=esp_wifi_get_protocol(WIFI_IF_STA,&protocol)!=ESP_OK;
    error|=esp_wifi_get_bandwidth(WIFI_IF_STA,&bandwidth)!=ESP_OK;
    un_nb.metrics[UN_NB_APPLIED]=(un_nb.metrics[UN_NB_APPLIED]&0xffff0000u)|protocol|((uint32_t)bandwidth<<8);
    if(error)un_nb.flags|=2u;
}
static void un_nb_finish(void){
    un_nb_advance(0);esp_restart();
}
static void un_nb_tick(void){
    un_nb_init();
    uint32_t now=un_nb_ms(),elapsed=now-un_nb_at;
    if(elapsed<1000u)return;
    un_nb_at=now;
    if(un_nb.profile>=UN_NB_COUNT)return;
    taskENTER_CRITICAL();if(un_nb.flags&16u)un_nb.wall_ms+=elapsed;
    if(un_nb.flags&8u)un_nb.active_ms+=elapsed;
    un_nb.metrics[UN_NB_DISCONNECTS]+=un_wifi_diag.disconnects-un_nb_last_disconnects;
    un_nb.metrics[UN_NB_CONNECTS]+=un_wifi_diag.connections-un_nb_last_connects;
    un_nb_last_disconnects=un_wifi_diag.disconnects;un_nb_last_connects=un_wifi_diag.connections;
    un_nb.flags=(un_nb.flags&65535u)|((uint32_t)un_wifi_diag.reason<<16);
    ++un_nb.sequence;taskEXIT_CRITICAL();
    uint32_t heap=esp_get_free_heap_size();
    if(heap<un_nb.metrics[UN_NB_MIN_HEAP])un_nb.metrics[UN_NB_MIN_HEAP]=heap;
    UnRxFilterStats stats;un_rx_filter_get_stats(&stats);
    un_nb.metrics[UN_NB_FILTERED]+=stats.dropped_packets-un_nb_last_filtered;un_nb_last_filtered=stats.dropped_packets;
    un_nb_checkpoint();un_nb_apply();
    if(un_nb.active_ms>=CONFIG_UN_NETWORK_BENCH_SECONDS*1000u ||
       un_nb.wall_ms>=(CONFIG_UN_NETWORK_BENCH_SECONDS+120u)*1000u || un_nb.boots>=8u){
        if(un_nb.active_ms<CONFIG_UN_NETWORK_BENCH_SECONDS*1000u)un_nb.flags|=4u;
        un_nb_finish();
    }
}
static uint8_t un_nb_page(uint8_t page,uint8_t out[24]){
    if(page!=2u && page!=3u && page!=5u && page!=6u)return 0;
    un_nb_init();UnNetworkBenchRecord r=un_nb;
    if(un_nb_valid(un_nb_rtc+2,UN_NB_MAGIC^UN_BUILD_ID))r=*(const UnNetworkBenchRecord *)(un_nb_rtc+2);
    uint32_t words[6];
    if(page==2u){words[0]=r.metrics[UN_NB_RX_BYTES];words[1]=r.metrics[UN_NB_UART_CALLS];words[2]=r.metrics[UN_NB_UART_BYTES];words[3]=r.metrics[UN_NB_UART_TIME];words[4]=r.boots;words[5]=r.metrics[UN_NB_APPLIED];}
    else if(page==3u){words[0]=r.metrics[UN_NB_DISCONNECTS];words[1]=r.metrics[UN_NB_CONNECTS];words[2]=r.sequence;words[3]=r.flags;words[4]=r.profile;words[5]=UN_BUILD_ID;}
    else if(page==5u){words[0]=UN_NB_MAGIC;words[1]=r.profile;words[2]=r.wall_ms;words[3]=r.active_ms;words[4]=r.metrics[UN_NB_RX_PACKETS];words[5]=r.metrics[UN_NB_RX_PEAK];}
    else {words[0]=r.metrics[UN_NB_RX_HOLD];words[1]=r.metrics[UN_NB_ALLOC_FAIL];words[2]=r.metrics[UN_NB_COPY_FAIL];words[3]=r.metrics[UN_NB_UART_MAX];words[4]=r.metrics[UN_NB_MIN_HEAP];words[5]=r.metrics[UN_NB_FILTERED];}
    for(unsigned i=0;i<6u;++i)for(unsigned b=0;b<4u;++b)out[i*4u+b]=(uint8_t)(words[i]>>(8u*b));
    return 1;
}
