#pragma once
#include "actor_spawn.h"

enum {MM_BANNER_DRAW=1,MM_BANNER_DEPTH=2};
/* Native bank0 C0E9 (type3) and BA42 (type20), including the EE13 draw
   queue's canonical frame write. winner is native95: a negative byte cycles
   colors before anyone finishes; otherwise it supplies the winning color.
   DRAW changes frame/flags; DEPTH also sets Silly's biased depth to7FFC.
   Other actor bytes are retained. Drawing the recovered art is separate. */
static inline __attribute__((always_inline)) uint8_t MmBannerActorUpdate(
        MmSpawnActor *actor,uint8_t course,uint8_t clock,uint8_t winner){
    uint8_t result=MM_BANNER_DRAW;
    if(actor->behavior==3){
        if(course==4){actor->depth=0x7ffc;result|=MM_BANNER_DEPTH;}
        actor->flags=(winner&128)?(clock&1)|2:winner;
        actor->frame=((clock>>3)&3)|4;
    }else if(actor->behavior==20){
        actor->flags=(winner&128)?(clock>>3)&3:winner;
        actor->frame=((clock>>1)&3)+57;
    }else return 0;
    return result;
}
