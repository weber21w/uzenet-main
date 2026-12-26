//#include <stdbool.h>
#include <avr/io.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include <uzebox.h>

#ifndef TOR_BUILD_EX
#define TOR_BUILD_EX 0
#endif

#if TOR_BUILD_EX
#include <bootlib.h>
#include <spiram.h>
#include "uzenet.h"
#endif

#if TOR_BUILD_EX
/*
 * The EX mixer is ADPCM-only. Keep the symbolic effect IDs needed by shared
 * source, but do not instantiate the MIDI patch table in this link.
 */
#define TOR_PATCH_MENU_MOVE		11
#define TOR_PATCH_MENU_ADJUST		12
#define TOR_PATCH_GAMEPLAY_FIRST	13
#else
#include "data/patches.inc"
#endif
#include "data/inc/tiles.inc"
#include "data/inc/sprites.inc"

//extern u8 uzenet_state;
//extern u8 uzenet_error;
extern uint8_t ram_tiles[];
//extern uint8_t free_tile_index;

#define TOWER_OF_RUBBLE_EEPROM_ID	0x46//check if this is free
#define EEPROM_SLOT_SIZE		6
#define TOR_HIGHSCORE_DATA_BYTES	30
#define NUM_EEPROM_ENTRIES		(TOR_HIGHSCORE_DATA_BYTES/EEPROM_SLOT_SIZE)
const u8 default_eeprom_data[] PROGMEM = {
195,  1, 14,  8, 0, 81,	// DBOID
 64, 11,  4,  2, 0, 72,	// ALECB
 73,193,  0, 19, 0, 63,	// JBATN
147,152, 12,  3, 0, 54,	// TYMDK
 67, 19, 64,  3, 0, 45,	// DTADR
};

extern u8 joypad1_status_lo,joypad2_status_lo;

#define PTYPE_HUMAN	0
#define PTYPE_AI	1

#define MAX_PLAYERS	4
u8 pmax;
u8 pads_active = 1;//bitmap for each controller used to control a player(different if Uzenet match..)
u8 px[MAX_PLAYERS],py[MAX_PLAYERS],pframe[MAX_PLAYERS],pftime[MAX_PLAYERS],poffset[MAX_PLAYERS],pstate[MAX_PLAYERS];
u8 pscript_pos[MAX_PLAYERS],pscript_delay[MAX_PLAYERS],pmove_cmd[MAX_PLAYERS];
u8 ptype = 0;
u16 pscore[MAX_PLAYERS];
u8 pwins[MAX_PLAYERS];
// Tile occupied by the player when a climb-up finishes.  The older renderer
// kept px/py fixed and applied climb motion only as a sprite offset, so its
// collision check always referenced this one tile.  The 2600 script mover
// updates px/py directly, therefore the destination must be latched or the
// collision check walks across unrelated map cells during the animation.
u8 pclimb_top_x[MAX_PLAYERS],pclimb_top_y[MAX_PLAYERS];
u8 last_pad[MAX_PLAYERS],pad[MAX_PLAYERS];
u8 net_ids;//2bit each player, Pad1 is (net_ids&0b00000011)
#if TOR_BUILD_EX
sdc_struct_t sd_struct;
#endif
//u32 file_start;//raw offsets are stored in SPI RAM

//pstate
#define STATE_IDLE	0
#define STATE_FLIP	1	//changing direction
#define STATE_RUN	2	//running 1 square
#define STATE_HOP	3	//hopping up to ledge hang
#define STATE_HANG	4	//hanging from ledge
#define STATE_CLIMB_D	5	//descending from top to ledge hang
#define STATE_CLIMB_U	6	//climbing from ledge hang to top
#define STATE_JUMP	7	//jumping horizontally
#define STATE_FALLING	8	//facing right(or not)
#define STATE_RIGHT	128
#define STATE_DYING	250	//killed, animating explosion
#define STATE_HISCORE	254	//entering highscore(or immediately skipped)
#define STATE_DEAD	255	//not processing input until all players dead

#define STATE_FLIP_DELAY	8
#define STATE_RUN_DELAY		3
#define STATE_HOP_DELAY		3
#define STATE_JUMP_DELAY	3
#define STATE_DYING_DELAY	5

