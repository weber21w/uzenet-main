#ifndef AMOEBAX_GAME_H
#define AMOEBAX_GAME_H

#include <uzebox.h>

#define AX_BOARD_W 6u
#define AX_BOARD_H 15u
#define AX_HIDDEN_ROWS 3u
#define AX_VISIBLE_H 12u
#define AX_CELL_COUNT (AX_BOARD_W * AX_BOARD_H)
#define AX_MASK_BYTES ((AX_CELL_COUNT + 7u) / 8u)

#define AX_EMPTY 0u
#define AX_RED 1u
#define AX_BLUE 2u
#define AX_GREEN 3u
#define AX_ORANGE 4u
#define AX_PURPLE 5u
#define AX_GHOST 6u
#define AX_HARD 7u
#define AX_COLOR_COUNT 5u

#define AX_MODE_SINGLE 0u
#define AX_MODE_VERSUS 1u
#define AX_MODE_NETWORK 2u

#define AX_PHASE_FALLING 0u
#define AX_PHASE_CLEAR 1u
#define AX_PHASE_GRAVITY 2u
#define AX_PHASE_GARBAGE 3u
#define AX_PHASE_LOST 4u
#define AX_PHASE_GRAVITY_START 5u /* one-frame split after applying a clear */

/* AX_Board::gravity_landing is a packed resolver flag byte. */
#define AX_GRAVITY_FLAG_LANDING 0x01u
#define AX_GRAVITY_FLAG_GARBAGE 0x02u

#define AX_PAIR_VIS_NORMAL 0u
#define AX_PAIR_VIS_STRETCH 1u
#define AX_PAIR_VIS_LAND 2u

#define AX_WINNER_NONE 0xffu
#define AX_WINNER_DRAW 2u

/* Low two bits of AX_Board::attack_fx_event describe the visual route taken
 * by the most recent clear-generated attack. Upper bits are a wrapping event
 * serial so the renderer can detect a new launch without delaying gameplay. */
#define AX_ATTACK_FX_NONE 0u
#define AX_ATTACK_FX_DIRECT 1u
#define AX_ATTACK_FX_COUNTER 2u
#define AX_ATTACK_FX_COUNTER_SEND 3u
#define AX_ATTACK_FX_ROUTE_MASK 3u

/* Gameplay writes compact one-frame sound events; the sound layer consumes
 * them after AX_MatchStep(). This avoids comparing large slices of board state
 * every video frame just to detect edges. */
/* 0x01 reserved for the optional move PCM cue (currently disabled). */
#define AX_SOUND_LAND         0x02u
#define AX_SOUND_CLEAR        0x04u
#define AX_SOUND_SEND         0x08u
#define AX_SOUND_COUNTER      0x10u
#define AX_SOUND_GARBAGE_DROP 0x20u
#define AX_SOUND_STICK        0x40u

#define AX_SOUND_RESULT_NONE 0u
#define AX_SOUND_RESULT_WIN  1u
#define AX_SOUND_RESULT_LOSE 2u

typedef struct {
	s8 x;
	s8 y;
	u8 main_color;
	u8 satellite_color;
	u8 rotation; /* 0=up, 1=right, 2=down, 3=left */
	u8 drop_timer;
	u8 half_offset; /* 0 or 1 tile (8 px), matching desktop half-cell falling */
	u8 visual_state;
	u8 visual_timer;
	u8 active;
	u8 support_dirty; /* aligned support needs re-test after lateral/rotation movement */
} AX_FallingPair;

static inline u8 AX_MaskTest(const u8 *mask, u8 pos)
{
	return (u8)(mask[pos >> 3] & (u8)(1u << (pos & 7u)));
}

static inline void AX_MaskSet(u8 *mask, u8 pos)
{
	mask[pos >> 3] |= (u8)(1u << (pos & 7u));
}

static inline void AX_MaskClear(u8 *mask, u8 pos)
{
	mask[pos >> 3] &= (u8)~(u8)(1u << (pos & 7u));
}

/* Shared non-reentrant flood-fill workspace. Gameplay resolution and CPU AI
 * never execute concurrently. On AVR it lives immediately after the CPU's
 * 90-byte simulation board inside Mode 3 compositor RAM tiles 15+, so none of
 * these 39 transient bytes consume additional .bss. The renderer restores any
 * prior orb compositor references before gameplay/AI uses this region. */
