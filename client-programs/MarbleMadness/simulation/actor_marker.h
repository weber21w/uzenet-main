#pragma once
#include "actor_spawn.h"

/* Native bank0 BA32/BA36. The two Practice markers queue art66/67 with
   flags1 on every visit. Other behaviors and every other actor byte survive.
   This updates canonical visual state; drawing the marker art is separate. */
static inline __attribute__((always_inline)) uint8_t MmMarkerActorUpdate(MmSpawnActor *actor){
    if((uint8_t)(actor->behavior-22)>=2)return 0;
    actor->frame=actor->behavior+44;actor->flags=1;
    return 1;
}
