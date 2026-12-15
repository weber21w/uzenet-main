#include <avr/io.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <bootlib.h>
#include <spiram.h>

#include "data/patches.inc"//TODO REMOVE THIS...
#include "data/tiles.inc"
#include "data/sprites.inc"

#define JNB_REQUIRED_RAM	128UL*1024UL
#define JNB_MASTER_VOLUME	255
#define MAX_PLAYERS		4
#define MAX_OBJECTS		4
u8 game_state = 0;

#define GS_SOUND_FADE_IN	1
#define GS_NET_GAME		2
#define GS_IS_SERVER		4

#define JNB_INETPORT 11111

void tellServerPlayerMoved(u8 playerid, u8 movement_type, u8 newval);
#define MOVEMENT_LEFT  1
#define MOVEMENT_RIGHT 2
#define MOVEMENT_UP    3

#define OBJ_SPRING	0
#define OBJ_SPLASH	1
#define OBJ_SMOKE	2
#define OBJ_YEL_BUTFLY	3
#define OBJ_PINK_BUTFLY	4
#define OBJ_FUR		5
#define OBJ_FLESH	6
#define OBJ_FLESH_TRACE	7

#define SFX_JUMP	0
#define SFX_LAND	1
#define SFX_DEATH	2
#define SFX_SPRING	3
#define SFX_SPLASH	4

#define BAN_VOID	0
#define BAN_SOLID	1
#define BAN_WATER	2
#define BAN_ICE		3
#define BAN_SPRING	4

#define STATE_DIR		1
#define STATE_LEFT		2
#define STATE_UP		4
#define STATE_RIGHT		8
#define STATE_JUMP_READY	16
#define STATE_IN_WATER		32
#define STATE_DEAD		64
#define STATE_LOCAL		128//player is controlled locally(network prediction..)
//#define STATE_ENABLED		128

#define STOMP_BOUNCE_UP         (-180000L)
#define JETPACK_MAX_UP          (-400000L)
#define JUMP_GROUND             (-280000L)
#define JUMP_WATER              (-196608L)
#define X_ACCEL_RUN              12288L
#define X_ACCEL_BRAKE            16384L
#define X_ACCEL_ICE_FAST          1024L
#define X_ACCEL_ICE_SLOW           768L
#define X_SPEED_MAX              98304L
#define VOL_STEP                (JNB_MASTER_VOLUME/60u)

#define ANIM_RUN_TICKS	2
#define ANIM_FIRST_RUN_FRAME	0
#define ANIM_NUM_RUN_FRAMES	4
#define ANIM_FIRST_JUMP_FRAME	ANIM_FIRST_RUN_FRAME+ANIM_NUM_RUN_FRAMES
#define ANIM_NUM_JUMP_FRAMES	1
#define ANIM_FIRST_FLOAT_FRAME	ANIM_FIRST_JUMP_FRAME+ANIM_NUM_JUMP_FRAMES
#define ANIM_NUM_FLOAT_FRAMES	1	
#define ANIM_FIRST_FALL_FRAME	ANIM_FIRST_FLOAT_FRAME+ANIM_NUM_FLOAT_FRAMES
#define ANIM_NUM_FALL_FRAMES	2
#define ANIM_FIRST_DEAD_FRAME	ANIM_FIRST_FALL_FRAME+ANIM_NUM_FALL_FRAMES
#define ANIM_NUM_DEAD_FRAMES	1

typedef struct{
	u8 bumps;
	u8 bumped[JNB_MAX_PLAYERS];
	u32 x, y;
	u32 x_add, y_add;
	u8 state;
	u8 pad, last_pad;
	u8 frame:4, frame_ticks:4;
}player_t;

#define OSTATE_UNUSED	0
#define OSTATE_USED	1
#define OSTATE_READY	2
#define OSTATE_LEFT	4

typedef struct{
	int state, type;
	s32 x, y;
	s32 x_add, y_add;
	s32 x_acc, y_acc;
	u8 frame:4, ticks:4;
}object_t;

static void init();
static void collision_check();
static void kill_player(u8 c1, u8 c2);
static void steer_players();
static void player_x_move(u8 c1, s8 dir);
static void position_player(int p);
static void add_object(u8 type, int x, int y, int x_add, int y_add, int anim, int frame);
static void update_objects();
static u8 init_level(u8 level);
static u8 add_pob(int page, int x, int y, int image, gob_t *pob_data);