#ifdef __AVR__
extern u8 ram_tiles[];
#ifndef AX_USER_RAM_TILES
#define AX_USER_RAM_TILES 15u
#endif
#define AX_WORK_SCRATCH_BASE (&ram_tiles[(u16)AX_USER_RAM_TILES * 64u + AX_CELL_COUNT])
#define ax_work_bits         (AX_WORK_SCRATCH_BASE)
#define ax_work_group_bits   (AX_WORK_SCRATCH_BASE + AX_MASK_BYTES)
#define ax_work_pending_rows (AX_WORK_SCRATCH_BASE + AX_MASK_BYTES + AX_MASK_BYTES)
#else
extern u8 ax_work_bits[AX_MASK_BYTES];
extern u8 ax_work_group_bits[AX_MASK_BYTES];
extern u8 ax_work_pending_rows[AX_BOARD_H];
#endif

typedef struct {
	u8 cells[AX_CELL_COUNT];
	/* Six-bit row masks are faster than a packed 90-bit mask for the resolver:
	 * clear/gravity animation code already works in x/y coordinates. */
	u8 clear_rows[AX_BOARD_H];
	u16 clear_row_bits;              /* one bit per non-empty clear/animation row */
	u8 render_dirty_rows[AX_BOARD_H]; /* six-bit row masks: changed cells + connection neighbours */
	u16 render_dirty_row_bits;       /* one bit per row; skips untouched row-mask probes */
	/* Exact colored-cell seeds for the next match search. Row bits map x=0..5.
	 * This costs 15 bytes but avoids rescanning whole changed columns after
	 * gravity; seeds move with colored cells until the board settles. */
	u8 resolve_rows[AX_BOARD_H];
	u16 resolve_row_bits;            /* one bit per row containing a clear-search seed */
	u8 gravity_columns; /* bit per column that can still contain unsupported cells */
	AX_FallingPair pair;
	u16 pair_index;
	u16 pending_garbage;
	u8 outgoing_garbage;
	u8 attack_fx_event; /* serial in bits 7..2, AX_ATTACK_FX_* route in bits 1..0 */
	u8 sound_events;
	u8 sound_chain_depth;
	u8 phase;
	u8 phase_timer;
	u8 chain_step;
	u8 clear_colored_count;
	u8 gravity_landing;
	u8 lost;
	u8 ai_target_x;
	u8 ai_target_rotation;
	u8 ai_action_timer;
	u8 render_revision; /* settled-field visual changes; renderer skips scans until this changes */
	u32 score;
	u16 rng;
} AX_Board;

static inline u8 AX_ClearTestXY(const AX_Board *b, u8 x, u8 y)
{
	if (x >= AX_BOARD_W || y >= AX_BOARD_H) return 0u;
	return (u8)(b->clear_rows[y] & (u8)(1u << x));
}

static inline void AX_ClearSetXY(AX_Board *b, u8 x, u8 y)
{
	if (x < AX_BOARD_W && y < AX_BOARD_H) {
		b->clear_rows[y] |= (u8)(1u << x);
		b->clear_row_bits |= (u16)(1u << y);
	}
}

typedef struct {
	AX_Board board[2];
	u32 seed;
	u8 frame; /* low 3 bits drive the fast planetary/pivot highlight blink */
	u8 mode;
	u8 ai_level;
	u8 finished;
	u8 winner;
	u8 sound_result;
	u16 prev_joy[2];
	u8 left_hold[2];
	u8 right_hold[2];
} AX_Match;

void AX_MatchInit(AX_Match *m, u32 seed, u8 mode, u8 ai_level);
void AX_MatchStep(AX_Match *m, u16 joy1, u16 joy2);
/* Independent well tick for event-driven netplay; no cross-well transfer. */
u8 AX_MatchStepWell(AX_Match *m, u8 player, u16 joy);
void AX_BoardMoveLeft(AX_Board *b);
void AX_BoardMoveRight(AX_Board *b);
void AX_BoardRotateCW(AX_Board *b);
void AX_BoardRotateCCW(AX_Board *b);
void AX_BoardDropTick(AX_Board *b, u8 fast);
void AX_BoardPairColors(u32 seed, u16 index, u8 *main_color, u8 *satellite_color);
u8 AX_BoardGetCell(const AX_Board *b, u8 x, u8 y);
void AX_BoardSetCell(AX_Board *b, u8 x, u8 y, u8 value);
void AX_BoardResolveNow(AX_Board *b);
#if AX_VIDEO_DIAG
extern volatile u8 ax_diag_game_trace;
#endif

#endif
