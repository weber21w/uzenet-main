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
 * AT+UNCRASH   clear the record.
 *
 * The restart after AT+RESTORE carries cause 1 until the next startup reads it:
 * that one boot runs the UART at 115200, as stock ESP-AT does, because programs
 * such as UzeboxPC's UZECONF wait for "ready" there. The saved rate is still
 * the factory 9600, so every later boot uses 9600. */
#ifndef UN_CRASH_HOST_TEST
#include "esp_attr.h"
#endif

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
    uint32_t vaddr=0u;
#ifdef __XTENSA__
    __asm__ volatile("rsr %0, excvaddr":"=r"(vaddr));
#endif
    un_crash_save(wdt?2u:1u,r[20],r[1],vaddr);
    __real_panicHandler(frame,wdt);
}

void __real_esp_restart(void);
void __wrap_esp_restart(void){
#ifdef UN_BARE
    uint32_t kind=un_bare?5u:3u;
#else
    uint32_t kind=3u;
#endif
    un_crash_save(kind,un_restoring,(uint32_t)(uintptr_t)__builtin_return_address(0),0u);
    __real_esp_restart();
}

/* Call once at startup, after the UART driver has loaded its saved rate. */
static void un_restore_baud(void){
    if((un_crash[0]>>8)!=0xC5A301u || !un_crash_valid())return;
    un_crash_save(3u,0u,un_crash[1],0u);
    (void)uart_set_baudrate(esp_at_uart_port,115200u);
}

#ifdef UN_BARE
/* Kind 4 asks the next start for the no-Wi-Fi mode (__wrap_app_main). */
static void un_restart_bare(void){
    un_crash_save(4u,0u,0u,0u);
    __real_esp_restart();
}
static bool un_crash_take_bare(void){
    if(!un_crash_valid() || ((un_crash[0]>>16)&15u)!=4u)return false;
    un_crash[0]=0u; /* once: any other restart is a normal one */
    /* Not ==ESP_RST_SW: esp_restart jumps to the boot ROM, so after a start by
     * the reset pin the hardware still says external reset. */
    return esp_reset_reason()!=ESP_RST_POWERON;
}
/* Kind 5 is a restart out of that mode. The start after it leaves a stock saved
 * link (AT+SAVETRANSLINK) down, as BL6 does before it starts a program: in
 * passthrough the UART would never see the program's next PING. Asked once;
 * the record becomes an ordinary restart, so a later reset starts the link. */
static bool un_crash_take_return(void){
    if(!un_crash_valid() || ((un_crash[0]>>16)&15u)!=5u)return false;
    un_crash_save(3u,0u,un_crash[1],un_crash[2]);
    return esp_reset_reason()!=ESP_RST_POWERON;
}
#endif

/* Crash record queries/clears are served via binary COPROC_CMD_SYS_CTL (un_sys_ctl.inc). */
