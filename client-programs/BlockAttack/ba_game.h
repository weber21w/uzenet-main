#ifndef BA_GAME_H
#define BA_GAME_H

#include <uzebox.h>
#ifndef BA_ENABLE_AI
#define BA_ENABLE_AI 1
#endif

#define BA_COLS 6u
#define BA_PLAY_COLS BA_COLS
#define BA_ROWS 30u
#define BA_VISIBLE_ROWS 12u
#define BA_BASIC_BLOCK_VARIANTS 6u
#define BA_NUMBER_OF_CHAINS 32u
#define BA_CHAIN_USED_BYTES ((BA_NUMBER_OF_CHAINS + 7u) / 8u)
#define BA_GARBAGE_QUEUE_MAX 16u
#define BA_POP_EVENT_MAX 16u
#define BA_PENDING_COMBO_MAX 8u

/* Classic TA attack pipeline: 45-frame attack animation, 45-frame telegraph,
 * then 60 frames before the garbage may enter the opponent field. The packed
 * queue keeps a 7-bit counter; ticking it on five of every six frames maps 125
 * counter steps to exactly 150 display frames without growing BA_Garbage. */
#define BA_GARBAGE_ATTACK_FRAMES 45u
#define BA_GARBAGE_TELEGRAPH_FRAMES 45u
#define BA_GARBAGE_DROP_DELAY_FRAMES 60u
#define BA_GARBAGE_PIPELINE_FRAMES (BA_GARBAGE_ATTACK_FRAMES + BA_GARBAGE_TELEGRAPH_FRAMES + BA_GARBAGE_DROP_DELAY_FRAMES)
#define BA_GARBAGE_DELAY_COUNTER_MAX 125u
#define BA_GARBAGE_TRANSIT_FRAMES BA_GARBAGE_DELAY_COUNTER_MAX /* packed-counter compatibility */

#define BA_BSIZE 50u
/*
 * Native simulation timing.  Gameplay advances exactly once for each 60 Hz
 * simulation/display frame; there is no 10 ms catch-up loop in the runtime.
 * Three simulation frames are exactly one historical 50 ms event step.
 */
#define BA_SIM_HZ 60u
#define BA_MS_TO_FRAMES_NEAREST_U32(ms) ((((u32)(ms) * BA_SIM_HZ) + 500UL) / 1000UL)
#define BA_SECONDS_TO_FRAMES(sec) ((u32)(sec) * BA_SIM_HZ)
#define BA_FRAMELENGTH 3u
#define BA_START_DELAY_FRAMES 180UL
#define BA_CLASSIC_STOP_COMBO_FRAMES 120u
#define BA_CLASSIC_STOP_CHAIN_FRAMES 180u
#define BA_CLASSIC_STOP_DANGER_FRAMES 420u
#define BA_CLASSIC_HOVER_FRAMES 9u
#define BA_CLASSIC_GARBAGE_HOVER_FRAMES 4u
#define BA_CLASSIC_SWAP_FRAMES 4u
#define BA_CLASSIC_FIRST_POP_FRAMES 57u /* FLASH 36 + FACE 13 + first POP 8 */
#define BA_CLASSIC_POP_INTERVAL_FRAMES 8u
#define BA_WAITING_UNARMED_TIMER 63u
/* HANGING remains the legacy 50 ms garbage-reveal state. Native swap/hover
 * physics uses FALLING with a nonzero frame countdown. */
#define BA_HOVER_STEPS BA_CLASSIC_HOVER_FRAMES
#define BA_SWAP_STEPS BA_CLASSIC_SWAP_FRAMES
#define BA_HANGTIME 19u /* garbage reveal still uses 50 ms event steps */
#define BA_GARBAGE_SHAKE_1_TO_4_FRAMES 18u
#define BA_GARBAGE_SHAKE_5_FRAMES 24u
#define BA_GARBAGE_SHAKE_6_TO_11_FRAMES 42u
#define BA_GARBAGE_SHAKE_12_TO_23_FRAMES 66u
#define BA_GARBAGE_SHAKE_24_PLUS_FRAMES 76u
/* Compatibility names retained for older tests/callers. */
#define BA_GARBAGE_SHAKE_SMALL_FRAMES BA_GARBAGE_SHAKE_1_TO_4_FRAMES
#define BA_GARBAGE_SHAKE_LARGE_FRAMES BA_GARBAGE_SHAKE_6_TO_11_FRAMES
/*
 * Normal clear timing is native-frame exact: 57 frames to the first pop and
 * eight frames between later panels. Only one WAITING timer is armed at once;
 * the remaining matched panels use timer 63 as a compact unarmed sentinel.
 */
