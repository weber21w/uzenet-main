#include <avr/io.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include <uzebox.h>

extern volatile u8 trace_y;
extern struct SpriteStruct sprites[];
extern u8 ram_tiles[];

#include "data/title.inc"
#include "data/tiles.inc"
#include "data/sprites.inc"
#include "data/patches.inc"
#include "data/demos.inc"

#define JOUST_EEPROM_ID		0x60
#define JOUST_EEPROM_ID2	0x61
#define MAX_PLAYERS	2

/*
#define PATCH_COUNT	sizeof(patches)/sizeof(patches[0])
#define SFX_NEW_GAME	0
#define SFX_PTERODACTYL	1
#define SFX_DEATH	2
#define SFX_EGG		3
#define SFX_FLAP	4
#define SFX_LAVA	5
#define SFX_LIFE	6
#define SFX_RESPAWN	7
#define SFX_BOUNCE	8
#define SFX_DISSOLVE	9
*/

#define SND_FLAP_UP		0
#define SND_FLAP_DOWN		1
#define SND_SKID_LOOP		2
#define SND_SKID_END		3//TODO LANCE 2 pixels lower while skidding??
#define SND_RUN1		4
#define SND_RUN2		5
#define SND_FALL		6
#define SND_TREF		7
#define SND_CRE			8
#define SND_BIRD_KILL		9
#define SND_EGG_COLLECT_GROUND	10
#define SND_EGG_COLLECT_AIR	11
#define SND_PTERO_SCREAM  	12
#define SND_NEW_GAME		13
#define SND_DISSOLVE		14
#define PATCH_COUNT		15
const u8 respawn_delay[] PROGMEM = { 48, 40, 32, 24 };
const u8 sfx_priority[] PROGMEM = { 0, 185, 100, 1, 99, 200, 180, 190,};

#define CURSOR_TILE	1
#define SPACE_TILE	0

#define ANIM_WALK 16
#define ANIM_SKID  0
#define ANIM_FLY  48
#define ANIM_DEAD 64

#define ANIM_FLIP 8
#define ANIM_FRAME 16

#define FRAC_BITS	8UL//8:8

const u8 default_eeprom_data[] PROGMEM = {
'D','B','D',0x00,0x13,0x88,
'U','Z','E',0x00,0x12,0x88,
'R','Y','7',0x00,0x11,0x88,
'A','T','L',0x00,0x10,0x88,
'M','S','J',0x00,0x0F,0x88,
};

//wave actions
#define WACTION_NULL		0
#define WACTION_INTRO		1//BUZZARD BAIT!, full bridge, no lava
#define WACTION_RAISE_LAVA	2//raise to normal lava height
#define WACTION_BURN_BRIDGE	4//normal lava height, burn bridge
#define WACTION_PLAT1		8
#define WACTION_PLAT2		16
#define WACTION_PLAT3		32
#define WACTION_PLAT5		64
#define WACTION_SURVIVAL	128

#define PLAT1_X	0
#define PLAT1_Y	8
#define PLAT2_X	9
#define PLAT2_Y	9
#define PLAT3_X	SCREEN_TILES_H-4
#define PLAT3_Y	8
#define PLAT4_X	0
#define PLAT4_Y	15
#define PLAT5_X	11
#define PLAT5_Y	17
#define PLAT6_X	23
#define PLAT6_Y	14
#define PLAT7_X	5
#define PLAT7_Y	SCREEN_TILES_V-2

#define BRIDGE_TILES_W	5
#define BRIDGE_WIDTH	BRIDGE_TILES_W*TILE_WIDTH
#define BRIDGEL_X	0
#define BRIDGER_X	SCREEN_TILES_H-(1+BRIDGE_TILES_W)
#define BRIDGE_Y	PLAT7_Y

