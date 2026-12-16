#pragma once
#include "actor_black_control.h"

/* Common native DC23 wrapper for actor slots2..7. Caller owns the disabled
   gate and validated canonical actor state. Select blue/red from clock&3,
   require normal behavior1, then probe and apply ordered impulses. Mode0
   doubles player forces; mode1 is type40's ordinary impulse. NPC force caps
   do not consume grip/impulse aliases. Return the contacted seat mask (1 blue,2 red), or0. No I/O or fallible
   operation follows the first mutation. */
MM_ACTOR_CODE uint8_t MmActorPlayerContact(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                            uint8_t clock,uint8_t slot,uint8_t mode);
