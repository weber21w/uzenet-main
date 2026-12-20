/* The primary image owns SD loading and menus. All six gameplay images fit
   beside a network client without linking another filesystem/loader copy. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <spiram.h>
#include "campaign.h"
#include "archive.h"
#include "storage.h"
#include "load_context.h"
#include "config.h"
#include "manager_assets.h"
extern uint8_t ram_tiles[],vram[],direct_pair_lut[];
extern const uint8_t direct_pair_colors[] PROGMEM;
extern void MmDirectPairsInit(void),MmDirectBootMessage(uint8_t);
extern uint8_t MmDirectPlayerMenu(void);
extern uint32_t MmArchiveCrc32Update(uint32_t,const uint8_t *,uint8_t);
volatile uint8_t direct_hud_enabled,direct_hud_digits[4],direct_fine_y,direct_bank_rows;
volatile uint16_t direct_frame;
volatile uint8_t direct_load_status,direct_load_stage;
static uint8_t enemy_assets(uint8_t course){
    if(!course)return 0;
    uint32_t file=MM_ENEMY_ASSETS_FILE_BASE+(uint32_t)course*12288UL;
    if(!MmArchiveRead(file,ram_tiles,12))return MM_ARCHIVE_IO;
    uint16_t size=pgm_read_word(manager_sizes+course);uint32_t expected=pgm_read_dword(manager_crcs+course);
    if(memcmp(ram_tiles,"MMEG",4)||ram_tiles[4]!=1||ram_tiles[5]!=course||
       (ram_tiles[6]|(uint16_t)ram_tiles[7]<<8)!=size)return MM_ARCHIVE_SOURCE;
    uint32_t header;memcpy(&header,ram_tiles+8,4);if(header!=expected)return MM_ARCHIVE_SOURCE;
    uint32_t crc=0xffffffffUL;
    for(uint16_t at=0;at<size;){
        uint8_t take=size-at<64?size-at:64;
        if(!MmArchiveRead(file+512+at,ram_tiles,take))return MM_ARCHIVE_IO;
        crc=MmArchiveCrc32Update(crc,ram_tiles,take);SpiRamWriteFrom(0,8192+at,ram_tiles,take);at+=take;
    }
    if((crc^0xffffffffUL)!=expected)return MM_ARCHIVE_SOURCE;
    crc=0xffffffffUL;
    for(uint16_t at=0;at<size;){
        uint8_t take=size-at<64?size-at:64;SpiRamReadInto(0,8192+at,ram_tiles,take);
        crc=MmArchiveCrc32Update(crc,ram_tiles,take);at+=take;
    }
    return (crc^0xffffffffUL)==expected?0:MM_ARCHIVE_SOURCE;
}
int main(void){
    memcpy_P(direct_pair_lut,direct_pair_colors,DIRECT_PAIR_BYTES);MmDirectPairsInit();
    WaitVsync(1);MmCampaignRead();
    __asm__ volatile(".global mm_manager_begin\nmm_manager_begin:":::"memory");
    if(!direct_online && !direct_campaign_target && !direct_campaign_carry && !(ReadJoypad(0)&BTN_SELECT)){
        if(!MmCampaignPlayers(MmDirectPlayerMenu()))direct_load_status=MM_ARCHIVE_RAM;
    }
    WaitVsync(1);MmCampaignChoose(ReadJoypad(0));
    for(;;){
        MmDirectBootMessage(0);SetRenderingParameters(52,160);direct_load_stage=1;
        direct_load_status=MmStorageOpen(ram_tiles);
        if(!direct_load_status){direct_load_stage=2;direct_load_status=MmStorageLoad(direct_campaign_target,ram_tiles);}
        if(!direct_load_status)direct_load_status=enemy_assets(direct_campaign_target);
        MmAssetRange *ranges=(MmAssetRange *)(void *)(ram_tiles+768);
        for(uint8_t i=0;i<5 && !direct_load_status;++i){
            uint8_t kind=i==0?5:i==1?13:i==2?16:i==3?17:14;
            direct_load_status=MmArchiveFind(&mm_archive,direct_campaign_target,kind,ranges+i,ram_tiles);
        }
        if(!direct_load_status)direct_load_status=MmStorageSaveContext(direct_campaign_target,ranges,ram_tiles);
        if(!direct_load_status){
            direct_load_stage=3;
            __asm__ volatile(".global mm_manager_ready\nmm_manager_ready:":::"memory");
            direct_load_status=MmStorageSwitchCourse(direct_campaign_target,ram_tiles);
        }
        MmStorageRelease();MmDirectBootMessage(direct_load_status);
        uint16_t previous=ReadJoypad(0);
        for(;;){WaitVsync(1);uint16_t pad=ReadJoypad(0),pressed=pad&~previous;previous=pad;if(pressed&BTN_START)break;}
    }
}
