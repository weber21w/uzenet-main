/* Tools > Save ESP flash to SD and Tools > Restore ESP flash from SD.
 * Save: ROM mode, bundled flasher stub at 223460 baud, 64 KiB blocks into a
 * new contiguous ESPBKnnn.BIN. Erased blocks (by stub MD5) are written as
 * 0xFF; others come by READ_FLASH in 128-byte packets (two in flight). Every
 * block's SD reread must match the stub's MD5 of the flash.
 * Restore: the newest ESPBKnnn.BIN of the ESP's exact flash size, stub at
 * 223460 baud, whole-flash erase, then per 64 KiB block the sectors holding
 * data are written and the stub's MD5 of the block must match the file's. */
#include "esp_backup.h"
#include "esp_stub.h"
#include "esp_extras.h"
#include "esp_rom.h"
#include "esp_hw.h"
#include "platform_sd.h"
#include "platform_uart.h"
#include "serial_dump.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "md5.h"
#include <stdio.h>
#include <string.h>

#define WORKSPACE_BYTES 1376u
/* MD5 state lives in the progress workspace, after the bitmap. */
#define MD5_STATE(ws) ((Md5*)((ws)+1152))
static u32 flash_bytes;
static u16 file_number;
static char name[13];

void EspBackupName(char* out,u16 number){snprintf_P(out,13,PSTR("ESPBK%03u.BIN"),number);}

static void stage(PGM_P text,u32 done){
    char line[28];UiCopy_P(line,sizeof(line),text);UiProgressUpdate(line);
    UiProgressStats((u16)(done>>10),(u16)(flash_bytes>>10));
}
/* ROM mode plus measured flash size; 0 when unsupported. */
static u8 rom_and_size(void){
    u32 id;
    flash_bytes=0;
    if(!EspRomFlashId(&id))return 0;
    flash_bytes=EspFlashBytesFromId(id);
    return flash_bytes!=0;
}
static u8 start_stub(u8* ws){
    return EspExtrasLoad(ws+512) && EspStubStart(ws+512,ws);
}

/* Save works in 64 KiB blocks. The stub's MD5 of a block (about 0.25 s)
 * finds erased ones, which go to the card as 0xFF without crossing the UART
 * (about 5 s per block). Each block is then read back from the card and
 * checked against that MD5 (erased: every byte 0xFF). */
#define SAVE_BLOCK 0x10000UL
/* MD5 of 64 KiB of 0xFF: an erased block. */
static const u8 blank_md5[16] PROGMEM={0xec,0xb9,0x9e,0x6f,0xfe,0xa7,0xbe,0x1e,
    0x54,0x19,0x35,0x0f,0x72,0x5d,0xa8,0x6b};
static u8 sd_write(u8 streamed,u32 sector,const u8* data){
    return streamed?SerialDumpStreamSector(data):SerialDumpWriteSector(sector,data);
}
static u16 blank_blocks;

/* 0 ok; else the failed step for the result screen. */
static u8 __attribute__((noinline)) save(u8* ws){
    /* Digests also in the workspace: this chain runs under FatFs. */
    Md5* m=MD5_STATE(ws);u8* digest=ws+1248;u8* expected=ws+1264;
    blank_blocks=0;
    stage(PSTR("Read ESP flash size"),0);
    if(!rom_and_size())return 1;
    stage(PSTR("Load flash reader"),0);
    if(!start_stub(ws))return 2;
    if(!EspStubChangeBaud(ESP_STUB_FAST_BAUD))return 8;
    stage(PSTR("Create backup file"),0);
    u32 start=EspBackupCreate(ws,flash_bytes,&file_number);
    if(!start)return 3;
    EspBackupName(name,file_number);
    for(u32 base=0;base<flash_bytes;base+=SAVE_BLOCK){
        u32 first=start+(base>>9);
        if(!EspStubFlashMd5(base,SAVE_BLOCK,expected))return 4;
        u8 blank=!memcmp_P(expected,blank_md5,16);
        blank_blocks+=blank;
        /* One multi-block stream per block; single-block writes when the
         * card refuses it or SD Serial Dump is on (its recorder uses the
         * bus from the UART paths below). No other SPI use until it ends. */
        u8 streamed=SerialDumpStreamBegin(first,SAVE_BLOCK>>9);
        if(blank){
            stage(PSTR("Copy erased block"),base);
            memset(ws,0xff,512);
            for(u16 sector=0;sector<(u16)(SAVE_BLOCK>>9);sector++)
                if(!sd_write(streamed,first+sector,ws))return 5;
        }else{
            if(!EspStubReadStart(base,SAVE_BLOCK))return 4;
            for(u32 offset=0;offset<SAVE_BLOCK;offset+=ESP_STUB_PACKET){
                u16 pos=(u16)offset&511u;
                if(!EspStubReadPacket(ws+pos,ESP_STUB_PACKET))return 4;
                /* At most one more packet is in flight: write SD before acknowledging. */
                if(pos==512-ESP_STUB_PACKET && !sd_write(streamed,first+(offset>>9),ws))return 5;
                EspStubReadAck(offset+ESP_STUB_PACKET);
                if(!((offset+ESP_STUB_PACKET)&16383UL))stage(PSTR("Read ESP flash"),base+offset+ESP_STUB_PACKET);
            }
            /* The stub's MD5 of what it sent: the reread below checks it. */
            if(!EspStubReadPacket(digest,16))return 4;
        }
        if(!SerialDumpStreamEnd())return 5;
        stage(PSTR("Verify SD copy"),base);
        md5_init(m);
        for(u16 sector=0;sector<(u16)(SAVE_BLOCK>>9);sector++){
            if(!SerialDumpReadSector(first+sector,ws,512))return 7;
            if(!blank)md5_add(m,ws,512);
            else for(u16 i=0;i<512;i++)if(ws[i]!=0xff)return 6;
        }
        if(!blank){md5_end(m,digest);if(memcmp(digest,expected,16))return 6;}
    }
    return 0;
}

