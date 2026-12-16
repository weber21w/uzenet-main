#pragma once
#include <stdint.h>

/* Native Intermediate spring-script state, packed for rollback. The pose is
   reconstructed from the most recent setup command; bit 7 retains its gate.
   This module still needs campaign actor/sampler/render integration. */
typedef struct __attribute__((packed)) {
    uint8_t cursor,delay,count,start;
} MmSpringChannel;
typedef struct __attribute__((packed)) MmSprings {
    uint8_t phase[18];
    MmSpringChannel channel[3];
    uint8_t setup_gate[3];
} MmSprings;
typedef char mm_spring_snapshot_size[sizeof(MmSprings)==33?1:-1];

/* Normal means native behavior 1, independently of grounded/airborne status.
   The gate tests depth's low byte, including when the high byte is nonzero. */
typedef struct __attribute__((packed)) {
    uint16_t u,v;
    uint8_t depth_low,normal;
} MmSpringPlayer;

/* Embedded immutable data: scripts [100,45,71], 16 depth offsets, 8 kick
   speeds, 8 kick signs, then three 9-byte LE U/V region/threshold records. */
#define MM_SPRING_DATA_BYTES 275
#define MM_SPRING_DEPTH_OFFSET 216
#define MM_SPRING_KICK_SPEED 232
#define MM_SPRING_KICK_SIGN 240
#define MM_SPRING_REGIONS 248
uint8_t MmSpringRead(uint16_t at,uint8_t *out,uint8_t bytes);

void MmSpringsInit(MmSprings *s);
uint8_t MmSpringPhase(const MmSprings *s,uint8_t id);
/* Only behavior-39 actors present in the native actor scan update their
   channel. Absent owners retain the previous gate, rather than close it. */
uint8_t MmSpringsGate(MmSprings *s,uint8_t owners,const MmSpringPlayer players[2]);
/* Advance on odd native frame values. The two scan orders are 0,1,2 and
   2,1,2, preserving ACF0's asymmetric branch into the incrementing loop.
   A read/format failure returns zero without changing any state bytes. */
uint8_t MmSpringsStep(MmSprings *s,uint8_t frame);
uint8_t MmSpringPose(const MmSprings *s,uint8_t channel,uint8_t pose[4]);
/* AD75 derives the next actor frame after every gate/script pass, including
   even frames: 95 if any of this channel's twelve phases is active, else 0.
   Invalid channels return 255. No persistent visual-frame tail is needed. */
uint8_t MmSpringVisualFrame(const MmSprings *s,uint8_t channel);
