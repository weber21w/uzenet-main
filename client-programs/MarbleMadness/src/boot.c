/* Exclusive cold loading: SD/FAT/parser state borrows unpublished RAM tiles.
 * Only the complete checked archive and bound terrain/world enable play. */
#include "sim.h"
#include "config.h"
#include "campaign.h"
#include <uzebox.h>
#include <string.h>
#include "storage.h"
#include "terrain.h"
#include "spi_terrain.h"
#include "campaign_rules.h"
#include "respawn.h"
#include "world.h"
#include "load_context.h"
#include <spiram.h>
#include "spi_layout.h"
#ifdef MM_SPRITES_SPI
extern uint32_t MmArchiveCrc32Update(uint32_t,const uint8_t *,uint8_t);
static uint8_t EnemyAssets(uint8_t *scratch){
    uint32_t file=MM_ENEMY_ASSETS_FILE_BASE+DIRECT_COURSE*12288UL;
    if(!MmArchiveRead(file,scratch,12))return MM_ARCHIVE_IO;
    const uint8_t header[12]={'M','M','E','G',1,DIRECT_COURSE,DIRECT_SPI_BYTES&255,DIRECT_SPI_BYTES>>8,
        DIRECT_SPI_CRC&255,(DIRECT_SPI_CRC>>8)&255,(DIRECT_SPI_CRC>>16)&255,DIRECT_SPI_CRC>>24};
    if(memcmp(header,scratch,12))return MM_ARCHIVE_SOURCE;
    uint32_t crc=0xffffffffUL;
    for(uint16_t at=0;at<DIRECT_SPI_BYTES;){
        uint8_t take=DIRECT_SPI_BYTES-at<64?DIRECT_SPI_BYTES-at:64;
        if(!MmArchiveRead(file+512+at,scratch,take))return MM_ARCHIVE_IO;
        crc=MmArchiveCrc32Update(crc,scratch,take);
        SpiRamWriteFrom(0,MM_ENEMY_ASSETS_SPI_BASE+at,scratch,take);at+=take;
    }
    if((crc^0xffffffffUL)!=DIRECT_SPI_CRC)return MM_ARCHIVE_SOURCE;
    crc=0xffffffffUL;
    for(uint16_t at=0;at<DIRECT_SPI_BYTES;){
        uint8_t take=DIRECT_SPI_BYTES-at<64?DIRECT_SPI_BYTES-at:64;
        SpiRamReadInto(0,MM_ENEMY_ASSETS_SPI_BASE+at,scratch,take);
        crc=MmArchiveCrc32Update(crc,scratch,take);at+=take;
    }
    return (crc^0xffffffffUL)==DIRECT_SPI_CRC?0:MM_ARCHIVE_SOURCE;
}
#endif
extern uint8_t vram[],ram_tiles[];
extern uint8_t MmDirectLiveInit(void);
extern volatile uint8_t direct_live_enabled;
volatile uint8_t direct_load_status,direct_load_stage,direct_arena;
volatile uint16_t direct_load_attempts;
uint8_t MmDirectBoot(uint8_t allow_arena){
#ifdef MM_SPRITES_SPI
    extern uint8_t direct_map_coarse;direct_map_coarse=255;
#endif
    MmAssetRange *ranges=(MmAssetRange *)(void *)(ram_tiles+768);
    direct_live_enabled=0;direct_load_stage=1;++direct_load_attempts;
    MmCampaignRead();
#ifdef MM_RUNTIME_APP
    direct_load_status=MmStorageReadContext(ranges,DIRECT_COURSE,ram_tiles);
#else
#if DIRECT_COURSE == 0
    if(allow_arena && !direct_campaign_target && !direct_campaign_carry && !(ReadJoypad(0)&BTN_SELECT)){
        extern uint8_t MmDirectPlayerMenu(void);
        if(!MmCampaignPlayers(MmDirectPlayerMenu())){direct_load_status=MM_ARCHIVE_RAM;return 0;}
    }
#endif
    if(allow_arena){WaitVsync(1);MmCampaignChoose(ReadJoypad(0));}
    direct_load_status=MmStorageOpen(ram_tiles);
    if(!direct_load_status && direct_campaign_target!=DIRECT_COURSE)direct_load_status=MmStorageSwitchCourse(direct_campaign_target,ram_tiles);
    if(!direct_load_status){direct_load_stage=2;direct_load_status=MmStorageLoad(DIRECT_COURSE,ram_tiles);}
#ifdef MM_SPRITES_SPI
    if(!direct_load_status)direct_load_status=EnemyAssets(ram_tiles);
#endif
    for(uint8_t n=0;n<5 && !direct_load_status;++n){
        uint8_t kind=n==0?5:n==1?13:n==2?16:n==3?17:14;
        direct_load_stage=3;direct_load_status=MmArchiveFind(&mm_archive,DIRECT_COURSE,kind,ranges+n,ram_tiles);
    }
    MmStorageRelease();
#endif
    if(direct_load_status)return 0;
    direct_load_stage=4;
    SetRenderingParameters(52,0);
    memcpy(vram+256,ranges,5*sizeof *ranges);
    if(!MmDirectLiveInit()){direct_load_status=MM_ARCHIVE_SOURCE;return 0;}
    /* Default is the native two-player course start. Select alone at the end
     * of loading retains the qualified dense arena for performance checks. */
    direct_arena=DIRECT_COURSE==4 && allow_arena && ReadJoypad(0)==BTN_SELECT;
    if(direct_arena){
        for(uint8_t seat=0;seat<2;++seat){
            int16_t u=656+seat*8,v=720;Marble *p=game.player+seat;
            p->u=u*16;p->v=v*16;p->depth=SurfaceDepth(u,v);p->vx=p->vy=p->falling=0;
        }
        MmCourseRules rules;
        if(!MmCourseRulesRead(DIRECT_COURSE,&rules)){direct_load_status=MM_ARCHIVE_SOURCE;return 0;}
        MmCameraInit(&game,rules.height);
    }
    if(mm_terrain_status){direct_load_status=MM_ARCHIVE_SOURCE;return 0;}
    direct_load_stage=5;direct_live_enabled=1;return 1;
}
