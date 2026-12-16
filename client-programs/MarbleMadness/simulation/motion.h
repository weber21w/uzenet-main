#pragma once
#include <stdint.h>
#if defined(__AVR__) && defined(MM_GROUP_ACTOR_CODE)
#define MM_ACTOR_CODE __attribute__((section(".text.mm_actor_control")))
#else
#define MM_ACTOR_CODE
#endif

/* Native horizontal velocity: unsigned 8.8 magnitudes and independent signs.
   Negative zero is meaningful to the original slope-strength rules. */
typedef struct __attribute__((packed)) {
    uint16_t speed[2];
    uint8_t negative;
} MmMotion;

enum {MM_MOTION_U,MM_MOTION_V};
/* Coordinates are native unsigned16.8 values, including their24-bit wrap.
   This is temporary motion arithmetic, not a change to the wire snapshot.
   Hosts retain the independent32-bit implementation and explicit masks. */
#if defined(__AVR__) && defined(MM_MOTION_COORD24)
typedef __uint24 MmCoordinate;
typedef char MmCoordinateIsThreeBytes[sizeof(MmCoordinate)==3?1:-1];
#else
typedef uint32_t MmCoordinate;
#endif
/* Native bank-1 $CB5F. Return V+, U+, V-, U- in bits 0..3. */
uint8_t MmMotionAxes(uint8_t directions,uint8_t control90);
/* Native bank-0 $B11D..$B1DC, including zero crossings and fractional caps.
   grip is native $E2; impulse is $FB. Neither is a frame-timing input. */
MM_ACTOR_CODE void MmMotionForce(MmMotion *m,uint8_t axis,uint8_t negative,uint8_t amount,
                   uint8_t actor,uint8_t grip,uint8_t impulse);
void MmMotionControl(MmMotion *m,uint8_t axes,uint8_t amount,uint8_t actor,
                     uint8_t grip,uint8_t impulse);
/* Native $E236/$E253. Does not clear negative zero. */
void MmMotionDrag(MmMotion *m,uint8_t axis,uint8_t amount);
/* Native $B104: position words are unsigned 16.8, masked to 24 bits.
   Native negative-position clamping is retained. */
void MmMotionIntegrate(const MmMotion *m,MmCoordinate position[2]);
/* Native $8AD3..$8B15. Caller restores the pre-integration U/V position. */
void MmMotionReflect(MmMotion *m);
/* Native 8A16 wall response restores both complete previous coordinates. */
void MmMotionWall(MmMotion *m,MmCoordinate position[2],const MmCoordinate previous[2]);
/* Native course-specific ramp gates/clamps (B46A/B4B9/B538). Return C clear. */
uint8_t MmMotionRamp(MmMotion *m,uint8_t course,uint16_t u,uint16_t v,uint16_t depth);
/* Native bank-1 9F0C and bank-0 E363 disappearing-floor cycle. */
uint8_t MmMotionPhaseActive(uint8_t id,uint8_t phase);
uint8_t MmMotionPhaseTick(uint8_t phase,uint8_t frame);
/* Native vertical motion is another unsigned 8.8 magnitude/sign pair. Depth
   integration uses the native biased 16.8 coordinate, modulo 24 bits. */
typedef struct __attribute__((packed)) {uint16_t speed;uint8_t negative;} MmVertical;
void MmVerticalGravity(MmVertical *vertical,uint8_t amount);
/* C1DE..C219: prepare velocity and return the signed sampler probe offset
   ($DD), -3 airborne or -8 grounded. Non-player actors use the grounded path. */
uint8_t MmVerticalPrepare(MmVertical *vertical,uint8_t actor,uint8_t grounded);
MmCoordinate MmVerticalIntegrate(const MmVertical *vertical,MmCoordinate depth);
/* Native intrinsic surface forces ($B274 dispatch). The sampler supplies
   fallback_type ($BE) for types 14/15/23/24/25, phase ($9D), and moving_height
   ($07EF). Goal eligibility is $8B; return 2 on its first transition, 1 for
   an ordinary supported surface, 0 for malformed data (without a commit).
   Awarding score/time, sprite state, sounds and vertical response belong to
   the player controller. They are not side effects of this velocity helper. */
uint8_t MmMotionSurface(MmMotion *m,uint8_t course,uint8_t actor,uint8_t type,
                        uint8_t fallback_type,uint8_t grip,uint8_t impulse,
                        uint8_t phase,uint8_t moving_height,uint8_t eligible);