player_t player[MAX_PLAYERS];
object_t objects[MAX_OBJECTS];

u8 player_enabled : 4 = 0b00000001;
u8 bot_enabled : 4 = 0b0000111;
u8 teams;
#define GET_TEAM(p)	((u8)((teams >> ((p)*2)) & 0x3))
#define SET_TEAM(p,t) do {                                           \
    u8  _sh   = (u8)((p) << 1);      /* (p)*2 bit offset */          \
    u16 _mask = (u16)(0x3u << _sh);  /* two-bit field mask */        \
    teams = (u16)((teams & (u16)~_mask) |                            \
                  (((u16)(t) & 0x3u) << _sh));                       \
}while(0)

#define MAP_W 22
#define MAP_H 17
#define MAP_TILE(px, py) \
  ((((px)>>4)<0 || ((px)>>4)>=MAP_W || ((py)>>4)<0 || ((py)>>4)>=MAP_H) ? \
   BAN_VOID : pgm_read_byte(&ban_map[(py)>>4][(px)>>4]))

static inline u8 BAN_RC(u8 row, u8 col){//read by row/col(tile coordinates)
	if(row >= BAN_H || col >= BAN_W) return BAN_VOID;
	return pgm_read_byte(&ban_map[row][col]);
}

static inline u8 BAN_PX(s16 px, s16 py){//read by pixels
	if(px < 0 || py < 0) return BAN_VOID;
	return BAN_RC((u8)(py>>4), (u8)(px>>4));
}

static inline u8 BAN_FX(s32 fx, s32 fy){//read by 16.16
	return BAN_PX((s16)(fx>>16), (s16)(fy>>16));
}


const u8 ban_map[MAP_H][MAP_W] PROGMEM = {
	{1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0},
	{1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1},
	{1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
	{1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 1},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1},
	{1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 1, 0, 0, 0, 0, 0, 0, 0, 1},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1},
	{1, 0, 1, 1, 1, 1, 0, 0, 0, 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1},
	{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
	{1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1},
	{2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0, 0, 0, 1, 3, 3, 3, 1, 1, 1},
	{2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}
};


#define BM(x,y) pgm_read_byte(&ban_map[(y) >> 4][(x) >> 4])
#define GET_BAN_MAP_IN_WATER(s1, s2) (BM((s1), ((s2) + 7)) == BAN_VOID || BM(((s1) + 15), ((s2) + 7)) == BAN_VOID) && (BM((s1), ((s2) + 8)) == BAN_WATER || BM(((s1) + 15), ((s2) + 8)) == BAN_WATER)

struct{
	u8 num_frames;
	u8 restart_frame;
	struct{
		u8 image;
		u8 ticks;
	}frame[10];
}object_anims[8] = {
//TODO
};

u8 cheats = 0;
#define CHEAT_POGOSTICK	1
#define CHEAT_GRAVITY	2
#define CHEAT_JETPACK	4

s8 client_player_num = -1;


static u8 rr_frame = 0;
#define MAX_WAYPOINTS      64     // adjust for level size
#define BOT_FRAME_SKIP      3      // round-robin, 0=all tick every frame, 3=1/3rd tick per frame

#define BOT_BTN_MASK        (BTN_LEFT | BTN_RIGHT | BTN_UP)

typedef struct{
	u8 aggression;   // chance of chasing player vs. patrolling (0-255)
	u8 jumpiness;    // chance of attempting a jump at waypoint (0-255)
	u8 roam_bias;    // probability to choose "non-optimal" branch (0-255)
	u8 delay_min;    // minimum reaction delay frames (0-15)
	u8 delay_max;    // maximum reaction delay frames (0-15)
}bot_profile_t;

typedef struct{
	u8 personality;
	u8 fighting	: 1;
	u8 stuck	: 1;
	u8 delay	: 6;

	u8 current_wp;
	u8 target_wp;
	u8 stuck_timer;
}bot_state_t;

typedef struct{
	s16 x;
	s16 y;
	u8 branch_count;
	u8 next_wps[3];
	u8 weights[3];
}waypoint_t;

