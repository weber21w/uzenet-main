#include "esp_target.h"
#include "input_keyboard.h"
#include "esp_hw.h"
#include "serial_dump.h"
#include "ui_log.h"
#include "esp_rom.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "esp_mode.h"
#include <avr/io.h>
#include <stdio.h>

void EspHwInit(void){
    /* Open-drain style: low or high impedance. Never drive 5 V high.
     * ESP GPIO0/reset require their board's external 3.3 V pull-ups. */
    DDRA&=~_BV(PA7); PORTA&=~_BV(PA7);
    DDRD&=~_BV(PD3); PORTD&=~_BV(PD3);
}
static void reset_wait(u8 frames){
    while(frames--){if(EspAtForegroundIdle)EspAtForegroundIdle();WaitVsync(1);}
}
static void reset(u8 flash){
    SerialDumpEvent(DUMP_RESET,&flash,1);
    ESP_MODE(ESP_MODE_UNKNOWN);
    EspHwInit();
    DDRD|=_BV(PD3); /* Assert reset before changing GPIO0 (also game-mode input). */
    if(flash) DDRA|=_BV(PA7);
    reset_wait(2);
    DDRD&=~_BV(PD3);
    /* Keep GPIO0 asserted through the entire startup interval, not just
     * the first 33 ms after reset. Allow 3 s for first-boot init/RF cal
     * after a firmware update without depending on flash contents. */
    reset_wait(180);
    DDRA&=~_BV(PA7);
}
void EspHwResetNormal(void){ reset(0); }
static u8 reply(u8 flash){
    if(flash){ EspUartReopen(115200UL); return EspRomSync(115200UL); }
    /* Preserved SAVETRANSLINK settings can boot directly into passthrough.
     * Escape at each candidate baud before sending any AT command. */
    return EspProbeAtBaudEscaped(&g_cfg.at_baud,0);
}
static u8 __attribute__((noinline)) boot(u8 flash){
    UI_LOG_CLEAR("PA7 / PD3 boot");
    for(;;){
        EspUartResetRxCount();
        reset(flash);
        if(reply(flash)){
            UiLogAdd_P(flash?PSTR(ESP_TARGET_NAME " ROM verified"):PSTR("ESP detected"));
            WaitVsync(60); return 1;
        }
        if(flash && EspRomLastError()==0xFC){
            UI_LOG_ADD("Chip not verified; flash blocked");
            UI_LOG_ADD("Expected " ESP_TARGET_NAME " ROM");
            return 0;
        }
        char diagnostic[32];
        sprintf_P(diagnostic,PSTR("No sync; UART RX: %lu"),(unsigned long)EspUartRxCount());
        UiLogAdd(diagnostic);
        UI_LOG_ADD("RX is not an AT/ROM reply");
#ifndef UNTOOL_ESP32C3
        UI_LOG_ADD("ESP-01S: EN/GPIO2 pull-ups");
#endif
        if(flash) UI_LOG_ADD("Needs " ESP_BOOT_PIN " low during reset");
        UI_LOG_ADD("(A)[1] reset + retry  (B)[2] back");
        /* Each retry repeats the whole reset: a resync alone cannot recover
         * an ESP that already booted its application. */
        if(InputChooseAB()&BTN_B){UiLogDismiss();return 0;}
        UiLogClear_P(flash?PSTR("Retry: reset into ROM loader"):PSTR("Retry: reset ESP"));
    }
}
u8 EspBootNormal(void){ return boot(0); }
u8 EspBootFlash(void){ return boot(1); }
/* No screen output or prompts: safe inside UiProgress mode. */
u8 EspBootFlashQuiet(void){ EspUartResetRxCount(); reset(1); return reply(1); }