// Atari 2600 movement-script starts, relative to the $7C00 table.
// The reference table is 0xA5 bytes at ROM offset 0x0C00.  The host-side
// tools/verify_reference_mechanics.py audit reconstructs the logical 2600
// bytes from the translated initializer and verifies the complete sequence.
// These keep Uzebox gameplay at native 60Hz while matching the 2600/PC-like
// player cadence more closely than the old delay-based state movement.
#define TOR2600_SCRIPT_TABLE_BYTES	0xA5
#define TOR2600_SCRIPT_WALK_A		0x00
#define TOR2600_SCRIPT_WALK_B		0x3F
#define TOR2600_SCRIPT_CLIMB_U		0x1B
#define TOR2600_SCRIPT_CLIMB_D		0x2E
#define TOR2600_SCRIPT_DROP_D		0x4F
#define TOR2600_SCRIPT_JUMP		0x55
#define TOR2600_SCRIPT_HOP		0x70
#define TOR2600_SCRIPT_FLIP		0x7F
#define TOR2600_SCRIPT_DEATH		0x9B

#define MAX_MATCH_POINTS	7
#define MIN_MATCH_POINTS	1

#define GS_TITLE_SCREEN		1
#define GS_GHOSTS		2
//#define GS_COLLIDE		2
#define GS_SCORING		4
#define GS_HIGHSCORE_DIRTY	8
//#define GS_TEAMS		16
#define GS_SONG_LOADED		32

#define GS_NO_SD	64
#define GS_NO_SPIR	128

#define OPT_SCORING	0
#define OPT_MATCH	1
#define OPT_GHOSTS	2
#define OPT_SPACE	3
#define OPT_PAD1	4
#define OPT_PAD2	5
#define OPT_PAD3	6
#define OPT_PAD4	7
#define OPT_BACK	9
#define OPT_START	10

// UzeNet v4 uses ROM ID "TOWRUB01" + generated compatibility hash in uzenet.c.

#if TOR_BUILD_EX
#define SPIROFF_VAR_START	(128UL*1024UL)-512//a location that wont get overwritten by music...
#define SPIROFF_USER_NAME	SPIROFF_VAR_START

#define MAX_NAME_LEN		13+1
#define SPIROFF_P1_NAME		(SPIROFF_USER_NAME+MAX_NAME_LEN)//last character is always '\0'
#define SPIROFF_P2_NAME		(SPIROFF_P1_NAME+MAX_NAME_LEN)
#define SPIROFF_P3_NAME		(SPIROFF_P2_NAME+MAX_NAME_LEN)
#define SPIROFF_P4_NAME		(SPIROFF_P3_NAME+MAX_NAME_LEN)

#define SPIROFF_ROM_CRC		(SPIROFF_P4_NAME+MAX_NAME_LEN)
#define SPIROFF_ROM_LEN		sizeof(u16)

#define TOR_RESOURCE_INTRO	14
#define TOR_RESOURCE_TITLE	15
#define TOR_RESOURCE_LEVEL	16
#define TOR_RESOURCE_MENU_CLICK	17
#define TOR_RESOURCE_MENU_BLIP	18
#define TOR_RESOURCE_END	19
#if TOR_BUILD_EX
#include "data/generated/title-map-layout.h"
#endif

// Every EX stream uses dconvert transform 6: one byte per four source
// samples. Keep playback out of the sector padding which follows each encoded
// stream in TOWERUBL.DAT.
#define TOR_ADPCM_INTRO_BYTES	15224UL
#define TOR_ADPCM_TITLE_BYTES	64792UL
#define TOR_ADPCM_LEVEL_BYTES	128064UL
#define TOR_ADPCM_MENU_CLICK_BYTES	162U
#define TOR_ADPCM_MENU_BLIP_BYTES	470U
/* The title map is appended to TOWERUBL.DAT as a 300-byte 5-bit asset.
 * EX decodes it directly from the SD sector buffer into vram[] when drawing
 * title/menu screens, so it consumes no persistent AVR SRAM. */
typedef char TorTitleMapPackedSizeCheck[
	(TOR_TITLE_MAP_BYTES == 300U && TOR_TITLE_MAP_TILES == 480U) ? 1 : -1
];

/*
 * Bank 1 tail layout:
 *   0xFAE1..0xFD58  2-bit menu effects
 *   0xFE00..         persistent game variables
 *
 * UzeNet's 64-byte spill queue and Mode 3's 31x3-byte restore list moved to
 * internal SRAM after removing the old 524-byte VSYNC audio ring. This leaves
 * SPI RAM exclusively owned by the scanline audio producer during gameplay.
 */
#define TOR_SPI_SFX_CLICK_OFFSET	64225U
#define TOR_SPI_SFX_BLIP_OFFSET	\
	(TOR_SPI_SFX_CLICK_OFFSET+TOR_ADPCM_MENU_CLICK_BYTES)