u8 wave_action;
u8 wave_action_timer;
u8 num_humans;
const u8 wave_actions[] PROGMEM = {
WACTION_NULL,			//wave 0 not used...
WACTION_INTRO,			//wave 1(WELCOME TO JOUST,BUZZARD BAIT!)
WACTION_RAISE_LAVA|
WACTION_SURVIVAL,		//wave 2(SURVIVAL WAVE)
WACTION_BURN_BRIDGE,		//wave 3(---)
WACTION_NULL,			//wave 4(---)
WACTION_NULL,			//wave 5(EGG WAVE)
WACTION_PLAT2,			//wave 6(---)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_SURVIVAL,	//wave 7(SURVIVAL WAVE)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3,			//wave 8(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3,			//wave 9(---)
WACTION_NULL,			//wave 10(EGG WAVE)
WACTION_NULL,			//wave 11(---)
WACTION_PLAT5|WACTION_SURVIVAL,	//wave 12(SURVIVAL WAVE)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5,	//wave 13(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5,	//wave 14(---)
WACTION_NULL,			//wave 15(EGG WAVE)
WACTION_NULL,			//wave 16(---)
WACTION_NULL|WACTION_SURVIVAL,	//wave 17(SURVIVAL WAVE)
WACTION_NULL,			//wave 18(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_NULL,			//wave 19(---)
WACTION_NULL,			//wave 20(EGG WAVE)
WACTION_PLAT1|WACTION_PLAT3,	//wave 21(---)
WACTION_PLAT1|WACTION_PLAT3|
WACTION_SURVIVAL,		//wave 22(SURVIVAL WAVE)
WACTION_PLAT1|WACTION_PLAT3|
WACTION_PLAT5,			//wave 23(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT1|WACTION_PLAT3|
WACTION_PLAT5,			//wave 24(---)
WACTION_NULL,			//wave 25(EGG WAVE)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5,	//wave 26(---)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5|
WACTION_SURVIVAL,		//wave 27(SURVIVAL WAVE)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5,	//wave 28(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5,	//wave 29(---)
WACTION_NULL,			//wave 30(EGG WAVE)
WACTION_NULL,			//wave 31(---)
WACTION_NULL|WACTION_SURVIVAL,	//wave 32(SURVIVAL WAVE)
WACTION_PLAT2,			//wave 33(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT2,			//wave 34(---)
WACTION_NULL,			//wave 35(EGG WAVE)
WACTION_PLAT5,			//wave 36(---)
WACTION_PLAT5|WACTION_SURVIVAL,	//wave 37(SURVIVAL WAVE)
WACTION_PLAT2|WACTION_PLAT5,	//wave 38(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT2|WACTION_PLAT5,	//wave 39(---)
WACTION_NULL,			//wave 40(EGG WAVE)
WACTION_PLAT1|WACTION_PLAT3,	//wave 41(---)
WACTION_PLAT1|WACTION_PLAT3|
WACTION_PLAT5|WACTION_SURVIVAL,	//wave 42(SURVIVAL WAVE)
WACTION_PLAT1|WACTION_PLAT3|
WACTION_PLAT5,			//wave 43(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT1|WACTION_PLAT2|
WACTION_PLAT3|WACTION_PLAT5,	//wave 44(---)
WACTION_NULL,			//wave 45(EGG WAVE)
WACTION_NULL,			//wave 46(---)
WACTION_NULL|WACTION_SURVIVAL,	//wave 47(SURVIVAL WAVE)
WACTION_NULL,			//wave 48(BEWARE OF THE "UNBEATABLE?" PTERODACTYL)
WACTION_PLAT5,			//wave 49(---)
};

