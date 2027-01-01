/* GPL-3.0-or-later. Parent continuations after native locomotion returns. */
#ifndef UMK3_CPU_ARRIVAL_H
#define UMK3_CPU_ARRIVAL_H
#include "cpu_attack.h"
/* short_query is the result of original is_he_short(), not a stance guess.
   remaining is the movement helper's post-return counter. No sleep, motion,
   facing change, action cleanup or RNG call outside these parents is hidden. */
uint8_t umk3_cpu_arrive(Umk3Random *,const Umk3CpuAttackInput *,
                      uint8_t parent,uint16_t remaining,uint8_t short_query);
#endif