#define TOR_SPI_SFX_END_OFFSET	\
	(TOR_SPI_SFX_BLIP_OFFSET+TOR_ADPCM_MENU_BLIP_BYTES)
#define TOR_SPI_SFX_CLICK_ADDR	(65536UL+TOR_SPI_SFX_CLICK_OFFSET)
#define TOR_SPI_SFX_BLIP_ADDR	(65536UL+TOR_SPI_SFX_BLIP_OFFSET)
typedef char TorSpiSfxRangeCheck[
	(TOR_SPI_SFX_END_OFFSET <= 0xFE00U) ? 1 : -1
];
/* map.raw begins with 400 near-silent samples. After these 100 encoded bytes
 * the 2-bit decoder is back at reset state, so playback and loop rewind begin
 * here without a predictor discontinuity. */
#define TOR_ADPCM_LEVEL_LOOP_SKIP_BYTES	100UL

#define TOR_ADPCM_SONG_TITLE	0
#define TOR_ADPCM_SONG_LEVEL	1
#define TOR_ADPCM_SONG_NONE	255
#define SPIROFF_AUDIO_START	0UL
#endif

#define RAMOFF_MUSIC_BUF	(ram_tiles+(RAM_TILES_COUNT*64UL))-(300UL/4UL)

#define FIRST_PLAYER_SPRITE	0
#define NUM_PLAYER_SPRITES	48
#define NUM_PLAYER_COLORS	4
#define LAST_PLAYER_SPRITE FIRST_PLAYER_SPRITE+(NUM_PLAYER_SPRITES*NUM_PLAYER_COLORS)-1

#define IDLE_SPRITE		32
#define FIRST_RUN_SPRITE	IDLE_SPRITE+1
#define NUM_RUN_SPRITES		7
#define LAST_RUN_SPRITE		(FIRST_RUN_SPRITE+NUM_RUN_SPRITES)-1
#define FIRST_CLIMB_SPRITE	16
#define NUM_CLIMB_SPRITES	12
#define LAST_CLIMB_SPRITE	(FIRST_CLIMB_SPRITE+NUM_CLIMB_SPRITES)-1
#define FALLING_SPRITE		47

#define FIRST_HANG_SPRITE	43
#define NUM_HANG_SPRITES	4
#define LAST_HANG_SPRITE	(FIRST_HANG_SPRITE+NUM_HANG_SPRITES)-1

#define FIRST_HOP_SPRITE	LAST_RUN_SPRITE+1
#define NUM_HOP_SPRITES		3
#define LAST_HOP_SPRITE		(FIRST_HOP_SPRITE+NUM_HOP_SPRITES)-1

#define FIRST_JUMP_SPRITE	1
#define NUM_JUMP_SPRITES	7
#define LAST_JUMP_SPRITE	(FIRST_JUMP_SPRITE+NUM_JUMP_SPRITES)-1

#define FIRST_DYING_FRAME   10
#define NUM_DYING_FRAMES    4
#define LAST_DYING_FRAME    (FIRST_DYING_FRAME+NUM_DYING_FRAMES-1)

#define NUM_HOP_STEPS	8
#define NUM_JUMP_STEPS	NUM_HOP_STEPS*2

// HOP: subtle up-and-down over single gap
const s8 hop_xoff[NUM_HOP_STEPS] PROGMEM = {
	0, 0, 0, 0, 0, 0, 0, 0
};
const s8 hop_yoff[NUM_HOP_STEPS] PROGMEM = {
	-1, -2, -3, -3, -2, -1, 0, 0
};
// optional sprite-frame shaping (0..N-1 added to FIRST_HOP_SPRITE)
const u8 hop_frame[NUM_HOP_STEPS] PROGMEM = {
	0, 1, 1, 2, 2, 1, 1, 0
};

// JUMP (from hang): slightly longer, higher arc across ~2 tiles
const s8 jump_xoff[NUM_JUMP_STEPS] PROGMEM = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0
};
const s8 jump_yoff[NUM_JUMP_STEPS] PROGMEM = {
	-1, -2, -3, -4, -4, -3, -2, -1,
	-1, -1, -1, -1, -1,  0,  0,  0
};

const s8 climb_xoff[] PROGMEM = {0, 1, 2, 3, 4, 5, 5, 5, 6, 6, 7, 8,};//facing right
const s8 climb_yoff[] PROGMEM = {0,-1,-2,-3,-4,-5,-6,-7,-8,-8,-8,-8,};
const u8 climb_frame[] PROGMEM = {FIRST_CLIMB_SPRITE+0, FIRST_CLIMB_SPRITE+1};
const u8 jump_frame[] PROGMEM = {};