const u8 level_data[] PROGMEM = {
//bounders,hunters,shadow lords,
0,0,0,	//wave 0 not used
3,0,0,	//wave 1
4,0,0,	//wave 2
5,0,0,	//wave 3
5,0,0,	//wave 4
7,0,0,	//wave 5(egg wave)
5,0,0,	//wave 6
5,1,0,	//wave 7
5,1,0,	//wave 8
5,1,0,	//wave 9
7,0,0,	//wave 10(egg wave)
5,2,0,	//wave 11
5,2,0,	//wave 12
5,2,0,	//wave 13
5,2,0,	//wave 14
4,3,0,	//wave 15(egg wave)
4,3,0,	//wave 16
3,4,0,	//wave 17
3,4,0,	//wave 18
3,4,0,	//wave 19
2,4,1,	//wave 20(egg wave)2 pterodactyl
2,4,1,	//wave 21
2,4,1,	//wave 22
2,4,1,	//wave 23
2,4,1,	//wave 24
1,4,2,	//wave 25(egg wave)
1,4,2,	//wave 26
1,4,2,	//wave 27
1,4,2,	//wave 28
1,4,2,	//wave 29
0,4,3,	//wave 30(egg wave)
0,4,3,	//wave 31
0,4,3,	//wave 32
0,4,3,	//wave 33
0,4,3,	//wave 34
0,3,4,	//wave 35(egg wave)
0,3,4,	//wave 36
0,3,4,	//wave 37
0,3,4,	//wave 38
0,3,4,	//wave 39
0,3,4,	//wave 40(egg wave)
0,2,5,	//wave 41
0,2,5,	//wave 42
0,2,5,	//wave 43
0,2,5,	//wave 44
0,2,5,	//wave 45(egg wave)
0,0,7,	//wave 46
//all other waves as 46...
};

#define SCORE_DEATH		5
#define SCORE_BOUNDER		50
#define SCORE_HUNTER		75
#define SCORE_SHADOW_LORD	150
#define SCORE_PTERODACTYL	100
#define SCORE_SURVIVAL		300
#define SCORE_TEAM		300
#define SCORE_GLADIATOR		300
#define SCORE_EGG1		25
#define SCORE_EGG2		50
#define SCORE_EGG3		75
#define SCORE_EGG4		100
#define SCORE_EGG_AIR		50
#define SCORE_HUMAN		200
#define POINTS_NEW_BIRD		2000

const u8 enemy_points[] PROGMEM = {SCORE_BOUNDER, SCORE_HUNTER, SCORE_SHADOW_LORD, SCORE_PTERODACTYL};
#define SCORE_X_P1	PLAT7_X+5
#define SCORE_X_P2	SCORE_X_P1+11
#define SCORE_Y		PLAT7_Y+1

#define SURVIVE_X	2
#define SURVIVE_Y	PLAT7_Y-2

#define LIVES_X_P1	PLAT7_X+9
#define LIVES_X_P2	LIVES_X_P1+11
#define LIVES_Y		SCORE_Y

#define WAVE_X		(SCREEN_TILES_H/2)-5
#define WAVE_Y		PLAT2_Y-2

#define TYPE_P1			1
#define TYPE_P2			2
#define TYPE_P3			3
#define TYPE_P4			4
#define TYPE_BOUNDER		5
#define TYPE_HUNTER		6
#define TYPE_SHADOW_LORD	7
#define TYPE_EGG_BOUNDER	8//only exists during early egg waves(not spawned by enemy death)
#define TYPE_EGG_HUNTER		9//spawned by death of bounder
#define TYPE_EGG_SHADOW_LORD	10//spawned by death of >= hunter
#define TYPE_RIDER_BOUNDER	11//only exists during early egg waves
#define TYPE_RIDER_HUNTER	12
#define TYPE_RIDER_SHADOW_LORD	13
#define TYPE_PTERODACTYL	14
#define TYPE_RESCUER		15//enemy, players use their original slot
#define TYPE_EXPLOSION		16
#define TYPE_SCORE		17

#define BIRD_WIDTH	13
#define BIRD_HEIGHT	11
#define EGG_WIDTH	5
#define EGG_HEIGHT	6
#define RIDER_WIDTH	5
#define RIDER_HEIGHT	10
#define PTERO_WIDTH	23
#define PTERO_HEIGHT	12

