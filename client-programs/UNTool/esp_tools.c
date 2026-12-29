#include "serial_dump.h"
#include "lan_debug.h"
#include "esp_tools.h"
#include "esp_cfg.h"
#include "platform_sd.h"
#include "diagnostics.h"
#include "ui_log.h"
#include "spiram.h"
#include "stack_guard.h"
#include "input_keyboard.h"
#include "../UzenetRadio/uzenet_boot_handoff.h"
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
    StackGuardSave();
    u8 h[8]={'E','S','P','T',(u8)(2|((g_cfg_dirty&3)<<4)|((LanDebugActive()&1)<<6)),action,checksum(action),0};
    h[7]=~h[6]; ram_bus();
    SpiRamWriteFrom(MARKER_BANK,MARKER_ADDR+8,&g_cfg,sizeof(g_cfg));
    SpiRamWriteFrom(MARKER_BANK,MARKER_ADDR,h,sizeof(h));
}
static u8 resume_action(void){
    u8 h[8]; ram_bus();
    SpiRamReadInto(MARKER_BANK,MARKER_ADDR,h,sizeof(h));
    SpiRamWriteU8(MARKER_BANK,MARKER_ADDR,0); /* consume before any startup work */
    u8 a=h[5];
    /* Bundled tools: the low single-purpose codes, then 128..145 in DIAG,
     * INSTALL, SDLOG and SSLIMP (DUMP only when SERIAL_DUMP=1). */
    u8 known=a==ESP_TOOL_CONSOLE||a==ESP_TOOL_UPDATE||a==ESP_TOOL_RETURN||a==ESP_TOOL_ACCOUNT||a==ESP_TOOL_REGISTER||
        a==ESP_TOOL_INVITE||(a>=ESP_TOOL_WIFI&&a<=ESP_TOOL_WIFI_IMPORT)||
        (a>=ESP_TOOL_DIAG&&a<=ESP_TOOL_VALIDATE&&a!=130&&(UNTOOL_SERIAL_DUMP||a!=ESP_TOOL_DUMP));
    if(memcmp_P(h,PSTR("ESPT"),4) || (h[4]&15)!=2 || !known || (u8)(h[6]^h[7])!=255) return 0;
    SpiRamReadInto(MARKER_BANK,MARKER_ADDR+8,&g_cfg,sizeof(g_cfg));
    if(checksum(h[5])!=h[6]) return 0;
    g_cfg_dirty=(h[4]>>4)&3;
    LanDebugSetState((h[4]>>6)&1);
    return h[5];
}
static u8 radio_record(u8 r[UZ_BOOT_HANDOFF_SIZE]){
    ram_bus();SpiRamReadInto(UZ_BOOT_HANDOFF_BANK,UZ_BOOT_HANDOFF_ADDR,r,UZ_BOOT_HANDOFF_SIZE);
    return uz_boot_handoff_valid(r);
}
u8 RadioReturnReason(void){
    u8 r[UZ_BOOT_HANDOFF_SIZE];
    return radio_record(r)?r[10]+1:0;
}
void __attribute__((noinline)) RadioReturnLaunch(void){
    u8 r[UZ_BOOT_HANDOFF_SIZE];char path[14],*p=path;
    if(!radio_record(r))return;
    /* Packed 8.3 name, e.g. "UN_RADIOUZE" -> "/UN_RADIO.UZE". */
    *p++='/';
    for(u8 i=0;i<UZ_BOOT_HANDOFF_TARGET_LEN;i++){
        u8 c=r[12+i];
        if(i==8)*p++='.';
        if(c!=' ')*p++=c;
    }
    *p=0;
    UI_LOG_CLEAR("Loading UzeNet Radio...");
    /* Consumed: a later UN_TOOL start must not offer this return again. */
    ram_bus();SpiRamWriteU8(UZ_BOOT_HANDOFF_BANK,UZ_BOOT_HANDOFF_ADDR,0);
    if(!EspSdBootFile(path,0,0)){
        ram_bus();SpiRamWriteU8(UZ_BOOT_HANDOFF_BANK,UZ_BOOT_HANDOFF_ADDR,'U');
        UiLogAdd(path);UiLogAdd_P(EspSdBootErrorText_P());UiLogWait();
    }
}
u8 EspToolResume(void){u8 action=resume_action();SerialDumpResume(action!=0);StackGuardStart();return action;}
void __attribute__((noinline)) EspToolLaunch(u8 action){
    if(!EspToolLoaderAvailable()){
        UI_LOG_CLEAR("Bootloader 5 required");
        UI_LOG_ADD("Installed loader cannot open bundled tools");
        UiLogWait(); return;
    }
    UI_LOG_CLEAR("Loading tool...");
    if(!EspSdBootAt((action==ESP_TOOL_RETURN||action==ESP_TOOL_HOME)?0:(action==ESP_TOOL_INSTALL||action==ESP_TOOL_APP_UPDATE||action==ESP_TOOL_STOCK||action==ESP_TOOL_VALIDATE)?ESP_INSTALL_OFFSET:action==ESP_TOOL_SSL_IMPORT?ESP_SSL_IMPORT_OFFSET:(action==ESP_TOOL_DUMP||action==ESP_TOOL_DIAG_EXPORT||action==ESP_TOOL_FLASH_SAVE||action==ESP_TOOL_FLASH_RESTORE)?ESP_DUMP_OFFSET:action==ESP_TOOL_CONSOLE?ESP_TERMINAL_OFFSET:(action==ESP_TOOL_WIFI||action==ESP_TOOL_PING||action==ESP_TOOL_APPLY||action==ESP_TOOL_WIFI_IMPORT)?ESP_WIFI_OFFSET:(action==ESP_TOOL_ACCOUNT||action==ESP_TOOL_REGISTER||action==ESP_TOOL_INVITE)?ESP_ENROLL_OFFSET:(action==ESP_TOOL_DIAG||action==ESP_TOOL_HELP||action==ESP_TOOL_REPAIR||action==ESP_TOOL_DISPLAY||action==ESP_TOOL_SUMMARY||action==ESP_TOOL_RAM_TEST||action==ESP_TOOL_CONFIG||action==ESP_TOOL_ROM_INFO)?ESP_DIAG_OFFSET:ESP_TOOL_OFFSET,action)){
        UI_LOG_CLEAR("Tool load failed");
        UiLogAdd_P(EspSdBootErrorText_P());
        UI_LOG_ADD("Selected tool was not started");
        UiLogWait();
    }
}