static void bot_init();
static void bot_update(u8 idx);
static void bot_reset(u8 idx);
static inline u8 bot_get_delay(const bot_profile_t *p);
static inline u8 bot_next_waypoint(const waypoint_t *wp);

#define BOT_FIGHT_RADIUS_SQ 1600

#define BOT_READ_WORD(addr)   (pgm_read_word(&(addr)))
#define BOT_READ_BYTE(addr)   (pgm_read_byte(&(addr)))

bot_state_t bots[MAX_PLAYERS];

static const bot_profile_t bot_profiles[] PROGMEM = {
	// aggression, jumpiness, roam_bias, delay_min, delay_max
	{ 220, 180,  40, 1, 3 },   // Default: balanced but aggressive
	{ 150, 220,  80, 2, 5 },   // Jumper: likes risky jumps, less chasing
	{ 255, 100,  10, 0, 2 },   // Hunter: always seeks players, low delay
	{ 120, 100, 200, 4, 8 }    // Wanderer: prefers random exploration
};

static const u8 bot_rr_table[MAX_PLAYERS] PROGMEM = {
	0 % (BOT_FRAME_SKIP + 1),
	1 % (BOT_FRAME_SKIP + 1),
	2 % (BOT_FRAME_SKIP + 1),
	3 % (BOT_FRAME_SKIP + 1),
};

#define WP1(X,Y,N0,W0)                            { (s16)(X), (s16)(Y), 1, { (u8)(N0), 0, 0 }, { (u8)(W0), 0, 0 } }
#define WP2(X,Y,N0,N1,W0,W1)                      { (s16)(X), (s16)(Y), 2, { (u8)(N0), (u8)(N1), 0 }, { (u8)(W0), (u8)(W1), 0 } }
#define WP3(X,Y,N0,N1,N2,W0,W1,W2)                { (s16)(X), (s16)(Y), 3, { (u8)(N0), (u8)(N1), (u8)(N2) }, { (u8)(W0), (u8)(W1), (u8)(W2) } }
#define WP_SELFIDX(I,X,Y)                         { (s16)(X), (s16)(Y), 1, { (u8)(I), 0, 0 }, { 255, 0, 0 } }

#define W_FWD  180
#define W_BACK 75
#define W_UP   50
#define W_DOWN 50

