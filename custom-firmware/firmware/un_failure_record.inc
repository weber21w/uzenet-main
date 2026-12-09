/* Numeric failure evidence, independent of the optional runtime trace.
 * Two RTC slots survive an external/reset-pin or software reset, not power loss.
 * No allocation, flash write, UART output or network access in these hooks. */
#include "un_failure_record.h"
#include <errno.h>
static RTC_NOINIT_ATTR volatile UnFailureRecord un_failure_records[2];
static uint32_t un_failure_previous[UN_FAILURE_WORDS],un_failure_live[UN_FAILURE_WORDS];
static uint32_t un_failure_sequence,un_failure_last_tick,un_failure_connected_at;
static bool un_failure_initialized,un_failure_connected,un_failure_io_active;
static const void *un_failure_abort_pcb;
static unsigned un_failure_abort_caller;
#include "un_stream_record.inc"
static uint32_t un_failure_ms(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
#include "un_close_record.inc"
/* Caller holds the short scheduler/interrupt critical section. Publish last;
 * a reset partway through this copy leaves the other slot valid. */
static void un_failure_commit(void){
    int latest=un_failure_latest(un_failure_records);
    if(!++un_failure_sequence)++un_failure_sequence;
    un_failure_store(un_failure_records+(latest==0?1:0),un_failure_sequence,un_failure_live);
}
static void un_failure_init(void){
    if(esp_reset_reason()==ESP_RST_POWERON)
        un_failure_records[0].sequence=un_failure_records[1].sequence=0;
    int latest=un_failure_latest(un_failure_records);
    memset(un_failure_previous,0,sizeof un_failure_previous);
    memset(un_failure_live,0,sizeof un_failure_live);
    un_failure_sequence=0;
    if(latest>=0){
        for(unsigned i=0;i<UN_FAILURE_WORDS;i++)un_failure_previous[i]=un_failure_records[latest].data[i];
        un_failure_sequence=un_failure_records[latest].sequence;
        /* Never mix events from different source builds in one report. The
         * frozen previous report still identifies the older build. */
        if(un_failure_previous[1]==UN_BUILD_ID)
            memcpy(un_failure_live,un_failure_previous,sizeof un_failure_live);
    }
    un_failure_live[0]=UN_FAILURE_MAGIC;un_failure_live[1]=UN_BUILD_ID;
    un_failure_last_tick=un_failure_ms();un_failure_connected_at=0;
    un_failure_connected=un_failure_io_active=false;un_failure_initialized=true;
    un_failure_abort_pcb=NULL;un_failure_abort_caller=0;
    un_close_init();
}
static void un_failure_wifi(bool connected,uint16_t reason){
    if(!un_failure_initialized)return;
    uint32_t now=un_failure_ms();
    taskENTER_CRITICAL();
    if(connected){un_failure_connected=true;un_failure_connected_at=now;}
    else{
        /* Repeated NO_AP_FOUND/join failures after an AVR reset must not
         * overwrite the established-link failure that prompted recovery. */
        if(un_failure_connected || !(un_failure_live[2]&1u)){
            uint32_t *p=un_failure_live+UN_FAILURE_WIFI;
            p[0]=un_boot_record.boots;p[1]=now;p[2]=reason;
            p[3]=un_wifi_diag.disconnects;p[4]=un_wifi_diag.connections;
            p[5]=un_failure_connected?1u:0u;p[6]=un_failure_connected_at;
            un_failure_live[2]|=1u;un_failure_commit();
        }
        un_failure_connected=false;
    }
    taskEXIT_CRITICAL();
}
/* Operation1=plain read,2=plain write,3=TLS read,4=TLS write,
 * 5=TLS read poll error,6=TLS write poll error/timeout. Results retain
 * signed24 bits; the pinned socket/mbedTLS error ranges fit that field.
 * Operation7 separately records a failed libc malloc: result stores the
 * caller offset from0x40000000 and errno's word stores the requested bytes. */
void un_net_io_mark(unsigned operation,int result,int system_error){
    un_stream_io(operation,result);
    if(!un_failure_initialized || operation<1u || operation>6u)return;
    if(result<0 && (system_error==EAGAIN || system_error==EWOULDBLOCK || system_error==EINTR) && operation<=2u)return;
    uint32_t now=un_failure_ms();
    taskENTER_CRITICAL();
    uint32_t *p=un_failure_live+UN_FAILURE_IO;
    if(!un_failure_io_active){memset(p,0,7u*sizeof(*p));p[0]=un_boot_record.boots;un_failure_io_active=true;}
    p[1]=now;
    if(result>0)p[(operation&1u)?2:3]=now;
    else{
        p[4]=now;p[5]=(operation<<24)|((uint32_t)result&0xffffffu);p[6]=(uint32_t)system_error;
        un_failure_live[2]|=2u;un_failure_commit();
    }
    un_failure_live[2]|=2u;
    taskEXIT_CRITICAL();
}
void un_heap_failure_mark(unsigned caller,unsigned bytes){
    if(!un_failure_initialized || !bytes || caller<0x40000000u || caller>=0x40400000u)return;
    uint32_t now=un_failure_ms();
    taskENTER_CRITICAL();
    uint32_t *p=un_failure_live+UN_FAILURE_IO;
    if(!un_failure_io_active){memset(p,0,7u*sizeof(*p));p[0]=un_boot_record.boots;un_failure_io_active=true;}
    p[1]=p[4]=now;p[5]=(7u<<24)|(caller-0x40000000u);p[6]=bytes;
    un_failure_live[2]|=2u;un_failure_commit();
    taskEXIT_CRITICAL();
}
static void __attribute__((unused)) un_failure_tls(int result,int esp_error,int tls_error,int cert_flags,int state,int handshake){
    if(!un_failure_initialized)return;
    uint32_t now=un_failure_ms();
    taskENTER_CRITICAL();
    uint32_t *p=un_failure_live+UN_FAILURE_TLS;
    if((un_failure_live[2]&16u) && p[0]==un_boot_record.boots &&
       (uint32_t)(now-p[1])<5000u){taskEXIT_CRITICAL();return;}
    if((un_failure_live[2]&8u) && p[0]==un_boot_record.boots &&
       (uint32_t)(now-p[1])<1000u && (tls_error==0x7f00 || tls_error==-0x7f00)){
        taskEXIT_CRITICAL();return; /* Keep this failure's allocation details. */
    }
    p[0]=un_boot_record.boots;p[1]=now;p[2]=(uint32_t)result;
    p[3]=(uint32_t)esp_error;p[4]=(uint32_t)tls_error;p[5]=(uint32_t)cert_flags;
    p[6]=((uint32_t)state&0xffffu)|((uint32_t)handshake<<16);
    un_failure_live[2]=(un_failure_live[2]&~24u)|4u;un_failure_commit();
    taskEXIT_CRITICAL();
}
static void __attribute__((unused)) un_failure_allocation(unsigned site,unsigned bytes,
                                                        uint32_t free8,uint32_t free32,uint32_t min32){
    if(!un_failure_initialized)return;
    uint32_t now=un_failure_ms();
    taskENTER_CRITICAL();
    uint32_t *p=un_failure_live+UN_FAILURE_TLS;
    if((un_failure_live[2]&16u) && p[0]==un_boot_record.boots &&
       (uint32_t)(now-p[1])<5000u){taskEXIT_CRITICAL();return;}
    p[0]=un_boot_record.boots;p[1]=now;p[2]=site;p[3]=bytes;
    p[4]=free8;p[5]=free32;p[6]=min32;
    un_failure_live[2]=(un_failure_live[2]&~20u)|8u;un_failure_commit();
    taskEXIT_CRITICAL();
}
/* Exceptional TCP-core boundaries only. Preserve the initiating caller
 * rather than later resets responding to the already-aborted connection. */
void un_tcp_abort_mark(const void *pcb,unsigned caller){
    taskENTER_CRITICAL();un_failure_abort_pcb=pcb;un_failure_abort_caller=caller;taskEXIT_CRITICAL();
}
void un_tcp_reset_mark(const void *pcb,unsigned caller,unsigned state,
                       unsigned sequence,unsigned ack,unsigned remote_port){
    if(!un_failure_initialized)return;
    uint32_t now=un_failure_ms();
    taskENTER_CRITICAL();uint32_t *p=un_failure_live+UN_FAILURE_TLS;
    if((un_failure_live[2]&16u) && p[0]==un_boot_record.boots &&
       (uint32_t)(now-p[1])<1000u && (p[6]>>16)==remote_port){taskEXIT_CRITICAL();return;}
    bool abort=pcb && pcb==un_failure_abort_pcb;
    p[0]=un_boot_record.boots;p[1]=now;p[2]=abort?un_failure_abort_caller:caller;
    p[3]=state;p[4]=sequence;p[5]=ack;p[6]=(remote_port<<16)|(abort?1u:0u);
    un_failure_live[2]=(un_failure_live[2]&~12u)|16u;un_failure_commit();
    taskEXIT_CRITICAL();
}
static void un_failure_tick(void){
    if(!un_failure_initialized || !un_failure_io_active)return;
    uint32_t now=un_failure_ms();
    if((uint32_t)(now-un_failure_last_tick)<1000u)return;
    taskENTER_CRITICAL();
    un_failure_last_tick=now;
    un_failure_live[UN_FAILURE_IO+1u]=now;
    un_failure_commit();
    taskEXIT_CRITICAL();
}
