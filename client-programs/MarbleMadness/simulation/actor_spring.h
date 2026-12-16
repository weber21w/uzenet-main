#pragma once
#include "actor_spawn.h"

enum { MM_SPRING_ACTOR_NONE,MM_SPRING_ACTOR_INIT,MM_SPRING_ACTOR_DRAW,
       MM_SPRING_ACTOR_ERROR=255 };
/* Native object45 -> behavior39. Initialization clears only its channel's
   visual frame and returns without queueing a draw; behavior39 draws next
   time through the descending actor dispatcher. Other controllers are not
   handled here. Visual frame derivation/rendering remain separate work. */
uint8_t MmSpringActorUpdate(MmSpawnActor *actor,uint8_t visual_frames[3]);
/* One contribution to the AC50 owner mask, or ERROR for malformed state.
   Combine all six live slots after their controllers and before spring gates. */
uint8_t MmSpringActorOwner(const MmSpawnActor *actor);
