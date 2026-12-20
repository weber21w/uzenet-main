#include "bootloader.h"
#include "esp_tools.h"
#include "platform_sd.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
static void installed(u8* header){
#ifdef __AVR__
    for(u8 n=0;n<6;n++)header[n]=pgm_read_byte((const u8*)(0xF002u+n));
#else
    memset(header,255,6);
#endif
}
u16 EspBootloaderDecode(const u8* h){
    return h[0]==0xB0&&h[1]==7&&h[2]==0x10&&h[3]==0xAD?((u16)h[4]<<8)|h[5]:0;
}
u16 EspBootloaderVersion(void){u8 h[6];installed(h);return EspBootloaderDecode(h);}
void EspBootloaderStatus(char* text,u8 size){
    u8 h[6];installed(h);u16 v=EspBootloaderDecode(h);
    if(v)snprintf_P(text,size,PSTR("Bootloader: BL API %x.%x.%02x [B00710AD]"),v>>12,(v>>8)&15,v&255);
    else snprintf_P(text,size,PSTR("Bootloader: unknown [%02x%02x%02x%02x]"),h[0],h[1],h[2],h[3]);
}
static u32 read32(const u8* p){u32 v;memcpy(&v,p,4);return v;}
u8 EspBootjackerValid(void){
    u8 b[64];
    if(!EspSdOpen("/UN_TOOL.UZE")||!EspSdSeek(61952UL+304)||EspSdRead(b,20)!=20||memcmp_P(b,PSTR("UZBOOT01"),8))return 0;
    u32 offset=read32(b+8),bytes=read32(b+12),expected=read32(b+16),crc=0xffffffffUL;
    if(offset!=512UL+3145728UL+196608UL||bytes<=512||bytes>61952UL||
       !EspSdSeek(61952UL+offset)||EspSdRead(b,16)!=16||memcmp_P(b,PSTR("UZEBOX"),6)||read32(b+8)!=bytes-512)return 0;
    if(!EspSdSeek(61952UL+offset))return 0;
    for(u32 pos=0;pos<bytes;){
        u8 count=bytes-pos>sizeof(b)?sizeof(b):(u8)(bytes-pos);
        if(EspSdRead(b,count)!=count)return 0;
        for(u8 n=0;n<count;n++){
            crc^=b[n];for(u8 bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)?0xEDB88320UL:0);
        }
        pos+=count;if(!(pos&511))WaitVsync(1);
    }
    return (crc^0xffffffffUL)==expected;
}
void __attribute__((noinline)) EspBootloaderUpgrade(void){
    char text[64];
    UI_LOG_CLEAR("Upgrade Bootloader");EspBootloaderStatus(text,sizeof(text));UiLogAdd(text);
    if(!EspToolLoaderAvailable()){
        UI_LOG_ADD("Embedded upgrader cannot start");
        UI_LOG_ADD("Install BL5 separately for this loader");UiLogWait();return;
    }
    UI_LOG_ADD("Open bundled BootJacker?");
    UI_LOG_ADD("Installs bootloader V5 or V6 (UzeNet)");
    UI_LOG_ADD("It checks hardware before writing");
    UI_LOG_ADD("Install needs START+A for 3 seconds");
    UI_LOG_ADD("Keep power on during installation");
    UI_LOG_ADD("(A) Open   (B) Cancel");
    if(InputChooseAB()&BTN_B)return;
    UI_LOG_CLEAR("Checking bundled BootJacker...");
    if(!EspBootjackerValid()){UI_LOG_ADD("BootJacker missing or corrupt");UiLogWait();return;}
    /* ESP_TOOL_RETURN in the tool marker tells BootJacker it was started
     * here: it offers B to load UN_TOOL, which resumes at Tools. */
    if(!EspSdBootAt(ESP_BOOTJACKER_OFFSET,ESP_TOOL_RETURN)){UI_LOG_ADD("Could not load BootJacker");UiLogWait();}
}
