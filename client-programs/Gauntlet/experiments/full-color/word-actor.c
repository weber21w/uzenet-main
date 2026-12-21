/* Copy-ready ordinary actors on clean, unoccupied floor. The shared dirty
 * bitmap excludes earlier foreground footprints. Exact fallback conditions:
 * missing resident family, touched/non-floor background, or clipped actor.
 * No simulation limit changes. The general compositor handles those cases.
 */
#include <stdint.h>
#include "word-layout.h"
#include "word-compose.h"
#include "word-scratch.h"
extern uint8_t SpiRamReadU8(uint8_t,uint16_t);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void FullColorWordActorBlit(uint8_t,uint8_t,FullColorWordContext *);
#define ACTOR ((uint8_t *)0x540)
#define INFO ((uint8_t *)FC_WORD_ACTOR_INFO)
#if FC_WORD_ACTOR_C_REFERENCE

uint8_t FullColorWordActorFloor(uint8_t x,uint8_t y,uint8_t kind,uint8_t pose,FullColorWordContext *c){
    if(kind<18||kind>26||pose>=16)return 1;
    SpiRamReadInto(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET,INFO,6);
    return FullColorWordActorFloorKnown(x,y,kind,pose,c);
}

uint8_t FullColorWordActorFloorKnown(uint8_t x,uint8_t y,uint8_t kind,uint8_t pose,FullColorWordContext *c){
    uint8_t row,dx;
    uint16_t source;
    if(kind<18||kind>26||pose>=16)return 1;
    if(!(((uint16_t)INFO[4]|(uint16_t)INFO[5]<<8)&(1<<(kind-18))))return 1;
    dx=(x-(c->camera_x>>3))&63;
    if(dx>=31||y<(c->camera_y>>3)||y-(c->camera_y>>3)>=24||y>=59)return 2;
    if(c->last_valid&128){
        uint16_t mask=(c->last_valid&64)?*(uint16_t *)(void *)FC_WORD_ACTOR_BITS:
            FullColorWordPatchFootprint((uint16_t)x*8,(uint16_t)y*8);
        if((mask&27)!=27)return 2;
    }
    for(row=0;row<2;++row){
        if(FullColorWordOccupiedPair(x,y+row))return 2;
        source=(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)(y+row)*64+(x&63);
        if((x&63)==63){
            ACTOR[0]=SpiRamReadU8(3,source);
            ACTOR[1]=SpiRamReadU8(3,source-63);
        }else SpiRamReadInto(3,source,ACTOR,2);
        if(ACTOR[0]!=INFO[2]||ACTOR[1]!=INFO[2])return 2;
    }
    source=(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_ACTORS_OFFSET+(uint16_t)(kind-18)*1536+(uint16_t)pose*96;
    SpiRamReadInto(3,source,ACTOR,96);
    FullColorWordActorBlit(x,y,c);
    FullColorWordRememberFootprint((uint16_t)x*8,(uint16_t)y*8,27);
    return 0;
}
#endif
