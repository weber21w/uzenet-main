/*
 *  Astro Stacker
 *  Lee Weber 2017
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/

#include <stdbool.h>
#include <avr/io.h>
#include <stdlib.h>
#include <math.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <uzebox.h>

//external data
#include "data/tiles.inc"
#include "data/sprites.inc"
#include "data/maps.inc"

/* Mode 3 tile indices are one byte. RAM tiles occupy 0..RAM_TILES_COUNT-1
 * and ROM tiles follow them. Unused indices at the top of the 8-bit range are
 * harmless; only overflow beyond 255 is invalid. */
#define ASTROSTACK_ROM_TILE_COUNT (NUM_BLOCK_TILES + NUM_GRID_TILES + NUM_BIGFONT_TILES + NUM_TITLE_TILES + NUM_SCORE_DIGIT_TILES)
#if (RAM_TILES_COUNT + ASTROSTACK_ROM_TILE_COUNT) > 256
#error Astrostack RAM + ROM tile tables exceed the 8-bit Mode 3 tile index space
#endif

#ifdef ASTROSTACK_ENABLE_AUDIO
#include "data/patches.inc"
#include "data/music.inc"
/* Track is a MIDI-engine type and does not exist in the EX STREAM build. */
extern void TriggerCommon(Track* track,u8 patch,u8 volume,u8 note);
#endif
extern unsigned char ram_tiles[];

static void DrawBigChar(u8 x, u8 y, u8 c);
static void DrawBigString(u8 x, u8 y, const char *str);
static void DrawHudDigit(u8 x, u8 y, u8 digit);
static void DrawWell(u8 t);
static void ResetSprites();

static u8 TitleScreen();
#ifdef ASTROSTACK_AUDIO_DIAGNOSTICS
static void AudioDiagnosticsScreen(void);
#endif
static void VsyncHook();
static void FillScreenPattern();
static void DrawRectangle(u8 x, u8 y, u8 w, u8 h, u8 t);
static void DrawFrame(u8 x, u8 y, u8 w, u8 h);
static void DrawBlock(int8_t x, int8_t y, u8 b);
static void FillVram(u8 t);
static void DrawPreview(u8 i);
static void DrawScreen();
static void DrawScored(u8 i);
static void UndrawScored(u8 i);

static inline s16 clamp_s16(int32_t x);
static inline u8 AIDangerCheck(u8 pawn);
static inline u8 AIWellDanger(u8 i);
static s16 AIShapeScore(u8 i);
static void AINextMove(u8 i);
static s16 AISimulateMove(u8 i, u8 m);
static s16 AIScoreTwoPly(u8 i, u8 m1, u8 m2);
static u8 AIApplyAndSettle(u8 i, u8 useNext, u8 column, u8 rotation);
static void AICompactWell(u8 i);
static void AIAddChainStars(u8 i, u8 chain);
static void ProcessAI();

#define AS_MASTER_VOLUME 192
/* Keep the kernel master fixed so TriggerFx() remains at full requested FX
 * strength.  Music-only ducking uses the MIDI expression field on channels
 * 0-3; the shipped songs do not contain expression-controller events.
 */
#define AS_MUSIC_TRACKS 4
#define AS_MUSIC_EXPRESSION_FULL 255
#define AS_MUSIC_EXPRESSION_DUCKED 168
#define AS_DUCK_RECOVER_STEP 12

#define AS_MUSIC_NONE  0
#define AS_MUSIC_TITLE 1
#define AS_MUSIC_GAME  2

#define AS_SFX_NONE      255
#define AS_SFX_FIRST     32
#define AS_SFX_LAST      52
/* Patch routing for one-shot gameplay cues. Patches 32-52 are
 * Astrostack-specific type-2 patches routed to the optional fifth mixer
 * channel. Scoring cues occupy one contiguous arithmetic range: chain/score
 * 1 through 9 use patches 32-40 and every chain >=10 uses patch 41.
 * Remaining one-shot effects follow the scoring block. Every stream ends with
 * PC_NOTE_CUT so channel 5 cannot retain stale PLAYING/PRIORITY state.
 */