#define BA_FALLTIME BA_CLASSIC_FIRST_POP_FRAMES
#define BA_MATCH_STAGGER_STEPS BA_CLASSIC_POP_INTERVAL_FRAMES
#define BA_MATCH_FLASH_STEPS 36u /* timer is native frames for WAITING panels */
#define BA_GARBAGE_REVEAL_FLASH_STEPS 4u
#define BA_GARBAGE_REVEAL_STAGGER_STEPS 3u /* ~9 frames between garbage-panel reveals */
#define BA_COMBO_DISPLAY_TICKS 36u /* 600 ms at native 60 Hz; also marks a newly recognized clear */

#if BA_NUMBER_OF_CHAINS > 32u
#error "Packed BA_Cell supports at most 32 chain slots"
#endif
#if BA_HANGTIME > 63u || BA_FALLTIME > 63u
#error "Packed BA_Cell event timers are limited to 63 ticks"
#endif

/*
 * Packed 16-bit board cell.
 *
 * Basic block (low three bits 0..6):
 *   bits  0..2  color
 *   bits  3..4  state (stable/falling/hanging/waiting)
 *   bits  5..10 event timer, 0..63
 *   bits 11..15 chain id, 0..31
 *
 * Special cell (low three bits == 7):
 *   bits  3..4  empty/popped/normal garbage/gray garbage
 *   bits  5..15 garbage object id
 */
typedef u16 BA_Cell;

#define BA_CELL_COLOR_MASK 0x0007u
#define BA_CELL_STATE_MASK 0x0018u
#define BA_CELL_STATE_SHIFT 3u
#define BA_CELL_TIMER_MASK 0x07e0u
#define BA_CELL_TIMER_SHIFT 5u
#define BA_CELL_CHAIN_MASK 0xf800u
#define BA_CELL_CHAIN_SHIFT 11u
#define BA_CELL_SPECIAL_COLOR 7u

#define BA_CELL_STATE_STABLE 0u
#define BA_CELL_STATE_FALLING 1u
#define BA_CELL_STATE_HANGING 2u
#define BA_CELL_STATE_WAITING 3u

#define BA_CELL_SPECIAL_EMPTY 0u
#define BA_CELL_SPECIAL_POPPED 1u
#define BA_CELL_SPECIAL_GARBAGE 2u
#define BA_CELL_SPECIAL_GRAY 3u
#define BA_CELL_SPECIAL_SHIFT 3u
#define BA_CELL_SPECIAL_MASK 0x0018u
#define BA_CELL_GARBAGE_ID_SHIFT 5u
#define BA_CELL_GARBAGE_ID_MASK 0xffe0u
#define BA_GARBAGE_ID_MAX 2047u

#define BA_CELL_EMPTY ((BA_Cell)(BA_CELL_SPECIAL_COLOR | (BA_CELL_SPECIAL_EMPTY << BA_CELL_SPECIAL_SHIFT)))
#define BA_CELL_POPPED ((BA_Cell)(BA_CELL_SPECIAL_COLOR | (BA_CELL_SPECIAL_POPPED << BA_CELL_SPECIAL_SHIFT)))

#define BA_GARBAGE_NORMAL 1u
#define BA_GARBAGE_GRAY 2u

#define BA_GAME_EVENT_POP 0x01u
#define BA_GAME_EVENT_LONG_CHAIN 0x02u
#define BA_GAME_EVENT_WIN 0x04u
#define BA_GAME_EVENT_DRAW 0x08u
#define BA_GAME_EVENT_GAME_OVER 0x10u

typedef struct {
	u8 grey; /* bit 7 = grey, bits 0..6 = sender-side transit delay */
	u8 width;
	u8 height;
} BA_Garbage;

#define BA_GARBAGE_GREY_FLAG 0x80u
#define BA_GARBAGE_DELAY_MASK 0x7fu

static inline u8 BA_GarbageIsGrey(const BA_Garbage *g)
{
	return (u8)((g->grey & BA_GARBAGE_GREY_FLAG) != 0u);
}

static inline u8 BA_GarbageGetDelay(const BA_Garbage *g)
{
	return (u8)(g->grey & BA_GARBAGE_DELAY_MASK);
}

static inline void BA_GarbageSetGrey(BA_Garbage *g, u8 grey)
{
	g->grey = (u8)(((grey != 0u) ? BA_GARBAGE_GREY_FLAG : 0u) | (g->grey & BA_GARBAGE_DELAY_MASK));
}

static inline void BA_GarbageSetDelay(BA_Garbage *g, u8 delay)
{
	g->grey = (u8)((g->grey & BA_GARBAGE_GREY_FLAG) | (delay & BA_GARBAGE_DELAY_MASK));
}

