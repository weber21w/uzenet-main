/* Deferred saved link (CONFIG_UN_DEFERRED_LINK). See DEFERRED_LINK.md.
 *
 * With the "linkdefer" setting on, an ESP with a saved link
 * (AT+SAVETRANSLINK) boots in AT command mode with nothing connected. The
 * saved host, port and SSL setting stay in the AT core's NVS. A start request
 * (the PA7 start pulse, or AT+UNLINK) repeats exactly what boot would have
 * done:
 *   1. at_trans_client_init(record): link record, transmission mode, the
 *      passthrough message to the AT task and "\r\n>";
 *   2. start the socket task's "reconnect" timer. The task starts it itself
 *      only at its own start, if passthrough was already set; the timer waits
 *      for an IP and connects, and re-arms after drops.
 * With the setting off (AT+UNLINK=0) both hooks pass straight through.
 * Default when unset is held (1), so legacy software that never sends +++
 * sees plain AT command mode at boot.
 *
 * Symbols are from the pinned libesp8266_at_core.a, whose hash the overlay
 * checks: at_trans_client_init is defined in at_ipCmd.c.obj and called from
 * at_init_para.c.obj; xTimerCreate is an undefined reference in
 * at_ipCmd.c.obj. Both are therefore reachable with --wrap. */
#include "nvs.h"
#include "esp_system.h"
#include "un_saved_link.h"
#ifdef CONFIG_IDF_TARGET_ESP32C3
typedef nvs_handle_t UnLinkNvs;
#else
typedef nvs_handle UnLinkNvs;
#endif
#define UN_LINK_RECORD_BYTES 144u   /* at_nvm_init clears and reads 144 bytes */

void __real_at_trans_client_init(uint8_t *record);
bool at_nvm_trans_config_get(uint8_t *record);
int at_get_transmission_mode(void);
TimerHandle_t __real_xTimerCreate(const char *const name,const TickType_t period,
    const UBaseType_t reload,void *const id,TimerCallbackFunction_t callback);

static uint8_t un_link_defer;
static volatile uint8_t un_link_state=UNSL_NONE;
static TimerHandle_t un_link_reconnect;
static UnLinkPulse un_link_pulse;
static volatile bool un_link_requested;
/* at_trans_client_init reads 16- and 32-bit fields from the record (port at
 * +72, +76). The ESP8266 faults on unaligned loads: as a plain byte array this
 * landed at an odd address and every start crashed (LoadStoreAlignment,
 * found with AT+UNCRASH, 2026-12-19). */
static uint8_t un_link_record[UN_LINK_RECORD_BYTES] __attribute__((aligned(4)));

static uint8_t un_link_defer_read(void){
    UnLinkNvs handle;uint8_t value=1;
    if(nvs_open("uzenet",NVS_READONLY,&handle)!=ESP_OK)return 1;
    if(nvs_get_u8(handle,"linkdefer",&value)!=ESP_OK)value=1;
    nvs_close(handle);
    return value!=0;
}
static bool un_link_defer_write(uint8_t value){
    UnLinkNvs handle;
    if(nvs_open("uzenet",NVS_READWRITE,&handle)!=ESP_OK)return false;
    esp_err_t result=nvs_set_u8(handle,"linkdefer",value);
    if(result==ESP_OK)result=nvs_commit(handle);
    nvs_close(handle);
    return result==ESP_OK;
}

/* Boot (app_main -> esp_at_module_init -> at_nvm_init), before the socket
 * task exists. Called only when a saved-link record was read. */
void __wrap_at_trans_client_init(uint8_t *record){
    un_link_defer=un_link_defer_read();
    if(unsl_hold(un_link_defer,record)){un_link_state=UNSL_HELD;return;}
    if(record && record[0]==1)un_link_state=UNSL_BOOT;
    __real_at_trans_client_init(record);
}
TimerHandle_t __wrap_xTimerCreate(const char *const name,const TickType_t period,
        const UBaseType_t reload,void *const id,TimerCallbackFunction_t callback){
    TimerHandle_t timer=__real_xTimerCreate(name,period,reload,id,callback);
    if(timer && !un_link_reconnect && name && !strcmp(name,"reconnect"))un_link_reconnect=timer;
    return timer;
}

