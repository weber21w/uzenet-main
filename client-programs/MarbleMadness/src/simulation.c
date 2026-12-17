/* Live simulation using the terrain/world loaded from the embedded UZE. */
#include "sim.h"
#include "config.h"
#include "campaign.h"
#include "spi_terrain.h"
#include "terrain.h"
#include "world_data.h"
#include "world.h"
#include "frame_work.h"
#include "overlay_work.h"
#include "byte_compare.h"
#include <uzebox.h>
#include <spiram.h>
#include <avr/pgmspace.h>
#if DIRECT_COURSE == 4
#include "presentation.h"
#endif
volatile uint8_t direct_live_enabled;
volatile uint16_t direct_live_pads[2];
uint8_t mm_overlay_dirty;

uint8_t MmWorldRead(uint32_t at,uint8_t *out,uint16_t n){
    if(at>131072UL || n>131072UL-at)return 0;
    SpiRamReadInto(at>>16,(uint16_t)at,out,n);return 1;
}
uint8_t MmWorldWrite(uint32_t at,const uint8_t *in,uint16_t n){
    if(at>131072UL || n>131072UL-at)return 0;
    SpiRamWriteFrom(at>>16,(uint16_t)at,(void *)in,n);return 1;
}
uint8_t MmWorldDataRead(uint32_t at,uint8_t *out,uint16_t n){return MmWorldRead(at,out,n);}
uint8_t MmTerrainRead(uint32_t at,uint8_t *out,uint16_t n){return MmWorldRead(at,out,n);}
uint8_t MmTerrainWrite(uint32_t at,const uint8_t *in,uint16_t n){return MmWorldWrite(at,in,n);}
uint8_t MmTerrainCachedRead(uint8_t bank,uint16_t at,uint8_t *out,uint8_t n){
    SpiRamReadInto(bank,at,out,n);return 1;
}
uint8_t MmBytesDiffer(const void *a,const void *b,uint8_t n){
    const uint8_t *x=a,*y=b;while(n--)if(*x++!=*y++)return 1;return 0;
}
uint8_t MmDirectLiveTick(void){
    uint16_t pads[2]={direct_live_pads[0],direct_live_pads[1]};
    SimCampaignStep(&game,pads);
    return SimComplete(&game);
}
/* Keep initialization callable in the linked native proof. Archive ranges
 * occupy retired VRAM while unpublished; no persistent duplicate workspace. */
uint8_t MmDirectLiveInit(void){
#if DIRECT_COURSE == 4
    MmParticlesReset();
#endif
    extern uint8_t vram[];
    MmAssetRange *ranges=(MmAssetRange *)(void *)(vram+256);
    if(MmTerrainReadyPrepare(ranges,DIRECT_COURSE,vram+320))return 0;
    if(!MmWorldDataBind(ranges+4,DIRECT_COURSE))return 0;
    return MmCampaignInit();
}
