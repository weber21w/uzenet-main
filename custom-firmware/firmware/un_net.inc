/* Authenticated UDP backend. Included within the UART bridge; shared state is
 * serialized by its RX/TX locks. No ESP-AT socket or credentials are replaced.
 * CONFIG requires the existing saved TLS socket in transparent mode. */
#ifdef CONFIG_UN_RELAY
#include "un_client.h"
#include "un_game.h"
#include "un_endpoint.h"
#include "un_scores.h"
#ifndef UN_NET_HOST_TEST
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "mbedtls/md.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "nvs.h"
#include <fcntl.h>
#endif
#ifdef CONFIG_IDF_TARGET_ESP32C3
typedef nvs_handle_t UnNvsHandle;
#else
typedef nvs_handle UnNvsHandle;
#endif
/* On ESP8266 BL6+HTTP builds, allocate the 7.6 KiB UDP relay UrClient lazily
 * on PA7 entry (same lifetime as CONFIG_UN_LAZY_CLIENT) so Bootloader 6 retains
 * >=27 KiB contiguous free heap for 16 KiB TLS 1.2 records on /api/roms. */
#if defined(CONFIG_UN_LAZY_CLIENT) || (defined(CONFIG_UN_BOOT6_HOST) && defined(CONFIG_UN_BOOT6_HTTP) && defined(CONFIG_IDF_TARGET_ESP8266))
#define UN_LAZY_CLIENT_ENABLED 1
#endif
#ifdef UN_LAZY_CLIENT_ENABLED
#include <stdlib.h>
#ifndef UN_CLIENT_CALLOC
#define UN_CLIENT_CALLOC calloc
#endif
#ifndef UN_CLIENT_FREE
#define UN_CLIENT_FREE free
#endif
static UrClient *un_client_heap;
static UrFailure un_client_failure;
#define un_client (*un_client_heap)
static bool un_client_ready(void){return un_client_heap!=NULL;}
/* RX then TX ownership locks serialize acquisition and every client access.
 * Failure leaves stock UART traffic and PA7 unchanged; no partial entry. */
static bool un_net_acquire(void){
    if(!un_client_heap){
        un_client_heap=UN_CLIENT_CALLOC(1,sizeof(*un_client_heap));
        if(un_client_heap){un_client_heap->failure=un_client_failure;}
    }
    return un_client_ready();
}
#else
static UrClient un_client;
#define un_client_ready() true
#define un_net_acquire() true
#endif
static UrGame un_game;
static UnEndpoint un_endpoint;
static UnScores un_scores;
static bool un_score_mode;
int us_profile_read(uint8_t local,uint8_t text[US_NAME_MAX]){
    UnNvsHandle handle;char key[]="player0";key[6]+=(char)local;
    esp_err_t result=nvs_open("uzenet",NVS_READONLY,&handle);
    if(result==ESP_ERR_NVS_NOT_FOUND)return -1;
    if(result!=ESP_OK)return -2;
    size_t size=US_NAME_MAX;result=nvs_get_blob(handle,key,text,&size);nvs_close(handle);
    return result==ESP_OK?(int)size:result==ESP_ERR_NVS_NOT_FOUND?-1:-2;
}
int us_profile_write(uint8_t local,const uint8_t *text,uint8_t n){
    UnNvsHandle handle;char key[]="player0";key[6]+=(char)local;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)!=ESP_OK)return 0;
    esp_err_t result=nvs_set_blob(handle,key,text,n);
    if(result==ESP_OK)result=nvs_commit(handle);
    nvs_close(handle);return result==ESP_OK;
}
/* Pinned SDK exports these balanced CPU sleep locks (esp_sleep.c). Holding
 * one preserves the AT core's light-sleep configuration instead of replacing it. */
