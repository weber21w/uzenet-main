#pragma once
#include <stdint.h>
#include "car_physics.h"

/*
 * Pass 225: opponent drivers.
 *
 * R.C. Pro-Am's opponents replayed per-section paths with a target speed
 * and a rubber band. These drivers instead *drive the same car the player
 * does*: every frame they produce pad input (left/right/gas) for
 * RcpCarUpdate, so they slide, scrub on grass and bounce off walls and cars
 * with exactly the player's physics.
 *
 * What they look at:
 *   - a minimum-curvature racing line with a per-point corner speed and the
 *     room to either side (assets/ai_line.c, tools/build_ai_line.py);
 *   - a point some distance up the line (further at speed), shifted
 *     sideways by the driver's own lateral offset;
 *   - the rivals around them.
 * What makes them less robotic than the NES ones:
 *   - a personality: corner pace, aim distance, steering dead band, reaction
 *     time (decisions are only revised every few frames and held between),
 *     how much they catch a slide, how far they wander off the ideal line;
 *   - occasional mistakes: overcooking a corner entry, or a lazy correction;
 *   - racecraft: they pull out to pass a slower car on the side with room,
 *     back off rather than punt a car they cannot pass, and defend;
 *   - a mild rubber band (a few % of pace, never a speed cheat);
 *   - recovery: a car that is stuck is put back on the line.
 */

typedef struct {
    uint8_t wp;        /* nearest racing-line point */
    uint8_t lap;       /* 0 = before the first crossing of the start line */
} RcpProgress;

/* Bounded control fields save twelve bytes across the three AI drivers.
 * Steering windows are at most nine frames; directions stay in -1..1. */
typedef struct {
    uint8_t pers:2;      /* personality index */
    uint8_t input:3;     /* held pad input */
    uint8_t think:4;     /* frames left in the current steering window */
    uint8_t press_at:4;  /* window frame where this window's press starts */
    uint8_t press_n:4; /* frames pressed this window (0..9) */
    int8_t  dir:2;       /* this window's steer direction: -1 left, +1 right */
    int8_t  last_dir:2;  /* direction of the last frame actually pressed */
    uint8_t idle;      /* frames since a steering button was last held */
    int8_t  offset;    /* current lateral offset from the line, px (+ = left) */
    int8_t  goal;      /* offset it is drifting toward */
    uint8_t timer;     /* frames until a new wander goal */
    uint8_t mistake;   /* frames left in the current mistake */
    uint8_t stuck;     /* frames without reaching a new line point */
    uint8_t last_wp;   /* line point when 'stuck' was last reset */
} RcpAi;

#define RCP_AI_PERSONALITIES 3u
#define RCP_AI_DIFFICULTY_EASY   0u
#define RCP_AI_DIFFICULTY_NORMAL 1u
#define RCP_AI_DIFFICULTY_HARD   2u
#define RCP_AI_DIFFICULTIES      3u

void    RcpAiSetDifficulty(uint8_t difficulty);
uint8_t RcpAiGetDifficulty(void);
/* Reset the shared random stream when starting a synchronized race. */
void    RcpAiSeed(uint16_t seed);

void    RcpProgressInit(RcpProgress *p,const RcpCar *c);
void    RcpProgressUpdate(RcpProgress *p,const RcpCar *c);
/* race distance in line points (lap*N + wp) */
int16_t RcpProgressValue(const RcpProgress *p);

void    RcpAiInit(RcpAi *ai,uint8_t personality);
/* Decide this frame's pad input for cars[self]. prog[] = everyone's race
 * progress (same order as cars), player_value = the player's progress
 * (rubber band reference). */
uint8_t RcpAiDrive(RcpAi *ai,RcpCar *cars,RcpProgress *prog,uint8_t self,
                   uint8_t ncars,int16_t player_value);
/* Racing-line point `ahead` points past p (track pixels). Used by the
 * Pass226 look-ahead camera. */
void    RcpLineAhead(const RcpProgress *p,uint8_t ahead,int16_t *x,int16_t *y);
/* Put a car back on the racing line just ahead of its progress point. */
void    RcpAiRespawn(RcpAi *ai,RcpProgress *pr,RcpCar *c);
