/* Native Jungle gameplay. Coordinates and fractional velocities retain NES units.
 * Input bits are NES order: right,left,down,up,start,select,B,A. */
#pragma once
#include <stdint.h>
#define GAME_ENEMIES 7
#define GAME_PLAYER_BULLETS 4
#define GAME_PLAYER_SLOTS 5
#define GAME_FRIENDLY_BULLETS (GAME_PLAYER_SLOTS*2)
#define GAME_BULLETS (GAME_FRIENDLY_BULLETS+4)
/* Soldier attributes occupy the low nibble. Snipers reuse the same actor
 * slots and bytes; bit 6 records whether their hiding animation allows hits. */
#define ENEMY_SNIPER 128
#define ENEMY_EXPOSED 64
#define ENEMY_ROTATING_GUN 32
#define ENEMY_RED_TURRET 16
#define ENEMY_BACKGROUND (ENEMY_ROTATING_GUN|ENEMY_RED_TURRET)
#define ENEMY_KIND_MASK 176
#define ENEMY_PILL_BOX 48
#define ENEMY_SUPPLY 144
#define ENEMY_BOSS_GUN 160
#define ENEMY_BOSS_DOOR 176
#pragma pack(push,1)
typedef struct {
    uint16_t x;
    int16_t y,vy;
    uint8_t fraction,jump,edge,fall_freeze,facing,aim,water;
    uint8_t state,timer,invincible,animation,moving,weapon,rapid,reload;
    uint16_t barrier;
} JunglePlayer;
typedef struct {
    uint16_t x;
    int16_t y,vx,vy;
    uint8_t xf,yf,state,timer,attributes,turns,frame;
} JungleEnemy;
typedef struct {
    uint16_t x;
    int16_t y,vx,vy;
    uint8_t xf,yf,active;
} JungleBullet;
typedef struct {
    JunglePlayer player;
    JungleEnemy enemies[GAME_ENEMIES];
    JungleBullet bullets[GAME_BULLETS];
    uint16_t camera,ticks,kills,shots,deaths;
    uint8_t old_pad,paused,lives,event,generation,reached_end,sniper_event,gun_event,turret_event;
    JunglePlayer player2;
    uint8_t old_pad2,lives2,players;
    uint8_t extra_event,boss_phase,boss_timer,bridge_started[2],bridge_age[2],events;
    uint16_t rng;
    /* Bank2 soldier generator; `generation` above is its countdown. */
    uint8_t gen_routine,gen_screen,gen_count,gen_x,gen_y,scrolling;
    /* Which actor holds each of the sixteen NES enemy slots: 1-7 enemies,
     * 8-11 enemy shots, 12-13 bridges, 128+n an explosion's last n fields. */
    uint8_t slots[16];
} JungleGame;
#pragma pack(pop)
extern JungleGame jungle_game;
#ifdef JUNGLE_HOST
/* Reference checks substitute the NES values: $34 depends on idle CPU time,
 * so no port can derive it from controller input alone. */
extern uint8_t jungle_oracle,jungle_oracle_random,jungle_oracle_frame,jungle_oracle_scratch;
#endif
void JungleGameInit(void);
void JungleGameTick(uint8_t pad);
void JungleGameTickPair(uint8_t pad1,uint8_t pad2);
void JungleGameStart(uint8_t players);
uint8_t JungleCollision(uint16_t x,int16_t y);
uint8_t JunglePlayerSprite(const JungleGame *g);
uint8_t JunglePlayerPose(const JunglePlayer *p,uint8_t pad);
uint8_t JungleEnemySprite(const JungleEnemy *e);
uint8_t JungleEnemyIsBackground(const JungleEnemy *e);
