#pragma once
#include "actor_black_control.h"
#include "native_rng.h"
#include "sim.h"
/* World ABI, not the old8-byte-player/5-byte-frame private component ABI.
   Silly effects: draw; impact_mask=popup seats; palette=time bonus3 or0;
   all sound/death/score/palette-written fields are zero. BCC8/Y8 owns
   popup kind8/timer25 and a time bonus, never a sound request or score award. */
uint8_t MmSillyControllerWork(MmBlackState *,const MmBlackControlPlayer [2],
    const MmBlackFrame *,MmBlackEffects *,MmNativeRng *,const MmNativeRngInput *);
uint8_t MmSillyCommit(Simulation *,const MmBlackControlPlayer [2],const MmBlackEffects *);
