#ifndef QUADRAPONG_H
#define QUADRAPONG_H
#include <stdint.h>
#include <limits.h>
#include "Controls.h"
#include "Arena.h"
#include <stdlib.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "Uzenet.h"
#define MAX_PLAYERS 4
#define MAX_BALLS 4
#define FIELD_W_PX 256
#define FIELD_H_PX 192
#define BALL_W 8
#define BALL_H 8
#define PADDLE_THICKNESS 8
#define PADDLE_LENGTH 16
#define PADDLE_SPEED_88 (QP_PADDLE_SPEED*256)
#define BALL_VMAX_88 1024
#define SERVE_DELAY 61
/* One ball for 45 seconds, two for another 45, then three for 60.
 * Allow for the active sentinel (1) and the serve field's first decrement. */
#define MULTIBALL_DELAY (45u*60u+2u)
#define FINAL_BALL_DELAY (60u*60u+2u)
#define SCORE_X_RIGHT (FIELD_W_PX-BALL_W)
#define SCORE_Y_BOTTOM (FIELD_H_PX-BALL_H)
#define CENTER_BALL_X_PX ((FIELD_W_PX-BALL_W)/2)
#define CENTER_BALL_Y_PX ((FIELD_H_PX-BALL_H)/2)
#define P12_MIN_Y QP_GOAL_Y_MIN
#define P12_MAX_Y (QP_GOAL_Y_END-PADDLE_LENGTH)
#define P34_MIN_X QP_GOAL_X_MIN
#define P34_MAX_X (QP_GOAL_X_END-PADDLE_LENGTH)
#define P12_START_Y ((P12_MIN_Y+P12_MAX_Y)/2)
#define P34_START_X ((P34_MIN_X+P34_MAX_X)/2)
#define P1_X_PX 16
#define P2_X_PX 232
#define P3_Y_PX 16
#define P4_Y_PX 168
#define TYPE_DISABLED 0
#define TYPE_HUMAN 1
#define TYPE_CPU 2
#define TYPE_NETWORK 3
#define WALL_TILE 185
#define BALL_TILE 190
#define FIRST_PLAYER_SPRITE 97
#define AI_AIM_JITTER_PX 10
#define AI_REACT_MIN_FRAMES 12
#define AI_REACT_RAND_FRAMES 12
#define AI_DEADZONE_PX 3
#define AI_RETARGET_PX 8
#define AI_SETTLE_FRAMES 24
static inline s8 ForwardX(u8 p){return p==0?1:p==1?-1:0;}
static inline s8 ForwardY(u8 p){return p==2?1:p==3?-1:0;}
static inline u8 PaddleWidth(u8 p){return p<2?PADDLE_THICKNESS:PADDLE_LENGTH;}
static inline u8 PaddleHeight(u8 p){return p<2?PADDLE_LENGTH:PADDLE_THICKNESS;}
typedef struct {u16 x,y;u8 type,lives;} paddle_t;
typedef struct {u16 x,y;s16 vx,vy;u16 timer;} ball_t;
typedef struct {u8 target,react,ball,hold,direction;s8 aim;} ai_t;
#define ROLLBACK_WINDOW 8
/* Everything which can affect a simulation step is captured together. */
typedef struct {
    u16 tick,end_tick;
    u32 rng;
    paddle_t paddles[4];
    ball_t projectiles[4];
    ai_t brains[4];
    u8 inputs[4],previous_inputs[4];
    u8 next_ball,over,winner;
} GameState;
static GameState game;
#define players game.paddles
#define balls game.projectiles
#define ai game.brains
#define pad game.inputs
#define oldPad game.previous_inputs
#define frame game.tick
#define random_state game.rng
#define next_ball_to_spawn game.next_ball
#define game_over game.over
#define winner_player game.winner
static volatile u8 playing,replaying;
static volatile u16 online_overruns;
static u8 net_game,sprite_num,lives=11;
static u8 AabbOverlapPx(s16,s16,u8,u8,s16,s16,u8,u8);
static void DrawSquare(u8,u8,u8,u8,u8);
static u8 CountAlivePlayers(void);
static void UpdateBalls(void);
#endif