#define AS_SFX_SCORE_FIRST 32
#define AS_SFX_SCORE_LAST  41
#define AS_SFX_SCORE_10PLUS 41

#define AS_SFX_MOVE      42
#define AS_SFX_MENU      42
#define AS_SFX_GO        43
#define AS_SFX_DROP      44
#define AS_SFX_LOSS      45
#define AS_SFX_BOMB      46
#define AS_SFX_REJECT    47
#define AS_SFX_ROTATE    48
#define AS_SFX_SELECT    49
#define AS_SFX_READY     50
#define AS_SFX_COUNTDOWN 51
#define AS_SFX_LOCK      52

#define AS_SFX_PRIO_MOVE      1
#define AS_SFX_PRIO_MENU      2
#define AS_SFX_PRIO_ROTATE    3
#define AS_SFX_PRIO_LOCK      4
#define AS_SFX_PRIO_DROP      5
#define AS_SFX_PRIO_SELECT    6
#define AS_SFX_PRIO_READY     7
#define AS_SFX_PRIO_SCORE     7
#define AS_SFX_PRIO_CHAIN     8
#define AS_SFX_PRIO_BOMB      9
#define AS_SFX_PRIO_GO        10
#define AS_SFX_PRIO_REJECT    11
#define AS_SFX_PRIO_LOSS      12

#define AS_SFX_VOL_MOVE      144
#define AS_SFX_VOL_MENU      168
#define AS_SFX_VOL_ROTATE    176
#define AS_SFX_VOL_LOCK      192
#define AS_SFX_VOL_DROP      224
#define AS_SFX_VOL_SELECT    200
#define AS_SFX_VOL_READY     208
#define AS_SFX_VOL_COUNTDOWN 196
#define AS_SFX_VOL_SCORE     208
#define AS_SFX_VOL_CHAIN     232
#define AS_SFX_VOL_CHAIN_BIG 255
#define AS_SFX_VOL_BOMB      255
#define AS_SFX_VOL_GO        255
#define AS_SFX_VOL_REJECT    224
#define AS_SFX_VOL_LOSS      255

#define AS_COOLDOWN_MOVE   4
#define AS_COOLDOWN_ROTATE 3
#define AS_COOLDOWN_REJECT 8
#define AS_COOLDOWN_CHAIN  3
#define AS_COOLDOWN_CHAIN_BIG 5
#define AS_COOLDOWN_LOCK   2

/* One-shot channel-5 occupancy in video frames. Short semantic cues match
 * their patch's actual PC_NOTE_CUT time; long dramatic cues use bounded
 * protection windows so result/menu input does not remain blocked for their
 * entire tail. Higher-priority events may still interrupt lower priorities.
 */
#define AS_FX_BUSY_MOVE      3
#define AS_FX_BUSY_MENU      3
#define AS_FX_BUSY_ROTATE    6
#define AS_FX_BUSY_LOCK      4
#define AS_FX_BUSY_DROP      7
#define AS_FX_BUSY_SELECT    6
#define AS_FX_BUSY_READY     8
#define AS_FX_BUSY_COUNTDOWN 7
#define AS_FX_BUSY_SCORE     7
#define AS_FX_BUSY_CHAIN     10
#define AS_FX_BUSY_CHAIN_BIG 14
#define AS_FX_BUSY_BOMB      14
#define AS_FX_BUSY_GO        15
#define AS_FX_BUSY_REJECT    8
#define AS_FX_BUSY_LOSS      50

#define AS_DUCK_BOMB       16
#define AS_DUCK_LOSS       50
#define AS_DUCK_SCORE      4
#define AS_DUCK_CHAIN      10
#define AS_DUCK_CHAIN_BIG  14
#define AS_DUCK_GO         6
#define AS_DUCK_DROP       8

#define MAX_PLAYERS	2

