#pragma once
#include <stdint.h>
/* Recovered LC $E5BB-$E5CE and $F508-$F5CE, independent of BASIC RND. */
void OregonHuntRandomSeed(uint8_t state[6],const uint8_t basic[5],uint16_t timer);
uint16_t OregonHuntRandomRange(uint8_t state[6],uint16_t limit);