#define FIRST_LAVA_SPRITE LAST_PLAYER_SPRITE+1
#define NUM_LAVA_SPRITES NUM_LAVA_TILES/4
#define LAST_LAVA_SPRITE FIRST_LAVA_SPRITE+NUM_LAVA_SPRITES-1

#define FIRST_V_BEAM_SPRITE LAST_LAVA_SPRITE+1
#define NUM_V_BEAM_SPRITES 8
#define LAST_V_BEAM_SPRITE FIRST_V_BEAM_SPRITE+NUM_V_BEAM_SPRITES-1

#define FIRST_TITLE_TILE 0
#define NUM_TITLE_TILES	37
#define FIRST_CHECKER_BEAM_TILE 27
#define NUM_CHECKER_BEAM_TILES 3
#define LAST_CHECKER_BEAM_TILE FIRST_CHECKER_BEAM_TILE+NUM_CHECKER_BEAM_TILES-1
#define LAST_TITLE_TILE FIRST_TITLE_TILE+NUM_TITLE_TILES-1

#define CURSOR_TILE 64
#define MENU_BORDER_TILE (FIRST_CHECKER_BEAM_TILE+1)

#define FIRST_ALPHA_TILE LAST_TITLE_TILE+1
#define NUM_ALPHA_TILES	26
#define LAST_ALPHA_TILE FIRST_ALPHA_TILE+NUM_ALPHA_TILES-1

#define FIRST_SYMBOL_TILE LAST_ALPHA_TILE+1
#define NUM_SYMBOL_TILES 4
#define LAST_SYMBOL_TILE FIRST_SYMBOL_TILE+NUM_SYMBOL_TILES-1

#define FIRST_NUM_TILE LAST_SYMBOL_TILE+1
#define NUM_NUM_TILES 10
#define LAST_NUM_TILE FIRST_NUM_TILE+NUM_NUM_TILES-1

#define FIRST_STAR_TILE LAST_NUM_TILE+1
#define NUM_STAR_TILES 16
#define LAST_STAR_TILE FIRST_STAR_TILE+NUM_STAR_TILES-1

#define FIRST_MOON_TILE LAST_STAR_TILE+1
#define NUM_MOON_TILES 9
#define LAST_MOON_TILE FIRST_MOON_TILE+NUM_MOON_TILES-1

#define FIRST_PLAYER_TILE LAST_MOON_TILE+1
#define NUM_PLAYER_TILES (NUM_PLAYER_COLORS*2)
#define LAST_PLAYER_TILE FIRST_PLAYER_TILE+NUM_PLAYER_TILES-1

#define FIRST_GROUND_TILE LAST_PLAYER_TILE+1
#define NUM_GROUND_UNIQUE_TILES 3
#define LAST_GROUND_TILE (FIRST_GROUND_TILE+NUM_GROUND_UNIQUE_TILES)-1

#define FIRST_GROUND_DISSOLVE_TILE LAST_GROUND_TILE+1
#define NUM_GROUND_DISSOLVE_FRAMES 5
#define LAST_GROUND_DISSOLVE_TILE FIRST_GROUND_DISSOLVE_TILE+(NUM_GROUND_UNIQUE_TILES*NUM_GROUND_DISSOLVE_FRAMES)-1

#define FIRST_GROUND_BEAM_TILE LAST_GROUND_DISSOLVE_TILE+1
#define NUM_GROUND_BEAM_FRAMES 4
#define NUM_GROUND_TILES NUM_GROUND_UNIQUE_TILES*(1+NUM_GROUND_DISSOLVE_FRAMES+NUM_GROUND_BEAM_FRAMES)
#define LAST_GROUND_BEAM_TILE FIRST_GROUND_BEAM_TILE+(NUM_GROUND_UNIQUE_TILES*NUM_GROUND_BEAM_FRAMES)-1

#define FIRST_LAVA_TILE LAST_GROUND_BEAM_TILE+1
#define NUM_LAVA_FRAMES 8
#define NUM_LAVA_TILES NUM_LAVA_FRAMES*(1+NUM_GROUND_UNIQUE_TILES)
#define LAST_LAVA_TILE FIRST_LAVA_TILE+NUM_LAVA_TILES-1

