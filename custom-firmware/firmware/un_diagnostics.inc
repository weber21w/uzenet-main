/* Included under the UART bridge's locks. No credential, packet or SSID data
 * is exposed. All counters are boot lifetime, independent of match cleanup. */
#include "un_diagnostics.h"
#ifndef UN_DIAG_HOST_TEST
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "un_build.h"
#endif
#ifndef UN_BUILD_ID
#define UN_BUILD_ID 0
#endif
/* The pinned ESP8266 SDK reads g_esp_os_us and CCOUNT separately. Its tick
 * ISR adds CCOUNT to the base then clears CCOUNT; interrupting the read can
 * move time backwards by one tick. Only protect this short snapshot, never
 * the measured work. ESP32-C3 supplies its own atomic timer implementation. */
static int64_t un_diag_time_us(void){
#ifdef CONFIG_IDF_TARGET_ESP8266
    taskENTER_CRITICAL();
#endif
    int64_t now=esp_timer_get_time();
#ifdef CONFIG_IDF_TARGET_ESP8266
    taskEXIT_CRITICAL();
#endif
    return now;
}
#if defined(CONFIG_UN_RELAY) && defined(CONFIG_UN_FAULT_INJECTION)
static uint8_t un_fault_page(uint8_t p[24]);
#endif
#ifdef CONFIG_UN_MAC_BENCH
static uint8_t un_mac_bench_page(uint8_t p[24]);
#endif
#define UN_DIAG_TOTAL_PAGES 11
static UnDiagnostics un_diagnostics;
static UnServiceProfile un_profile;
/* Called under the bridge locks. No allocation, logging or packet storage.
 * Sample only custom sessions; idle AT/TLS work has a different workload. */
