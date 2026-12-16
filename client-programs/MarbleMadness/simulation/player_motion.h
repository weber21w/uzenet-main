#pragma once
#include "motion.h"

/* Authoritative per-player physics, included in rollback. U/V remain Q4 in
   Marble for projection; fractions supplies each missing low nibble. */
typedef struct __attribute__((packed)) {
    MmMotion motion;
    MmVertical vertical;
    uint8_t fractions,depth_fraction;
    uint8_t grip,impact,jump,airborne,landing;
    uint8_t control; /* Native E4: zero attaches the automatic ride, 1/3 free. */
} MmPlayerMotion;

struct MmSimulation;
void MmPlayerMotionReset(struct MmSimulation *s,uint8_t seat);
/* Return the first native goal transition. Terrain faults latch normally. */
uint8_t MmPlayerMotionStep(struct MmSimulation *s,uint8_t seat,uint16_t pad);
struct MmSprings;
/* MM_PLAYER_SPRINGS builds expose the native controller with an explicit live
   spring context. The caller must retain that context in its world snapshot;
   this entry does not advance scripts or infer actor ownership. NULL retains
   the old captured-floor path for the existing campaign adapter. */
uint8_t MmPlayerMotionSpringStep(struct MmSimulation *s,uint8_t seat,uint16_t pad,
                                const struct MmSprings *springs);
/* Keep the legacy signed Q4 velocity view used by presentation/current actors
   synchronized with the authoritative native magnitudes. */
void MmPlayerMotionProject(struct MmSimulation *s,uint8_t seat);
/* Native shared 9D clock advances after both players, and freezes on pause. */
uint8_t MmPlayerMotionPhaseTick(uint8_t phase,uint8_t frame);

/* Native C120->C43F holds physics but still ages the impact pose. */
void MmPlayerMotionHold(struct MmSimulation *s,uint8_t seat);
