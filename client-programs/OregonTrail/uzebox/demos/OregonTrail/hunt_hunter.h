#pragma once
#include "hunt_field.h"
typedef struct __attribute__((packed)) {
    int16_t x;
    uint8_t y,aim,turns;
    int8_t turn;
    uint8_t walking,period,poll_count,move_count,phase,escape,paused;
} OregonHuntHunter;
typedef uint8_t (*OregonHuntBlocked)(const OregonHuntBox *box);
#define HUNT_INPUT_FIRE 1u
#define HUNT_INPUT_ABORT 2u
/* Initialize storage with {.period=1} once. Re-entry preserves the original
 * pending turn and speed bytes instead of resetting them between hunts. */
void OregonHuntHunterInitialize(OregonHuntHunter *hunter,const OregonHuntField *field);
/* Apple keyboard codes; key0 means no strobe. Polls every third engine tick,
 * rotates one eighth-turn per poll and moves on the original8/6/4-tick clock. */
uint8_t OregonHuntHunterTick(OregonHuntHunter *hunter,uint8_t key,OregonHuntBlocked blocked);