#define WELL_WIDTH	6
#define WELL_HEIGHT	(12+1)
#define WELL_SIZE	(WELL_WIDTH*WELL_HEIGHT)

/* Symmetric 256-pixel Mode 3 layout. The two 12-tile wells are centered with
 * a two-tile decorative channel between their frames. */
#define WELL_LEFT_X          2
#define WELL_RIGHT_X         18
#define WELL_FRAME_LEFT_X    1
#define WELL_FRAME_RIGHT_X   17
#define WELL_SCREEN_X(i)     ((i) ? WELL_RIGHT_X : WELL_LEFT_X)
#define WELL_FRAME_X(i)      ((i) ? WELL_FRAME_RIGHT_X : WELL_FRAME_LEFT_X)
#define WELL_X_DELTA         (WELL_RIGHT_X-WELL_LEFT_X)
#define PREVIEW_LEFT_X       6
#define PREVIEW_RIGHT_X      22
#define PREVIEW_SCREEN_X(i)  ((i) ? PREVIEW_RIGHT_X : PREVIEW_LEFT_X)

#define BLOCK_EMPTY	0
#define BLOCK_RED	1
#define BLOCK_GREEN	2
#define BLOCK_BLUE	3
#define BLOCK_GARBAGE	4
#define BLOCK_BOMB	5
#define BLOCK_STAR	6//7 and 8 are also animation frames
#define BLOCK_SKULL	9

#define HALFSTEP	32
#define SCORE		64

#define STATE_DISABLED			0//don't run logic for this player
#define STATE_AWAIT_READY		1//waiting for user to be ready
#define STATE_COUNT_DOWN		2//counting down before play
#define STATE_AWAIT_LOCK		4//waiting for pieces to lock, no player control
#define STATE_AWAIT_SCORE		5//scoring is happening, no player control until it is done
#define STATE_AWAIT_DUST		6//waiting for stars to finish dropping from the top
#define STATE_WON_GAME			9//game over, this player won. wait for the other player to finish losing, then wait for input to start a new game
#define STATE_LOST_GAME			10//game over, this player lost. do the skull well animation, sound effect, music, etc. then wait for input to start a new game
#define STATE_SPAWN_BLOCKS		11//put the preview blocks into the controllable blocks, then generate new preview blocks based on the player's LFSR(both players will always get the same block order)
#define STATE_MOVING			12//move the blocks around until they drop, then go to STATE_SET_BLOCKS
#define STATE_SCORING			13//find and mark all scores, go to STATE_SCORE_FLASHING if there were scores, otherwise go to STATE_CHAIN_END(if chain) or go to STATE_GARBAGE(if no chain)
#define STATE_SCORE_FLASHING	14//flash all scored blocks in the well for a time then clear them, if there was a bomb(s) go to STATE_BOMB, otherwise go to STATE_GRAVITY
#define STATE_GRAVITY			15//drop any block that can, once per tick. When nothing dropped, goto STATE_SCORING(which if a score happened, will keep coming back here until it doesn't)
#define STATE_CHAIN_END			16//drops stars into the well depending on the chain count. Then go to STATE_GRAVITY(which could lead to another score)
#define STATE_ADDED_CHAIN_END	17//the last star drop failed, end the chain count to break out of the loop. Go to STATE_GRAVITY
#define STATE_BOMB				18//explode all bombs in the well, once the state is over go to STATE_GRAVITY
#define STATE_SET_BLOCKS		19//set the player's controlled blocks into the well, then go to STATE_GRAVITY
#define STATE_GARBAGE			20//keep track of garbage we have sent, and add any garbage received from the opponent. Then go to STATE_SPAWN_BLOCKS.

#define SUBSTATE_PAUSE_MENU_CONTINUE	1//cursor is on "CONTINUE"
#define SUBSTATE_PAUSE_MENU_BACK		SUBSTATE_PAUSE_MENU_CONTINUE//legacy source compatibility
#define SUBSTATE_PAUSE_MENU_QUIT		2//cursor is on "QUIT"