#ifndef CONFIG_IDF_TARGET_ESP32C3
void esp_sleep_lock(void);
void esp_sleep_unlock(void);
static bool un_sleep_acquire(void){esp_sleep_lock();return true;}
static void un_sleep_release(void){esp_sleep_unlock();}
#endif
/* Game packets are UDP and carry recent history, so a fresh packet beats a
 * late one. By default the closed Wi-Fi library tries an unanswered frame 32
 * times (or for 1 s) and holds everything behind it. Use fewer tries during a
 * match only: TCP wants the normal limit. Both library counters are set; zero
 * leaves the frame lifetimes alone. lmacSetRetryLimit() cannot be used here,
 * because it stops at 20 and could not restore 32. */
#if CONFIG_UN_MATCH_RETRY_LIMIT
#if CONFIG_UN_MATCH_RETRY_LIMIT < 5 || CONFIG_UN_MATCH_RETRY_LIMIT > 32
#error "CONFIG_UN_MATCH_RETRY_LIMIT must be 0 (off) or 5-32"
#endif
#define UN_WIFI_RETRY_DEFAULT 32
void esp_wifi_internal_set_tx_param(uint32_t,uint32_t,uint32_t,uint8_t,uint8_t);
static bool un_retry_held;
static void un_retry_set(bool match) {
    if(match==un_retry_held)return;
    uint8_t limit=match?CONFIG_UN_MATCH_RETRY_LIMIT:UN_WIFI_RETRY_DEFAULT;
    esp_wifi_internal_set_tx_param(0,0,0,limit,limit);
    un_retry_held=match;
}
#else
#define un_retry_set(match) ((void)0)
#endif
static wifi_ps_type_t un_saved_ps;
static bool un_power_held;
static bool un_power_begin(void) {
    if(un_power_held)return true;
    if(esp_wifi_get_ps(&un_saved_ps)!=ESP_OK)return false;
    if(!un_sleep_acquire())return false;
    if(esp_wifi_set_ps(WIFI_PS_NONE)!=ESP_OK){un_sleep_release();return false;}
    un_power_held=true;return true;
}
static bool un_power_end(void) {
    un_retry_set(false); /* Every way out of a match ends here. */
    if(!un_power_held)return true;
    if(esp_wifi_set_ps(un_saved_ps)!=ESP_OK)return false;
    un_sleep_release();un_power_held=false;return true;
}
static volatile int un_socket=-1;
static volatile bool un_transparent;
#ifdef CONFIG_UN_BOOT_STREAM
/* Status callbacks can disconnect/reconnect between worker polls. */
static volatile uint32_t un_boot_connection_epoch;
#endif
static uint8_t un_inject[25],un_open_req[25],un_inject_pos,un_inject_count;
static uint8_t un_control[260];
static uint16_t un_control_used;
static bool un_capture,un_ticket_pending;
static uint8_t un_peer_query,un_open_retries;
static uint32_t un_peer_query_at,un_direct_at,un_open_sent_at;
static uint32_t un_now(void) {return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
#ifdef CONFIG_UN_LAN_ROOM
static uint8_t un_lan_room_mode(void);
static bool    un_lan_room_active(void);
static bool    un_lan_room_is_host_endpoint(const uint8_t address[6]);
static void    un_lan_room_local_tx(const uint8_t *pkt, size_t len);
static int     un_lan_room_local_rx(uint8_t *out, size_t cap);
static int     un_lan_room_begin(const uint8_t cfg[19], const uint8_t req[25],
                                 uint8_t tkt_out[68], uint32_t now);
static int     un_lan_room_take_ticket(uint8_t tkt_out[68]);
static void    un_lan_room_on_close(void);
#endif
static void un_net_send_raw(const uint8_t *packet,size_t len,const uint8_t address[6]) {
#ifdef CONFIG_UN_LAN_ROOM
    if(un_lan_room_is_host_endpoint(address)){
        un_lan_room_local_tx(packet,len);
        return;
    }
#endif
    struct sockaddr_in endpoint={0};endpoint.sin_family=AF_INET;
    memcpy(&endpoint.sin_addr.s_addr,address,4);endpoint.sin_port=htons((uint16_t)address[4]|((uint16_t)address[5]<<8));
    uint32_t profile_at=un_profile_start();
    int result=sendto(un_socket,packet,len,0,(struct sockaddr*)&endpoint,sizeof(endpoint));
    un_profile_end(&un_profile.send_call,profile_at);
    if(result!=(int)len && un_client_ready() &&
       un_client.tx_errors<65535)un_client.tx_errors++;
}
#include "un_fault.inc"
#ifdef CONFIG_UN_MAC_BENCH
#include "un_mac_bench.inc"
#elif defined(CONFIG_IDF_TARGET_ESP8266)
#include "un_mac_sha256.h"
#endif
int ur_mac(const uint8_t key[32],uint8_t domain,const uint8_t *body,size_t bytes,uint8_t tag[16]) {
    uint32_t profile_at=un_profile_start();
#ifdef CONFIG_UN_MAC_BENCH
    int ok=un_mac_benchmark(key,domain,body,bytes,tag);
#elif defined(CONFIG_IDF_TARGET_ESP8266)
    int ok=un_mac_sha256(key,domain,body,bytes,tag);
#else
    uint8_t input[320],output[32];const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if(bytes+1>sizeof(input))return 0;
    input[0]=domain;memcpy(input+1,body,bytes);
    int ok=md && !mbedtls_md_hmac(md,key,32,input,bytes+1,output);
    if(ok)memcpy(tag,output,16);
#endif
    un_profile_end(&un_profile.mac,profile_at);return ok;
}
static void un_at_status(int status) {
    bool transparent=status==ESP_AT_STATUS_TRANSMIT;
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_rx_lock)xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    if(transparent!=un_transparent)++un_boot_connection_epoch;
#endif
#ifdef CONFIG_UN_RADIO_PACING
    if(transparent!=un_transparent)un_radio_pace_connection_reset();
#endif
    un_transparent=transparent;
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_rx_lock)xSemaphoreGive(un_rx_lock);
#endif
}
static void un_net_disconnect(void) {
    if(un_socket>=0){close(un_socket);un_socket=-1;}
    (void)un_power_end();
}
static void un_net_init(void) {
    ug_reset(&un_game);ue_reset(&un_endpoint);
}
static uint8_t un_cancelling;
static void un_net_close(void) {
    un_score_mode=false;
    un_cancelling=0;
#ifdef CONFIG_UN_FAULT_INJECTION
    un_fault_pending=0;
#endif
    /* The TLS CLOSE acknowledgement fences all ticket bytes, even if EXIT
     * happens halfway through a ticket. Keep filtering until that fence. */
    if(un_capture && un_transparent){un_inject[0]=UR_CLOSE;un_inject_pos=0;un_inject_count=1;}
    if(un_client_ready() && un_socket>=0 && un_client.state>=UC_BINDING && un_client.state<=UC_READY && un_client.seq<UINT32_MAX){
        uint8_t packet[UV3_PACKET_MAX];
        int out_n=uv3_seal_fields(packet,un_client.key,0u,un_client.match,un_client.peer,UR_LEAVE,++un_client.seq,0,0,un_client.history.width,0,NULL,0);
        if(out_n>0)un_net_send(packet,(size_t)out_n,un_client.endpoint);
    }
    un_net_disconnect();
#if defined(CONFIG_UN_COPROC) && defined(CONFIG_UN_VOICE)
    ucp_voice_reset();
#endif
#ifdef CONFIG_UN_LAN_ROOM
    un_lan_room_on_close();
#endif
    if(un_client_ready())uc_restart(&un_client);
    ug_reset(&un_game);ue_reset(&un_endpoint);
}
static uint32_t un_cancel_at;
static uint8_t un_cancel_step(uint32_t now){
    un_discard_ready_beacons(&un_session);
    if(un_cancelling==1 && !un_inject_count){un_net_close();un_endpoint.cancelling=1;un_cancelling=2;}
    bool link_ready=un_transparent;
#ifdef CONFIG_UN_LAN_ROOM
    if(un_lan_room_active())link_ready=true;
#endif
    if(un_cancelling==2 && !un_capture && !un_ticket_pending && !un_control_used && !un_inject_count && link_ready && un_power_end())un_cancelling=3;
    if(un_cancelling<3 && (un_io_failed || now-un_cancel_at>=3000)){
        uc_note_failure(&un_client,5,UE_SESSION_TIMEOUT,0);un_cancelling=4;
    }
    return un_cancelling==3?1:un_cancelling==4?2:0;
}
uint8_t ue_stop(UrClient *c,uint8_t begin,uint32_t now){
    (void)c;if(begin){un_cancelling=1;un_cancel_at=now;}
    return un_cancel_step(now);
}
uint8_t un_session_can_exit(void) {return un_inject_count==0 && un_power_end();}
static bool un_net_emit(uint8_t byte) {
    if(un_session.active)return un_defer(&un_session,&byte,1)==1;
    return at_port_write_data(&byte,1)==1;
}
static bool un_net_tap(uint8_t byte) {
    static const uint8_t prefix[3]={'U','N','C'};
    if(!un_capture)return false;
    if(!un_client_ready()){un_io_failed=true;return false;}
    /* Caller reserves four ring bytes before each call, so a mismatched
     * partial prefix can be restored without losing or reordering data. */
    if(un_control_used<3){
        if(byte==prefix[un_control_used]){un_control[un_control_used++]=byte;return true;}
        for(unsigned i=0;i<un_control_used;i++)if(!un_net_emit(un_control[i]))un_io_failed=true;
        un_control_used=0;
        if(byte=='U'){un_control[un_control_used++]=byte;return true;}
        if(!un_net_emit(byte))un_io_failed=true;
        return true;
    }
    if(un_control_used==3 && byte=='X'){
        memset(un_control,0,sizeof(un_control));un_control_used=0;un_capture=un_ticket_pending=false;un_score_mode=false;return true;
    }
    if(un_control_used==3 && byte!='T' && byte!='P' && byte!='S'){
        for(unsigned i=0;i<3;i++)if(!un_net_emit(un_control[i]))un_io_failed=true;
        un_control_used=0;
        if(byte=='U')un_control[un_control_used++]=byte;
        else if(!un_net_emit(byte))un_io_failed=true;
        return true;
    }
    un_control[un_control_used++]=byte;
    unsigned expected=un_control[3]=='S'?(un_control_used>=5?5u+un_control[4]:5u):68u;
    if(un_control_used==expected){
        if(un_control[3]=='S'){(void)uscores_receive(&un_scores,un_control+5,un_control[4]);}
        else if(un_control[3]=='P')(void)ud_offer(&un_client,un_control,un_now());
        else (void)uc_ticket(&un_client,un_control,un_now());
        if(un_control[3]!='S')un_ticket_pending=false;
        /* A stale nonce's ticket is also secret; never forward it to AVR. */
        memset(un_control,0,sizeof(un_control));un_control_used=0;
    }
    return true;
}
uint8_t ue_scores(const uint8_t *p,uint8_t n,uint32_t now,uint8_t out[22]){
    if(n){
        uint8_t op=(p[0]&USCORE_SUBMIT24)?p[0]:(uint8_t)(p[0]&(uint8_t)~USCORE_WAIT);
        if((op==USCORE_SUBMIT || op==USCORE_TOP || (op&USCORE_SUBMIT24)) && (!un_transparent || un_io_failed)){
#ifdef CONFIG_UN_DEFERRED_LINK
            if(!un_io_failed && !(p[0]&USCORE_SUBMIT24) && (p[0]&USCORE_WAIT) && un_link_connecting()){
                out[0]=USCORE_PENDING;return 1;
            }
#endif
            out[0]=USCORE_ERROR;return 1;
        }
    }
    if(un_cancelling==3)un_cancelling=0;
    return uscores_command(&un_scores,p,n,now,out);
}

