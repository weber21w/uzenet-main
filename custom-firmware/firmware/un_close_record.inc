/* Exceptional teardown requests only. Separate from NFR1 so TCP reset sequence
 * numbers, Wi-Fi failures and preceding TLS errors remain independently usable.
 * No allocation, UART output, flash writes or packet contents. */
#if !defined(CONFIG_UN_NETWORK_BENCH) && !defined(CONFIG_UN_RUNTIME_TRACE) && !defined(CONFIG_UN_FAULT_INJECTION)
#include "un_close_record.h"
static RTC_NOINIT_ATTR volatile UnCloseRecord un_close_records[2];
static uint32_t un_close_previous[UN_CLOSE_WORDS],un_close_sequence;
static uint32_t un_close_boot,un_close_at,un_close_kind;
static int un_close_fd;
static void un_close_init(void){
    if(esp_reset_reason()==ESP_RST_POWERON)
        un_close_records[0].sequence=un_close_records[1].sequence=0;
    int latest=un_close_latest(un_close_records);
    memset(un_close_previous,0,sizeof un_close_previous);un_close_sequence=0;
    if(latest>=0){
        for(unsigned i=0;i<UN_CLOSE_WORDS;i++)un_close_previous[i]=un_close_records[latest].data[i];
        un_close_sequence=un_close_records[latest].sequence;
    }
    un_close_boot=un_close_at=un_close_kind=0;un_close_fd=-1;
}
/* kind1=TLS deletion,2=socket close,3=socket shutdown. Address1/2 are
 * SDK unwinder results and may be zero; they are not stack-word guesses. */
void un_close_request_mark(unsigned kind,int fd,unsigned caller,unsigned parent,
                           unsigned grandparent,unsigned state){
    if(!un_failure_initialized || kind<1u || kind>3u || fd<0)return;
    uint32_t now=un_failure_ms(),v[UN_CLOSE_WORDS]={UN_CLOSE_MAGIC,UN_BUILD_ID};
    taskENTER_CRITICAL();
    /* TLS deletion itself calls shutdown/close. Preserve its higher caller
     * through those nested operations, rather than report mbedtls_net_free. */
    if(kind!=1u && un_close_kind==1u && un_close_boot==un_boot_record.boots &&
       fd==un_close_fd && (uint32_t)(now-un_close_at)<1000u){taskEXIT_CRITICAL();return;}
    v[2]=un_boot_record.boots;v[3]=now;
    v[4]=(kind<<16)|((unsigned)fd&0xffffu);
    /* Last delivered Wi-Fi event, not an instantaneous RF-health claim. */
    if(un_failure_connected)v[4]|=1u<<28;
    if(un_wifi_diag.connections || un_wifi_diag.disconnects)v[4]|=1u<<29;
    const uint32_t *wifi=un_failure_live+UN_FAILURE_WIFI;
    if((un_failure_live[2]&1u) && wifi[0]==un_boot_record.boots)
        v[4]|=(wifi[2]&255u)<<20;
    v[5]=caller;v[6]=parent;v[7]=grandparent;v[8]=state;
    const uint32_t *io=un_failure_live+UN_FAILURE_IO;
    if(un_failure_io_active && io[0]==un_boot_record.boots){
        v[9]=io[4];v[10]=io[5];v[11]=io[6];
    }
    int latest=un_close_latest(un_close_records);
    if(!++un_close_sequence)++un_close_sequence;
    un_close_store(un_close_records+(latest==0?1:0),un_close_sequence,v);
    un_close_boot=v[2];un_close_at=now;un_close_fd=fd;un_close_kind=kind;
    taskEXIT_CRITICAL();
}
#else
/* Private trace/trial profiles already own the available RTC/page budget. */
static void un_close_init(void){}
void un_close_request_mark(unsigned kind,int fd,unsigned caller,unsigned parent,
                           unsigned grandparent,unsigned state){
    (void)kind;(void)fd;(void)caller;(void)parent;(void)grandparent;(void)state;
}
#endif