/* Claim the held link for one start request and read its current record.
 * False leaves nothing changed, except a claimed link whose record is gone. */
static bool un_link_claim(void){
    bool claimed=false;
    taskENTER_CRITICAL();
    if(un_link_state==UNSL_HELD && un_link_reconnect){un_link_state=UNSL_STARTING;claimed=true;}
    taskEXIT_CRITICAL();
    if(!claimed)return false;
    memset(un_link_record,0,sizeof un_link_record);
    if(at_nvm_trans_config_get(un_link_record) && un_link_record[0]==1)return true;
    un_link_state=UNSL_FAILED;
    return false;
}
/* noinline: package_firmware.py checks for this symbol. */
static void __attribute__((noinline)) un_link_go(void){
    __real_at_trans_client_init(un_link_record);
    un_link_state=(at_get_transmission_mode()&2) &&
        xTimerStart(un_link_reconnect,pdMS_TO_TICKS(100))==pdPASS?UNSL_STARTED:UNSL_FAILED;
}
/* The start runs on its own short-lived task. At boot, at_nvm_init calls
 * at_trans_client_init from app_main's 3584-byte stack; it calls printf and
 * posts to the AT queue, so this gives it the same stack rather than the
 * 2048-byte AT task (AT+UNLINK) or UN worker (pulse). The task frees its
 * stack when done, before the reconnect timer opens the TLS link. */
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
/* Priority 5, above the AT task (4): as at boot, the AT task handles the
 * passthrough message only after the whole start has run.
 * After a successful claim. False: no task; the link is held again. */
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
/* UN worker: may a requested UN session enter now? An entry pulse while the
 * link is held starts it first (unsl_entry). */
static UnLinkEntry un_link_entry;
static bool un_link_entry_ready(void){
    int step=unsl_entry(&un_link_entry,un_link_state,un_transparent,
                        (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS);
    if(step==UNSL_REQUEST)un_link_requested=true;
    return step==UNSL_ENTER;
}
/* UN worker, holding no UART lock: hands the start to un_link_spawn. */
static void un_link_service(void){
    if(!un_link_requested)return;
    un_link_requested=false;
    if(!un_session.active && un_link_claim())(void)un_link_spawn();
}

/* AT+UNLINK?      +UNLINK:<deferral 0|1>,<state> (state: un_saved_link.h)
 * AT+UNLINK=<0|1> store deferral; it applies from the next boot
 * AT+UNLINK       start the held link now. Like AT+CIPSEND: OK, then "\r\n>"
 *                 and passthrough. ERROR if no link is held. */
static uint8_t un_link_query(uint8_t *name){
    char reply[24];(void)name;
    int n=snprintf(reply,sizeof reply,"+UNLINK:%u,%u\r\n",(unsigned)un_link_defer_read(),(unsigned)un_link_state);
    esp_at_port_write_data((uint8_t *)reply,n);
    return ESP_AT_RESULT_CODE_OK;
}
static uint8_t un_link_setup(uint8_t count){
    int32_t value;
    if(count!=1 || esp_at_get_para_as_digit(0,&value)!=ESP_AT_PARA_PARSE_RESULT_OK ||
       (value!=0 && value!=1))return ESP_AT_RESULT_CODE_ERROR;
    return un_link_defer_write((uint8_t)value)?ESP_AT_RESULT_CODE_OK:ESP_AT_RESULT_CODE_ERROR;
}
static uint8_t un_link_execute(uint8_t *name){
    (void)name;
    /* OK must precede the task's "\r\n>" (CIPSEND order), and the task
     * preempts this one, so check memory before answering OK. */
    if(!un_ready || un_session.active || esp_get_free_heap_size()<UN_LINK_START_STACK+1024u ||
       !un_link_claim())
        return ESP_AT_RESULT_CODE_ERROR;
    esp_at_response_result(ESP_AT_RESULT_CODE_OK);
    (void)un_link_spawn();
    return ESP_AT_RESULT_CODE_IGNORE;
}