static void un_net_queue_open(uint32_t now) {
    memcpy(un_inject,un_open_req,25);
    un_inject_pos=0;un_inject_count=25;
    un_open_sent_at=now;
}
uint8_t ue_start(const uint8_t p[19],uint32_t now) {
    if(!un_client_ready())return UE_BACKEND;
#ifdef CONFIG_UN_LAN_ROOM
    if(un_lan_room_mode()!=0){
        if(un_client.state!=UC_IDLE)return UE_NOT_READY;
        uint32_t nonce=esp_random();
        if(!uc_begin(&un_client,p,(uint8_t*)&nonce,now,un_inject))return UE_BAD_REQUEST;
        if(!un_power_begin()){uc_note_failure(&un_client,5,UE_BACKEND,0);uc_restart(&un_client);return UE_BACKEND;}
        uint8_t tkt[68];
        int rc=un_lan_room_begin(p,un_inject,tkt,now);
        if(rc<0){uc_restart(&un_client);return UE_BACKEND;}
        if(rc==0 && !uc_ticket(&un_client,tkt,now)){uc_restart(&un_client);return UE_BACKEND;}
        un_score_mode=false;un_cancelling=0;ug_reset(&un_game);un_inject_pos=0;un_inject_count=0;
        un_capture=un_ticket_pending=false;un_peer_query_at=now;un_peer_query=0;
        un_retry_set(true);return 0;
    }
#endif
    if(!un_transparent || (un_capture && !un_score_mode) || un_control_used || un_inject_count || un_client.state!=UC_IDLE)return UE_NOT_READY;
    uint32_t nonce=esp_random();
    if(!uc_begin(&un_client,p,(uint8_t*)&nonce,now,un_inject))return UE_BAD_REQUEST;
    if(!un_power_begin()){uc_note_failure(&un_client,5,UE_BACKEND,0);uc_restart(&un_client);return UE_BACKEND;}
    uint8_t score_open[9]={USCORE_OPEN},score_reply[22];memcpy(score_open+1,p,8);
    (void)uscores_command(&un_scores,score_open,9,now,score_reply);
    memcpy(un_open_req,un_inject,25);
    un_score_mode=false;un_cancelling=0;ug_reset(&un_game);un_inject_pos=0;un_inject_count=25;
    un_open_sent_at=now;un_open_retries=0;
    un_capture=un_ticket_pending=true;un_peer_query_at=now;un_peer_query=0;
    un_retry_set(true);return 0;
}
static uint8_t un_net_extension(uint8_t type,const uint8_t *p,uint8_t n) {
    if(!un_client_ready())return 0;
    #ifdef CONFIG_UN_FAULT_INJECTION
    if(type==UN_FAULT_CONFIG){uint8_t ok=un_fault_config(p,n);un_send(UN_FAULT_REPLY,&ok,1);return 1;}
    #endif
    if(type==UN_CANCEL && !n){ue_cancel_control(&un_endpoint,&un_game,&un_client,un_now());return 1;}
    if(type==UN_SNAPSHOT_WRITE){ue_snapshot_write(&un_endpoint,&un_client,p,n,un_now());return 1;}
    if(type==UN_INPUT_WRITE){ue_input_write(&un_endpoint,&un_client,p,n,un_now());return 1;}
    if(type==UN_INPUT_SLIM_WRITE){ue_input_slim_write(&un_endpoint,&un_client,p,n,un_now());return 1;}
    if(type==UN_JOIN_WRITE){ue_join_write(&un_endpoint,&un_client,p,n,un_now());return 1;}
    if(type==UN_TIMED_WRITE){ue_timed_write(&un_endpoint,&un_client,p,n,un_now());return 1;}
    if(type==UN_VOICE_WRITE){ue_voice_write(&un_endpoint,&un_client,p,n,un_now());return 1;}
    if(type==UN_CHECK_WRITE){ue_check_write(&un_endpoint,&un_client,p,n);return 1;}
    if(type!=UE_REQUEST)return 0;
    ue_command(&un_endpoint,&un_game,&un_client,p,n,un_now());return 1;
}
#ifdef UN_LAZY_CLIENT_ENABLED
/* EXIT may precede a partial authenticated ticket and its CLOSE fence. Keep
 * the client until that entire exchange and the UDP socket are retired.
 * uc_restart's retained failure contract survives deallocation. */
