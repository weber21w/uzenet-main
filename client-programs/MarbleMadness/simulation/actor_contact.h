#pragma once
#include "motion.h"

/* Whole native coordinates and biased depth. Fractions do not participate in
   bank0 AEA5's overlap test. Actor indices are the original slots0..7. */
typedef struct __attribute__((packed)) {
    uint16_t u,v,depth;
    MmMotion motion;
    uint8_t actor,grip,impulse;
} MmContactBody;
typedef struct __attribute__((packed)) {uint8_t quadrant,angle;} MmActorContact;

/* AEA5..AF5E. mode is native DC: only128 uses undoubled V. Preserve native
   word-subtraction/high-byte gates, including their extreme-coordinate wrap.
   On no overlap or invalid input, hit and both bodies remain unchanged. */
MM_ACTOR_CODE __attribute__((noinline)) uint8_t MmActorContactProbe(const MmContactBody bodies[2],uint8_t mode,MmActorContact *hit);
/* DC63..DD3F, with the same ordered forces, final axis signs, fractional caps
   and doubled player forces when mode==0. Scheduling, player behavior gates,
   contact-only modes, score/audio and snapshot publication belong to caller.
   No overlap probe is implied. Invalid input changes nothing. */
MM_ACTOR_CODE uint8_t MmActorContactImpulse(MmContactBody bodies[2],uint8_t mode,const MmActorContact *hit);