static void result(PGM_P title,u8 failed,PGM_P steps,u8 count){
    char text[48];
    UiProgressEnd();UiLogClear_P(title);
    if(file_number){snprintf_P(text,sizeof(text),PSTR("File: %s"),name);UiLogAdd(text);}
    if(!failed)return;
    PGM_P p=steps;for(u8 i=1;i<failed && i<count;i++)while(pgm_read_byte(p++)){}
    snprintf_P(text,sizeof(text),PSTR("FAILED at step %u:"),failed);UiLogAdd(text);UiLogAdd_P(p);
}

void __attribute__((noinline)) EspFlashSaveRun(void){
    UiClear();UI_PRINT(2,1,"Save ESP flash to SD");
    UI_PRINT(2,3,"Copies the whole ESP flash (1-4 MiB) to a new ESPBKnnn.BIN");
    UI_PRINT(2,5,"WARNING: the copy contains your WiFi password and UzeNet key");
    UI_PRINT(2,6,"Keep it private; do not share it");
    UI_PRINT(2,8,"Tools > Restore ESP flash from SD writes it back");
    UI_PRINT(2,9,"1-7 minutes (erased flash is quick); the ESP restarts after");
    UI_PRINT(2,11,"Needs a FAT16/32 card with room for one more copy");
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Save  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    /* SD Serial Dump cannot keep up with 223460-baud flash traffic (Save
     * then fails reading the ESP), and its recorder shares the SPI bus
     * with the SD writes. Stop it (a no-op when off). */
    SerialDumpStop();
    file_number=0;
    if(!EspBootFlash()){UiLogWait();return;}
    UiProgressBegin();
    u8 failed=save(UiProgressWorkspace());
    (void)SerialDumpStreamEnd(); /* Closes the stream on a failed save. */
    EspHwResetNormal();
    result(PSTR("Save ESP flash to SD"),failed,PSTR(
        "ESP ROM loader / flash size\0Load flash reader from UN_TOOL.UZE\0"
        "Create file (card full or read-only?)\0Read ESP flash\0SD write\0"
        "Checksum: SD copy differs from ESP flash\0SD reread\0"
        "Switch UART to 223460 baud"),8);
    if(!failed){
        char text[48];
        snprintf_P(text,sizeof(text),PSTR("Saved %lu KiB; checksums verified"),(unsigned long)(flash_bytes>>10));
        UiLogAdd(text);
        snprintf_P(text,sizeof(text),PSTR("Erased (skipped): %u of %u 64 KiB blocks"),blank_blocks,(unsigned)(flash_bytes>>16));
        UiLogAdd(text);UI_LOG_ADD("Contains WiFi password and key: keep private");
        UiLogAdd_P(SerialDumpStreamUsed()?PSTR("SD writes: multi-block (CMD25)"):PSTR("SD writes: single-block (Serial Dump on, or card refused CMD25)"));
    }else if(failed>=4 && failed<=7)UI_LOG_ADD("Incomplete file kept; delete it on a PC");
    UiLogWait();
}

/* Newest ESPBKnnn.BIN: numbers are created in order, so stop at a gap. */
static u8 find_backup(void){
    file_number=0;
    for(u16 n=1;n<=ESP_BACKUP_MAX;n++){
        EspBackupName(name,n);
        if(!EspSdOpen(name))break;
        file_number=n;
    }
    if(file_number)EspBackupName(name,file_number);
    return file_number!=0;
}

