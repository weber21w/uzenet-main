#pragma once
#include "sim.h"

/* Native B58C..B5AD's odd-tick, normal-player contact phase with DC=0.
   Flight is eligible; overlap uses native whole U/V/depth. No presentation,
   audio or I/O occurs here. The caller owns transactional publication.
   Return1 only after applying the native impulse to both marbles. */
uint8_t MmPlayerContactStep(Simulation *s);
