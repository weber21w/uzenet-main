#ifndef QBERT_H
#define QBERT_H

/*
 * Qbert.h
 *
 * Pico-8 Q*bert 0.80 game-logic port scaffold for Uzebox.
 *
 * This first pass keeps the original 128x128 logical coordinate system and
 * ports the game/session/level/AI/movement/collision logic. Rendering, sound,
 * persistence, and exact bitmap assets are routed through weak platform hooks
 * in Qbert.c so the Uzebox video mode can provide proper 8x8 tiles/sprites.
 */


#include <uzebox.h>

#define QBERT_TILE_SIZE			8
#define QBERT_TILE_DEPTH		9
#define QBERT_ARENA_W			16
#define QBERT_ARENA_H			16
#define QBERT_SCREEN_W			128
#define QBERT_SCREEN_H			128

#define QBERT_PLAYERS 2
#ifndef QBERT_MAX_CREATURES
#define QBERT_MAX_CREATURES 13 /* two players and eleven enemies */
#endif
#ifndef QBERT_MAX_DISCS
#define QBERT_MAX_DISCS			8
#endif
#ifndef QBERT_MAX_PARTICLES
#define QBERT_MAX_PARTICLES		42
#endif
#ifndef QBERT_MAX_STARS
#define QBERT_MAX_STARS			50
#endif
#define QBERT_MESSAGE_LEN		24
#define QBERT_ENEMY_STR_LEN		16

#define QBERT_Q					8
#define QBERT_ONE				((s16)1 << QBERT_Q)
#define QBERT_FIX(v)			((s16)((v) * QBERT_ONE))
#define QBERT_TO_INT(v)			((s16)((v) >> QBERT_Q))

/* movement */
enum {
	QBERT_D_NONE = 0,
	QBERT_D_UP = 1,
	QBERT_D_RIGHT = 2,
	QBERT_D_DOWN = 3,
	QBERT_D_LEFT = 4
};

/* global game state */
enum {
	QBERT_GS_TITLES = 0,
	QBERT_GS_GAME = 3
};

/* game mode */
enum {
	QBERT_GM_CLASSIC = 0,
	QBERT_GM_ADVENTURE = 1
};

/* session state */
enum {
	QBERT_S_PLAYING = 0,
	QBERT_S_LOSTLIFE = 1,
	QBERT_S_LEVELSTART = 2,
	QBERT_S_ROUNDSTART = 3,
	QBERT_S_LEVELINTRO = 4,
	QBERT_S_LEVELCOMPLETE = 8,
	QBERT_S_GAMEOVER = 9
};

/* tile type */
enum {
	QBERT_TT_NONE = -1,
	QBERT_TT_NORMAL = 128,
	QBERT_TT_DISC = 5
};

/* creature state */
enum {
	QBERT_CS_NORMAL = 1,
	QBERT_CS_DYING = 2
};

/* creature type */
enum {
	QBERT_CT_PLAYER = 0,
	QBERT_CT_BALL = 1,
	QBERT_CT_BONUSBALL = 2,
	QBERT_CT_SNAKE = 3,
	QBERT_CT_SLICK = 4,
	QBERT_CT_SAM = 5,
	QBERT_CT_UGG = 6,
	QBERT_CT_WRONGWAY = 7,
	QBERT_CT_THING = 10
};

/* title mode */
enum {
	QBERT_TM_MAIN = 0,
	QBERT_TM_CREATURES = 1
};

typedef struct QbertVec2 {
	s16 x;
	s16 y;
} QbertVec2;

typedef struct QbertRect {
	s16 x;
	s16 y;
	s16 w;
	s16 h;
} QbertRect;

/* Layouts and geometry live in flash or are derived from cell coordinates.
 * Only these changing bits are stored per cell in SRAM. */
typedef struct QbertTileState {
	u8 colour : 2;
	u8 fromcolour : 2;
	u8 transition_ticks : 4; /* 0..11; matches the old Q8.8 animation timing */
} QbertTileState;
typedef char QbertTileStateMustFitOneByte[(sizeof(QbertTileState) == 1) ? 1 : -1];

typedef struct QbertDisc {
	u8 active;
	s16 x;
	s16 y;
	s16 z;
	s16 startx;
	s16 starty;
	s16 destx;
	s16 desty;
	s16 destz;
	s8 desttilex;
	s8 desttiley;
	u16 movepos;
	u16 moveinterval;
	s8 creature_index;
} QbertDisc;

typedef struct QbertCreature {
	u8 active;
	u8 type;
	u8 state;
	u16 statecount;

	s16 x;
	s16 y;
	s16 z;
	s16 oldx;
	s16 oldy;
	s16 oldz;
	s16 destx;
	s16 desty;
	s16 destz;
	s16 startjumpz;

	s16 isox;
	s16 isoy;
	s16 drawx;
	s16 drawy;
	QbertRect collisionrect;

	u8 w;
	u8 h;
	s8 sideways;
	s8 sideway_tile_x;
	s8 sideway_tile_y;

	u8 spritew;
	u8 spriteh;
	u8 spriteflippable;
	u8 maincolour;
	s16 sprite;

	u8 dir;
	u8 movedir;
	u8 lastmovedir;
	u8 movedelay;
	s16 movedelaycounter;
	s16 speed;
	s16 mz;

	s8 tilechange;
	u8 falling;
	u8 hatched;
	s16 hatchdelay;
	u8 landed;
	u16 nomovecounter;
	u8 drawbehind;
	s8 ondisc;
	u8 current_tile_valid;
	s8 current_tile_x;
	s8 current_tile_y;
	u8 dest_tile_valid;
	s8 dest_tile_x;
	s8 dest_tile_y;

	u8 automovepointer;

	/* animation */
	u8 animation;
	u16 animpos;

	/* player fields */
	u16 score;
	u16 displayscore;
	u16 invulnerable;
} QbertCreature;