static uint32_t un_profile_start(void){
    return un_session.active?(uint32_t)un_diag_time_us():0;
}
static void un_profile_end(uint32_t *maximum,uint32_t start){
    if(un_session.active)un_diag_elapsed(maximum,start,(uint32_t)un_diag_time_us());
}
static void un_profile_sample(void){
    uint32_t heap=heap_caps_get_free_size(MALLOC_CAP_8BIT);
    if(!un_profile.samples || heap<un_profile.min_heap8)un_profile.min_heap8=heap;
    un_profile.samples++;
}
#ifdef CONFIG_UN_LOW_LATENCY
void esp_sleep_lock(void);
#include "un_network_policy.h"
#endif
#ifdef CONFIG_UN_STARTUP_TRACE
#include "un_startup_trace.h"
static UnStartupTrace un_startup_trace;
static void un_startup_wifi_mark(unsigned event,unsigned detail){
    uint32_t ms=(uint32_t)(un_diag_time_us()/1000);
    taskENTER_CRITICAL();un_startup_wifi(&un_startup_trace,ms,event,detail);taskEXIT_CRITICAL();
}
void un_dhcp_phase_mark(unsigned state){un_startup_wifi_mark(5,state);}
void un_ssl_phase_owner(const void *owner,const void *ssl){
    taskENTER_CRITICAL();un_startup_bind(&un_startup_trace,owner,ssl);taskEXIT_CRITICAL();
}
void un_tls_phase_mark(const void *ssl,unsigned state,int end){
    uint32_t now=(uint32_t)un_diag_time_us();
    taskENTER_CRITICAL();un_startup_step(&un_startup_trace,ssl,state,end,now);taskEXIT_CRITICAL();
}
#endif
static volatile struct {uint32_t disconnects,connections;uint16_t reason;uint8_t registered;} un_wifi_diag;
static RTC_NOINIT_ATTR volatile struct {uint32_t magic,boots,fault,build,check;} un_boot_record;
static uint32_t un_previous_fault,un_previous_build;
#include "un_failure_record.inc"
static void un_diag_commit(void){
    un_boot_record.check=un_boot_record.magic^un_boot_record.boots^un_boot_record.fault^un_boot_record.build;
}
static void un_diag_fault(uint32_t code){
    if(!un_boot_record.fault){un_boot_record.fault=code;un_diag_commit();}
}
#ifdef CONFIG_UN_RUNTIME_TRACE
#include "un_runtime_trace.inc"
#else
#define UN_RT_STAGE(kind,stage) ((void)0)
#define UN_RT_CALL(kind) ((void)0)
#define UN_RT_BYTES(kind,n) ((void)0)
#define UN_RT_ENABLE() ((void)0)
#define UN_RT_INIT() ((void)0)
#define UN_RT_TICK() ((void)0)
#define UN_RT_WIFI(connected) ((void)0)
#endif
#ifdef CONFIG_UN_NETWORK_BENCH
#include "un_network_bench.inc"
#endif
#if defined(CONFIG_UN_DATA_LIVENESS) || defined(CONFIG_UN_MBSSID_BEACON)
#include "un_link_liveness.inc"
#endif
#ifdef CONFIG_UN_BEACON_TRACE
#include "un_beacon_trace.inc"
#endif
void un_diag_rx_fault(uint8_t reason){
    if(reason==UN_RX_CRC)un_diagnostics.crc++;else un_diagnostics.malformed++;
}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
#include "un_wifi_fast.h"
#include "nvs.h"
extern bool un_wifi_set_sta_config_ram(wifi_config_t *cfg);
static UnWifiFastState un_wifi_fast;
static uint8_t un_wifi_fast_nvs_tried;
static void un_wifi_fast_load(void){
    if(un_wifi_fast_nvs_tried)return;
    un_wifi_fast_nvs_tried=1u;
    nvs_handle handle;size_t sz=sizeof(un_wifi_fast.hint);
    if(nvs_open("uzenet",NVS_READONLY,&handle)!=ESP_OK)return;
    esp_err_t r=nvs_get_blob(handle,"wfast",&un_wifi_fast.hint,&sz);
    nvs_close(handle);
    if(r==ESP_OK && sz==sizeof(un_wifi_fast.hint) && unwf_valid(&un_wifi_fast.hint))
        un_wifi_fast.loaded=1u;
    else memset(&un_wifi_fast.hint,0,sizeof(un_wifi_fast.hint));
}
static void un_wifi_fast_apply(void){
    wifi_config_t cfg;
    un_wifi_fast_load();
    if(!un_wifi_fast.loaded || un_wifi_fast.applied || un_wifi_fast.connected)return;
    if(esp_wifi_get_config(WIFI_IF_STA,&cfg)!=ESP_OK)return;
    if(!unwf_should_apply(&un_wifi_fast,cfg.sta.ssid,sizeof(cfg.sta.ssid),
                          cfg.sta.bssid_set,cfg.sta.channel))return;
    cfg.sta.scan_method=WIFI_FAST_SCAN;
    cfg.sta.bssid_set=true;
    memcpy(cfg.sta.bssid,un_wifi_fast.hint.bssid,6u);
    cfg.sta.channel=un_wifi_fast.hint.channel;
    if(un_wifi_set_sta_config_ram(&cfg))un_wifi_fast.applied=1u;
}
static void un_wifi_fast_clear_ram(void){
    wifi_config_t cfg;
    if(esp_wifi_get_config(WIFI_IF_STA,&cfg)!=ESP_OK)return;
    cfg.sta.scan_method=WIFI_ALL_CHANNEL_SCAN;
    cfg.sta.bssid_set=false;
    memset(cfg.sta.bssid,0,6u);
    cfg.sta.channel=0u;
    (void)un_wifi_set_sta_config_ram(&cfg);
}
static void un_wifi_fast_service(void){
    UnWifiFastHint copy;
    bool pending=false;
    taskENTER_CRITICAL();
    if(un_wifi_fast.save_pending){
        copy=un_wifi_fast.pending;
        un_wifi_fast.save_pending=0u;
        pending=true;
    }
    taskEXIT_CRITICAL();
    if(!pending || !unwf_valid(&copy))return;
    nvs_handle handle;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)!=ESP_OK)return;
    if(nvs_set_blob(handle,"wfast",&copy,sizeof(copy))==ESP_OK)(void)nvs_commit(handle);
    nvs_close(handle);
}
#endif
static void un_diag_wifi(void *arg,esp_event_base_t base,int32_t event,void *data){
    (void)arg;(void)base;
#ifdef CONFIG_UN_NETWORK_BENCH
    un_nb_wifi((unsigned)event);
#endif
#ifdef CONFIG_UN_BEACON_TRACE
    un_bt_wifi(event,data);
#endif
#ifdef CONFIG_UN_LOW_LATENCY
    if(event==WIFI_EVENT_STA_START)un_network_beacon_ready(1);
    if(event==WIFI_EVENT_STA_STOP)un_network_beacon_ready(0);
    if(event==WIFI_EVENT_STA_START || event==WIFI_EVENT_STA_CONNECTED || event==WIFI_EVENT_STA_DISCONNECTED)
        un_network_apply();
#endif
#ifdef CONFIG_UN_STARTUP_TRACE
    if(event==WIFI_EVENT_STA_START)un_startup_wifi_mark(1,0);
    if(event==WIFI_EVENT_STA_CONNECTED)un_startup_wifi_mark(2,0);
    if(event==WIFI_EVENT_STA_DISCONNECTED)un_startup_wifi_mark(3,data?((wifi_event_sta_disconnected_t*)data)->reason:0);
#endif
    if(event==WIFI_EVENT_STA_DISCONNECTED){
        UN_RT_WIFI(false);
        un_wifi_diag.disconnects++;
        if(data)un_wifi_diag.reason=((wifi_event_sta_disconnected_t*)data)->reason;
        un_failure_wifi(false,data?((wifi_event_sta_disconnected_t*)data)->reason:0);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
        if(unwf_on_disconnected(&un_wifi_fast))un_wifi_fast_clear_ram();
#endif
    }else if(event==WIFI_EVENT_STA_CONNECTED){
        UN_RT_WIFI(true);un_wifi_diag.connections++;un_failure_wifi(true,0);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
        if(data){
            const wifi_event_sta_connected_t *c=(const wifi_event_sta_connected_t *)data;
            taskENTER_CRITICAL();
            (void)unwf_on_connected(&un_wifi_fast,c->ssid,c->ssid_len,c->bssid,c->channel);
            taskEXIT_CRITICAL();
        }
#endif
    }
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
    else if(event==WIFI_EVENT_STA_START){
        un_wifi_fast_apply();
    }
#endif
}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
#include "tcpip_adapter.h"
void un_tls_buffer_failure_mark(unsigned site,unsigned bytes){
    if(!un_failure_initialized)return;
    uint32_t free8=heap_caps_get_free_size(MALLOC_CAP_8BIT);
    uint32_t free32=heap_caps_get_free_size(MALLOC_CAP_32BIT);
    uint32_t min32=heap_caps_get_minimum_free_size(MALLOC_CAP_32BIT);
    un_failure_allocation(site,bytes,free8,free32,min32);
}
static struct {
    const void *owner;
    uint32_t ip,start,dns,tcp,done,attempts,failures;
    unsigned stage;
    int result;
} un_ssl_timing;
/* Preserve failures across later successful reconnects. No TLS record, key,
 * hostname or certificate contents are retained. The SDK's error object is
 * observed before its owner frees it, without clearing the caller's errors. */