#define INPUT_NULL			0
#define INPUT_DOWN			1
#define INPUT_LEFT			2
#define INPUT_RIGHT			4
#define INPUT_ROTATE_RIGHT	8//clockwise
#define INPUT_ROTATE_LEFT	16//counterclockwise
#define INPUT_START			32


#define SCORE_STATE_LENGTH	45
#define BOMB_STATE_LENGTH	45

#define MAX_PARTICLES	6

#define PARTICLE_STAR	0
#define PARTICLE_NORMAL_TIME	45

#ifdef ASTROSTACK_ENABLE_AUDIO
static inline void db(void){
	TriggerFx(0,255,1);
}
#else
static inline void db(void){
}
#endif
//network states

#define NET_GET_PAD
#define NET_SEND_LFSR
#define NET_GET_LFSR
 
typedef struct{
	u16 lfsr, rolling_lfsr;
	u8 spawn_pos;
	u8 state;
	u8 sub_state;
	u8 state_count;
	u8 x,y,r;//position of current piece
	u8 blocks[2];
	u8 next[2];
	u8 chain;
	u8 iteration_stars;
	u16 total_stars;
	u16 garbage_rx;//total garbage rows actually received/raised
	u16 garbage_tx;//total uncancelled garbage sent
	u16 garbage_pending;//queued incoming rows waiting to be raised
	u8 garbage_turn;//garbage processed this frame
	u8 piece_count;//used to add auto-garbage every other turn
	u8 added_chain;//whether or not this chain has been extended by falling stars
////	u8 input;//either game pad, demo data, or network data to be applied this tick
	u8 well[WELL_WIDTH*WELL_HEIGHT];
	u8 input_source;
	u16 checksum;//checksum of state, for network consistency verification
	u8 padState;
	u8 oldPadState;
	u8 latest_input_tick;//this is designed to roll over
	u8 network_state;
	u8 net_last_sync_spot;
	u16 tick;
}player_t;

player_t p[MAX_PLAYERS];

u8 sprite_count;
#define MAX_TURN_GARBAGE	3

#define MAX_AIS		1 /* Current modes support one CPU opponent (player 2). */
#define AI_SECONDARY_MOVES 8            /* Ranked fallback / danger candidates. */
#define AI_EXPERT_MOVES (WELL_WIDTH*4)  /* Exhaustive first-ply set for Expert. */
#define AI_DANGER_SECONDARY_MOVES AI_SECONDARY_MOVES
#define	AI_TICKS_PER_FRAME	2
#define AI_EXPERT_TICKS_PER_FRAME 4
#define AI_EXPERT_COUNTDOWN_TICKS 8
#define AI_NEG_INF  ((s16)-30000)   // "never choose this"
#define AI_MAX_SCORE ((s16) 30000)  // clamp ceiling for noisy tweaks
#define AI_DANGER_ROWS     3     // rows 1..3 (row 0 is invisible)
#define AI_DANGER_THR      8     // how many occupied cells across those rows is "danger"
#define AI_DANGER_BONUS    120   // reward for any immediate clear when dangerous
#define AI_DANGER_PENALTY  120   // penalty for NOT clearing when dangerous
#define AI_SCORE_WEIGHT   64    // immediate clears must dominate shape polish
#define AI_HEIGHT_WEIGHT  7
#define AI_TOTAL_WEIGHT   2
#define AI_HOLE_WEIGHT    18
#define AI_BUMP_WEIGHT    4
#define AI_TOP_WEIGHT     28
#define AI_BOMB_BONUS     24
#define AI_STAR_BONUS     2
#define AI_DIFFICULTY_EASY    0
#define AI_DIFFICULTY_NORMAL  2
#define AI_DIFFICULTY_HARD    5
#define AI_DIFFICULTY_EXPERT  8
#define AI_DEFAULT_DIFFICULTY AI_DIFFICULTY_NORMAL