typedef struct QbertParticle {
	u8 active;
	s16 x;
	s16 y;
	s16 z;
	s16 dx;
	s16 dy;
	s16 dz;
	s16 r;
	u8 ttl;
	u8 colour;
	u8 usescreenpos;
	s16 isox;
	s16 isoy;
} QbertParticle;

typedef struct QbertStar {
	s16 x;
	s16 y;
	s16 speed;
} QbertStar;

typedef struct QbertInput {
	u8 up;
	u8 down;
	u8 left;
	u8 right;
	u8 fire1;
	u8 fire2;
	u8 fire1hit;
	u8 fire2hit;
	u8 lefthit;
	u8 righthit;
	u8 dir;
	u8 moved;
	u8 fire1old;
	u8 fire2old;
	u8 leftold;
	u8 rightold;
	u16 fire2downtime;
} QbertInput;

typedef struct QbertGame {
	u8 state;
	u8 gamestate;
	u16 gstatecount;
	u8 mode;
	u8 demo;
	u8 gameover;
	u16 gameloops;
	u16 titlecounter;
	u16 titlemodecounter;
	u8 titlemode;
	u8 flash;
	u8 flicker;

	u16 hiscore;
	u16 hiscore_adventure;
	u16 hiscore_mode;
	s8 newhiscore;

	u8 level;
	u8 round;
	u8 lives;
	u16 leveltime;
	u8 totalcubes;
	u8 maxcolour;
	u8 flipswitch;
	u16 freezecounter;
	u16 lastbonusballtime;
	u16 slicksamdelay;
	s16 lastdropintime;
	u16 spawninterval;
	u8 maxcreatures;
	u8 enemiespointer;
	char enemies[QBERT_ENEMY_STR_LEN];
	char message[QBERT_MESSAGE_LEN];
	const char *levelname;
	u8 layout_index;
	s8 playerstartx;
	s8 playerstarty;

	u8 colours[3];
	const u8 (*heights)[QBERT_ARENA_W / 2]; /* points into PROGMEM */
	QbertTileState tile_state[QBERT_ARENA_H * QBERT_ARENA_W];
	QbertCreature creatures[QBERT_MAX_CREATURES];
	QbertDisc discs[QBERT_MAX_DISCS];
	QbertParticle particles[QBERT_MAX_PARTICLES];
	QbertStar stars[QBERT_MAX_STARS];
	QbertInput input; /* player one / menu controls */
	QbertInput input2;

	u8 usecamerax;
	u8 usecameray;
	s16 camerax;
	s16 cameray;
	s16 cameratargetx;
	s16 cameratargety;
	s16 topcubey;
	s16 camymin;
	s16 camymax;

	s16 transition_value;
	u32 frame;
	u16 rng;
} QbertGame;

/* public API */
void QbertInit(void);
void QbertStartNetworkGame(u8 mode, u32 seed);
u32 QbertStateHash(void);
void QbertResetTitles(void);
void QbertStartGame(u8 mode);
void QbertTick(void);
void QbertDraw(void);
/* Repeat the same visual frame without advancing presentation flicker. */
void QbertRedraw(void);
void QbertSetInput(u8 up, u8 down, u8 left, u8 right, u8 fire1, u8 fire2);
/* Poll both physical pads before QbertTick in the Uzebox frame loop. */
void QbertPollControllers(void);
/* Zero-based player index; QbertSetInput remains player one. */
void QbertSetPlayerInput(u8 player, u8 up, u8 down, u8 left, u8 right, u8 fire1, u8 fire2);
QbertGame *QbertGetGame(void);

/* platform hooks; override these from your Uzebox video/sound module */
void QbertPlatformClear(u8 colour);
void QbertPlatformPixel(s16 x, s16 y, u8 colour);
void QbertPlatformRectFill(s16 x0, s16 y0, s16 x1, s16 y1, u8 colour);
void QbertPlatformCircleFill(s16 x, s16 y, s16 r, u8 colour);
void QbertPlatformOvalFill(s16 x0, s16 y0, s16 x1, s16 y1, u8 colour);
void QbertPlatformSprite(u16 sprite, s16 x, s16 y, u8 w, u8 h, u8 flags);
void QbertPlatformPrint(s16 x, s16 y, const char *text, u8 colour, u8 shadow_colour);
void QbertPlatformPalette(u8 pico_index, u8 colour);
void QbertPlatformTileChanged(s16 world_y);
u8 QbertPlatformTilesBegin(void);
void QbertPlatformTilesEnd(void);
u8 QbertPlatformMeasuring(void);
void QbertPlatformSfx(u8 sfx_id);
void QbertPlatformMusic(s8 music_id);
u16 QbertPlatformLoadHiscore(u8 index);
void QbertPlatformSaveHiscore(u8 index, u16 score);


#endif
