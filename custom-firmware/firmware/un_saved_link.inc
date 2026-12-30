/* Separate UzeNet-only saved link (CONFIG_UN_DEFERRED_LINK, UZENET_LINK.md).
 *
 * - Stock AT+SAVETRANSLINK / CIPMODE belong to user/non-UzeNet programs and
 *   start at power-on exactly as on stock ESP-AT.
 * - The UzeNet link lives in NVS "uzenet"/"link", never starts at power-on,
 *   and starts only on a UzeNet trigger (PA7 start pulse, UN session entry
 *   pulse, or AT+UNLINK).
 * - Starting the UzeNet link stops any running stock connection for this
 *   session (without altering stock NVS), applies the saved SSL/MUX/IPv6
 *   settings in RAM only, then starts the link on its own 3584-byte task.
 * - On first boot with no "uzenet/link" and "uzenet/linkmig" unset, an
 *   enabled stock SSL/SSLv6 record on port 34567 is migrated once into
 *   "uzenet/link" and cleared from stock AT+SAVETRANSLINK.
 *
 * Symbols are from the pinned libesp8266_at_core.a:
 *   at_trans_client_init, xTimerCreate, at_nvm_restore (wrapped with --wrap),
 *   at_nvm_trans_config_get/set, at_ssl_client_config_set,
 *   at_set_transmit_reconnect_interval, at_ipv6_set, g_at_ipmux,
 *   esp_at_transmit_terminal, at_socket_client_cleanup_all_task. */
#include "nvs.h"
#ifndef CONFIG_IDF_TARGET_ESP32C3
#include "nvs_flash.h"
#endif
#include "esp_system.h"
#include "un_saved_link.h"
#ifdef CONFIG_IDF_TARGET_ESP32C3
typedef nvs_handle_t UnLinkNvs;
#else
typedef nvs_handle UnLinkNvs;
#endif

void __real_at_trans_client_init(uint8_t *record);
bool at_nvm_trans_config_get(uint8_t *record);
bool at_nvm_trans_config_set(uint8_t *record);
int at_get_transmission_mode(void);
void esp_at_transmit_terminal(void);
void at_socket_client_cleanup_all_task(void);
int at_ssl_client_config_set(uint8_t link_id,uint8_t auth,uint8_t pki,int8_t ca);
int at_set_transmit_reconnect_interval(uint32_t interval_100ms);
void at_ipv6_set(uint8_t enable);
extern uint8_t g_at_ipmux;
TimerHandle_t __real_xTimerCreate(const char *const name,const TickType_t period,
    const UBaseType_t reload,void *const id,TimerCallbackFunction_t callback);

static volatile uint8_t un_link_state=UNSL_NONE;
static uint8_t un_link_saved;
static uint8_t un_link_tls_active;
static volatile uint8_t un_link_fast_backoff;
static TimerHandle_t un_link_reconnect;
#ifdef CONFIG_IDF_TARGET_ESP8266
static void un_tls_session_clear(void);
#endif
static UnLinkPulse un_link_pulse;
static volatile bool un_link_requested;
static UnLinkRecord un_link_rec;
/* at_trans_client_init reads 16- and 32-bit fields from the record (port at
 * +72, +76). The ESP8266 faults on unaligned loads, so keep it 4-byte aligned. */
static uint8_t un_link_record[UN_LINK_RECORD_BYTES] __attribute__((aligned(4)));

/* Optional TLS CN override hook called by esp_tls_conn_new_sync while the
 * UzeNet saved link is active, so stock CN/SNI changes cannot break it. */
const char *un_link_tls_cn(void){
    if(!un_link_tls_active || !un_link_saved)return NULL;
    return un_link_rec.cn[0]?un_link_rec.cn:un_link_rec.host;
}

static bool un_link_nvs_load(UnLinkRecord *out){
    UnLinkNvs handle;size_t size=sizeof *out;
    if(nvs_open("uzenet",NVS_READONLY,&handle)!=ESP_OK)return false;
    esp_err_t result=nvs_get_blob(handle,"link",out,&size);
    nvs_close(handle);
    return result==ESP_OK && size==sizeof *out && unsl_valid(out);
}
static bool un_link_nvs_store(const UnLinkRecord *rec){
    UnLinkNvs handle;
    if(!unsl_valid(rec))return false;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)!=ESP_OK)return false;
    esp_err_t result=nvs_set_blob(handle,"link",rec,sizeof *rec);
    if(result==ESP_OK)result=nvs_commit(handle);
    nvs_close(handle);
    return result==ESP_OK;
}
static bool un_link_nvs_erase(void){
    UnLinkNvs handle;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)!=ESP_OK)return false;
    esp_err_t result=nvs_erase_key(handle,"link");
    if(result==ESP_OK)result=nvs_commit(handle);
    nvs_close(handle);
    return result==ESP_OK || result==ESP_ERR_NVS_NOT_FOUND;
}

