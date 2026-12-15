#include "serial_dump.h"
#include "esp_tools.h"
#include "esp_cfg.h"
#include "diagnostics.h"
#include "ui_log.h"
#include "spiram.h"
#include <avr/io.h>
#include <string.h>
#define MARKER_BANK 1
#define MARKER_ADDR 0xC000u
static void ram_bus(void){
#ifdef __AVR__
    PORTD|=_BV(PD6); DDRD|=_BV(PD6);
    PORTA|=_BV(PA4); DDRA|=_BV(PA4);
    DDRB|=_BV(PB7)|_BV(PB5);
    SPCR=_BV(SPE)|_BV(MSTR); SPSR=_BV(SPI2X);
#endif
}
static u8 checksum(u8 action){
    const u8* p=(const u8*)&g_cfg;
    for(u8 n=0;n<sizeof(g_cfg);n++) action=(action<<1|action>>7)^p[n];
    return action;
}
void EspToolSave(u8 action){
    SerialDumpSave(action);
    u8 h[8]={'E','S','P','T',2|((g_cfg_dirty&3)<<4),action,checksum(action),0};
    h[7]=~h[6]; ram_bus();
    SpiRamWriteFrom(MARKER_BANK,MARKER_ADDR+8,&g_cfg,sizeof(g_cfg));
    SpiRamWriteFrom(MARKER_BANK,MARKER_ADDR,h,sizeof(h));
}
static u8 resume_action(void){
    u8 h[8]; ram_bus();
    SpiRamReadInto(MARKER_BANK,MARKER_ADDR,h,sizeof(h));
    SpiRamWriteU8(MARKER_BANK,MARKER_ADDR,0); /* consume before any startup work */
    if(memcmp_P(h,PSTR("ESPT"),4) || (h[4]&15)!=2 || (h[5]!=ESP_TOOL_CONSOLE && h[5]!=ESP_TOOL_UPDATE && h[5]!=ESP_TOOL_RETURN && h[5]!=ESP_TOOL_HOME && h[5]!=ESP_TOOL_PING && h[5]!=ESP_TOOL_APPLY && h[5]!=ESP_TOOL_ACCOUNT && h[5]!=ESP_TOOL_REGISTER && h[5]!=ESP_TOOL_INVITE && h[5]!=ESP_TOOL_WIFI && h[5]!=ESP_TOOL_DIAG && h[5]!=ESP_TOOL_HELP && h[5]!=ESP_TOOL_INSTALL && h[5]!=ESP_TOOL_REPAIR && h[5]!=ESP_TOOL_DISPLAY && h[5]!=ESP_TOOL_SUMMARY
#if UNTOOL_LAN_TERMINAL
        && h[5]!=ESP_TOOL_LAN
#endif
        && h[5]!=ESP_TOOL_RAM_TEST && h[5]!=ESP_TOOL_APP_UPDATE && h[5]!=ESP_TOOL_DUMP) || (u8)(h[6]^h[7])!=255) return 0;
    SpiRamReadInto(MARKER_BANK,MARKER_ADDR+8,&g_cfg,sizeof(g_cfg));
    if(checksum(h[5])!=h[6]) return 0;
    g_cfg_dirty=(h[4]>>4)&3;
    return h[5];
}
u8 EspToolResume(void){u8 action=resume_action();SerialDumpResume(action!=0);return action;}
void __attribute__((noinline)) EspToolLaunch(u8 action){
    if(!EspToolLoaderAvailable()){
        UI_LOG_CLEAR("Bootloader 5 required");
        UI_LOG_ADD("Installed loader cannot open bundled tools");
        UiLogWait(); return;
    }
    UI_LOG_CLEAR("Loading tool...");
    if(!EspSdBootAt((action==ESP_TOOL_RETURN||action==ESP_TOOL_HOME)?0:(action==ESP_TOOL_INSTALL||action==ESP_TOOL_APP_UPDATE)?ESP_INSTALL_OFFSET:action==ESP_TOOL_DUMP?ESP_DUMP_OFFSET:action==ESP_TOOL_CONSOLE?ESP_TERMINAL_OFFSET:(action==ESP_TOOL_WIFI||action==ESP_TOOL_PING||action==ESP_TOOL_APPLY)?ESP_WIFI_OFFSET:(action==ESP_TOOL_ACCOUNT||action==ESP_TOOL_REGISTER||action==ESP_TOOL_INVITE)?ESP_ENROLL_OFFSET:(action==ESP_TOOL_DIAG||action==ESP_TOOL_HELP||action==ESP_TOOL_REPAIR||action==ESP_TOOL_DISPLAY||action==ESP_TOOL_SUMMARY||action==ESP_TOOL_RAM_TEST
#if UNTOOL_LAN_TERMINAL
        ||action==ESP_TOOL_LAN
#endif
        )?ESP_DIAG_OFFSET:ESP_TOOL_OFFSET,action)){
        UI_LOG_ADD("Check UN_TOOL.UZE on SD");
        UiLogWait();
    }
}
