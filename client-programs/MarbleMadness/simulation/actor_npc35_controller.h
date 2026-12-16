#pragma once
#include "actor_black_control.h"
/* Private validated world buffers. Surface_grip carries native random05 for
   behavior35; goal carries its player-death mask. Motion/extra actor bytes
   remain unchanged. Caller applies behavior38 and animation parameters13/21
   to canonical player recovery state before publishing. */
uint8_t MmNpc35ControllerWork(MmBlackState *,MmBlackControlPlayer [2],const MmBlackFrame *,MmBlackEffects *);