/* One-time migration on first boot of separate-link firmware:
 * moves an existing UzeNet stock AT+SAVETRANSLINK (SSL/SSLv6 on port 34567)
 * into NVS "uzenet/link", clears the stock record, erases "linkdefer", and
 * sets "uzenet/linkmig"=1. */
static void un_link_init(void){
    UnLinkNvs handle;uint8_t migrated=0;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)==ESP_OK){
        if(nvs_get_u8(handle,"linkmig",&migrated)!=ESP_OK)migrated=0;
        if(!migrated){
            UnLinkRecord tmp;
            size_t sz=sizeof tmp;
            bool has_link=(nvs_get_blob(handle,"link",&tmp,&sz)==ESP_OK && sz==sizeof tmp && unsl_valid(&tmp));
            if(!has_link){
                memset(un_link_record,0,sizeof un_link_record);
                if(at_nvm_trans_config_get(un_link_record) && unsl_from_stock(un_link_record,&tmp)){
                    if(nvs_set_blob(handle,"link",&tmp,sizeof tmp)==ESP_OK){
                        memset(un_link_record,0,sizeof un_link_record);
                        (void)at_nvm_trans_config_set(un_link_record);
                        (void)nvs_erase_key(handle,"linkdefer");
                    }
                }
            }
            (void)nvs_set_u8(handle,"linkmig",1u);
            (void)nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if(un_link_nvs_load(&un_link_rec)){
        un_link_saved=1u;
        un_link_state=UNSL_HELD;
    }else{
        memset(&un_link_rec,0,sizeof un_link_rec);
        un_link_saved=0u;
        un_link_state=UNSL_NONE;
    }
}

/* Boot (app_main -> esp_at_module_init -> at_nvm_init):
 * Stock AT+SAVETRANSLINK belongs to user/non-UzeNet programs and always runs
 * as on stock ESP-AT, except once after a no-Wi-Fi session (un_crash.inc).
 * The UzeNet link never starts at power-on. */
#ifdef UN_BARE
static bool un_crash_take_return(void); /* un_crash.inc */
#endif
void __wrap_at_trans_client_init(uint8_t *record){
#ifdef UN_BARE
    if(un_crash_take_return())return;
#endif
    __real_at_trans_client_init(record);
}
TimerHandle_t __wrap_xTimerCreate(const char *const name,const TickType_t period,
        const UBaseType_t reload,void *const id,TimerCallbackFunction_t callback){
    TimerHandle_t timer=__real_xTimerCreate(name,period,reload,id,callback);
    if(timer && !un_link_reconnect && name && !strcmp(name,"reconnect"))un_link_reconnect=timer;
    return timer;
}

#ifndef CONFIG_IDF_TARGET_ESP32C3
void __real_at_nvm_restore(void);
/* Preserve UzeNet's separate "uzenet"/"link" record across AT+RESTORE.
 * Stock Wi-Fi, baud, SAVETRANSLINK, and all other NVS keys are wiped as
 * stock ESP-AT expects. Static storage avoids growing the AT task stack.
 * un_restoring makes the restart that follows come up at 115200 (un_crash.inc). */
static UnLinkRecord un_link_restore_buf;
static uint8_t un_restoring;
void __wrap_at_nvm_restore(void){
    un_restoring=1u;
    bool had=un_link_nvs_load(&un_link_restore_buf);
    __real_at_nvm_restore();
    if(!had)return;
    (void)nvs_flash_deinit();
    if(nvs_flash_init()!=ESP_OK){
        memset(&un_link_restore_buf,0,sizeof un_link_restore_buf);
        return;
    }
    (void)un_link_nvs_store(&un_link_restore_buf);
    UnLinkNvs handle;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)==ESP_OK){
        if(nvs_set_u8(handle,"linkmig",1u)==ESP_OK)(void)nvs_commit(handle);
        nvs_close(handle);
    }
    memset(&un_link_restore_buf,0,sizeof un_link_restore_buf);
}
#endif

