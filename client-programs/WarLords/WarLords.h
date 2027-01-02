#ifndef WARLORDS_GAME_H
#define WARLORDS_GAME_H
#include <stdint.h>
#define WL_NEO 0
#define WL_CLASSIC 1
#define WL_PLAYERS 4
#define WL_BALLS 4
#define WL_TILES 26
#define WL_BRICKS 152
#define WL_DAMAGE_BYTES 19
#define WL_SIZE 208
#define WL_RADIUS 4
#define WL_PATH_END 144
#define WL_SPEED 4
#define WL_BALL_SPEED 576
#define WL_MAX_SPEED 1024
#define WL_READY 0
#define WL_PLAY 1
#define WL_OVER 2
#define WL_OFF 0
#define WL_PORT1 1
#define WL_PORT2 2
#define WL_CPU 3
#define WL_REMOTE 4
#define WL_BRICK 1
#define WL_SHIELD 2
#define WL_WALL 4
#define WL_SERVE 8
#define WL_DEFEAT 16
#define WL_WIN 32
#define WL_NO_PLAYER 255
/* Coordinates are ball centers in 8:8 fixed point. Physics never reads sprite
 * VRAM: original tiles plus this compact damage mask define the whole arena. */
typedef struct {uint16_t x,y;int16_t vx,vy;uint16_t timer;uint8_t last;} WLBall;
typedef struct {uint8_t type,position,target,react,hold,ball;int8_t direction,aim;} WLPlayer;
typedef struct {volatile uint16_t tile;volatile uint8_t life;} WLBurst;
typedef struct {
 uint32_t rng;
 uint16_t tick,ready;
 WLBall balls[WL_BALLS];
 WLPlayer players[WL_PLAYERS];
 uint8_t damage[WL_DAMAGE_BYTES];
 WLBurst bursts[4];
 uint8_t wins[4],alive,phase,winner,next_ball,events,next_burst;
} WLGame;
extern WLGame wl;
extern uint8_t wl_arena;
void WL_SelectArena(uint8_t arena);
uint8_t WL_MapTile(uint16_t at);
void WL_LordAt(uint8_t p,uint8_t *x,uint8_t *y);
static inline uint8_t WL_Horizontal(uint8_t p){return wl_arena==WL_CLASSIC || p==0 || p==3;}
static inline uint8_t WL_Reverse(uint8_t p){return wl_arena==WL_NEO && (p==1 || p==3);}
void WL_Begin(const uint8_t types[4],uint32_t seed,uint8_t keep_wins);
void WL_Step(const int8_t movement[4]);
void WL_ShieldAt(uint8_t player,uint8_t position,int16_t *x,int16_t *y,uint8_t *angle);
uint8_t WL_Background(uint8_t x,uint8_t y);
uint8_t WL_VisualTile(uint8_t x,uint8_t y);
uint8_t WL_CountAlive(void);
uint8_t WL_DamageIndex(uint16_t tile);
uint16_t WL_DamageTile(uint8_t bit);
uint8_t WL_BreakTile(uint16_t tile,uint8_t animate);
uint8_t WL_TileOwner(uint8_t tile);
void WL_AdvanceBall(uint8_t ball,uint8_t authoritative);
void WL_Finalize(uint8_t winner);
void WL_Revenge(uint8_t player,const WLBall *impact);
#endif
