#pragma once
#include "actor_black.h"
#include "actor_contact.h"

/* Native controller bytes retained in each MM_WORLD_BLACK canonical slot. */
typedef struct __attribute__((packed)) {
    MmSpawnActor actor;
    uint8_t cooldown,negative_depth;
} MmBlackState;
typedef struct __attribute__((packed)) {
    MmBlackPlayer view;
    MmMotion motion;
    uint8_t grip,impulse,active;
} MmBlackControlPlayer;
typedef struct __attribute__((packed)) {
    union {uint8_t course,grip;};
    uint8_t clock,slot,disabled;
    union {uint8_t terrain_phase,impulse;};
    uint8_t platform_phase;
    /* Native E2+slot and8B+slot are aliases outside the player arrays.
       Supply the caller's defined context rather than reading unrelated SRAM.
       Slot4's E6 and slot7's E9 are assigned by the sampler itself. */
    union {uint8_t surface_grip,camera_low;};
    union {uint8_t goal_eligible,timing_phase;};
} MmBlackFrame;
typedef struct __attribute__((packed)) {
    uint8_t draw,retirement; /* retirement:0 none,1 clear,2 permanently retire */
    uint8_t sound[4];       /* Native D3,D4,D5,D6 intents;0 means no write. */
    uint8_t defeat_awards;  /* Seats receiving BCC8/Y0's1000 points + popup. */
    union {uint8_t goal,impact_mask;}; /* Behavior-discriminated goal/type40 impact intent. */
    uint8_t palette,palette_written; /* Native05C9 palette-table selector. */
} MmBlackEffects;
typedef char BlackStateSize[sizeof(MmBlackState)==32?1:-1];
typedef char BlackControlPlayerSize[sizeof(MmBlackControlPlayer)==16?1:-1];

/* Normal24 plus defeated43/44. Calls the production terrain sampler and
   physical surface helpers. All input/output records commit together after
   successful reads; I/O/format failure changes none of them and latches the
   terrain fault. Context and world ownership remain caller-owned. Effect
   intents must be applied to canonical state before publication, then to
   confirmed audio/drawing. */
uint8_t MmBlackControllerStep(MmBlackState *state,MmBlackControlPlayer players[2],
                              const MmBlackFrame *frame,MmBlackEffects *effects);

/* Update caller-owned disposable work without duplicating actor/effect state.
   On failure, the work records may be partially changed and must be discarded.
   The caller must roll back the whole tick and must not publish any work until
   success. MmWorldBegin uses this with its existing unpublished world scratch. */
MM_ACTOR_CODE uint8_t MmBlackControllerWork(MmBlackState *state,MmBlackControlPlayer players[2],
                              const MmBlackFrame *frame,MmBlackEffects *effects);
