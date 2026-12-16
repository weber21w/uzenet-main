#pragma once
#include <stdint.h>

#define MM_SPAWN_RECORDS 15
#define MM_ACTOR_SLOTS 6
/* Native D7/D8 plus 05A9/0565. Each record packs its native slot (0..7),
   live status (bit6) and permanently retired status (bit7). Valid native
   statuses are 0,1,128. A cleared record retains its stale slot mapping. */
typedef struct __attribute__((packed)) {
    uint8_t offset,index,records[MM_SPAWN_RECORDS];
    uint16_t projectile_depth; /* Native $79/$7A, written by type 10/16. */
} MmActorSpawn;

/* Native spawner fields plus controller-owned sprite flags. Further
   controllers must extend this record for every additional field they use.
   Position/depth use the original unsigned whole/biased coordinates. */
typedef struct __attribute__((packed)) {
    uint16_t u,v,depth;
    uint8_t fraction[3];
    uint16_t speed[3];
    uint8_t negative_u,negative_v,counter,behavior,parameter,subtype,frame;
    uint8_t flags; /* Native $0438,X; retained when a slot is reallocated. */
    uint8_t screen_y_high;
    uint16_t anchor_u,anchor_v;
    uint8_t parameter_copy,source_record;
} MmSpawnActor;
typedef char mm_actor_spawn_size[sizeof(MmActorSpawn)==19?1:-1];
typedef char mm_spawn_actor_size[sizeof(MmSpawnActor)==30?1:-1];

/* Immutable original variable-length spawn stream, including its terminator.
   The production provider will read the embedded UZE payload, never SD files. */
uint8_t MmSpawnRead(uint8_t course,uint8_t offset,uint8_t *out,uint8_t bytes);
void MmActorSpawnInit(MmActorSpawn *s);
/* One native B2D7 visit, not a whole sweep. Camera is native $30/$31; its
   coarse row and +28 window deliberately wrap modulo 256. Pool indices 0..5
   correspond to native slots 2..7. Read/format failure commits nothing. */
uint8_t MmActorSpawnStep(MmActorSpawn *s,MmSpawnActor actors[MM_ACTOR_SLOTS],
                         uint8_t course,uint16_t camera);

/* An allocation visit changes at most one actor. Plan that patch without a
   six-actor SRAM pool, then commit its scan and actor bytes together. A reader
   may partially fill out on failure, but must never change its source image.
   Slots are 0..5; offset/bytes always stay within one packed actor. */
typedef uint8_t (*MmSpawnActorReader)(void *context,uint8_t slot,uint8_t offset,
                                    uint8_t *out,uint8_t bytes);
typedef struct __attribute__((packed)) {
    MmActorSpawn scan;
    MmSpawnActor actor;
    uint8_t slot,offset,bytes; /* bytes==0 means no actor patch */
} MmActorSpawnUpdate;
/* Inputs and the reader's actor image are never written. On failure update is
   unpublished/unspecified. Only use it after a successful return. */
uint8_t MmActorSpawnPlan(const MmActorSpawn *s,uint8_t course,uint16_t camera,
                        MmSpawnActorReader read,void *context,MmActorSpawnUpdate *update);