#define FIRST_BEAM_BLOCK_TILE LAST_LAVA_TILE+1
#define NUM_BEAM_BLOCK_TILES 8
#define LAST_BEAM_BLOCK_TILE FIRST_BEAM_BLOCK_TILE+NUM_BEAM_BLOCK_TILES-1

#define FIRST_V_BEAM_TILE LAST_BEAM_BLOCK_TILE+1
#define NUM_V_BEAM_TILES 8
#define LAST_V_BEAM_TILE FIRST_V_BEAM_TILE+NUM_V_BEAM_TILES-1

#define FIRST_H_BEAM_TILE LAST_V_BEAM_TILE+1
#define NUM_H_BEAM_TILES 8
#define LAST_H_BEAM_TILE FIRST_H_BEAM_TILE+NUM_H_BEAM_TILES-1

#define NUM_TILES LAST_H_BEAM_TILE+1

// Gameplay timing constants.  These are intentionally expressed in primary
// drop counts rather than seconds so the Uzebox version can keep different
// video/audio/UI timing while matching the C64/2600 hazard cadence.  One
// primary drop is TOR_PRIMARY_DROP_FRAMES video frames.
#define TOR_PRIMARY_DROP_FRAMES	64
#define TOR_HAZARD_ACTIVE_FRAMES	(TOR_PRIMARY_DROP_FRAMES*3)

// Every fourth primary drop may seed the midpoint of an internal lava gap
// wider than the two-tile hang-jump limit.
#define TOR_GAP_FILL_MIN_WIDTH	3
#define TOR_GAP_FILL_PERIOD_DROPS	4

// C64 observation: after either two-block drop family begins, seven normal
// single-block drops occur before the next event of that family.  Therefore
// the event-to-event period is eight primary drops.
#define TOR_DOUBLE_DROP_SINGLE_GAP	7
#define TOR_DOUBLE_DROP_PERIOD	(TOR_DOUBLE_DROP_SINGLE_GAP+1)

#define TOR_TALL_FIRST_DROP	8
#define TOR_TALL_REPEAT_DROPS	TOR_DOUBLE_DROP_PERIOD

#define TOR_WIDE_FIRST_DROP	11
#define TOR_WIDE_REPEAT_DROPS	TOR_DOUBLE_DROP_PERIOD

#define TOR_HBEAM_FIRST_DROP	30
#define TOR_HBEAM_REPEAT_DROPS	15

// Match the original dissolve schedule: first event at primary drop 11,
// then every 10 primary drops.  The flatter C64-style opening arena provides
// the intended early-round breathing room without altering hazard cadence.
#define TOR_DISSOLVE_FIRST_DROP	11
#define TOR_DISSOLVE_REPEAT_DROPS	10

// Mechanics-parity debug overlay.  Leave disabled for normal builds; set to 1
// while comparing Uzebox play captures against the C64 / Atari 2600 versions.
#ifndef TOR_PARITY_DEBUG
#define TOR_PARITY_DEBUG	0
#endif

// Hang input grace is gameplay, not presentation: keep it named so captures can
// be compared against the C64 / 2600 versions without hunting for magic values.
#define TOR_HANG_GRACE_FRAMES	6

#define TOR_HAZARD_TRACE_PRIMARY	1
#define TOR_HAZARD_TRACE_TALL0		2
#define TOR_HAZARD_TRACE_TALL1		4
#define TOR_HAZARD_TRACE_TALL2		8
#define TOR_HAZARD_TRACE_WIDE		16
#define TOR_HAZARD_TRACE_HBEAM		32
#define TOR_HAZARD_TRACE_DISSOLVE	64

#define TOR_PLAYER_TRACE_STATE_CHANGE	1
#define TOR_PLAYER_TRACE_DIR_CHANGE		2
#define TOR_PLAYER_TRACE_SCRIPT_START	4
#define TOR_PLAYER_TRACE_SCRIPT_END		8
#define TOR_PLAYER_TRACE_KILLED		16

#define TOR_COLLISION_TRACE_FALL		1
#define TOR_COLLISION_TRACE_LAND		2
#define TOR_COLLISION_TRACE_GRAB		4
#define TOR_COLLISION_TRACE_LEDGE_LOST	8
#define TOR_COLLISION_TRACE_HAND_BLOCKED	16
#define TOR_COLLISION_TRACE_CRUSH		32
#define TOR_COLLISION_TRACE_DROP_INPUT	64
#define TOR_COLLISION_TRACE_LAVA		128