#define UN_SSL_FAILURE_SLOTS 4u
static struct un_ssl_failure {
    uint32_t attempt,elapsed,heap8,min_heap8;
    int result,esp_error,tls_error,cert_flags,connection_state,handshake_state,system_error;
} un_ssl_failures[UN_SSL_FAILURE_SLOTS];
static uint8_t un_ssl_failure_next,un_ssl_failure_count;
void un_ssl_failure_mark(const void *owner,int result,int esp_error,int tls_error,
                         int cert_flags,int connection_state,int handshake_state,int system_error){
    struct un_ssl_failure entry={0};
    uint32_t now=(uint32_t)(un_diag_time_us()/1000);
    entry.heap8=heap_caps_get_free_size(MALLOC_CAP_8BIT);
    entry.min_heap8=heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    entry.result=result;entry.esp_error=esp_error;entry.tls_error=tls_error;
    entry.cert_flags=cert_flags;entry.connection_state=connection_state;
    entry.handshake_state=handshake_state;entry.system_error=system_error;
    taskENTER_CRITICAL();
    if(owner==un_ssl_timing.owner){
        entry.attempt=un_ssl_timing.attempts;entry.elapsed=now-un_ssl_timing.start;
        un_ssl_failures[un_ssl_failure_next]=entry;
        un_ssl_failure_next=(un_ssl_failure_next+1u)%UN_SSL_FAILURE_SLOTS;
        if(un_ssl_failure_count<UN_SSL_FAILURE_SLOTS)++un_ssl_failure_count;
    }
    taskEXIT_CRITICAL();
    un_failure_tls(result,esp_error,tls_error,cert_flags,connection_state,handshake_state);
}