#define FALL_SPEED		1UL<<FRAC_BITS
#define TROLL_PULL_SPEED	FALL_SPEED*2UL
#define MAX_FALL_SPEED		4096UL//(16<<8)
#define MAX_RISE_SPEED		1024UL//(4<<8)		
#define FLAP_THRUST		MAX_RISE_SPEED//after any flap, the bird is maxed out on rise speed..
#define MAX_H_SPEED		2048UL//(8<<8)
#define SKID_SPEED		MAX_H_SPEED/2
#define AIR_FRICTION		1UL<<(FRAC_BITS-1)
#define GROUND_FRICTION 	1<<FRAC_BITS
#define BOUNCE_NUMER		6UL
#define BOUNCE_DENOM		8UL//bounces swap the direction of y velocity with a 6/8 speed
#define LANCE_NUDGE_X_SPEED	24
#define LANCE_NUDGE_Y_SPEED	16
#define LANCE_SEP_X_DIST	
#define LANCE_SEP_Y_DIST	
#define EXPLODE_FRAME_TIME	20UL

#define HIT_LEFT	1
#define HIT_RIGHT	2
#define HIT_TOP		4
#define HIT_BOTTOM	8

#define STATE_UNUSED	0
#define STATE_RESPAWN	1
#define STATE_FLAP	2
#define STATE_FLAP_HELD	4
#define STATE_RIGHT	8
#define STATE_GROUND	16
#define STATE_SKID	32
#define STATE_HELD	64//#define STATE_SLAIN	64//for players, we don't give up the slot
#define STATE_SURVIVED	128
#define STATE_GAMEOVER	255

#define STATE_EGG_FALL		1
#define STATE_EGG_LAND		2
#define STATE_EGG_JIGGLE	4
#define STATE_EGG_HIT		128

#define STATE_SCORE_ACTIVE	1

#define AI_DISABLED	0
#define AI_PATROL	1
#define AI_CHASE	2
#define AI_DIVE		3
#define AI_ESCAPE	4
#define AI_RESCUE	5

const u8 ai_patrol_speed[] PROGMEM =	{  2,  3,  4,  5};
const u8 ai_chase_speed[]  PROGMEM =	{  3,  4,  5,  6};
const u8 ai_patrol_timeout[] PROGMEM =	{128, 96, 64, 32};
const u8 ai_dive_timeout[] PROGMEM =	{ 96, 80, 64, 48};
const u8 ai_engage_dist[]  PROGMEM =	{ 48, 40, 32, 24};
const u8 ai_flap_interval[] PROGMEM =	{ 64, 48, 32, 16};

#define MAX_ACTORS	8
#define NUM_BIRD_SPAWNS	4
#define NUM_EGG_SPAWNS	8
#define EGG_JIGGLE_RATE	24
#define EGG_JIGGLE_RAND	7

const u8 egg_hatch_times[] PROGMEM =	{ 36,  32, 24, 18, 12,  6,  3, 1 };//these are multiplied by 10
const u8 egg_jiggle_times[] PROGMEM =	{120, 100, 80, 60, 40, 20, 10, 4 };
const u8 egg_point_time[] PROGMEM = {25,50,75,100};
const u8 egg_point_val[] PROGMEM = { };

#define TILE_LAVA_LVL1	13
#define TILE_LAVA_LVL2	TILE_LAVA_LVL1+1
#define TILE_LAVA_LVL3	TILE_LAVA_LVL2+1
#define TILE_LAVA_LVL4	0x78//0x0D

#define TILE_LAVA_EDGE_L1
#define TILE_BRIDGE_MID		0x59

typedef struct actor_t{
	u8 type:6, team:2;
	u8 ftime:4, frame:4;
	u8 state, ai_state;
	u16 x,y;
	s16 xv,yv;//in the original xv is only 8bit??
	u8 flight_timer;//also hatch timer for eggs
	u8 ai_timer;//also jiggle timer for eggs
}actor_t;
u8 flap_timer;//used by all AI

struct actor_t actors[MAX_ACTORS];

typedef struct ctf_flag_t{
	u8 carrier;
}ctf_flag_t;
ctf_flag_t ctf_flags[2];

u8 game_flags = 0;
#define GF_P1_CTRL		1
#define GF_P2_CTRL		2
#define GF_P3_CTRL		4
#define GF_P4_CTRL		8
#define GF_MULTITAP_DETECTED	16
#define GF_INFINITE_LIVES	128