#define TOR_DEATH_TRACE_POINT		1
#define TOR_DEATH_TRACE_PRIMARY		2
#define TOR_DEATH_TRACE_TALL		4
#define TOR_DEATH_TRACE_WIDE		8
#define TOR_DEATH_TRACE_HBEAM		16
#define TOR_DEATH_TRACE_CRUSH		32
#define TOR_DEATH_TRACE_LAVA		64

#define TOR_SCORE_TRACE_INCREMENT	1

#define TOR_ACTION_TRACE_GRAB		1
#define TOR_ACTION_TRACE_CLIMB_UP	2
#define TOR_ACTION_TRACE_CLIMB_DOWN	4
#define TOR_ACTION_TRACE_DROP		8
#define TOR_ACTION_TRACE_JUMP		16
#define TOR_ACTION_TRACE_FLIP		32
#define TOR_ACTION_TRACE_RUN		64
#define TOR_ACTION_TRACE_HOP		128

#define TOR_REJECT_TRACE_HANG_GRACE	1
#define TOR_REJECT_TRACE_NO_LEDGE	2
#define TOR_REJECT_TRACE_HAND_BLOCKED	4
#define TOR_REJECT_TRACE_DROP_BLOCKED	8
#define TOR_REJECT_TRACE_SIDE_BLOCKED	16
#define TOR_REJECT_TRACE_WRONG_DIR	32
#define TOR_REJECT_TRACE_SCRIPT_LOCK	64
#define TOR_REJECT_TRACE_RELEASE_STOP	128

#define TOR_SELECT_TRACE_PRIMARY	1
#define TOR_SELECT_TRACE_TALL		2
#define TOR_SELECT_TRACE_WIDE		4
#define TOR_SELECT_TRACE_HROW		8
#define TOR_SELECT_TRACE_DISSOLVE	16
#define TOR_SELECT_TRACE_RANDOM_HIT	32
#define TOR_SELECT_TRACE_FALLBACK	64
#define TOR_SELECT_TRACE_FAILED		128

#define TOR_ROUND_TRACE_TITLE_EXIT	1
#define TOR_ROUND_TRACE_ROUND_START	2
#define TOR_ROUND_TRACE_ROUND_END	4
#define TOR_ROUND_TRACE_SCORING_RULE	8
#define TOR_ROUND_TRACE_SURVIVAL_RULE	16
#define TOR_ROUND_TRACE_WINNER		32
#define TOR_ROUND_TRACE_DRAW		64
#define TOR_ROUND_TRACE_MATCH_WIN	128

// Cross-platform parity event latch categories. Unlike the one-frame trace
// fields above, these remain visible until another notable mechanics event
// replaces them, making video/emulator comparisons practical.
#define TOR_EVENT_TRACE_HAZARD		1
#define TOR_EVENT_TRACE_STATE		2
#define TOR_EVENT_TRACE_COLLISION	4
#define TOR_EVENT_TRACE_ACTION		8
#define TOR_EVENT_TRACE_REJECT		16
#define TOR_EVENT_TRACE_DEATH		32
#define TOR_EVENT_TRACE_SCORE		64
#define TOR_EVENT_TRACE_ROUND		128

// Debug-only event history.  Eight records are enough to preserve a short
// cause/effect chain around a death or round boundary without consuming RAM in
// normal builds.
#define TOR_PARITY_EVENT_HISTORY_DEPTH	8


#define FIRST_WALL_LEAP_FRAME	0
#define NUM_WALL_LEAP_FRAMES	4
#define LAST_WALL_LEAP_FRAME	(FIRST_WALL_LEAP_FRAME+NUM_WALL_LEAP_FRAMES-1)


u8 first_frame_player = 0;//which player is process first this frame
u16 global_frame;
u8 beam_drop_count;//completed primary falling-block events; secondary hazards key from this
#if TOR_PARITY_DEBUG
u8 tor_hazard_trace_flags;//bitfield of hazards that started on the last completed primary drop
u8 tor_hazard_trace_x;//last started column/base column, or 255 if row-only/no target
u8 tor_hazard_trace_y;//last started row, or 255 if column-only/no target
typedef struct {
	u16 sequence;//notable-event sequence number, saturating with tor_parity_event_count
	u16 frame;//global gameplay frame at the event
	u16 capture;//frame-signature capture number at the event
	u16 frame_sig;//frame signature associated with the event
	u16 roll_sig;//rolling signature associated with the event
	u8 flags;//TOR_EVENT_TRACE_* categories present in the event frame
	u8 player;//selected detail player, or 255 for map/round events
	u8 detail;//source-specific selected detail bitfield
	u8 x;//tile/context x, or 255
	u8 y;//tile/context y, or 255
	u8 state;//selected player state, or game_state for non-player events
	u8 input;//selected player's raw input sample
	u8 drop_count;//primary drop count at the event
} TorParityEventRecord;

