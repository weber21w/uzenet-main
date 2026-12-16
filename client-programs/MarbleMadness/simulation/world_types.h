#pragma once
#include "actor_spawn.h"
#include "springs.h"
#include "spi_layout.h"
#if defined(MM_WORLD_HAZARD40) && !defined(MM_WORLD_BLACK)
#error Hazard40 requires canonical black-world actor slots
#endif
#ifdef MM_WORLD_BLACK
#ifndef MM_NATIVE_PLAYER_CONTACTS
#error The black actor world requires native player contacts
#endif
#include "actor_black_control.h"
#endif

#if defined(__AVR__) && !defined(MM_WORLD_EXTERNAL)
#define MM_WORLD_EXTERNAL 1
#endif
#ifdef MM_WORLD_BLACK
/* A canonical actor extends the stable30-byte spawn prefix, preserving both
   controller-owned tail bytes across allocation/culling and slot reuse. */
typedef MmBlackState MmWorldActor;
#define MM_WORLD_ACTOR_BYTES 32u
#define MM_WORLD_BYTES 221u
static inline MmSpawnActor *MmWorldActorBase(MmWorldActor *a){return &a->actor;}
#else
typedef MmSpawnActor MmWorldActor;
#define MM_WORLD_ACTOR_BYTES 30u
#define MM_WORLD_BYTES 199u
static inline MmSpawnActor *MmWorldActorBase(MmWorldActor *a){return a;}
#endif
typedef char mm_world_actor_size[sizeof(MmWorldActor)==MM_WORLD_ACTOR_BYTES?1:-1];
#define MM_WORLD_CORE_BYTES 131u
#define MM_WORLD_BLOCK_BYTES 32u
#define MM_WORLD_MAP_MASK 127u
#define MM_WORLD_CONFIRMED 128u
typedef char mm_world_image_fits[MM_WORLD_BYTES+2<=MM_WORLD_BANK_STRIDE?1:-1];
#ifdef MM_WORLD_VERSIONED
#if !defined(MM_WORLD_EXTERNAL) || !defined(MM_SPI_HISTORY)
#error Versioned world storage requires external actor state and history
#endif
#define MM_WORLD_IMAGE_COUNT MM_WORLD_VERSION_BANKS
#define MM_WORLD_LIVE_LIMIT (MM_WORLD_VERSION_BANKS-1)
extern uint8_t mm_world_confirmed;
#else
#define MM_WORLD_IMAGE_COUNT MM_ACTOR_BANK_COUNT
#define MM_WORLD_LIVE_LIMIT MM_WORLD_MAP_MASK
#endif
/* Local storage selects bank zero/one for each 32-byte block, with bank two
   holding a linear confirmed view. Versioned network storage uses complete
   immutable images, pinned by live state, confirmed view and history records. */
#ifdef MM_WORLD_VERSIONED
/* Versioned callers pass the actual pinned image ID. Share address arithmetic
   across the many read/write sites instead of inlining a multiply each time. */
uint16_t MmWorldImageAddress(uint8_t bank,uint8_t offset);
#else
static inline uint16_t MmWorldImageAddress(uint8_t map,uint8_t offset){
    uint8_t bank=map==MM_WORLD_CONFIRMED?2:(map>>(offset/ MM_WORLD_BLOCK_BYTES))&1;
    return MM_ACTOR_BANK_BASE+(uint16_t)bank*MM_WORLD_BANK_STRIDE+offset;
}
#endif
/* The spawner's full touched-field records remain intact. Controllers that
   need additional state must extend this representation, not drop fields. */
typedef struct __attribute__((packed)) {
    MmWorldActor actors[MM_ACTOR_SLOTS];
    MmActorSpawn spawn;
    uint8_t rng[10]; /*04,57/58,55/56,59/5A,05CC,05CD,05CB;05/06 in core.random. */
} MmActorWorld;
typedef char mm_world_wire_size[sizeof(MmActorWorld)==MM_WORLD_BYTES?1:-1];