#define NUM_HIGH_SCORES 5

#define FLAME_L_X	2
#define FLAME_R_X	SCREEN_TILES_H-3
#define FLAME_Y		SCREEN_TILES_V-2

#define TROLL_Y_LIMIT	(PLAT4_Y*8)+24
#define TROLL_XL_LIMIT	(PLAT7_X*8)-20
#define TROLL_XR_LIMIT	((PLAT7_X+22)*8)+20
#define TROLL_STEP_TIME	30
#define LAVA_Y		(PLAT7_Y*8)+12
#define LAVA_Y_SINK	(PLAT7_Y*8)-2	//point at which lava is inescapable

u8 troll_target;
u8 troll_timer;


static void LoadRamTilesP(u16 roff, u16 len, const char *d);
static void DrawBG();
static void Intro();
static u8 CheckHighScore(u32 score);
static void AddHighScore(u32 score, u8 *initials);
static void Score(u8 p, u16 val);
static void ResetSprites();
static void RestoreClearRamTiles();
static void SetSprite(u8 x, u8 y, u8 t, u8 f);
static void UpdateTroll();
static void HighScores();
static void SoundTest();
static u8 TitleScreen();
//static void UpdateEgg(u8 i);
static u8 FindSlot();
//static u8 UpdateBirds(u8 i, u16 pad);
static u8 UpdateActors();
static void SpawnBird(u8 i);
static void SpawnEggBird(u8 i);
static void SpawnEggPlat();
static void NextLevel();
static void ResetActors(u8 s);
static u8 ActorOverlap(u8 a1, u8 w1, u8 h1, u8 a2, u8 w2, u8 h2);
static u8 Spawn(u8 type);
static void DrawBird(u8 x, u8 y, u8 t, u8 f, u8 o);

const u8 bird_spawn_points[NUM_BIRD_SPAWNS*2] PROGMEM = {
((PLAT2_X+2)*8),((PLAT2_Y-2)*8),
((PLAT4_X+2)*8),((PLAT4_Y-2)*8),
((PLAT5_X+2)*8),((PLAT5_Y-2)*8),
((PLAT7_X+8)*8),((PLAT7_Y-2)*8),
};

const u8 egg_spawn_points[NUM_EGG_SPAWNS*2] PROGMEM = {
((PLAT1_X+2)*8),((PLAT1_Y-1)*8),
((PLAT2_X+2)*8),((PLAT2_Y-1)*8),
((PLAT2_X+7)*8),((PLAT2_Y-1)*8),
((PLAT5_X+4)*8),((PLAT5_Y-1)*8),
((PLAT6_X+6)*8),((PLAT6_Y+0)*8),
((PLAT7_X+4)*8),((PLAT7_Y-1)*8),
((PLAT7_X+9)*8),((PLAT7_Y-1)*8),
};

u8 wave;
u8 wave_timer;

const u16 sound_test_code[] PROGMEM = { BTN_DOWN, BTN_UP, BTN_LEFT, BTN_LEFT, BTN_A, BTN_RIGHT, BTN_DOWN };
const u16 konami_code[] PROGMEM = { BTN_UP, BTN_UP, BTN_DOWN, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_LEFT, BTN_RIGHT, BTN_B, BTN_A };
u8 sprite_count;
u8 round_ticks;
u16 egg_timer;// Timer so that eggs stop spawning after a certain time
#define EGG_LIMIT 900*4

u8 lives[MAX_PLAYERS];
u8 eggs [MAX_PLAYERS];
u32 score[MAX_PLAYERS];

#define GS_WAVE_SURVIVED	1

u8 game_state;

u8 pad[MAX_PLAYERS];
u8 oldpad[MAX_PLAYERS];

u16 demo_pos = 0xFFFF;
u8 demo_action = 0xFF;
u8 demo_action_len = 0;
static void DemoPlay();
static u8 DemoRead();
#if (DEMO_RECORD == 1)
static void DemoWrite(u8 d);
#endif

