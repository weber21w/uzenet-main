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
extern uint8_t vram[],ram_tiles[];
extern uint8_t MmDirectLiveInit(void);
extern volatile uint8_t direct_live_enabled;
volatile uint8_t direct_load_status,direct_load_stage,direct_arena;
volatile uint16_t direct_load_attempts;
uint8_t MmDirectBoot(uint8_t allow_arena){
    MmAssetRange *ranges=(MmAssetRange *)(void *)(ram_tiles+768);
    direct_live_enabled=0;direct_load_stage=1;++direct_load_attempts;
    MmCampaignRead();
    if(allow_arena){WaitVsync(1);MmCampaignChoose(ReadJoypad(0));}
    direct_load_status=MmStorageOpen(ram_tiles);
    if(!direct_load_status && direct_campaign_target!=DIRECT_COURSE)direct_load_status=MmStorageSwitchCourse(direct_campaign_target,ram_tiles);
    if(!direct_load_status){direct_load_stage=2;direct_load_status=MmStorageLoad(DIRECT_COURSE,ram_tiles);}
    for(uint8_t n=0;n<5 && !direct_load_status;++n){
        uint8_t kind=n==0?5:n==1?13:n==2?16:n==3?17:14;
        direct_load_stage=3;direct_load_status=MmArchiveFind(&mm_archive,DIRECT_COURSE,kind,ranges+n,ram_tiles);
    }
    MmStorageRelease();
    if(direct_load_status)return 0;
    direct_load_stage=4;
    SetRenderingParameters(36,0);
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
