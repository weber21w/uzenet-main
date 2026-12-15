#ifndef MINIGOLF_H
#define MINIGOLF_H

#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>

extern void ArduboyClear(void);
extern void ArduboyDisplay(void);
extern void ArduboyDrawPixel(s16 x,s16 y,u8 color);
extern void ArduboyDrawLine(s16 x1,s16 y1,s16 x2,s16 y2,u8 color);
extern void ArduboyDrawRect(s16 x,s16 y,u8 w,u8 h,u8 color);
extern void ArduboyFillRect(s16 x,s16 y,u8 w,u8 h,u8 color);
extern void ArduboyDrawCircle(s16 x,s16 y,u8 r,u8 color);
extern void ArduboyFillCircle(s16 x,s16 y,u8 r,u8 color);
extern void ArduboyDrawBitmap(s16 x,s16 y,const u8 *bmp,u8 w,u8 h,u8 color);

#define MG_SCREEN_W 128
#define MG_SCREEN_H 64

#define MG_WHITE 1
#define MG_BLACK 0
#define MG_INVERT 2

#define MG_BTN_A BTN_A
#define MG_BTN_B BTN_B
#define MG_BTN_UP BTN_UP
#define MG_BTN_DOWN BTN_DOWN
#define MG_BTN_LEFT BTN_LEFT
#define MG_BTN_RIGHT BTN_RIGHT
#define MG_BTN_START BTN_START
#define MG_BTN_SELECT BTN_SELECT

#define MG_MAX_MAPS 9
#define MG_MAX_WALLS 21
#define MG_MAX_CIRCLES 14
#define MG_MAX_SANDTRAPS 6
#define MG_MAX_TREADMILLS 5

#define MG_HOLE_RADIUS 3
#define MG_BALL_RADIUS 2

#define MG_BALL_MIN_POWER 20
#define MG_BALL_MAX_POWER 150
#define MG_BALL_DEFAULT_POWER ((MG_BALL_MIN_POWER + MG_BALL_MAX_POWER) / 2)

#define MG_FRICTION 0.60f
#define MG_POWER_CHANGE_PER_SECOND 100.0f
#define MG_MIN_VELOCITY_THRESHOLD 4.0f
#define MG_MIN_VELOCITY_SECONDS_THRESH 1.0f
#define MG_TREADMILL_SPEED 100.0f
#define MG_AIM_STEP 1

typedef struct { u8 x; u8 y; } MgPoint8;
typedef struct { MgPoint8 p1; MgPoint8 p2; } MgWall;
typedef struct { MgPoint8 location; u8 radius; } MgCircle;
typedef struct { u8 x; u8 y; u8 width; u8 height; } MgSandTrap;

typedef enum { MG_DIR_UP = 0, MG_DIR_DOWN, MG_DIR_LEFT, MG_DIR_RIGHT } MgDirection;

typedef struct { u8 x; u8 y; u8 width; u8 height; u8 direction; } MgTreadmill;

typedef struct
{
	u8 par;
	u8 width;
	u8 height;
	MgPoint8 start;
	MgPoint8 end;
	const char *name;
	MgWall walls[MG_MAX_WALLS];
	MgCircle circles[MG_MAX_CIRCLES];
	MgSandTrap sandTraps[MG_MAX_SANDTRAPS];
	MgTreadmill treadmills[MG_MAX_TREADMILLS];
} MgMap;

typedef struct { float x; float y; } MgVec2;

typedef struct
{
	float x;
	float y;
	MgVec2 velocity;
	u8 direction;
	float power;
	u8 powerIncreasing;
	float minVelocitySeconds;
} MgBall;