/* Restore in the same 64 KiB blocks, after one whole-flash erase. A block's
 * sectors are read from the card once to find the 4 KiB sectors holding data
 * and to take the MD5 (only blocks with data need one: an erased block's is
 * blank_md5). Those sectors are written, then the stub's MD5 of the block
 * must match. ws: 0-1023 FLASH_DATA buffer, 512-1023 0xFF while scanning. */
static u8 __attribute__((noinline)) restore(u8* ws){
    Md5* m=MD5_STATE(ws);u8* digest=ws+1248;u8* expected=ws+1264;
    stage(PSTR("Check backup file"),0);
    if(!EspSdOpen(name) || !EspSdHasExactSize(flash_bytes))return 1;
    stage(PSTR("Load flash reader"),0);
    if(!EspStubFastWrite(ws))return 4;
    stage(PSTR("Erase whole ESP flash"),0);
    /* Up to about 40 s for 4 MiB; allow 240 s. */
    if(!EspFlashBeginWait(0,flash_bytes,14400))return 2;
    for(u32 base=0;base<flash_bytes;base+=SAVE_BLOCK){
        u16 used=0,erased=0;
        memset(ws+512,0xff,512);md5_init(m);
        if(!EspSdOpen(name) || !EspSdSeek(base))return 1;
        stage(PSTR("Check backup block"),base);
        for(u16 sector=0;sector<(u16)(SAVE_BLOCK>>9);sector++){
            if(EspSdRead(ws,512)!=512)return 1;
            if(!memcmp(ws,ws+512,512)){erased++;continue;}
            /* Erased sectors before this one were left out of the MD5. */
            for(;erased;erased--)md5_add(m,ws+512,512);
            md5_add(m,ws,512);used|=1u<<(sector>>3);
        }
        if(used){
            for(;erased;erased--)md5_add(m,ws+512,512);
            md5_end(m,expected);
            for(u8 s=0;s<16;s++){
                if(!(used&(1u<<s)))continue;
                u32 address=base+((u32)s<<12);
                if(!EspFlashBegin(address,4096))return 3;
                for(u8 b=0;b<4;b++){
                    u8 ok=0;
                    for(u8 retry=0;retry<3 && !ok;retry++)ok=EspFlashBlockFromSd(address+b*1024UL,1024,b,ws);
                    if(!ok)return 3;
                }
                stage(PSTR("Write ESP flash"),address+4096);
            }
            if(!EspFlashSync())return 3;
        }else memcpy_P(expected,blank_md5,16);
        if(!EspStubFlashMd5(base,SAVE_BLOCK,digest) || memcmp(digest,expected,16))return 5;
    }
    return 0;
}

void __attribute__((noinline)) EspFlashRestoreRun(void){
    char text[64];
    UiClear();UI_PRINT(2,1,"Restore ESP flash from SD");
    if(!find_backup()){
        UI_PRINT(2,3,"No ESPBK001.BIN on the SD card");
        UI_PRINT(2,4,"Make one first with Tools > Save ESP flash to SD");
        UiLogWait();return;
    }
    snprintf_P(text,sizeof(text),PSTR("Newest backup: %s"),name);UiPrint(2,3,text);
    UI_PRINT(2,5,"Replaces EVERYTHING on the ESP with this copy:");
    UI_PRINT(2,6,"firmware, WiFi settings and certificate");
    UI_PRINT(2,8,"Use a copy made from this ESP; about 6 minutes for 4 MiB");
    UI_PRINT(2,9,"To restore an older copy, delete or rename the newer ones");
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Restore  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    /* SD Serial Dump cannot keep up with 223460-baud flash traffic (Save
     * then fails reading the ESP), and its recorder shares the SPI bus
     * with the SD writes. Stop it (a no-op when off). */
    SerialDumpStop();
    if(!EspBootFlash()){UiLogWait();return;}
    UiProgressBegin();
    u8 failed=7;
    if(rom_and_size())failed=restore(UiProgressWorkspace());
    else failed=6;
    EspHwResetNormal();
    result(PSTR("Restore ESP flash from SD"),failed,PSTR(
        "Backup file missing, damaged or wrong size\0Erase ESP flash\0Write ESP flash\0"
        "Load flash reader from UN_TOOL.UZE\0ESP flash differs from backup\0"
        "ESP ROM loader / flash size"),6);
    if(!failed){
        snprintf_P(text,sizeof(text),PSTR("Restored %lu KiB; ESP checksum verified"),(unsigned long)(flash_bytes>>10));
        UiLogAdd(text);UI_LOG_ADD("ESP restarted with the restored firmware");
    }else if(failed>=2 && failed<=5)UI_LOG_ADD("ESP may not boot: run Restore again");
    UiLogWait();
}
