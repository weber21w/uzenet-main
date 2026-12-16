#pragma once
#include <stdint.h>
#include <stddef.h>
#include "race.h"
#if defined(MM_WORLD_BLACK) && !defined(MM_SIM_WORLD)
#error The black actor runtime requires the canonical actor world
#endif
#ifdef MM_SIM_CAMPAIGN
#include "player_motion.h"
#ifdef MM_SIM_WORLD
#include "world_types.h"
#ifdef MM_WORLD_BLACK
#include "black_presentation.h"
#endif
#ifndef MM_PLAYER_SPRINGS
#define MM_PLAYER_SPRINGS 1
#endif
#endif
#endif
#define PAD_B 1u
#define PAD_SELECT 4u
#define PAD_START 8u
#define PAD_UP 16u
#define PAD_DOWN 32u
#define PAD_LEFT 64u
#define PAD_RIGHT 128u
#define PAD_A 256u
#ifndef ROLLBACK_WINDOW
#define ROLLBACK_WINDOW 4
#endif
#if ROLLBACK_WINDOW < 0 || ROLLBACK_WINDOW > 4
#error This build reserves at most four predictive frames
#endif

/* The first SPI gameplay profile deliberately supports one local player.
   Default builds retain their existing two-player/network behavior. */
#ifdef MM_SIM_SINGLE_PLAYER
#define SIM_COUNT(s) 1
#else
#define SIM_COUNT(s) ((s)->count)
#endif
typedef struct __attribute__((packed)) {
    int16_t u, v;
    int8_t vx, vy;
    uint16_t previous; /* buttons 0..8; remaining time in bits 9..15 */
    uint8_t falling, deaths, roll; /* roll bits 0..2 animate; upper bits hold clock phase */
#if COURSE_WIDE_DEPTH
#ifdef MM_SIM_CAMPAIGN
    int16_t depth; /* Signed for Silly's surfaces above the depth origin. */
#else
    uint16_t depth;
#endif
#else
    uint8_t depth;
#endif
} Marble;
#if COURSE_ID == 1
typedef struct
#ifdef MM_SIM_CAMPAIGN
__attribute__((packed))
#endif
{ int16_t v; int8_t speed,command; } Enemy;
#endif
#ifdef MM_SIM_CAMPAIGN
typedef struct __attribute__((packed)) {
    uint8_t state,attempt,best_y,best_checkpoint,timer;
} MmRespawn;
#define MM_RESPAWN_SEARCH 30
#define MM_RESPAWN_FADE 11
#define MM_RESPAWN_DROP 9
#define MM_TRANSPORT_ENTER 27
#define MM_TRANSPORT_WAIT 28
#endif
#ifdef MM_SIM_CAMPAIGN
/* The renderer retains only the published pose/HUD/recovery prefix. Physics
   and future actor scripts belong solely to the authoritative snapshot. Keep
   this prefix at offset zero so both simulation and display use typed views. */
#ifdef MM_WORLD_BLACK
#define MM_SIM_ENEMY_FIELDS union { Enemy enemy; MmBlackPresentation black; };
#else
#define MM_SIM_ENEMY_FIELDS Enemy enemy;
#endif
#define MM_SIM_VIEW_FIELDS \
    Marble player[2]; \
    uint16_t frame; \
    uint8_t paused,count; \
    uint16_t score_units[2]; \
    uint8_t score_fraction[2]; \
    MM_SIM_ENEMY_FIELDS \
    uint8_t course; \
    uint8_t checkpoint[2]; \
    uint16_t camera,random; \
    MmRespawn respawn[2]; \
    uint8_t advance,bonus_claimed;
typedef struct __attribute__((packed)) { MM_SIM_VIEW_FIELDS } MmSimulationView;
typedef struct __attribute__((packed)) MmSimulation {
    union {
        MmSimulationView view;
        struct __attribute__((packed)) { MM_SIM_VIEW_FIELDS };
    };
    MmPlayerMotion motion[2];
    uint8_t terrain_phase; /* Native $9D; deterministic moving-surface phase. */
    uint8_t platform_phase; /* Native $9B for Ultimate's disappearing floors. */
#ifdef MM_SIM_WORLD
    MmSprings springs;
    uint8_t world_clock; /* Native low-byte clock, independent of transport. */
    uint32_t world_hash; /* Digest of the committed external actor image. */
#ifndef MM_WORLD_EXTERNAL
    MmActorWorld world; /* Self-contained native-host snapshots/replays. */
#endif
#endif
} Simulation;
#undef MM_SIM_VIEW_FIELDS
#undef MM_SIM_ENEMY_FIELDS
typedef char simulation_view_is_prefix[offsetof(Simulation,view)==0 &&
    offsetof(Simulation,motion)==sizeof(MmSimulationView)?1:-1];