/* Claim the held UzeNet link for one start request and reload its record. */
static bool un_link_claim(void){
    bool claimed=false;
    taskENTER_CRITICAL();
    if(un_link_state==UNSL_HELD && un_link_saved && un_link_reconnect){
        un_link_state=UNSL_STARTING;
        claimed=true;
    }
    taskEXIT_CRITICAL();
    if(!claimed)return false;
    if(un_link_nvs_load(&un_link_rec))return true;
    un_link_saved=0u;
    un_link_state=UNSL_NONE;
    return false;
}
/* noinline: package_firmware.py checks for this symbol. */
static void __attribute__((noinline)) un_link_go(void){
    /* 1. Stop any running stock link for this session (never touch stock NVS). */
    if(at_get_transmission_mode()&2)esp_at_transmit_terminal();
    (void)xTimerStop(un_link_reconnect,pdMS_TO_TICKS(100));
    at_socket_client_cleanup_all_task();
    /* 2. Apply UzeNet link settings in RAM only. Use a short reconnect interval
     *    while waiting for initial Wi-Fi/IP so startup does not stall 1 s per
     *    poll, and restore the saved backoff once passthrough comes up. */
    g_at_ipmux=0;
    (void)at_ssl_client_config_set(0,un_link_rec.auth,un_link_rec.pki,(int8_t)un_link_rec.ca);
    (void)at_set_transmit_reconnect_interval(unsl_reconnect_100ms(&un_link_rec,1));
    if(un_link_rec.kind==UN_LINK_KIND_SSLV6)at_ipv6_set(1);
    un_link_tls_active=1u;
    un_link_fast_backoff=1u;
    /* 3. Build stock-format 144-byte record in RAM and fire reconnect timer
     *    promptly (10 ms instead of waiting a full 1000 ms period). */
    unsl_to_stock(&un_link_rec,un_link_record);
    __real_at_trans_client_init(un_link_record);
    TickType_t kick=pdMS_TO_TICKS(UN_LINK_FAST_KICK_MS);
    if(!kick)kick=1;
    un_link_state=(at_get_transmission_mode()&2) &&
        xTimerChangePeriod(un_link_reconnect,kick,pdMS_TO_TICKS(100))==pdPASS?UNSL_STARTED:UNSL_FAILED;
    if(un_link_state!=UNSL_STARTED){
        un_link_fast_backoff=0u;
        un_link_tls_active=0u;
    }
}
/* Trigger an immediate reconnect check as soon as DHCP delivers an IP. */
static void un_link_on_got_ip(void){
    if(un_link_state==UNSL_STARTED && un_link_reconnect && !un_transparent){
        TickType_t kick=pdMS_TO_TICKS(UN_LINK_FAST_KICK_MS);
        if(!kick)kick=1;
        (void)xTimerChangePeriod(un_link_reconnect,kick,0);
    }
}
#ifdef CONFIG_UN_RELAY
static bool un_link_connecting(void){
    return un_link_saved && (un_link_state==UNSL_HELD || un_link_state==UNSL_STARTING || un_link_state==UNSL_STARTED);
}
#endif
#ifdef CONFIG_IDF_TARGET_ESP32C3
#define UN_LINK_START_STACK 4096
#else
#define UN_LINK_START_STACK 3584
#endif
static void un_link_start_task(void *unused){
    (void)unused;
    un_link_go();
    vTaskDelete(NULL);
}
static bool un_link_spawn(void){
    if(xTaskCreate(un_link_start_task,"un-link",UN_LINK_START_STACK,NULL,5,NULL)==pdPASS)return true;
    un_link_state=UNSL_HELD;
    return false;
}

/* Timer service, every 5 ms, beside the entry sampler. No UART or network. */
static void un_link_sample(int high,uint32_t now){
    if(un_link_state==UNSL_HELD && unlp_sample(&un_link_pulse,high,now)){
        un_link_requested=true;xTaskNotifyGive(un_task_handle);
    }
}
/* UN worker: an entry pulse while the UzeNet link is held starts it first. */
static UnLinkEntry un_link_entry;
static bool un_link_entry_ready(void){
    int step=unsl_entry(&un_link_entry,un_link_state,un_transparent,
                        (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS);
    if(step==UNSL_REQUEST)un_link_requested=true;
    return step==UNSL_ENTER;
}
static void un_link_service(void){
    if(un_link_tls_active && un_link_state==UNSL_STARTED && !(at_get_transmission_mode()&2)){
        un_link_tls_active=0u;
        un_link_fast_backoff=0u;
    }
    if(un_link_fast_backoff && un_transparent){
        un_link_fast_backoff=0u;
        (void)at_set_transmit_reconnect_interval(unsl_reconnect_100ms(&un_link_rec,0));
    }
    if(!un_link_requested)return;
    un_link_requested=false;
    if(!un_session.active && un_link_claim())(void)un_link_spawn();
}

/* Saved UzeNet link control is exposed via binary COPROC_CMD_SYS_CTL (un_sys_ctl.inc). */