// ---- Waypoints --------------------------------------------------------------
const waypoint_t waypoints[MAX_WAYPOINTS] PROGMEM = {
	/*  0 */ WP2(  16,224,  1, 7,  W_FWD, W_BACK),      // ground loop start (left)
	/*  1 */ WP2(  64,224,  2, 0,  W_FWD, W_BACK),
	/*  2 */ WP3( 112,224,  3, 1, 10,  140, 60, W_UP),  // branch up to mid-left (10)
	/*  3 */ WP3( 160,224,  4, 2,  8,  150, 60, W_UP),  // branch up to mid-center (8)
	/*  4 */ WP2( 208,224,  5, 3,  W_FWD, W_BACK),
	/*  5 */ WP3( 256,224,  6, 4, 14,  150, 60, W_UP),  // branch up to mid-right (14)
	/*  6 */ WP2( 304,224,  7, 5,  W_FWD, W_BACK),
	/*  7 */ WP2( 336,224,  0, 6,  W_FWD, W_BACK),      // ground loop end (right -> back to 0)

	// Mid platform band (~y=176). These connect to ground via their parents above.
	/*  8 */ WP3( 160,176,  9,  3, 13,  140, W_DOWN, W_UP), // center mid: right, drop to 3, up to top (13)
	/*  9 */ WP3( 208,176, 14,  8, 11,  130, 60, W_UP),     // right mid: go further right (14), back (8), up (11)
	/* 10 */ WP3( 112,176,  8,  2, 12,  130, W_DOWN, W_UP), // left mid: to center (8), drop (2), up (12)
	/* 11 */ WP2( 208,128, 13,  9,  150, W_BACK),           // upper-right connector -> top center (13)
	/* 12 */ WP2( 112,128, 13, 10,  150, W_BACK),           // upper-left connector  -> top center (13)

	// Top route (~y=80). Tiny crossbar; can drop to 8/10 via 11/12.
	/* 13 */ WP3( 160, 80, 12, 11, 15,  80, 80, 95),        // meetpoint: left (12), right (11), to far top (15)
	/* 14 */ WP2( 304,176,  9,  5,  W_BACK, W_DOWN),        // mid-right outpost: mostly head back or drop
	/* 15 */ WP2( 288, 80, 13, 16,  W_BACK, 100),           // far top right → tiny top chain
	/* 16 */ WP2( 224, 80, 15, 13,  W_BACK, W_BACK),        // link back toward center top

	// ---- Fill the rest with safe self-loops near walkable ground (x=16,y=224) ----
	/* 17 */ WP_SELFIDX(17, 16,224),
	/* 18 */ WP_SELFIDX(18, 16,224),
	/* 19 */ WP_SELFIDX(19, 16,224),
	/* 20 */ WP_SELFIDX(20, 16,224),
	/* 21 */ WP_SELFIDX(21, 16,224),
	/* 22 */ WP_SELFIDX(22, 16,224),
	/* 23 */ WP_SELFIDX(23, 16,224),
	/* 24 */ WP_SELFIDX(24, 16,224),
	/* 25 */ WP_SELFIDX(25, 16,224),
	/* 26 */ WP_SELFIDX(26, 16,224),
	/* 27 */ WP_SELFIDX(27, 16,224),
	/* 28 */ WP_SELFIDX(28, 16,224),
	/* 29 */ WP_SELFIDX(29, 16,224),
	/* 30 */ WP_SELFIDX(30, 16,224),
	/* 31 */ WP_SELFIDX(31, 16,224),
	/* 32 */ WP_SELFIDX(32, 16,224),
	/* 33 */ WP_SELFIDX(33, 16,224),
	/* 34 */ WP_SELFIDX(34, 16,224),
	/* 35 */ WP_SELFIDX(35, 16,224),
	/* 36 */ WP_SELFIDX(36, 16,224),
	/* 37 */ WP_SELFIDX(37, 16,224),
	/* 38 */ WP_SELFIDX(38, 16,224),
	/* 39 */ WP_SELFIDX(39, 16,224),
	/* 40 */ WP_SELFIDX(40, 16,224),
	/* 41 */ WP_SELFIDX(41, 16,224),
	/* 42 */ WP_SELFIDX(42, 16,224),
	/* 43 */ WP_SELFIDX(43, 16,224),
	/* 44 */ WP_SELFIDX(44, 16,224),
	/* 45 */ WP_SELFIDX(45, 16,224),
	/* 46 */ WP_SELFIDX(46, 16,224),
	/* 47 */ WP_SELFIDX(47, 16,224),
	/* 48 */ WP_SELFIDX(48, 16,224),
	/* 49 */ WP_SELFIDX(49, 16,224),
	/* 50 */ WP_SELFIDX(50, 16,224),
	/* 51 */ WP_SELFIDX(51, 16,224),
	/* 52 */ WP_SELFIDX(52, 16,224),
	/* 53 */ WP_SELFIDX(53, 16,224),
	/* 54 */ WP_SELFIDX(54, 16,224),
	/* 55 */ WP_SELFIDX(55, 16,224),
	/* 56 */ WP_SELFIDX(56, 16,224),
	/* 57 */ WP_SELFIDX(57, 16,224),
	/* 58 */ WP_SELFIDX(58, 16,224),
	/* 59 */ WP_SELFIDX(59, 16,224),
	/* 60 */ WP_SELFIDX(60, 16,224),
	/* 61 */ WP_SELFIDX(61, 16,224),
	/* 62 */ WP_SELFIDX(62, 16,224),
	/* 63 */ WP_SELFIDX(63, 16,224),
};

static u16 lfsr_state = 0;
static inline void lfsr_seed(u16 s);
static inline u8 lfsr_rand8();

#define RAND8()        lfsr_rand8()
#define RAND16()       ((u16)(((u16)lfsr_rand8()<<8) | lfsr_rand8()))
#define RAND_RANGE(N)  ((u8)((u16)RAND8() * (u8)(N) >> 8))   // 0..N-1

#define ABS16(a) ((a)<0?-(a):(a))
#define BOT_FIGHT_TAXI 72   //~1.5× old Euclidean radius