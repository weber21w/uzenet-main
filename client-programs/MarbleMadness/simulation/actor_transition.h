#pragma once
#include "actor_spawn.h"

enum {
    MM_ACTOR_TRANSITION_NONE=0,
    MM_ACTOR_TRANSITION_DRAW=1,
    MM_ACTOR_TRANSITION_IDLE=2
};

/* Original bank-zero C0B4/EA1F: behavior34 emergence, behavior36 death,
   and behavior37 disappearance. The34->35 handoff preserves the original
   actor bytes for the separate living controller. The caller retains the
   native descending slot order and queues a sprite only for DRAW.
   Unsupported/null inputs return NONE without mutation. */
uint8_t MmActorTransitionUpdate(MmSpawnActor *actor);

/* Private world path: nonnull actor with immutable identity34/36/37. */
uint8_t MmActorTransitionWork(MmSpawnActor *actor);