typedef struct {
	BA_Cell board[BA_COLS][BA_ROWS];
	u8 chain_size[BA_NUMBER_OF_CHAINS];
	u8 chain_used[BA_CHAIN_USED_BYTES];
	BA_Garbage send_queue[BA_GARBAGE_QUEUE_MAX];
	u8 send_count;
	u8 pop_x[BA_POP_EVENT_MAX];
	u8 pop_y[BA_POP_EVENT_MAX];
	u8 pop_color[BA_POP_EVENT_MAX];
	u8 pop_count;
	u8 waiting_count;

	u32 ticks;
	u32 game_started_at;
	u32 game_ended_after;
	u32 pushed_pixel_at;
	u32 next_random_number;
	u32 last_ai_move; /* AI movement phase in 1/10-frame units */

	s16 stop;
	u32 score;
	u16 lines_cleared;
	u16 panel_source_row; /* last generated six-color row packed in base 6 */
	u16 nr_pushed_pixel;
	u16 active_rows;      /* rows 0..15 containing native-frame transient panels */
	u16 hang_ticks;
	u16 next_garbage_number;

	u32 speed_q8;      /* classic TA Q8 milliseconds per BA fine-rise step */
	u32 garbage_random_number; /* independent garbage-conversion panel stream */
	u8 speed_level;
	u8 pixels;
	u8 tower_height;
	u8 garbage_shake_frames;
	u8 cursor_x;
	u8 cursor_y;
	u8 combo;
	u8 combo_ticks;
	u8 chain;
	u8 basic_block_variants; /* protocol/state compatibility; release ruleset is fixed at 6 */
	u8 panels_to_speedup;
	u8 pending_combo_count;
	u8 pending_combo_values[BA_PENDING_COMBO_MAX];

	u8 garbage_drop_phase;
	u8 game_over;
	u8 won;
	u8 draw;
	u8 vs_mode;
	u8 ai_enabled;
	u8 scheduler_state; /* packed 60 Hz frame countdowns for match scans and AI planning */
	u8 ai_move_speed; /* AI movement interval in 1/10-frame units */
	s8 ai_line_offset; /* AI scratch / cached vertical target column */
	s8 ai_line_to_clear;
	s8 ai_color_to_clear;
	u8 ai_status;
	u8 ai_first_line_created;
	u8 ai_think_phase;
	s8 ai_scan_line;
	u8 ai_scan_color;
	u8 ai_scan_flags;
	u8 ai_scan_colors[7];
	u8 event_flags;
} BA_Game;

typedef struct {
	BA_Game p1;
	BA_Game p2;
	u8 finished;
	u8 winner; /* 0 none/draw, 1 p1, 2 p2 */
} BA_Versus;

void BA_NewVersus(BA_Versus *vs, u32 seed, u8 p2_ai, u8 ai_level, u8 speed_level, u8 handicap_p1, u8 handicap_p2);
void BA_GameNew(BA_Game *g, u32 seed, u8 vs_mode, u8 ai_enabled, u8 ai_level, u8 speed_level, u8 handicap);
void BA_GameUpdateTo(BA_Game *g, u32 new_tick);
void BA_GamePrimeStartDelay(BA_Game *g);
void BA_GameMoveCursor(BA_Game *g, char way);
u8 BA_GameTrySwitchAtCursor(BA_Game *g);
void BA_GameSwitchAtCursor(BA_Game *g);
u8 BA_GameTryPushLine(BA_Game *g);
void BA_GamePushLine(BA_Game *g);
u8 BA_GameTryManualRaise(BA_Game *g, u8 *line_pushed);
u8 BA_GameGarbageRiseLocked(const BA_Game *g);
void BA_GamePushGarbage(BA_Game *g, const BA_Garbage *items, u8 count);
u8 BA_GamePopSendGarbage(BA_Game *g, BA_Garbage *dst, u8 max_count);
void BA_VersusUpdate(BA_Versus *vs, u32 tick);
void BA_VersusUpdateSmoothOffline(BA_Versus *vs, u32 tick, u8 p1_heavy_input, u8 *ai_deferred_steps);
void BA_VersusUpdateP1Only(BA_Versus *vs, u32 tick);
void BA_VersusExchangeGarbage(BA_Versus *vs);
void BA_VersusCheckWin(BA_Versus *vs);
void BA_GameTickOutgoing(BA_Game *g);
u8 BA_GameTakeOutgoing(BA_Game *g);
u8 BA_GameAcceptIncoming(BA_Game *g, u8 item);

BA_Cell BA_GetCell(const BA_Game *g, u8 x, u8 y);
u8 BA_GetCellColor(BA_Cell block);
u8 BA_GetCellGarbage(BA_Cell block);
u8 BA_GetCellEventTimer(BA_Cell block);
u8 BA_IsWaiting(BA_Cell block);
u8 BA_IsHanging(BA_Cell block);
u8 BA_IsFalling(BA_Cell block);
BA_Cell BA_GetBlockWithoutChain(BA_Cell block);

#endif
