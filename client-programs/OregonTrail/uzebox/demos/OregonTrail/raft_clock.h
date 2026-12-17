#pragma once
#include <stdint.h>

/* Original1170 -> next1070. Body work is computed from live state, using the
 * exact DALLES graphics clock plus calibrated BASIC overhead. */
#define OREGON_RAFT_LOOP_CYCLES 6622UL
/*900: HP=17 coordinate/PUTP setup, then return-to-pre-disk33000 work.
 * Measured unchanged across the stored normal/missed/sprite histories. */
#define OREGON_RAFT_LANDING_PRELUDE 22061u
#define OREGON_RAFT_LANDING_TAIL 31324u
/* One output field represents262 source audio samples at65 Apple clocks. */
#define OREGON_RAFT_FIELD_CYCLES 17030u
typedef struct { uint16_t deadline,remainder; } OregonRaftClock;
static inline void OregonRaftClockReset(OregonRaftClock *clock,uint16_t now){
    clock->deadline=now;clock->remainder=0;
}
static inline void OregonRaftClockAdvance(OregonRaftClock *clock,uint32_t cycles){
    cycles+=clock->remainder;
    clock->deadline+=(uint16_t)(cycles/OREGON_RAFT_FIELD_CYCLES);
    clock->remainder=(uint16_t)(cycles%OREGON_RAFT_FIELD_CYCLES);
}
static inline uint8_t OregonRaftClockDue(uint16_t now,uint16_t deadline){
    return (int16_t)(now-deadline)>=0;
}