#else
typedef struct MmSimulation {
    Marble player[2];
    uint16_t frame;
    uint8_t paused,count;
    uint16_t score_units[2]; /* ten points per unit */
    uint8_t score_fraction[2];
#if COURSE_ID == 1
    Enemy enemy;
#endif
} Simulation;
#endif
#ifdef MM_SIM_WORLD
#define MM_SIM_CORE_BYTES MM_WORLD_CORE_BYTES
#define SimPhaseFrame(s) ((s)->world_clock)
#ifndef MM_WORLD_EXTERNAL
typedef char mm_world_is_wire_tail[offsetof(Simulation,world)==MM_SIM_CORE_BYTES?1:-1];
#endif
#else
#define MM_SIM_CORE_BYTES sizeof(Simulation)
#define SimPhaseFrame(s) ((s)->frame)
#endif
/* Falling counts use 1..63; bit 7 instead marks a finished marble.
 * The low bits then hold place (1 or 2); simultaneous finishes both get 1. */
#ifdef MM_WORLD_HAZARD40
/* All4 native values0/4/8/12, losslessly packed in unused red roll bits6/7.
   The8-bit SimClockPhase result never consumes those bits. RESET preserves
   all upper roll bits, and the animation updater changes only bits0..2. */
static inline uint8_t SimHazardPhase(const Simulation *s){return (s->player[1].roll>>4)&12;}
static inline void SimSetHazardPhase(Simulation *s,uint8_t phase){
    s->player[1].roll=(s->player[1].roll&63)|((phase&12)<<4);
}
#endif
#define MARBLE_FINISHED 128u
#define MARBLE_TIMEOUT 64u
#define PAD_MASK 511u
/* Per-input control choice, carried over Uzenet; not a previous-button bit. */
#define PAD_CONTROL_90 512u
static inline uint8_t SimTime(const Marble *p){return p->previous>>9;}
static inline void SimSetTime(Marble *p,uint8_t time){p->previous=(p->previous&PAD_MASK)|((uint16_t)time<<9);}
static inline uint8_t SimClockPhase(const Simulation *s){return (s->player[0].roll>>3)|((s->player[1].roll>>3)<<5);}
static inline void SimSetClockPhase(Simulation *s,uint8_t phase){
    s->player[0].roll=(s->player[0].roll&7)|((phase&31)<<3);
#ifdef MM_WORLD_HAZARD40
    /* The8-bit clock consumes only red roll bits3..5. Its two high bits
       retain the independent native07DD phase; animation remains in0..2. */
    s->player[1].roll=(s->player[1].roll&199)|((phase>>5)<<3);
#else
    s->player[1].roll=(s->player[1].roll&7)|((phase>>5)<<3);
#endif
}
static inline uint8_t SimFinished(const Marble *p){return !!(p->falling&MARBLE_FINISHED);}
static inline uint8_t SimTimedOut(const Marble *p){return !!(p->falling&MARBLE_TIMEOUT);}
static inline uint8_t SimDone(const Marble *p){return !!(p->falling&(MARBLE_FINISHED|MARBLE_TIMEOUT));}
#ifdef MM_SIM_CAMPAIGN
static inline uint8_t SimViewComplete(const MmSimulationView *s){
    return SimDone(s->player) && (SIM_COUNT(s)==1 || SimDone(s->player+1));
}
static inline uint8_t SimComplete(const Simulation *s){return SimViewComplete(&s->view);}
#else
static inline uint8_t SimComplete(const Simulation *s){
    return SimDone(s->player) && (SIM_COUNT(s)==1 || SimDone(s->player+1));
}
#endif
typedef char simulation_snapshot_matches_course[sizeof(Simulation)==COURSE_SNAPSHOT_BYTES?1:-1];
extern Simulation game;
void SimInit(Simulation *s, uint8_t count);
#ifdef MM_SIM_CAMPAIGN
/* The matching typed course must already be loaded. Reject an unknown course
   without changing state. This starts one race; campaign carry is separate. */
uint8_t SimInitCourse(Simulation *s,uint8_t course,uint8_t count);
#define SIM_COURSE_NONE 255
/* NONE means incomplete, game over, final course, or invalid state. */
uint8_t SimNextCourse(const Simulation *s);
/* Load/validate the matching next terrain before calling. Carries survivors,
   scores and clocks; commits only after their spawn floors can be sampled.
   Rejection leaves the terminal snapshot unchanged for a storage retry. */
uint8_t SimAdvanceCourse(Simulation *s,uint8_t course);
/* A fresh campaign for an existing network session. Retain the transport frame
   and held buttons; reset scores, clocks, random state and recovery normally.
   Load Practice terrain first. Rejection leaves the terminal state unchanged. */
uint8_t SimRestartCampaign(Simulation *s);
#ifdef MM_WORLD_SHARED_WORK
/* Build into a disjoint, unpublished private destination. Failure may change
   that destination, but preserves the source and aborts external actor edits.
   The frontend publishes only after terrain, palette and actor-plan admission. */
uint8_t SimPrepareCourse(Simulation *out,const Simulation *current,uint8_t course,uint8_t count,uint8_t carry);
#endif
/* Full-campaign input, including terminal intent instead of SimStep's
   single-race A restart. The loader commits a requested course separately. */
void SimCampaignStep(Simulation *s,const uint16_t pads[2]);
#endif
void SimStep(Simulation *s, const uint16_t pads[2]);
int16_t SimScreenX(const Marble *p);
int16_t SimScreenY(const Marble *p);
uint32_t SimHash(const Simulation *s);
