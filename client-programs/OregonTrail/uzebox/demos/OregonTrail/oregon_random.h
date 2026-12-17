#pragma once
#include <stdint.h>

/* Applesoft stored-float seed: exponent and four big-endian mantissa bytes.
 * These routines reproduce RND(positive), RND(0), and integer negative seeds. */
void OregonRandomNext(uint8_t state[5]);
void OregonRandomSeed(uint8_t state[5],uint16_t magnitude);
/* Fractional projection truncates below 2^-32; unity projects to UINT32_MAX. */
uint32_t OregonRandomFraction(const uint8_t state[5]);
uint16_t OregonRandomRange(uint8_t state[5],uint16_t scale);

#include "party_state.h"
void OregonPartyRandomReset(OregonPartyState *party);
uint16_t OregonPartyRandom16(OregonPartyState *party);
uint16_t OregonPartyRandomRange(OregonPartyState *party,uint16_t scale);
