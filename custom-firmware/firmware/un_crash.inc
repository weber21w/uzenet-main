/* Crash record (ESP8266, CONFIG_UN_DEFERRED_LINK builds).
 *
 * The SDK prints its panic report only on UART1 (GPIO2), which the Uzebox
 * cannot read. This keeps the essentials in RTC memory, which survives the
 * reboot that follows, so AT+UNCRASH? can report them on the AT port:
 *   panicHandler  exceptions and task-watchdog panics (wrapped: called from
 *                 xtensa_vectors.S and task_wdt.c, defined in panic.c)
 *   esp_restart   deliberate software restarts, AT+RST included; pc is the
 *                 caller's return address
 * The other RTC diagnostics leave exactly 12 bytes free, so the record is
 * three words: tag (magic 0xC5A, kind, exception cause, check), pc, address.
 * AT+UNCRASH?  +UNCRASH:<reset reason>,<kind>,<exccause>,<pc>,<excvaddr>
 *              kind 0 none, 1 exception, 2 task watchdog, 3 esp_restart;
 *              reset reason is esp_reset_reason() (4 panic, 3 software)
 * AT+UNCRASH   clear the record. */
#include "esp_attr.h"

static RTC_NOINIT_ATTR volatile uint32_t un_crash[3];

static uint32_t IRAM_ATTR un_crash_check(uint32_t pc,uint32_t vaddr){
    uint32_t x=pc^vaddr;
    x^=x>>16;x^=x>>8;
    return x&0xffu;
}
static void IRAM_ATTR un_crash_save(uint32_t kind,uint32_t cause,uint32_t pc,uint32_t vaddr){
    un_crash[1]=pc;un_crash[2]=vaddr;
    un_crash[0]=0xC5A00000u|(kind&15u)<<16|(cause&255u)<<8|un_crash_check(pc,vaddr);
}
static bool un_crash_valid(void){
    uint32_t tag=un_crash[0];
    return (tag>>20)==0xC5Au && (tag&0xffu)==un_crash_check(un_crash[1],un_crash[2]);
}

void __real_panicHandler(void *frame,int wdt);
void IRAM_ATTR __wrap_panicHandler(void *frame,int wdt){
    const uint32_t *r=(const uint32_t *)frame; /* xtensa_context.h: PC +4, EXCCAUSE +0x50 */
    uint32_t vaddr;
    __asm__ volatile("rsr %0, excvaddr":"=r"(vaddr));
    un_crash_save(wdt?2u:1u,r[20],r[1],vaddr);
    __real_panicHandler(frame,wdt);
}

void __real_esp_restart(void);
void __wrap_esp_restart(void){
    un_crash_save(3u,0u,(uint32_t)__builtin_return_address(0),0u);
    __real_esp_restart();
}

static uint8_t un_crash_query(uint8_t *name){
    char reply[64];(void)name;
    bool saved=un_crash_valid();
    int n=snprintf(reply,sizeof reply,"+UNCRASH:%u,%u,%u,0x%08x,0x%08x\r\n",
        (unsigned)esp_reset_reason(),saved?(unsigned)(un_crash[0]>>16&15u):0u,
        saved?(unsigned)(un_crash[0]>>8&255u):0u,saved?(unsigned)un_crash[1]:0u,
        saved?(unsigned)un_crash[2]:0u);
    esp_at_port_write_data((uint8_t *)reply,n);
    return ESP_AT_RESULT_CODE_OK;
}
static uint8_t un_crash_clear(uint8_t *name){
    (void)name;
    un_crash[0]=0;
    return ESP_AT_RESULT_CODE_OK;
}
