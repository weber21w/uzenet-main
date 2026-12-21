/* The comparison already saved current canonical draw commands. Reuse them
 * instead of fetching each native record again. Plan intersecting groups
 * against one region read before atlas scratch replaces it. Earlier/later
 * overlapping actors still draw in native slot order. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "word-compose.h"
#include "word-layout.h"
#include "word-scratch.h"
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);
extern uint8_t FullColorWordPatchMasks(void);
#define COMMANDS ((uint8_t *)FC_WORD_ACTOR_COMMANDS)
#define MASKS ((uint8_t *)FC_WORD_ACTOR_RECORD)
#define REGION ((uint8_t *)FC_WORD_SOURCE)
static const uint16_t frames[9] PROGMEM={0,24,48,72,96,176,120,144,200};

uint8_t FullColorWordPatchMonsters(FullColorWordContext *c,uint16_t groups){
    uint8_t group,n,status=0,cached=255;
    if(!groups)return 0;
    if(groups&(groups-1)){
        uint16_t planned=0;
        SpiRamReadInto(3,(uint16_t)FC_WORD_PATCH_BASE,REGION,100);
        for(group=0;groups;++group,groups>>=1){
            if(!(groups&1))continue;
            SpiRamReadInto(3,(uint16_t)FC_WORD_SNAPSHOT_BASE+(uint16_t)group*32,COMMANDS,32);
            if(!FullColorWordPatchMasks())continue;
            if(cached==255){
                cached=group;
                memcpy((void *)FC_WORD_PATCH_COMMAND_CACHE,COMMANDS,32);
                memcpy((void *)FC_WORD_PATCH_MASK_CACHE,MASKS,8);
            }else SpiRamWriteFrom(3,(uint16_t)FC_WORD_PATCH_MASKS+(uint16_t)group*8,MASKS,8);
            planned|=(uint16_t)1<<group;
        }
        groups=planned;
        if(!groups)return 0;
    }
    SpiRamReadInto(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET,(void *)FC_WORD_ACTOR_INFO,6);
    c->last_valid|=64;
    for(group=0;groups;++group,groups>>=1){
        if(!(groups&1))continue;
        if(group==cached){
            memcpy(COMMANDS,(void *)FC_WORD_PATCH_COMMAND_CACHE,32);
            memcpy(MASKS,(void *)FC_WORD_PATCH_MASK_CACHE,8);
        }else{
            if(cached==255)SpiRamReadInto(3,(uint16_t)FC_WORD_PATCH_BASE,REGION,100);
            SpiRamReadInto(3,(uint16_t)FC_WORD_SNAPSHOT_BASE+(uint16_t)group*32,COMMANDS,32);
            if(cached==255){if(!FullColorWordPatchMasks())continue;}
            else SpiRamReadInto(3,(uint16_t)FC_WORD_PATCH_MASKS+(uint16_t)group*8,MASKS,8);
        }
        for(n=0;n<8;++n){
            if(!MASKS[n])continue;
            uint8_t x=COMMANDS[n*4],y=COMMANDS[n*4+1]&127,kind=COMMANDS[n*4+2],pose=COMMANDS[n*4+3];
            *(uint16_t *)(void *)FC_WORD_ACTOR_BITS=MASKS[n];
            status=FullColorWordActorFloorKnown(x,y,kind,pose,c);
            if(status)status=FullColorWordOverlay((uint16_t)x*8,(uint16_t)y*8,pgm_read_word(frames+kind-18)+pose,c);
            if(status)goto done;
        }
    }
done:
    c->last_valid&=~64;
    return status;
}