typedef struct{
	u8 state;
	u8 iteration,iteration2,iteration3;
	s16 score[WELL_WIDTH*4];
	u8 pawn;//this is which player the AI is controlling
	u8 well[WELL_SIZE];
	u8 best[AI_SECONDARY_MOVES];
	u8 best_n;
	u8 target_rotation;
	u8 target_x;
	u8 wait;
	u8 difficulty;
	u8 padState;
}ai_t;

ai_t ai[MAX_AIS];

#define AI_MAX_DIFFICULTY	8
static const u8 AI_STEP_DELAY[AI_MAX_DIFFICULTY+1] PROGMEM = {36,30,24,18,15,12,6,3,1};

#define AI_IMPLEMENT_MOVE	4
#define AI_CALCULATE_MOVE	8
#define	AI_REFINE_MOVE		16
#define AI_WAIT_NEXT_MOVE	32
#define AI_WAIT_ROUND_START	64

u8 global_frame = 0;
typedef struct{
	u8 x,y;
	u8 time,type;
	
}particle_t;

particle_t particles[MAX_PARTICLES];


const u8 chain_star_count[] PROGMEM = {
0,2,4,5,6,12,12,12,12,12,12,12,12,12,12,12,0,0,
};

const u8 title_block_coords[] PROGMEM = {
2,1,//'A'
0,3,
4,3,
0,5,
2,5,
4,5,
0,7,
4,7,

9,1,//'S'
7,2,
8,4,
10,6,
8,7,

12,1,//'T'	
14,1,
13,3,
13,5,
13,7,

17,1,//'R'
19,1,
17,3,
20,3,
17,5,
19,5,
17,7,
20,7,

24,1,//'O'
26,1,
23,3,
27,3,
23,5,
27,5,
24,7,
26,7,


2,11,//'S'
0,12,
1,14,
3,16,
1,17,

5,11,//'T'	
7,11,
6,13,
6,15,
6,17,

12,11,//'A'
10,13,
14,13,
10,15,
12,15,
14,15,
10,17,
14,17,

18,11,//'C'
20,11,
17,13,
17,15,
18,17,
20,17,

23,11,//'K'
23,13,
26,13,
23,15,
25,15,
23,17,
26,17,

};

const u8 title_star_effect_pos[] PROGMEM = {
6,4,//A
14,7,//R
20,7,//O

14,13,//A

	
};



const u8 spawn_pile[] PROGMEM = { /* observed Kirby's Star Stacker falling-block sequence */
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_STAR,BLOCK_GREEN,BLOCK_BLUE,BLOCK_RED,
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_STAR,BLOCK_BLUE,BLOCK_STAR,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_STAR,BLOCK_BLUE,BLOCK_STAR,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_STAR,BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR,
};

const u8 garbage_pile[] PROGMEM = {
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,

BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR+0,BLOCK_RED,BLOCK_BOMB,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,
BLOCK_GREEN,BLOCK_BLUE,BLOCK_RED,BLOCK_STAR+1,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR+2,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR+0,BLOCK_RED,BLOCK_STAR+0,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,
BLOCK_GREEN,BLOCK_BLUE,BLOCK_RED,BLOCK_STAR+1,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,
BLOCK_RED,BLOCK_GREEN,BLOCK_BLUE,BLOCK_STAR+2,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
BLOCK_BLUE,BLOCK_GREEN,BLOCK_RED,
};

/* STAR+1 and STAR+2 entries preserve the observed weighting only.
 * AddGarbageLine() normalizes them back to logical BLOCK_STAR before storage. */

const s8 orbital_vpos_lookup[] PROGMEM = {//this is for drawing positions
	0,-2,	2,0,	0,2,	-2,0,
};

const s8 orbital_grid_lookup[] PROGMEM = {//this is for grid logic
-WELL_WIDTH,	1,	WELL_WIDTH,	-1,
};

const char round_text_rt_map[] PROGMEM = {
1,2,		5,6,		9,10,		13,14,		17,18,		21,22,
3,4,		7,8,		11,12,		15,16,		19,20,		23,24,
};