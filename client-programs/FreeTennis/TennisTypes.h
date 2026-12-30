#pragma once
#include <stdint.h>
#include "coproc/ft_config.h"

typedef uint8_t  u8;
typedef int8_t   s8;
typedef uint16_t u16;
typedef int16_t  s16;
typedef uint32_t u32;
typedef int32_t  s32;

/* Free Tennis uses centimeters. World positions remain in 1/8 cm (Q3).
 * Ball velocity is Q3 centimeters per 60 Hz frame.
 * Ball spin is stored as Q11 acceleration: Q3/frame^2 with 8 fractional bits.
 */
#define FT_SHIFT 3
#define FT_ONE   (1 << FT_SHIFT)
#define FT_CM(v) ((s16)((v) * FT_ONE))
#define FT_VEL_FROM_CMS(v) ((s16)(((s32)(v) * FT_ONE) / 60L))
#define FT_ACC_FROM_CMSS(v) ((s16)(((s32)(v) * FT_ONE * 256L) / 3600L))

typedef struct { s16 x; s16 z; } TennisVec2;
typedef struct { s16 x; s16 y; s16 z; } TennisVec3;

typedef struct {
    TennisVec2 pos;
    s16 vel_x;
    s16 vel_z;
    u16 point_distance_cm;
    u16 sprint_left_cm;
    u8 player_no;
    u8 profile;      /* Mats / Ivan / Pete; constants live in PROGMEM. */
} TennisPlayer;

typedef enum {
    TENNIS_SURFACE_CEMENT = 0,
    TENNIS_SURFACE_GRASS  = 1,
    TENNIS_SURFACE_CLAY   = 2,
    TENNIS_SURFACE_COUNT  = 3
} TennisSurfaceId;

typedef enum {
    TENNIS_SPIN_TOPSPIN = 0,
    TENNIS_SPIN_BACKSPIN = 1,
    TENNIS_SPIN_FLAT = 2
} TennisSpinKind;

typedef enum {
    TENNIS_SHOT_TOPSPIN = 0,
    TENNIS_SHOT_SLICE = 1,
    TENNIS_SHOT_LOB = 2,
    TENNIS_SHOT_VOLLEY = 3,
    TENNIS_SHOT_SMASH = 4
} TennisShotKind;

typedef enum {
    TENNIS_REACH_NORMAL = 0,
    TENNIS_REACH_STRETCH = 1,
    TENNIS_REACH_DIVE = 2
} TennisReachKind;

#define TENNIS_BALL_FIRST_BOUNCE_IN 0x01
#define TENNIS_BALL_HIT_NET         0x02
#define TENNIS_BALL_STOPPED         0x04

typedef struct {
    TennisVec3 pos;
    TennisVec3 vel;      /* Q3 cm per 60 Hz frame */
    TennisVec3 spin;     /* Q11 acceleration components */
    TennisVec3 accel_rem;/* signed Q11 fractional integration remainder */
    u8 bounces;          /* ground bounces only */
    u8 flags;
} TennisBall;

typedef struct {
    u8 arm_frames;
    u8 shot_kind;
    u8 aim_flags;
    u8 cooldown;
    u8 forehand;
    u8 anim_frames;
    u8 reach_kind;       /* normal / forward stretch / dive */
    u8 recovery_frames;  /* movement lock after a dive */
} TennisStrokeState;

typedef enum {
    TENNIS_PHASE_SERVE_READY = 0,
    TENNIS_PHASE_SERVE_TOSS = 1,
    TENNIS_PHASE_RALLY = 2,
    TENNIS_PHASE_POINT_DELAY = 3,
    TENNIS_PHASE_MATCH_OVER = 4
} TennisPhase;

/* Event flags emitted by TennisPlay for SFX, bounce rings, cheers, callouts */
#define FT_EVT_HIT_NORM     0x01u
#define FT_EVT_HIT_HARD     0x02u
#define FT_EVT_BOUNCE       0x04u
#define FT_EVT_NET          0x08u
#define FT_EVT_FAULT        0x10u
#define FT_EVT_DOUBLE_FAULT 0x20u
#define FT_EVT_POINT_WON    0x40u
#define FT_EVT_OUT          0x80u

enum {
    FT_CALL_NONE = 0,
    FT_CALL_FAULT,
    FT_CALL_DOUBLE,
    FT_CALL_LET,
    FT_CALL_OUT,
    FT_CALL_ACE,
    FT_CALL_POINT,
    FT_CALL_GAME,
    FT_CALL_SET,
    FT_CALL_MATCH
};

enum {
    FT_FORMAT_1SET = 0,
    FT_FORMAT_3SET = 1,
    FT_FORMAT_TIEBREAK = 2,
    FT_FORMAT_COUNT = 3
};

#define TENNIS_SCORE_TIEBREAK   0x01
#define TENNIS_SCORE_MATCH_OVER 0x02

typedef struct {
    u8 points[2];       /* normal points: 0,15,30,40,ADV represented 0..4 */
    u8 games[2];
    u8 sets[2];
    u8 tie_points[2];
    u8 flags;
    u8 server;
    u8 tiebreak_first_server;
} TennisScore;

typedef struct {
    TennisStrokeState strokes[2];
    TennisScore score;
    u8 phase;
    u8 last_hitter;
    u8 serve_faults;
    u8 serve_live;
    u8 last_bounces;
    u8 delay_frames;
    u8 serve_timer;
    u8 cpu_p1;
    u8 cpu_p2;
    u8 rally_hits;         /* successful rally contacts since the serve */
    u8 point_serial;       /* increments after every completed point */
    u8 last_point_winner;  /* 0/1, or 0xff before the first point */
    u8 match_format;       /* FT_FORMAT_1SET / FT_FORMAT_3SET / FT_FORMAT_TIEBREAK */
    u8 events;             /* FT_EVT_* bitmask for audio/VFX */
    u8 last_callout;       /* FT_CALL_* */
    u8 aces[2];
    u8 winners[2];
} TennisPlayState;

typedef struct {
    s16 target_x;
    s16 target_z;
    s16 impact_x;       /* researched future ball contact */
    s16 impact_z;
    u8 plan_valid;      /* 0=new, 1=normal, 2=stretch, 3=dive, 4=fallback */
    u8 stroke_latched;
    u8 seen_point_serial;
    u8 attack_won;
    u8 attack_lost;
    u8 stay_won;
    u8 stay_lost;
} TennisAIState;