typedef enum
{
	MG_STATE_START_SCREEN = 0,
	MG_STATE_HOLE_SELECTION,
	MG_STATE_INSTRUCTIONS,
	MG_STATE_MAP_SUMMARY,
	MG_STATE_AIMING,
	MG_STATE_CHOOSING_POWER,
	MG_STATE_MAP_EXPLORER,
	MG_STATE_PAUSE_MENU,
	MG_STATE_BALL_IN_MOTION,
	MG_STATE_MAP_COMPLETE,
	MG_STATE_GAME_SUMMARY,
	MG_STATE_MULTIPLAYER_SETUP,
	MG_STATE_NET_CONNECT,
	MG_STATE_NET_SYNC,
	MG_STATE_NET_ERROR,
    MG_STATE_NET_MATCHUP
} MgGameState;

typedef struct {
    u16 current,previous;
    s8 mouseDx,mouseDy;
    u8 port,mouse;
} MgInputState;

typedef struct
{
	s16 cameraX;
	s16 cameraY;
	u8 treadmillFrame;
	u8 holeFrame;
	u8 startFlagFrame;
	s8 startFlagDir;
	u8 textFlashToggle;
} MgCameraState;

typedef struct { s16 x; s16 y; u8 w; u8 h; } MgRect;
typedef struct { char c; const u8 data[5]; } MgGlyph4x6;
extern const u8 font6x8_h[] PROGMEM;

typedef struct
{
	MgMap map;
	MgBall balls[2];
	MgCameraState cam;
	MgInputState input;

	MgGameState state;
	MgGameState stateBeforePause;

	u8 mapIndex;
	u8 strokes[2][MG_MAX_MAPS];
	u8 playerCount, activePlayer, finishedMask, online, localSeat;
	u8 setupOption, syncStage, outgoingLength, incomingLength;
	u8 outgoing[37], incoming[37];
    char chatDraft[36];
    u8 chatLength,chatEditing,chatGuard;
	u16 shotSequence, syncStarted, motionFrames;
    u8 cursorX[2],cursorY[2],cursorVisible[2],cursorPort,cursorState,pointerAction;
    u8 readyMask,turnTimer,remoteValid,remoteMode,remoteCursorX,remoteCursorY,remoteCursorVisible;
    s16 remoteCameraX,remoteCameraY;
	u8 totalPar;

	u8 startScreenOptionIdx;
	u8 holeSelectionIdx;
	u8 instructionsPageIdx;
	u8 pauseOptionIdx;
	u8 singleHoleMode;
	u8 holeNameTimer;

	s8 holeScoreDelta;
	s16 totalScoreDelta;

	float secondsDelta;
} MgGame;

extern const char * const mg_map_names[MG_MAX_MAPS] PROGMEM;
extern const MgMap mg_maps[MG_MAX_MAPS] PROGMEM;

extern const MgGlyph4x6 mg_font4x6[] PROGMEM;
extern const u8 mg_font4x6_count;

extern const u8 mg_sandtrap[] PROGMEM;
extern const u8 mg_sin_q1[65] PROGMEM;

extern const u8 mg_treadmill_up[] PROGMEM;
extern const u8 mg_treadmill_down[] PROGMEM;
extern const u8 mg_treadmill_left[] PROGMEM;
extern const u8 mg_treadmill_right[] PROGMEM;
extern const u8 mg_hole_no_flag_img[] PROGMEM;
extern const u8 mg_hole_no_flag_mask[] PROGMEM;
extern const u8 mg_hole_with_flag_img[] PROGMEM;
extern const u8 mg_hole_with_flag_mask[] PROGMEM;
extern const u8 mg_start_ground_img[] PROGMEM;
extern const u8 mg_start_ground_mask[] PROGMEM;
extern const u8 mg_start_flag_wave_img[] PROGMEM;
extern const u8 mg_start_flag_wave_mask[] PROGMEM;
extern const u8 mg_instructions[] PROGMEM;
extern const u8 mg_splash[] PROGMEM;

void MgInit(MgGame *g,u8 mapIndex);
void MgTick(MgGame *g);
void MgDisplay(const MgGame *g);

#endif
