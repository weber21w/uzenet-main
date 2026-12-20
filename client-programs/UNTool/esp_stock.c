/* Tools > Restore Espressif FW: installs Espressif's last ESP8266 NonOS AT
 * release, bundled in UN_TOOL.UZE (esp_extras.h). Vendor layout:
 *   1 MiB: 512+512 map (2): boot 0x0, user1.1024.new.2 0x1000, init 0xFC000
 *   2/4 MiB: 1024+1024 map (5): boot 0x0, user1.2048.new.5 0x1000, init 0x1FC000
 * The two user1 images differ in a few bytes; the 1 MiB one is the bundled
 * 1024+1024 image plus the bundled patch list. The vendor's blank.bin sectors
 * need no write: the whole chip is erased first, which also removes the UzeNet
 * certificate, private key and WiFi settings. Map 5 is used even on 4 MiB
 * chips; this release has no 4 MiB map. Boot header: DIO, 40 MHz. */
#include "esp_extras.h"
#include "esp_rom.h"
#include "esp_stub.h"
#include "esp_hw.h"
#include "esp_at_cmd.h"
#include "platform_sd.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include <stdio.h>
#include <string.h>

static u32 flash_bytes,total,written;
static u8 one_m;
static u16 patch_count;
static char version[16];

static void stage(PGM_P text){
    char line[28];UiCopy_P(line,sizeof(line),text);UiProgressUpdate(line);
    UiProgressStats((u16)(written>>10),(u16)(total>>10));
}
static void crc_progress(u32 done,u32 len){(void)done;(void)len;stage(PSTR("Check bundled firmware"));}

/* blob: offset,bytes,crc in the extras sector copy. patches: 4 bytes each. */
static u8 __attribute__((noinline)) write_blob(const u8* blob,u32 address,u8* block,const u8* patches,u8 boot){
    u32 offset=ExU32(blob),bytes=ExU32(blob+4);
    if(!EspSdOpen(ESP_FW_UZE_PATH))return 0;
    for(u32 pos=0;pos<bytes;pos+=4096){
        u16 n=bytes-pos>4096?4096:(u16)(bytes-pos);
        if(!EspFlashBegin(address+pos,n))return 0;
        for(u16 b=0;b<n;b+=1024){
            u16 valid=n-b>1024?1024:n-b;
            u32 at=pos+b;
            if(!EspSdSeek(offset+at) || EspSdRead(block,valid)!=valid)return 0;
            memset(block+valid,0xff,1024-valid);
            if(boot && !at){block[2]=2;block[3]=one_m?0x20:0x50;}
            for(u16 i=0;patches && i<patch_count;i++){
                u32 p=ExU32(patches+4*i),where=p&0xffffffUL;
                if(where>=at && where<at+valid)block[where-at]=(u8)(p>>24);
            }
            if(!EspFlashBlock(block,1024,b/1024))return 0;
            written+=valid;
        }
        stage(PSTR("Write stock firmware"));
    }
    return 1;
}

/* 0 ok; else the failed step. ws: 1376 bytes of progress workspace. */
static u8 __attribute__((noinline)) install(u8* ws){
    u8 boot[12],user1[12],init[12];
    u32 id;
    written=total=0;
    stage(PSTR("Read ESP flash size"));
    if(!EspRomFlashId(&id) || !(flash_bytes=EspFlashBytesFromId(id)))return 1;
    one_m=flash_bytes==0x100000UL;
    /* Optional: without the stub the ROM loader writes at 115200. */
    stage(PSTR("Load flash reader"));
    (void)EspStubFastWrite(ws);
    if(!EspExtrasLoad(ws))return 2;
    memcpy(boot,ws+EX_BOOT,12);memcpy(user1,ws+EX_USER1,12);memcpy(init,ws+EX_INIT,12);
    memcpy(version,ws+EX_STOCK_NAME,15);version[15]=0;
    patch_count=ws[EX_PATCH_COUNT]|((u16)ws[EX_PATCH_COUNT+1]<<8);
    if(patch_count>EX_PATCH_MAX)return 2;
    /* Patches live after the 1 KiB block buffer for the whole install. */
    memcpy(ws+1024,ws+EX_PATCHES,patch_count*4u);
    total=ExU32(boot+4)+ExU32(user1+4)+ExU32(init+4);
    /* Progress for the large user1 image only. */
    u8 ok=EspExtrasCheckCrc(ExU32(boot),ExU32(boot+4),ExU32(boot+8),ws);
    EspExtrasProgress=crc_progress;
    ok=ok && EspExtrasCheckCrc(ExU32(user1),ExU32(user1+4),ExU32(user1+8),ws);
    EspExtrasProgress=0;
    if(!ok || !EspExtrasCheckCrc(ExU32(init),ExU32(init+4),ExU32(init+8),ws))return 2;
    stage(PSTR("Erase whole ESP flash"));
    /* Up to about 40 s for 4 MiB; allow 240 s. */
    if(!EspFlashBeginWait(0,flash_bytes,14400))return 3;
    if(!write_blob(boot,0,ws,0,1) ||
       !write_blob(user1,0x1000,ws,one_m?ws+1024:0,0) ||
       !write_blob(init,one_m?0xFC000UL:0x1FC000UL,ws,0,0) || !EspFlashSync())return 4;
    return 0;
}

void __attribute__((noinline)) InstallerStockRun(void){
    UiClear();
    UI_PRINT(2,1,"Restore Espressif FW");
    UI_PRINT(2,3,"Installs Espressif's last ESP8266 NonOS AT firmware (1.7.5)");
    UI_PRINT(2,4,"Stock AT commands at 115200 baud, as on a new module");
    UI_PRINT(2,6,"ERASES THE WHOLE ESP: UzeNet firmware, WiFi and certificate");
    UI_PRINT(2,7,"UzeNet needs Install Uzenet FW and Guided Setup afterwards");
    UI_PRINT(2,9,"Tip: Tools > Save ESP flash to SD first keeps a copy");
    UI_PRINT(2,10,"Takes about 1-2 minutes; no network needed");
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Erase and install  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    if(!EspBootFlash()){UiLogWait();return;}
    UiProgressBegin();
    u8 failed=install(UiProgressWorkspace());
    UiProgressEnd();
    UI_LOG_CLEAR("Restore Espressif FW");
    if(failed){
        static const char steps[] PROGMEM="ESP ROM loader / flash size (1-4 MiB)\0"
            "Bundled firmware missing or damaged\0Erase ESP flash\0Write ESP flash";
        PGM_P p=steps;for(u8 i=1;i<failed;i++)while(pgm_read_byte(p++)){}
        UI_LOG_ADD("FAILED at:");UiLogAdd_P(p);
        if(failed>=3)UI_LOG_ADD("ESP may not boot: run this again or Install Uzenet FW");
        EspHwResetNormal();UiLogWait();return;
    }
    char line[48];
    snprintf_P(line,sizeof(line),PSTR("Written: NonOS AT %s"),version);
    UiLogAdd(line);
    if(one_m)UI_LOG_ADD("Layout: 512+512 (1 MiB)");else UI_LOG_ADD("Layout: 1024+1024");
    if(EspBootNormal() && EspAtReadVersion()){
        UI_LOG_ADD("Running:");UiLogAdd(esp_at_version);
        UI_LOG_ADD("SUCCESS: stock Espressif AT firmware");
    }else UI_LOG_ADD("Written, but no AT reply after reboot");
    UI_LOG_ADD("UzeNet: Tools > Install Uzenet FW");
    UiLogWait();
}