u8 tor_player_trace_flags[MAX_PLAYERS];//per-player transition/script/death flags latched for the debug overlay
u8 tor_player_trace_state[MAX_PLAYERS];//previous frame's complete pstate value, including facing bit
u8 tor_player_state_frames[MAX_PLAYERS];//frames spent in the current state, saturating at 255
u8 tor_player_collision_flags[MAX_PLAYERS];//fall/land/grab/crush style events latched for the debug overlay
u8 tor_player_collision_x[MAX_PLAYERS];//last collision-relevant tile x for trace comparison
u8 tor_player_collision_y[MAX_PLAYERS];//last collision-relevant tile y for trace comparison
u8 tor_player_death_flags[MAX_PLAYERS];//why this player was killed this frame, if any
u8 tor_player_death_x[MAX_PLAYERS];//tile x associated with death trace, or 255
u8 tor_player_death_y[MAX_PLAYERS];//tile y associated with death trace, or 255
u8 tor_player_input_raw[MAX_PLAYERS];//raw input sample captured after pad read for decision-boundary trace
u8 tor_player_input_pressed[MAX_PLAYERS];//newly pressed buttons for this player on the current frame
u8 tor_player_action_flags[MAX_PLAYERS];//accepted gameplay actions from the current input/state decision
u8 tor_player_action_x[MAX_PLAYERS];//tile x associated with accepted action, or 255
u8 tor_player_action_y[MAX_PLAYERS];//tile y associated with accepted action, or 255
u16 tor_player_action_frame[MAX_PLAYERS];//global frame on which the accepted action occurred
u8 tor_player_reject_flags[MAX_PLAYERS];//sampled input/state decision that was blocked this frame
u8 tor_player_reject_x[MAX_PLAYERS];//tile x associated with blocked decision, or 255
u8 tor_player_reject_y[MAX_PLAYERS];//tile y associated with blocked decision, or 255
u16 tor_player_reject_frame[MAX_PLAYERS];//global frame on which the blocked decision was captured
u8 tor_hazard_select_flags;//debug-only hazard target selection path/type bitfield
u8 tor_hazard_select_candidate;//last tested/random candidate column/row, or 255
u8 tor_hazard_select_result;//accepted selected column/row, or 255 on failure
u8 tor_hazard_select_attempts;//random/tie attempts consumed by the selected hazard chooser
u8 tor_hazard_select_extra;//chooser-specific context: wide avoid, hbeam first-ground row, dissolve width, etc.
u8 tor_hazard_select_count;//number of hazard target selections traced this frame
u16 tor_hazard_select_frame;//global frame on which the selection trace was captured
u16 tor_parity_frame_sig;//debug-only compact signature of current frame inputs/state/events/map
u16 tor_parity_roll_sig;//debug-only rolling signature for frame-by-frame capture comparisons
u16 tor_parity_map_sig;//debug-only playfield/VRAM signature folded into tor_parity_frame_sig
u16 tor_parity_capture_count;//number of frame signatures captured since the current map loaded
u8 tor_parity_event_flags;//latched categories present in the most recently recorded notable event
u8 tor_parity_event_player;//player selected for detail, or 255 for a map/round event
u8 tor_parity_event_detail;//source-specific flags for the selected event detail
u8 tor_parity_event_x;//tile/context x for the selected event, or 255
u8 tor_parity_event_y;//tile/context y for the selected event, or 255
u8 tor_parity_event_state;//selected player's complete state, or game_state for non-player events
u8 tor_parity_event_input;//selected player's raw input at the event
u8 tor_parity_event_drop_count;//primary drop count at the event
u16 tor_parity_event_frame;//global frame at the event
u16 tor_parity_event_frame_sig;//frame signature associated with the event
u16 tor_parity_event_roll_sig;//rolling signature associated with the event
u16 tor_parity_event_capture;//captured-frame number associated with the event
u16 tor_parity_event_count;//number of notable events latched since the current map loaded
TorParityEventRecord tor_parity_event_history[TOR_PARITY_EVENT_HISTORY_DEPTH];//oldest records are overwritten after the ring fills
u8 tor_parity_event_history_head;//next ring slot to write
u8 tor_parity_event_history_count;//valid records currently stored in the ring
u8 tor_score_trace_flags;//per-frame score event bitfield
u8 tor_score_trace_mask;//players that received score this frame
u8 tor_round_trace_flags;//round/match boundary events latched for parity capture
u8 tor_round_trace_winner;//winner for the latest round/match boundary, or 255 for draw/none
u8 tor_round_trace_alive;//enabled players still alive at the latest boundary
u8 tor_round_trace_limit;//alive-count threshold used by the active round-end rule
u8 tor_round_trace_award_player;//player who would receive the round point, or 255
u8 tor_round_trace_award_wins;//winner's post-award match-point total, or 255
u8 tor_round_trace_match_points;//configured match points captured at boundary
u8 tor_round_trace_drop_count;//primary drop count captured at boundary
u16 tor_round_trace_frame;//global frame captured at boundary
u8 tor_round_trace_wins[MAX_PLAYERS];//match wins captured at boundary
#endif
u8 game_state;
u8 match_points = 1;//points required before overall victory is established
u8 lava_timer;
u8 sprite_num;

