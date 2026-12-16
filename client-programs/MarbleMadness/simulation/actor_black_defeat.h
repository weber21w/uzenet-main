#pragma once
#include "actor_spawn.h"
enum {MM_BLACK_DEFEAT_DRAW=1,MM_BLACK_DEFEAT_RETIRE=2,MM_BLACK_DEFEAT_PALETTE=4};

/* Native bank0 B72B, shared by behaviors43/44 after a black marble defeat.
   Parameter advances every tick; counter advances on clock&15==1. A counter5
   transition advances behavior and resets parameter. The animation eventually
   draws frame0, then retires the owning spawn record. No coordinate movement
   occurs in this handler. PALETTE reports an explicit05C9 palette-table
   selector write, including zero; this native byte is not a countdown.
   Return0 for invalid input without mutation. The caller must atomically
   publish actor, palette and permanent descriptor retirement when requested. */
uint8_t MmBlackDefeatStep(MmSpawnActor *actor,uint8_t clock,uint8_t *palette);