static void un_diag_ip(void *arg,esp_event_base_t base,int32_t event,void *data){
    (void)arg;(void)base;(void)event;(void)data;
#ifdef CONFIG_UN_LOW_LATENCY
    un_network_apply();
#endif
    uint32_t ms=(uint32_t)(un_diag_time_us()/1000);
    taskENTER_CRITICAL();
    un_ssl_timing.ip=ms;
#ifdef CONFIG_UN_STARTUP_TRACE
    un_startup_wifi(&un_startup_trace,ms,4,0);
#endif
    taskEXIT_CRITICAL();
#ifdef CONFIG_UN_DEFERRED_LINK
    un_link_on_got_ip();
#endif
}
void un_ssl_timing_mark(const void *owner,unsigned stage,int result){
#ifdef CONFIG_UN_LOW_LATENCY
    if(!stage)un_network_apply();
#endif
    uint32_t ms=(uint32_t)(un_diag_time_us()/1000);
    taskENTER_CRITICAL();
    if(!stage){
        un_ssl_timing.owner=owner;
#ifdef CONFIG_UN_STARTUP_TRACE
        un_startup_attempt(&un_startup_trace,owner);
#endif
        un_ssl_timing.start=ms;
        un_ssl_timing.dns=un_ssl_timing.tcp=un_ssl_timing.done=0;
        un_ssl_timing.stage=1;
        un_ssl_timing.result=0;
        un_ssl_timing.attempts++;
    }else{
        if(stage==3 && result!=1)un_ssl_timing.failures++;
        if(owner==un_ssl_timing.owner){
            if(stage==1)un_ssl_timing.dns=ms;
            if(stage==2)un_ssl_timing.tcp=ms;
            if(stage==3){
                un_ssl_timing.done=ms;
                un_ssl_timing.result=result;
                un_ssl_timing.owner=NULL;
            }
            un_ssl_timing.stage=stage+1;
        }
    }
    taskEXIT_CRITICAL();
}
static uint8_t un_query_ssl_timing(uint8_t *name){
    (void)name;
    if(!un_ready || un_session.active)return ESP_AT_RESULT_CODE_ERROR;
    taskENTER_CRITICAL();
    __typeof__(un_ssl_timing) t=un_ssl_timing;
    taskEXIT_CRITICAL();
    char line[192];
    int n=snprintf(line,sizeof(line),"+UNSSL:%lu,%lu,%lu,%lu,%lu,%lu,%lu,%u,%d\r\n",
        (unsigned long)t.ip,(unsigned long)t.start,(unsigned long)t.dns,
        (unsigned long)t.tcp,(unsigned long)t.done,(unsigned long)t.attempts,
        (unsigned long)t.failures,t.stage,t.result);
    if(n<=0 || (unsigned)n>=sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
    esp_at_port_write_data((uint8_t *)line,n);
    taskENTER_CRITICAL();
    uint8_t count=un_ssl_failure_count,next=un_ssl_failure_next;
    struct un_ssl_failure entries[UN_SSL_FAILURE_SLOTS];
    memcpy(entries,un_ssl_failures,sizeof(entries));
    taskEXIT_CRITICAL();
    for(uint8_t i=0;i<count;++i){
        const struct un_ssl_failure *f=&entries[(next+UN_SSL_FAILURE_SLOTS-count+i)%UN_SSL_FAILURE_SLOTS];
        n=snprintf(line,sizeof(line),"+UNSSLERR:%lu,%lu,%d,%d,%d,%d,%d,%d,%d,%lu,%lu\r\n",
            (unsigned long)f->attempt,(unsigned long)f->elapsed,f->result,
            f->esp_error,f->tls_error,f->cert_flags,f->connection_state,
            f->handshake_state,f->system_error,(unsigned long)f->heap8,(unsigned long)f->min_heap8);
        if(n<=0 || (unsigned)n>=sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
        esp_at_port_write_data((uint8_t *)line,n);
    }
#ifdef CONFIG_UN_LOW_LATENCY
    taskENTER_CRITICAL();
    uint32_t applications=un_network_applications,failures=un_network_failures;
    taskEXIT_CRITICAL();
    wifi_ps_type_t ps=WIFI_PS_NONE;
    int ps_result=esp_wifi_get_ps(&ps);
    n=snprintf(line,sizeof(line),"+UNNET:1,%u,%lu,%lu,%d,%d\r\n",un_network_awake,
        (unsigned long)applications,(unsigned long)failures,ps_result,(int)ps);
    if(n<=0 || (unsigned)n>=sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
    esp_at_port_write_data((uint8_t *)line,n);
#endif
#ifdef CONFIG_UN_STARTUP_TRACE
    UnStartupTrace trace;
    taskENTER_CRITICAL();trace=un_startup_trace;taskEXIT_CRITICAL();
    n=snprintf(line,sizeof(line),"+UNTRACE:%lu,%u\r\n",(unsigned long)trace.wifi_total,trace.wifi_count);
    if(n<=0 || (unsigned)n>=sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
    esp_at_port_write_data((uint8_t*)line,n);
    for(unsigned i=0;i<trace.wifi_count;++i){
        UnStartupWifi *w=&trace.wifi[(trace.wifi_next+UN_STARTUP_WIFI_SLOTS-trace.wifi_count+i)%UN_STARTUP_WIFI_SLOTS];
        n=snprintf(line,sizeof(line),"+UNWIFI:%lu,%u,%u\r\n",(unsigned long)w->ms,w->event,w->detail);
        if(n<=0 || (unsigned)n>=sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
        esp_at_port_write_data((uint8_t*)line,n);
    }
    for(unsigned i=0;i<UN_STARTUP_TLS_STATES;++i){
        UnStartupTlsStep *p=&trace.steps[i];if(!p->calls)continue;
        n=snprintf(line,sizeof(line),"+UNSSLSTEP:%u,%lu,%lu,%lu\r\n",i,(unsigned long)p->calls,(unsigned long)p->total_us,(unsigned long)p->max_us);
        if(n<=0 || (unsigned)n>=sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
        esp_at_port_write_data((uint8_t*)line,n);
    }
#endif
    return ESP_AT_RESULT_CODE_OK;
}
#endif
static void un_diag_wifi_register(void){
    if(!un_wifi_diag.registered && esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,un_diag_wifi,NULL)==ESP_OK)
        un_wifi_diag.registered=1;
}
static void un_diag_ip_register(void){
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
    static uint8_t registered;
    if(!registered && esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,un_diag_ip,NULL)==ESP_OK)registered=1;
#endif
}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
/* Called after SDK Wi-Fi initialization, before the first station start.
 * The UART bridge also retries initialization; its lifetime lock is idempotent. */
void un_wifi_init_complete(void){
#ifdef CONFIG_UN_LOW_LATENCY
    un_network_init();
#endif
#ifdef CONFIG_UN_STARTUP_TRACE
    un_startup_wifi_mark(6,0);
#endif
    un_wifi_fast_apply();
    un_diag_wifi_register();un_diag_ip_register();
}
#endif
static void un_diag_init(void){
#ifdef CONFIG_UN_LOW_LATENCY
    un_network_init();
#endif
    uint32_t check=un_boot_record.magic^un_boot_record.boots^un_boot_record.fault^un_boot_record.build;
    if(esp_reset_reason()==ESP_RST_POWERON || un_boot_record.magic!=0x554e4447 || check!=un_boot_record.check)
        un_boot_record.magic=un_boot_record.boots=un_boot_record.fault=un_boot_record.build=un_boot_record.check=0;
    un_previous_fault=un_boot_record.fault;un_previous_build=un_boot_record.build;
    un_boot_record.magic=0x554e4447;un_boot_record.boots++;un_boot_record.fault=0;un_boot_record.build=UN_BUILD_ID;un_diag_commit();
    un_failure_init();un_stream_init();UN_RT_INIT();
#ifdef CONFIG_UN_STARTUP_TRACE
    un_startup_wifi_mark(0,0);
#endif
    un_diag_wifi_register();
    un_diag_ip_register();
}
static void un_diag_put32(uint8_t *p,uint32_t value){for(unsigned i=0;i<4;i++){p[i]=value;value>>=8;}}
static uint8_t un_diag_page(uint8_t page,uint8_t p[24]){
    uint32_t now=(uint32_t)un_diag_time_us(),v[6]={0};
#ifdef CONFIG_UN_RX_PATH_TRACE
    if(un_rx_path_page(page,p))return 1;
#endif
#ifdef CONFIG_UN_UART_PATH_TRACE
    if(un_uart_trace_page(page,p))return 1;
#endif
#ifdef CONFIG_UN_BEACON_TRACE
    if(un_bt_page(page,p))return 1;
#endif
#ifdef UN_STREAM_RECORD_ENABLED
    if(page>=1u && page<=3u && un_stream_previous[0]==UN_STREAM_MAGIC){
        unsigned base=(page-1u)*6u;
        for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,un_stream_previous[base+i]);
        return 1;
    }
#endif
#ifdef CONFIG_UN_NETWORK_BENCH
    if(un_nb_page(page,p))return 1;
#endif
#ifdef CONFIG_UN_RUNTIME_TRACE
    if(page==4 || page==8 || page==9 || page==10){
        unsigned base=page==4?0:page==8?6:page==9?12:18;
        for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,un_rt_previous[base+i]);
        return 1;
    }
#elif !defined(CONFIG_UN_FAULT_INJECTION)
    /* Keep the existing11-page protocol/ROM. Previous teardown provenance
     * replaces current-session profiling only when a valid record exists. */
#ifndef CONFIG_UN_NETWORK_BENCH
    if((page==5 || page==6) && un_close_previous[0]==UN_CLOSE_MAGIC){
        unsigned base=page==5?0:6;
        for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,un_close_previous[base+i]);
        return 1;
    }
#endif
    if(page==4 || page==8 || page==9 || page==10){
        unsigned base=page==4?0:page==8?6:page==9?12:18;
        for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,un_failure_previous[base+i]);
        return 1;
    }
#endif
#ifdef CONFIG_UN_MAC_BENCH
    if(page==7)return un_mac_bench_page(p);
#elif defined(CONFIG_IDF_TARGET_ESP8266)
    /* On-demand only: retain the worker's lifetime stack watermark without
     * scanning its stack on the packet hot path. This pinned port uses byte
     * StackType_t units. No equivalent C3 unit assumption is made here. */
    if(page==7){
        if(!un_task_handle)return 0;
        v[0]=0x314b5453;v[1]=UN_WORKER_STACK*sizeof(StackType_t);
        v[2]=uxTaskGetStackHighWaterMark(un_task_handle)*sizeof(StackType_t);
        uint16_t inactive=0;uint8_t protocols=0;
        if(esp_wifi_get_inactive_time(WIFI_IF_STA,&inactive)==ESP_OK)v[4]=0x80000000u|inactive;
        if(esp_wifi_get_protocol(WIFI_IF_STA,&protocols)==ESP_OK)v[5]=0x80000000u|protocols;
#ifdef CONFIG_UN_RELAY
        v[3]=1; /* Heap-free MAC is the live ESP8266 backend. */
#endif
#if CONFIG_UN_NETWORK_BENCH_SACK_HT
        wifi_ap_record_t ap;
        if(esp_wifi_sta_get_ap_info(&ap)==ESP_OK)
            v[3]|=0x80000000u|((uint32_t)(uint8_t)ap.rssi<<8)|((uint32_t)ap.primary<<16);
#endif
        for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,v[i]);
        return 1;
    }