u8 beam_v_next;//single block every second
u8 beam_v_x;//, beam_v_y;

typedef char TorHazardTimerFitsByte[
	(TOR_HAZARD_ACTIVE_FRAMES <= 255) ? 1 : -1
];

u8 beam_vw_next;//two horizontal block pairs, with seven single drops between events
u8 beam_vw_x[2];


//u16 beam_v_wide_next;//2 beams of 2 horizontal blocks, always simultaneous(starting at 23, then 33,43,53,etc.)
//u8 beam_v_wide_x[2];

u8 beam_v_tall_next[3];//rotating slots for recurring 2-block vertical drops
u8 beam_v_tall_x[3];

u8 beam_h_next;//horizontal beam across entire screen(starting at 45, then 60,75,90,etc.)
u8 beam_h_y;

u16 island_dissolve_next;//erodes 2 blocks horizontally(all the way up vertically, starting at 11, lasting 4.5(?) frames before dropping)
u8 island_dissolve_x[2];//leftmost of 2 block wide section(needn't be the same island)


void TorPrint(int x,int y,const char *string);
void TorPrintInt(u8 x, u8 y, u16 v);
void TitleScreenSetup();
void TitleScreenUpdate();
u8 RoundEnd();
void Intro();
void ResetSprites();
void LoadMap(const u8* map);
void PopulateStars();
void AnimateStars();
void RestoreStarColumn(u8 x);
void RestoreStarRow(u8 y);
void DropTilesAbove(u8 y);
void AnimateLava();//this first saves the original tiles
void RestoreLavaStrip();
#if TOR_BUILD_EX
u8 LoadSpiRamSong(u8 s);
#endif
void LoadingTransition();//load level music while doing a (cycle friendly) transition
void CheckPlayerHit(u8 x, u8 y);
void CheckPlayerHitColumn(u8 x);
void CheckPlayerHitRow(u8 y);
u8 DetectMultitap();
u8 LocalGameSetup();
u8 InGameMenu(u8 instigator);
u16 CalculateFlashCRC();
#if TOR_BUILD_EX
u8 UzenetGameSetup();
#endif
void PostVsyncCallback();
u8 HighScore(u8 p, u8 *name, u8 *draw);
u8 RoundEnd();
void MatchVictory(u8 p);

const u8 practice_map[] PROGMEM = {
4,5,3,24,3,7,4,23,2,
// Player spawns: P1 right 1 (retained), P2 left 1, P3 right 1/down 3,
// and P4 down 1 to better distribute the title-practice characters.
// Keep the decorative outer towers, but lower both walls beside the central
// two-column lava gap by one tile so the title-screen arena is traversable.
0b10010000,0b00000000,0b00000000,0b00100100,
0b10110100,0b10100100,0b10010100,0b10110100,
0b11111111,0b11111100,0b11111111,0b11111100,
0b11111111,0b11111100,0b11111111,0b11111100,
};

const u8 game_map[] PROGMEM = {
// C64-style opening arena: a flat 26-column platform, two tiles high.
// Columns 2..27 are solid, leaving one clear border column plus the outer
// off-platform margin on each side.  All four players begin on its top row.
2,6,2,11,2,17,2,22,2,
0b00111111,0b11111111,0b11111111,0b11110000,
0b00111111,0b11111111,0b11111111,0b11110000,
};


/* Exact packed background restore maps.  These decode to the former
 * 960-byte star_map[] and 960-byte ground_map[] byte-for-byte. */
#if !TOR_BUILD_EX
void db(){TriggerFx(TOR_PATCH_MENU_MOVE,255,1);}
#endif
#define FAST_DEBUG 0