static void un_net_release_idle(void){
    if(un_client_ready() && !un_session.active && un_socket<0 &&
       !un_capture && !un_ticket_pending && !un_control_used &&
       !un_inject_count && !un_cancelling && un_client.state==UC_IDLE){
        un_client_failure=un_client.failure;
        uc_reset(&un_client); /* Erase all traffic state before returning RAM. */
        UN_CLIENT_FREE(un_client_heap);un_client_heap=NULL;
    }
}
#endif
static void un_net_poll(void) {
#ifdef UN_LAZY_CLIENT_ENABLED
    un_net_release_idle();
#endif
    if(!un_client_ready())return;
    uint32_t profile_at=un_profile_start();
    uint8_t packet[UV3_PACKET_MAX+1],direct[UV3_PACKET_MAX],address[6];uint32_t now=un_now();
    if(un_cancelling){if(un_cancelling<3)(void)un_cancel_step(now);un_profile_end(&un_profile.receive,profile_at);return;}
    un_fault_poll(now);
    if(un_io_failed)uc_note_failure(&un_client,6,1,0); /* UART queue/driver failure */
    if(un_ticket_pending && (un_client.config[18]&UR_DROPIN))un_discard_ready_beacons(&un_session);
    uscores_tick(&un_scores,now);
    if(!un_transparent){
        uscores_disconnect(&un_scores);
        bool lan_ticket=false;
#ifdef CONFIG_UN_LAN_ROOM
        lan_ticket=un_lan_room_active();
#endif
        if(un_client.state==UC_TICKET && !lan_ticket)uc_fail(&un_client,12);
        un_inject_count=un_inject_pos=0;
        /* An established UDP lease survives control-TCP loss. Only a ticket
         * still in flight must remain filtered until its close fence/reset. */
        if(!un_ticket_pending && !un_control_used)un_capture=false;
    }
#ifdef CONFIG_UN_LAN_ROOM
    if(un_lan_room_active() && un_client.state==UC_TICKET){
        uint8_t tkt[68];
        int tr=un_lan_room_take_ticket(tkt);
        if(tr>0){
            if(!uc_ticket(&un_client,tkt,now))uc_fail(&un_client,6);
        }else if(tr<0){
            uc_fail(&un_client,13);
        }
    }
    if(un_client.state>=UC_BINDING && un_client.state<=UC_READY){
        for(unsigned budget=0;budget<8;budget++){
            int ln=un_lan_room_local_rx(packet,sizeof(packet));
            if(ln<=0)break;
            (void)uc_receive(&un_client,packet,(size_t)ln,now);
        }
    }
#endif
    if(un_client.state>=UC_BINDING && un_client.state<=UC_READY && un_socket<0){
        un_socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(un_socket<0){uc_fail(&un_client,13);un_profile_end(&un_profile.receive,profile_at);return;}
        int flags=fcntl(un_socket,F_GETFL,0);
        struct sockaddr_in local={0};local.sin_family=AF_INET;
        if(flags<0 || fcntl(un_socket,F_SETFL,flags|O_NONBLOCK)<0 ||
           bind(un_socket,(struct sockaddr*)&local,sizeof(local))<0)uc_fail(&un_client,13);
    }
    if(un_socket>=0){
        for(unsigned budget=0;budget<8;budget++){
            struct sockaddr_in source;socklen_t length=sizeof(source);
            uint32_t receive_at=un_profile_start();
            int n=recvfrom(un_socket,packet,sizeof(packet),0,(struct sockaddr*)&source,&length);
            un_profile_end(&un_profile.recv_call,receive_at);if(n<=0)break;
            memcpy(address,&source.sin_addr.s_addr,4);uint16_t port=ntohs(source.sin_port);
            address[4]=(uint8_t)port;address[5]=(uint8_t)(port>>8);
            if(!memcmp(address,un_client.endpoint,6))(void)uc_receive(&un_client,packet,(size_t)n,now);
            else (void)ud_receive(&un_client,packet,(size_t)n,address,now);
        }
    }
    un_profile_end(&un_profile.receive,profile_at);profile_at=un_profile_start();
    ue_tick(&un_endpoint,&un_client,now);
    /* Stream recovery is serviced by ue_tick, including held UART replies. */
    if(!un_endpoint.input_duplex)ug_recover(&un_game,&un_client);
    int pkt_len;
    if((pkt_len=uc_next(&un_client,now,packet))>0 && un_socket>=0){
        for(unsigned i=0;i<4;i++){
            int dlen=ud_input(&un_client,i,packet,now,direct,address);
            if(dlen>0)un_net_send(direct,(size_t)dlen,address);
        }
        un_net_send(packet,(size_t)pkt_len,un_client.endpoint);
    }
    if(un_socket>=0 && now-un_direct_at>=5){
        un_direct_at=now;
        for(unsigned i=0;i<4;i++){
            int dlen=ud_next(&un_client,i,now,direct,address);
            if(dlen>0)un_net_send(direct,(size_t)dlen,address);
        }
    }
    if(un_socket>=0 && (pkt_len=up_next(&un_client,now,packet,address))>0)un_net_send(packet,(size_t)pkt_len,address);
    /* Its own aggregate budget and class scheduler arbitrate OOB. Requiring
     * an idle gap here can starve control/state behind a continuous input
     * stream. Network service remains independent of PA7/UART readiness. */
    if(un_socket>=0 && (pkt_len=uo_next(&un_client,now,packet,address))>0)un_net_send(packet,(size_t)pkt_len,address);
    if(un_socket>=0 && (pkt_len=uc_voice_next(&un_client,now,packet,address))>0)un_net_send(packet,(size_t)pkt_len,address);
    if(un_session.active && un_transparent && !un_inject_count && !un_ticket_pending && !un_control_used &&
       uscores_next(&un_scores,now,un_inject)){
        if(un_client.state==UC_IDLE)un_score_mode=true;
        un_inject_pos=0;un_inject_count=USCORE_REQUEST_BYTES;un_capture=true;
    }
    /* If UR_OPEN was consumed during the ESP-AT trans_config_reinit window
     * (before at_transparent_transmit_set_func finished registering), resend
     * the exact same request with the same nonce (idempotent on room server). */
    if(un_session.active && un_transparent && un_client.state==UC_TICKET && un_ticket_pending &&
       !un_inject_count && !un_control_used && un_open_retries<4u &&
       (uint32_t)(now-un_open_sent_at)>=1000u){
        un_net_queue_open(now);
        un_open_retries++;
    }
    if(un_session.active && un_transparent && un_client.protocol>=UR_PROFILE && un_client.state>=UC_WAITING && un_client.state<=UC_READY &&
       !un_inject_count && !un_ticket_pending && now-un_peer_query_at>=(now-un_client.born<5000?250u:2000u)){
        un_peer_query_at=now;un_peer_query=(un_peer_query+1)&3;
        if(un_peer_query==un_client.peer)un_peer_query=(un_peer_query+1)&3;
        un_inject[0]=UR_PEER_INFO;un_inject[1]=un_peer_query;un_inject_pos=0;un_inject_count=2;un_capture=un_ticket_pending=true;
    }
    if(un_client.state==UC_FAILED)un_net_disconnect();
    un_profile_end(&un_profile.schedule,profile_at);
}
#else
#define un_client_ready() false
#define un_net_acquire() true
#define un_net_init() ((void)0)
#define un_net_close() ((void)0)
#define un_net_poll() ((void)0)
#if defined(CONFIG_UN_RUNTIME_TRACE) || defined(CONFIG_UN_COPROC)
static volatile bool un_transparent;
static void un_at_status(int status) {un_transparent=status==ESP_AT_STATUS_TRANSMIT;}
#else
#define un_at_status(status) ((void)(status))
#endif
#endif