#endif
#if defined(CONFIG_UN_RELAY) && defined(CONFIG_UN_FAULT_INJECTION)
    if(page==4)return un_fault_page(p);
#endif
    if(page==5 || page==6){
        if(page==5){v[0]=un_profile.uart;v[1]=un_profile.boot;v[2]=un_profile.receive;
            v[3]=un_profile.schedule;v[4]=un_profile.endpoint;v[5]=un_profile.lock_wait;
        }else{v[0]=un_profile.recv_call;v[1]=un_profile.send_call;v[2]=un_profile.mac;
            v[3]=un_profile.flush;v[4]=un_profile.min_heap8;v[5]=un_profile.samples;
        }
        for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,v[i]);
        return 1;
    }
    if(page>=UN_DIAG_PAGES)return 0;
    if(page==0){v[0]=UN_BUILD_ID;v[1]=esp_reset_reason();v[2]=un_boot_record.boots;
        v[3]=un_previous_fault;v[4]=un_previous_build;v[5]=(uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;
    }else if(page==1){v[0]=un_diagnostics.crc;v[1]=un_diagnostics.malformed;v[2]=un_diagnostics.overflow;
        v[3]=un_diagnostics.framing;v[4]=un_diagnostics.parity;v[5]=un_diagnostics.buffer_full;
    }else if(page==2){
        un_diag_pause(&un_diagnostics,now,un_diagnostics.paused);
        v[0]=un_diagnostics.pause_max;v[1]=un_diagnostics.service_gap;v[2]=un_diagnostics.service_work;
        v[3]=un_diagnostics.services;v[4]=un_diagnostics.pause_total+(un_diagnostics.paused?now-un_diagnostics.pause_at:0);
        (void)uart_get_baudrate(esp_at_uart_port,v+5);
    }else{
        un_diag_wifi_register();
        wifi_ap_record_t ap;wifi_ps_type_t ps;
        uint8_t flags=un_wifi_diag.registered?4:0;
        if(esp_wifi_sta_get_ap_info(&ap)==ESP_OK){v[0]=(uint8_t)ap.rssi|((uint32_t)ap.primary<<8);flags|=1;}
        if(esp_wifi_get_ps(&ps)==ESP_OK){v[0]|=(uint32_t)ps<<16;flags|=2;}
        v[0]|=(uint32_t)flags<<24;v[1]=un_wifi_diag.disconnects;v[2]=un_wifi_diag.connections;
        v[3]=un_wifi_diag.reason;v[4]=esp_get_free_heap_size();v[5]=esp_get_minimum_free_heap_size();
    }
    for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,v[i]);
    return 1;
}
/* UART driver events are observations; existing overflow recovery remains. */
static inline void un_uart_error(unsigned type){
#ifdef CONFIG_UN_UART_PATH_TRACE
    un_uart_trace_event(type);
#endif
    if(type==UART_BUFFER_FULL)un_stream_fault(1);
    else if(type==UART_FRAME_ERR)un_stream_fault(2);
    else if(type==UART_PARITY_ERR)un_stream_fault(3);
    if(type!=UART_FRAME_ERR && type!=UART_PARITY_ERR && type!=UART_BUFFER_FULL)return;
    if(!un_rx_lock || !un_tx_lock)return;
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);xSemaphoreTake(un_tx_lock,portMAX_DELAY);
    if(type==UART_FRAME_ERR)un_diagnostics.framing++;
    else if(type==UART_PARITY_ERR)un_diagnostics.parity++;
    else if(type==UART_BUFFER_FULL)un_diagnostics.buffer_full++;
    xSemaphoreGive(un_tx_lock);xSemaphoreGive(un_rx_lock);
}
static uint8_t un_diag_control(uint8_t type,const uint8_t *p,uint8_t n){
    uint8_t page[24];
    if(type==UN_DIAGNOSTIC && n==1){
        if(un_diag_page(p[0],page))un_send(UN_DIAGNOSTIC_REPLY,page,sizeof page);
        else{uint8_t error=p[0];un_send(UN_ERROR,&error,1);}return 1;
    }
    if(type==UN_ECHO){un_send(UN_ECHO_REPLY,p,n);return 1;}
    return 0;
}
static uint8_t un_query_diagnostics(uint8_t *name){
    (void)name;uint8_t p[24];char line[64];static const char hex[]="0123456789abcdef";
    if(!un_ready || un_session.active)return ESP_AT_RESULT_CODE_ERROR;
    for(unsigned page=0;page<UN_DIAG_TOTAL_PAGES;page++){
        xSemaphoreTake(un_rx_lock,portMAX_DELAY);xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        uint8_t present=un_diag_page(page,p);
        xSemaphoreGive(un_tx_lock);xSemaphoreGive(un_rx_lock);
        if(!present)continue;
        int prefix=snprintf(line,sizeof(line),"+UNDIAG:%u,",page);
        if(prefix<0 || (unsigned)prefix+50u>sizeof(line))return ESP_AT_RESULT_CODE_ERROR;
        for(unsigned i=0;i<24;i++){line[prefix+2*i]=hex[p[i]>>4];line[prefix+2*i+1]=hex[p[i]&15];}
        line[prefix+48]='\r';line[prefix+49]='\n';
        esp_at_port_write_data((uint8_t*)line,prefix+50);
    }
    return ESP_AT_RESULT_CODE_OK;
}

