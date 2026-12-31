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
    /* Bundled tools: powers of two 1..32, WiFi 64..68, and 128..146 in DIAG,
     * INSTALL, SDLOG and SSLIMP (DUMP only when SERIAL_DUMP=1). */
    u8 known=(a && a<=ESP_TOOL_INVITE && !(a&(u8)(a-1u)))||
        (a>=ESP_TOOL_WIFI&&a<=ESP_TOOL_WIFI_IMPORT)||
        (a>=ESP_TOOL_DIAG&&a<=ESP_TOOL_TIMEZONE&&a!=130&&(UNTOOL_SERIAL_DUMP||a!=ESP_TOOL_DUMP));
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
static u32 tool_offset(u8 action){
    /* Slot N>0 maps to ESP_TOOL_OFFSET + (N-1)*65536; slot 0 maps to 0 (main). */
    enum {
        CHK_TERM = 1 / ((ESP_TOOL_OFFSET + (1UL << 16)) == ESP_TERMINAL_OFFSET),
        CHK_WIFI = 1 / ((ESP_TOOL_OFFSET + (2UL << 16)) == ESP_WIFI_OFFSET),
        CHK_DIAG = 1 / ((ESP_TOOL_OFFSET + (4UL << 16)) == ESP_DIAG_OFFSET),
        CHK_ENRL = 1 / ((ESP_TOOL_OFFSET + (5UL << 16)) == ESP_ENROLL_OFFSET),
        CHK_INST = 1 / ((ESP_TOOL_OFFSET + (6UL << 16)) == ESP_INSTALL_OFFSET),
        CHK_DUMP = 1 / ((ESP_TOOL_OFFSET + (7UL << 16)) == ESP_DUMP_OFFSET),
        CHK_SSLI = 1 / ((ESP_TOOL_OFFSET + (8UL << 16)) == ESP_SSL_IMPORT_OFFSET)
    };
    /* Packed nibbles for actions 128..146 (low nibble = even, high nibble = odd). */
    static const u8 hi_slot[10] PROGMEM = {
        0x55, 0x71, 0x55, 0x55, 0x87, 0x89, 0x55, 0x88, 0x77, 0x09
    };
    u8 slot = 1;
    if(action == ESP_TOOL_RETURN || action == ESP_TOOL_HOME) return 0;
    if(action >= ESP_TOOL_DIAG && action <= ESP_TOOL_TIMEZONE){
        u8 idx = (u8)(action - ESP_TOOL_DIAG);
        u8 b = pgm_read_byte(&hi_slot[idx >> 1]);
        slot = (idx & 1u) ? (u8)(b >> 4) : (u8)(b & 0x0Fu);
    }else if(action == ESP_TOOL_CONSOLE) slot = 2;
    else if(action >= ESP_TOOL_WIFI && action <= ESP_TOOL_WIFI_IMPORT) slot = 3;
    else if(action == ESP_TOOL_ACCOUNT || action == ESP_TOOL_REGISTER || action == ESP_TOOL_INVITE) slot = 6;
    return ESP_TOOL_OFFSET + ((u32)(slot - 1u) << 16);
}
void __attribute__((noinline)) EspToolLaunch(u8 action){
    if(!EspToolLoaderAvailable()){
        UI_LOG_CLEAR("Bootloader 5 required");
        UI_LOG_ADD("Installed loader cannot open bundled tools");
        UiLogWait(); return;
    }
    UI_LOG_CLEAR("Loading tool...");
    if(!EspSdBootAt(tool_offset(action),action)){
        UI_LOG_CLEAR("Tool load failed");
        UiLogAdd_P(EspSdBootErrorText_P());
        UI_LOG_ADD("Selected tool was not started");
        UiLogWait();
    }
}
