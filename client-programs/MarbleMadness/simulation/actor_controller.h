#pragma once
#include "actor_black_control.h"

/* Common world adapter; the actor behavior discriminates its context/effects.
   Black kinds24/43/44 retain the existing frame/effect ABI. For type40 only,
   named union fields camera_low/timing_phase carry native30/07DD, and
   effects.impact_mask carries the player impact mask. These meanings never coexist
   within one actor update; the real Black API still rejects other behaviors. */
uint8_t MmActorControllerWork(MmBlackState *state,MmBlackControlPlayer players[2],
                             const MmBlackFrame *frame,MmBlackEffects *effects);