#ifdef CONFIG_UN_UART_PATH_TRACE
/* Idle query only. Fixed-size metadata, no arbitrary flash or payload access. */
static uint8_t un_setup_packets(uint8_t argc){
 extern unsigned un_uart_packet_record(unsigned,unsigned,uint8_t *);int32_t stage,offset;
 if(!un_ready||un_session.active||argc!=2||esp_at_get_para_as_digit(0,&stage)!=ESP_AT_PARA_PARSE_RESULT_OK||esp_at_get_para_as_digit(1,&offset)!=ESP_AT_PARA_PARSE_RESULT_OK||stage<1||stage>5||offset<0||offset>24||offset%8)return ESP_AT_RESULT_CODE_ERROR;
 const char hex[]="0123456789abcdef";char line[80];uint8_t p[24];
 for(unsigned n=0;n<=8;n++){
  unsigned index=n?(unsigned)offset+n-1:255;if(!un_uart_packet_record(stage,index,p))continue;
  int prefix=snprintf(line,sizeof line,"+UNPKT:%u,%u,",(unsigned)stage,index);
  for(unsigned i=0;i<24;i++){line[prefix+2*i]=hex[p[i]>>4];line[prefix+2*i+1]=hex[p[i]&15];}
  line[prefix+48]='\r';line[prefix+49]='\n';esp_at_port_write_data((uint8_t *)line,prefix+50);
 }
 return ESP_AT_RESULT_CODE_OK;
}
#endif

#ifdef CONFIG_UN_RADIO_GENERATOR
static uint8_t un_setup_generator(uint8_t argc){
 int32_t rate,frames;uint32_t result[3]={0};extern int un_radio_generate(unsigned,unsigned,uint32_t *);
 if(!un_ready||un_session.active||argc!=2||esp_at_get_para_as_digit(0,&rate)!=ESP_AT_PARA_PARSE_RESULT_OK||esp_at_get_para_as_digit(1,&frames)!=ESP_AT_PARA_PARSE_RESULT_OK||rate<1000||rate>44744||frames<1||frames>500||(uint32_t)frames*528u>(uint32_t)rate*60u)return ESP_AT_RESULT_CODE_ERROR;
 int code=un_radio_generate(rate,frames,result);char line[34]="+UNGEN:";static const char hex[]="0123456789abcdef";
#ifdef CONFIG_UN_RADIO_GENERATOR_MATRIX
 uint32_t options[2];extern void un_radio_generator_options(uint32_t *);un_radio_generator_options(options);
 char option_line[40];int option_length=snprintf(option_line,sizeof option_line,"+UNGCFG:%u,%u\r\n",(unsigned)options[0],(unsigned)options[1]);
 esp_at_port_write_data((uint8_t *)option_line,option_length);
#endif
 for(unsigned i=0;i<12;i++){uint8_t b=(uint8_t)(result[i/4]>>(8u*(i%4)));line[7+2*i]=hex[b>>4];line[8+2*i]=hex[b&15];}
 line[31]='\r';line[32]='\n';esp_at_port_write_data((uint8_t *)line,33);
 return code?ESP_AT_RESULT_CODE_ERROR:ESP_AT_RESULT_CODE_OK;
}
#endif
