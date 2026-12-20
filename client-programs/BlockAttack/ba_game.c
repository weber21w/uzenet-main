#include "ba_game.h"
#include "ba_fast_tables.h"

#define BA_AI_THINK_NONE 0u
#define BA_AI_THINK_ROWS 1u
#define BA_AI_THINK_HORI BA_AI_THINK_ROWS /* compatibility name for row-summary planner */
#define BA_AI_THINK_VERT_CENTER 2u
#define BA_AI_THINK_VERT_COLUMN 3u
#define BA_AI_THINK_TOWER 4u
#define BA_AI_THINK_FALLBACK 5u
/*
 * AI planning is intentionally incremental and worst-case bounded.  A real
 * planning micro-step examines at most one six-cell row (or one three-cell
 * vertical candidate); zero-work phase transitions are folded into the same
 * scheduler slot instead of consuming a slot of their own.  Movement timing
 * remains controlled separately by ai_move_speed.
 */
#ifndef BA_AI_WORK_BUDGET
#define BA_AI_WORK_BUDGET 1u
#endif
#ifndef BA_HOT_CLEAR_O2
#define BA_HOT_CLEAR_O2 0
#endif
#if BA_HOT_CLEAR_O2 && defined(__GNUC__) && !defined(__clang__)
#define BA_HOT_CLEAR_ATTR __attribute__((optimize("O2")))
#else
#define BA_HOT_CLEAR_ATTR
#endif
/* User-facing AI tuning remains specified in milliseconds, but is quantized
 * once to native 60 Hz frame intervals. */
#ifndef BA_AI_THINK_INTERVAL_EASY_MS
#define BA_AI_THINK_INTERVAL_EASY_MS 30UL
#endif
#ifndef BA_AI_THINK_INTERVAL_NORMAL_MS
#define BA_AI_THINK_INTERVAL_NORMAL_MS 20UL
#endif
#ifndef BA_AI_THINK_INTERVAL_HARD_MS
#define BA_AI_THINK_INTERVAL_HARD_MS 10UL
#endif
#ifndef BA_AI_MOVE_LEVEL1_MS
#define BA_AI_MOVE_LEVEL1_MS 210u
#endif
#ifndef BA_AI_MOVE_LEVEL2_MS
#define BA_AI_MOVE_LEVEL2_MS 155u
#endif
#ifndef BA_AI_MOVE_LEVEL3_MS
#define BA_AI_MOVE_LEVEL3_MS 130u
#endif
#ifndef BA_AI_MOVE_LEVEL4_MS
#define BA_AI_MOVE_LEVEL4_MS 105u
#endif
#ifndef BA_AI_MOVE_LEVEL5_MS
#define BA_AI_MOVE_LEVEL5_MS 85u
#endif
#ifndef BA_AI_MOVE_LEVEL6_MS
#define BA_AI_MOVE_LEVEL6_MS 65u
#endif
#ifndef BA_AI_MOVE_LEVEL7_MS
#define BA_AI_MOVE_LEVEL7_MS 50u
#endif
#ifndef BA_AI_MOVE_LEVEL8_MS
#define BA_AI_MOVE_LEVEL8_MS 40u
#endif
#ifndef BA_AI_MOVE_LEVEL9_MS
#define BA_AI_MOVE_LEVEL9_MS 30u
#endif
#define BA_MS_TO_FRAMES_NEAREST(ms) ((u8)BA_MS_TO_FRAMES_NEAREST_U32(ms))
#define BA_AI_THINK_EASY_FRAMES BA_MS_TO_FRAMES_NEAREST(BA_AI_THINK_INTERVAL_EASY_MS)
#define BA_AI_THINK_NORMAL_FRAMES BA_MS_TO_FRAMES_NEAREST(BA_AI_THINK_INTERVAL_NORMAL_MS)
#define BA_AI_THINK_HARD_FRAMES BA_MS_TO_FRAMES_NEAREST(BA_AI_THINK_INTERVAL_HARD_MS)
/* AI movement keeps its original average millisecond cadence while actions may
 * occur only on 60 Hz frames.  One unit is 1/10 frame; all configured move
 * speeds are multiples of 5 ms, so ms * 3 / 5 is exact. */
#define BA_MS_TO_Q10_FRAMES(ms) ((u8)(((u16)(ms) * 3u) / 5u))
#define BA_AI_MOVE_LEVEL1_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL1_MS)
#define BA_AI_MOVE_LEVEL2_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL2_MS)
#define BA_AI_MOVE_LEVEL3_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL3_MS)
#define BA_AI_MOVE_LEVEL4_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL4_MS)
#define BA_AI_MOVE_LEVEL5_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL5_MS)
#define BA_AI_MOVE_LEVEL6_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL6_MS)
#define BA_AI_MOVE_LEVEL7_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL7_MS)
#define BA_AI_MOVE_LEVEL8_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL8_MS)
#define BA_AI_MOVE_LEVEL9_Q10 BA_MS_TO_Q10_FRAMES(BA_AI_MOVE_LEVEL9_MS)
#if (BA_AI_THINK_INTERVAL_EASY_MS < 10UL) || (BA_AI_THINK_INTERVAL_EASY_MS > 100UL) || \
    (BA_AI_THINK_INTERVAL_NORMAL_MS < 10UL) || (BA_AI_THINK_INTERVAL_NORMAL_MS > 100UL) || \
    (BA_AI_THINK_INTERVAL_HARD_MS < 10UL) || (BA_AI_THINK_INTERVAL_HARD_MS > 100UL)
#error BA_AI_THINK_INTERVAL_*_MS values must be 10..100 ms
#endif
#if (BA_AI_MOVE_LEVEL1_MS < 20u) || (BA_AI_MOVE_LEVEL1_MS > 250u) || \
    (BA_AI_MOVE_LEVEL2_MS < 20u) || (BA_AI_MOVE_LEVEL2_MS > 250u) || \
    (BA_AI_MOVE_LEVEL3_MS < 20u) || (BA_AI_MOVE_LEVEL3_MS > 250u) || \
    (BA_AI_MOVE_LEVEL4_MS < 20u) || (BA_AI_MOVE_LEVEL4_MS > 250u) || \
    (BA_AI_MOVE_LEVEL5_MS < 20u) || (BA_AI_MOVE_LEVEL5_MS > 250u) || \
    (BA_AI_MOVE_LEVEL6_MS < 20u) || (BA_AI_MOVE_LEVEL6_MS > 250u) || \
    (BA_AI_MOVE_LEVEL7_MS < 20u) || (BA_AI_MOVE_LEVEL7_MS > 250u) || \
    (BA_AI_MOVE_LEVEL8_MS < 20u) || (BA_AI_MOVE_LEVEL8_MS > 250u) || \
    (BA_AI_MOVE_LEVEL9_MS < 20u) || (BA_AI_MOVE_LEVEL9_MS > 250u)
#error BA_AI_MOVE_LEVELn_MS values must be 20..250 ms
#endif

/* Match recognition and hanging/waiting timers use a 50 ms cadence. */
#define BA_AI_MAX_SWAP_ROW BA_VISIBLE_ROWS
#define BA_AI_MAX_VERTICAL_BASE_ROW (BA_AI_MAX_SWAP_ROW - 2u)


#ifdef BA_AI_PROFILE_BOARD_READS
u16 ba_ai_profile_board_reads;
#define BA_AI_READ(g, x, y) (ba_ai_profile_board_reads++, (g)->board[(x)][(y)])
#else
#define BA_AI_READ(g, x, y) ((g)->board[(x)][(y)])
#endif

#define BA_GAME_INTERNAL_STATIC_CHAIN 0x80u
#define BA_GAME_INTERNAL_PRESTOP 0x40u
#define BA_GAME_INTERNAL_GARBAGE_FALLING 0x20u
#define BA_GARBAGE_DROP_PHASE_MASK 0x07u
/* garbage_drop_phase packs three unrelated tiny state values to avoid SRAM:
 * bits 0..2 placement cycle, bits 3..5 5/6 queue-delay cadence, bit 7 previous
 * active-panel rise lock. */
#define BA_GARBAGE_DELAY_PHASE_SHIFT 3u
#define BA_GARBAGE_DELAY_PHASE_MASK 0x38u
#define BA_GARBAGE_PREV_ACTIVE_FLAG 0x80u

static inline __attribute__((always_inline)) u8 BA_HadPreviousActive(const BA_Game *g)
{
	return (u8)((g->garbage_drop_phase & BA_GARBAGE_PREV_ACTIVE_FLAG) != 0u);
}


static u32 BA_PixelsFromNow(const BA_Game *g, u32 now_time);

#define BA_SCHED_MATCH_MASK 0x07u
#define BA_SCHED_AI_SHIFT 3u
#define BA_SCHED_AI_MASK 0x18u
#define BA_SCHED_AI_HARD 0x20u
#define BA_SCHED_AI_EXPERT 0x40u
#define BA_MATCH_SCAN_RELOAD 2u /* run every third 60 Hz frame = 50 ms */

static u8 BA_SchedGetMatch(const BA_Game *g)
{
	return (u8)(g->scheduler_state & BA_SCHED_MATCH_MASK);
}

static void BA_SchedSetMatch(BA_Game *g, u8 value)
{
	g->scheduler_state = (u8)((g->scheduler_state & (u8)~BA_SCHED_MATCH_MASK) |
		(value & BA_SCHED_MATCH_MASK));
}

static u8 BA_SchedGetAI(const BA_Game *g)
{
	return (u8)((g->scheduler_state & BA_SCHED_AI_MASK) >> BA_SCHED_AI_SHIFT);
}

static void BA_SchedSetAI(BA_Game *g, u8 value)
{
	g->scheduler_state = (u8)((g->scheduler_state & (u8)~BA_SCHED_AI_MASK) |
		((value << BA_SCHED_AI_SHIFT) & BA_SCHED_AI_MASK));
}

static u8 BA_AIThinkReload(const BA_Game *g)
{
	u8 frames;
	/* Every planner cadence is now an integer number of 60 Hz simulation frames. */
	if (g->scheduler_state & BA_SCHED_AI_HARD) frames = BA_AI_THINK_HARD_FRAMES;
	else if (g->ai_move_speed >= BA_AI_MOVE_LEVEL2_Q10) frames = BA_AI_THINK_EASY_FRAMES;
	else frames = BA_AI_THINK_NORMAL_FRAMES;
	if (frames < 1u) frames = 1u;
	return (u8)(frames - 1u);
}

static u8 BA_AIThinkBudget(const BA_Game *g)
{
	/* The old 10 ms service could contribute several planner slices to one
	 * displayed frame.  Native 60 Hz timing makes that explicit and bounded:
	 * hard CPUs may use at most four tiny slices in one simulation frame. */
	return (g->scheduler_state & BA_SCHED_AI_HARD) ? 4u : BA_AI_WORK_BUDGET;
}

static u8 BA_AIMoveSpeedFromLevel(u8 ai_level)
{
	switch (ai_level) {
	case 1u: return BA_AI_MOVE_LEVEL1_Q10;
	case 2u: return BA_AI_MOVE_LEVEL2_Q10;
	case 3u: return BA_AI_MOVE_LEVEL3_Q10;
	case 4u: return BA_AI_MOVE_LEVEL4_Q10;
	case 5u: return BA_AI_MOVE_LEVEL5_Q10;
	case 6u: return BA_AI_MOVE_LEVEL6_Q10;
	case 7u: return BA_AI_MOVE_LEVEL7_Q10;
	case 8u: return BA_AI_MOVE_LEVEL8_Q10;
	case 9u: return BA_AI_MOVE_LEVEL9_Q10;
	default: return BA_AI_MOVE_LEVEL5_Q10;
	}
}

#define BA_GARBAGE_PLACE_BLOCKED 0u
#define BA_GARBAGE_PLACE_PLACED 1u
#define BA_GARBAGE_PLACE_INVALID 2u

/*
 * Match/garbage marks are row masks rather than a tightly packed 180-bit
 * bitmap.  Six useful bits per row cost 30 bytes per plane instead of 23,
 * but every hot mark operation becomes one byte load plus a bit operation.
 * The +14 bytes total SRAM are intentionally traded for speed.
 */
#define BA_MARK_BYTES BA_ROWS
#define BA_MARK_ROW_MASK 0x3fu

static u8 ba_to_be_cleared[BA_MARK_BYTES];
static u8 ba_garbage_to_be_cleared[BA_MARK_BYTES];
static u8 ba_garbage_row_masks[BA_ROWS];

static void BA_FindTowerHeight(BA_Game *g);

static inline __attribute__((always_inline)) u8 BA_MarkGet(const u8 *marks, u8 x, u8 y)
{
	return (u8)((marks[y] >> x) & 1u);
}

static inline __attribute__((always_inline)) void BA_MarkSet(u8 *marks, u8 x, u8 y)
{
	marks[y] |= (u8)(1u << x);
}

static inline __attribute__((always_inline)) void BA_MarkClear(u8 *marks, u8 x, u8 y)
{
	marks[y] &= (u8)~(1u << x);
}

static void BA_MatchMarksResetRows(u8 rows)
{
	u8 i;
	for (i = 0u; i < rows; i++) ba_to_be_cleared[i] = 0u;
}

static void BA_MatchMarksReset(void)
{
	BA_MatchMarksResetRows(BA_ROWS);
}

static void BA_GarbageMarksReset(void)
{
	u8 i;
	for (i = 0u; i < BA_ROWS; i++) ba_garbage_to_be_cleared[i] = 0u;
}

static void BA_MarksReset(void)
{
	BA_MatchMarksReset();
	BA_GarbageMarksReset();
}

static u8 BA_ChainIsUsed(const BA_Game *g, u8 chain)
{
	return (u8)((g->chain_used[chain >> 3] >> (chain & 7u)) & 1u);
}

static void BA_ChainSetUsed(BA_Game *g, u8 chain)
{
	g->chain_used[chain >> 3] |= (u8)(1u << (chain & 7u));
}

static void BA_ChainClearUsed(BA_Game *g, u8 chain)
{
	g->chain_used[chain >> 3] &= (u8)~(1u << (chain & 7u));
}

static inline __attribute__((always_inline)) u8 BA_AnyChainUsed(const BA_Game *g)
{
	return (u8)(g->chain_used[0] | g->chain_used[1] |
		g->chain_used[2] | g->chain_used[3]);
}

static u8 BA_CellIsBasic(BA_Cell block)
{
	return (u8)((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR);
}

static inline __attribute__((always_inline)) u8 BA_CellIsStableBasic(BA_Cell block)
{
	return (u8)(((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR) &&
		((block & BA_CELL_STATE_MASK) == 0u));
}

static inline __attribute__((always_inline)) u8 BA_CellGarbageFast(BA_Cell block)
{
	u8 special;
	if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR) return 0u;
	special = (u8)(block & BA_CELL_SPECIAL_MASK);
	if (special == (BA_CELL_SPECIAL_GARBAGE << BA_CELL_SPECIAL_SHIFT)) return BA_GARBAGE_NORMAL;
	if (special == (BA_CELL_SPECIAL_GRAY << BA_CELL_SPECIAL_SHIFT)) return BA_GARBAGE_GRAY;
	return 0u;
}

static u8 BA_CellIsEmpty(BA_Cell block)
{
	return (u8)(block == BA_CELL_EMPTY);
}

static BA_Cell BA_MakeBasic(u8 color, u8 state, u8 timer, u8 chain)
{
	return (BA_Cell)((color & 7u) |
		((BA_Cell)(state & 3u) << BA_CELL_STATE_SHIFT) |
		((BA_Cell)(timer & 63u) << BA_CELL_TIMER_SHIFT) |
		((BA_Cell)(chain & 31u) << BA_CELL_CHAIN_SHIFT));
}

static BA_Cell BA_MakeGarbage(u8 garbage_type, u16 id)
{
	u8 special = (garbage_type == BA_GARBAGE_GRAY) ? BA_CELL_SPECIAL_GRAY : BA_CELL_SPECIAL_GARBAGE;
	return (BA_Cell)(BA_CELL_SPECIAL_COLOR |
		((BA_Cell)special << BA_CELL_SPECIAL_SHIFT) |
		((BA_Cell)(id & BA_GARBAGE_ID_MAX) << BA_CELL_GARBAGE_ID_SHIFT));
}

static inline __attribute__((always_inline,unused)) u16 BA_GetGarbageId(BA_Cell block)
{
	return (u16)((block & BA_CELL_GARBAGE_ID_MASK) >> BA_CELL_GARBAGE_ID_SHIFT);
}

static inline __attribute__((always_inline,unused)) u8 BA_GetBlockChain(BA_Cell block)
{
	if (!BA_CellIsBasic(block)) return 0u;
	return (u8)((block & BA_CELL_CHAIN_MASK) >> BA_CELL_CHAIN_SHIFT);
}

u8 BA_GetCellGarbage(BA_Cell block)
{
	u8 special;
	if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR) {
		return 0u;
	}
	special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
	if (special == BA_CELL_SPECIAL_GARBAGE) {
		return BA_GARBAGE_NORMAL;
	}
	if (special == BA_CELL_SPECIAL_GRAY) {
		return BA_GARBAGE_GRAY;
	}
	return 0u;
}

u8 BA_GetCellEventTimer(BA_Cell block)
{
	if (!BA_CellIsBasic(block)) {
		return 0u;
	}
	return (u8)((block & BA_CELL_TIMER_MASK) >> BA_CELL_TIMER_SHIFT);
}

u8 BA_GetCellColor(BA_Cell block)
{
	return (u8)(block & BA_CELL_COLOR_MASK);
}

u8 BA_IsWaiting(BA_Cell block)
{
	return (u8)(BA_CellIsBasic(block) &&
		((block & BA_CELL_STATE_MASK) == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)));
}

u8 BA_IsHanging(BA_Cell block)
{
	return (u8)(BA_CellIsBasic(block) &&
		((block & BA_CELL_STATE_MASK) == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT)));
}

u8 BA_IsFalling(BA_Cell block)
{
	return (u8)(BA_CellIsBasic(block) &&
		((block & BA_CELL_STATE_MASK) == (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT)));
}

BA_Cell BA_GetBlockWithoutChain(BA_Cell block)
{
	if (!BA_CellIsBasic(block)) {
		return block;
	}
	return (BA_Cell)(block & (BA_Cell)~BA_CELL_CHAIN_MASK);
}

BA_Cell BA_GetCell(const BA_Game *g, u8 x, u8 y)
{
	if (x >= BA_COLS || y >= BA_ROWS) {
		return BA_CELL_EMPTY;
	}
	return g->board[x][y];
}

static BA_Cell BA_BlockWithChain(BA_Cell block, u8 chain)
{
	if (!BA_CellIsBasic(block)) {
		return block;
	}
	return (BA_Cell)((block & (BA_Cell)~BA_CELL_CHAIN_MASK) |
		((BA_Cell)(chain & 31u) << BA_CELL_CHAIN_SHIFT));
}

static inline __attribute__((always_inline,unused)) BA_Cell BA_BlockWithStateTimer(BA_Cell block, u8 state, u8 timer)
{
	if (!BA_CellIsBasic(block)) return block;
	return (BA_Cell)((block & (BA_Cell)~(BA_CELL_STATE_MASK | BA_CELL_TIMER_MASK)) |
		((BA_Cell)(state & 3u) << BA_CELL_STATE_SHIFT) |
		((BA_Cell)(timer & 63u) << BA_CELL_TIMER_SHIFT));
}

static inline __attribute__((always_inline)) void BA_ActiveMarkRow(BA_Game *g, u8 row)
{
	if (row < 16u) g->active_rows |= (u16)(1u << row);
}

static u16 BA_Rand2(BA_Game *g)
{
	g->next_random_number = g->next_random_number * 1103515245UL + 12345UL;
	/* Historical ANSI-C rand output: bits 16..30.  Spell the shifts/mask out
	 * directly so AVR never needs generic divide/modulo helpers here. */
	return (u16)((g->next_random_number >> 16u) & 0x7fffu);
}

static u16 BA_GarbageRand2(BA_Game *g)
{
	g->garbage_random_number = g->garbage_random_number * 1103515245UL + 12345UL;
	return (u16)((g->garbage_random_number >> 16u) & 0x7fffu);
}

static inline __attribute__((always_inline)) u8 BA_Mod6(u16 value)
{
	u8 r = pgm_read_byte(&ba_mod6_byte_lut[(u8)value]);
	r = (u8)(r + (u8)(pgm_read_byte(&ba_mod6_byte_lut[(u8)(value >> 8u)]) << 2u));
	/* r <= 25.  Three bounded subtracts are cheaper than a 16-bit modulo. */
	if (r >= 18u) r = (u8)(r - 18u);
	if (r >= 12u) r = (u8)(r - 12u);
	if (r >= 6u) r = (u8)(r - 6u);
	return r;
}

static inline __attribute__((always_inline)) u8 BA_Mod3(u16 value)
{
	u8 r = BA_Mod6(value);
	return (r >= 3u) ? (u8)(r - 3u) : r;
}

static u8 BA_FirstUnusedChain(BA_Game *g)
{
	u8 byte_index;
	for (byte_index = 0u; byte_index < BA_CHAIN_USED_BYTES; byte_index++) {
		u8 used = g->chain_used[byte_index];
		u8 bit;
		if (byte_index == 0u) used |= 1u; /* chain 0 is reserved */
		if (used == 0xffu) continue;
		for (bit = 0u; bit < 8u; bit++) {
			if ((used & (u8)(1u << bit)) == 0u) {
				return (u8)((byte_index << 3u) + bit);
			}
		}
	}
	return 0u;
}

static void BA_AwardStopMax(BA_Game *g, u16 frames)
{
	if ((s16)frames > g->stop) g->stop = (s16)frames;
}

/* Classic TA rise table, mirrored from Panel Attack's classic engine data.
 * Values are the number of 60 Hz frames required to rise one full 16-pixel
 * row.  Internally Block Attack still tracks a BA_BSIZE fine-rise phase and a
 * Q8 milliseconds-per-fine-step velocity, so convert once at load/update time. */
static const u16 ba_speed_row_frames[99] PROGMEM = {
	942u, 983u, 838u, 790u, 755u, 695u, 649u, 604u, 570u, 515u,
	474u, 444u, 394u, 370u, 347u, 325u, 306u, 289u, 271u, 256u,
	240u, 227u, 213u, 201u, 189u, 178u, 169u, 158u, 148u, 138u,
	129u, 120u, 112u, 105u, 99u, 92u, 86u, 82u, 77u, 73u,
	69u, 66u, 62u, 59u, 56u, 54u, 52u, 50u, 48u, 47u,
	47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u,
	47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u,
	47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u,
	47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u,
	47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u, 47u
};

static const u8 ba_panels_to_next_speed[99] PROGMEM = {
	9u, 12u, 12u, 12u, 12u, 12u, 15u, 15u, 18u, 18u,
	24u, 24u, 24u, 24u, 24u, 24u, 21u, 18u, 18u, 18u,
	36u, 36u, 36u, 36u, 36u, 36u, 36u, 36u, 36u, 36u,
	39u, 39u, 39u, 39u, 39u, 39u, 39u, 39u, 39u, 39u,
	45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u,
	45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u,
	45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u,
	45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u,
	45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u,
	45u, 45u, 45u, 45u, 45u, 45u, 45u, 45u, 255u
};


static u8 BA_ClampSpeedLevel(u8 speed_level)
{
	if (speed_level < 1u) return 1u;
	if (speed_level > 99u) return 99u;
	return speed_level;
}

static u32 BA_SpeedFromLevel(u8 speed_level)
{
	u32 row_frames = pgm_read_word(&ba_speed_row_frames[BA_ClampSpeedLevel(speed_level) - 1u]);
	/* Q8 ms per BA fine-rise step. One full row uses BA_BSIZE fine steps;
	 * 60 Hz frame = 1000/60 ms, so
	 * row_frames * 1000 * 256 / (BA_BSIZE * 60) == row_frames * 256 / 3. */
	return ((row_frames * 256UL) + 1UL) / 3UL;
}

static void BA_OnPanelPopped(BA_Game *g)
{
	if (g->speed_level >= 99u) return;
	if (g->panels_to_speedup > 0u) g->panels_to_speedup--;
	if (g->panels_to_speedup == 0u) {
		g->speed_level++;
		g->speed_q8 = BA_SpeedFromLevel(g->speed_level);
		g->panels_to_speedup = pgm_read_byte(&ba_panels_to_next_speed[g->speed_level - 1u]);
		g->nr_pushed_pixel = (u16)BA_PixelsFromNow(g, g->ticks);
	}
}

static inline __attribute__((always_inline)) u8 BA_LineEmpty(const BA_Game *g, u8 line_nr)
{
	/* Six fixed columns: unroll this frequent garbage-staging query. */
	return (u8)(g->board[0][line_nr] == BA_CELL_EMPTY &&
		g->board[1][line_nr] == BA_CELL_EMPTY &&
		g->board[2][line_nr] == BA_CELL_EMPTY &&
		g->board[3][line_nr] == BA_CELL_EMPTY &&
		g->board[4][line_nr] == BA_CELL_EMPTY &&
		g->board[5][line_nr] == BA_CELL_EMPTY);
}

static void BA_ClearBoard(BA_Game *g)
{
	u8 x;
	u8 y;
	g->waiting_count = 0u;
	for (x = 0u; x < BA_COLS; x++) {
		for (y = 0u; y < BA_ROWS; y++) {
			g->board[x][y] = BA_CELL_EMPTY;
		}
	}
}

static u8 BA_SourceRowColor(u16 packed, u8 column)
{
	while (column-- != 0u) packed = (u16)(packed / 6u);
	return (u8)(packed % 6u);
}

static u16 BA_PackSourceRow(const u8 colors[BA_PLAY_COLS])
{
	u16 packed = 0u;
	u16 factor = 1u;
	u8 column;
	for (column = 0u; column < BA_PLAY_COLS; column++) {
		packed = (u16)(packed + (u16)colors[column] * factor);
		factor = (u16)(factor * 6u);
	}
	return packed;
}

static void BA_GeneratePanelRow(BA_Game *g, u8 colors[BA_PLAY_COLS], u8 have_previous)
{
	u8 column;
	for (column = 0u; column < BA_PLAY_COLS; column++) {
		u8 color;
		do {
			color = BA_Mod6(BA_Rand2(g));
		} while ((have_previous && color == BA_SourceRowColor(g->panel_source_row, column)) ||
			(column != 0u && color == colors[column - 1u]));
		colors[column] = color;
	}
	g->panel_source_row = BA_PackSourceRow(colors);
}

static void BA_PutStartBlocks(BA_Game *g, u32 seed)
{
	u8 row;
	u8 column;
	u8 colors[BA_PLAY_COLS];
	u8 heights[BA_PLAY_COLS] = { 7u, 7u, 7u, 7u, 7u, 7u };
	BA_ClearBoard(g);
	g->next_random_number = seed;
	g->panel_source_row = 0u;
	/* Classic Normal uses full adjacent denial.  Generate the same way as the
	 * classic PanelGenerator: no color may equal the source panel below it and
	 * no horizontal neighbor may share its color. */
	for (row = 0u; row < 7u; row++) {
		BA_GeneratePanelRow(g, colors, (u8)(row != 0u));
		for (column = 0u; column < BA_PLAY_COLS; column++) {
			g->board[column][row] = BA_MakeBasic(colors[column], BA_CELL_STATE_STABLE, 0u, 0u);
		}
	}
	/* Remove twelve topmost panels, re-rolling only an already-empty column.
	 * The previous four-cut cap was not a TA rule and artificially prevented
	 * very short opening columns. */
	for (row = 0u; row < 12u; row++) {
		do {
			column = BA_Mod6(BA_Rand2(g));
		} while (heights[column] == 0u);
		heights[column]--;
		g->board[column][heights[column]] = BA_CELL_EMPTY;
	}
}


void BA_GameNew(BA_Game *g, u32 seed, u8 vs_mode, u8 ai_enabled, u8 ai_level, u8 speed_level, u8 handicap)
{
	u8 *raw = (u8 *)g;
	u16 raw_index;
	u8 i;
	/*
	 * Clear every byte, including padding and inactive event slots.  Besides
	 * making restarts fully deterministic, this allows equal AVR builds to
	 * hash BA_Versus directly for inexpensive netplay desync checks.
	 */
	for (raw_index = 0u; raw_index < (u16)sizeof(*g); raw_index++) {
		raw[raw_index] = 0u;
	}
	for (i = 0u; i < BA_NUMBER_OF_CHAINS; i++) {
		g->chain_size[i] = 0u;
	}
	for (i = 0u; i < BA_CHAIN_USED_BYTES; i++) {
		g->chain_used[i] = 0u;
	}
	for (i = 0u; i < BA_GARBAGE_QUEUE_MAX; i++) {
		g->send_queue[i].grey = 0u;
		g->send_queue[i].width = 0u;
		g->send_queue[i].height = 0u;
		BA_GarbageSetGrey(&g->send_queue[i], 0u);
		BA_GarbageSetDelay(&g->send_queue[i], 0u);
	}
	g->send_count = 0u;
	g->pop_count = 0u;
	g->waiting_count = 0u;
	g->ticks = 0UL;
	g->game_started_at = BA_START_DELAY_FRAMES;
	g->game_ended_after = 0UL;
	g->pushed_pixel_at = g->game_started_at;
	g->last_ai_move = BA_START_DELAY_FRAMES * 10UL;
	g->stop = 0;
	g->score = (u32)(1000u * handicap);
	g->lines_cleared = 0u;
	g->panel_source_row = 0u;
	g->nr_pushed_pixel = 0u;
	g->active_rows = 0u;
	g->hang_ticks = 0u;
	g->next_garbage_number = 10u;
	g->speed_level = BA_ClampSpeedLevel(speed_level);
	g->speed_q8 = BA_SpeedFromLevel(g->speed_level);
	g->panels_to_speedup = pgm_read_byte(&ba_panels_to_next_speed[g->speed_level - 1u]);
	g->garbage_random_number = seed ^ 0x9E3779B9UL;
	g->pixels = 0u;
	g->tower_height = 0u;
	g->garbage_shake_frames = 0u;
	g->cursor_x = 2u;
	g->cursor_y = 3u;
	g->combo = 0u;
	g->combo_ticks = 0u;
	g->chain = 0u;
	g->basic_block_variants = BA_BASIC_BLOCK_VARIANTS;
	g->pending_combo_count = 0u;
	g->garbage_drop_phase = 0u;
	g->game_over = 0u;
	g->won = 0u;
	g->draw = 0u;
	g->vs_mode = vs_mode;
	g->ai_enabled = BA_ENABLE_AI ? ai_enabled : 0u;
	g->scheduler_state = 0u;
	if (ai_level >= 6u) g->scheduler_state |= BA_SCHED_AI_HARD;
	if (ai_level >= 8u) g->scheduler_state |= BA_SCHED_AI_EXPERT;
	g->ai_move_speed = BA_AIMoveSpeedFromLevel(ai_level);
	BA_SchedSetMatch(g, BA_MATCH_SCAN_RELOAD);
	BA_SchedSetAI(g, BA_AIThinkReload(g));
	g->ai_line_offset = 0;
	g->ai_line_to_clear = 0;
	g->ai_color_to_clear = 0;
	g->ai_status = 0u;
	g->ai_first_line_created = 0u;
	g->ai_think_phase = BA_AI_THINK_NONE;
	g->ai_scan_line = 0;
	g->ai_scan_color = 0u;
	g->ai_scan_flags = 0u;
	for (i = 0u; i < 7u; i++) {
		g->ai_scan_colors[i] = 0u;
	}
	for (i = 0u; i < BA_PENDING_COMBO_MAX; i++) {
		g->pending_combo_values[i] = 0u;
	}
	g->event_flags = 0u;
	BA_PutStartBlocks(g, seed);
	BA_FindTowerHeight(g);
	BA_MarksReset();
}

void BA_NewVersus(BA_Versus *vs, u32 seed, u8 p2_ai, u8 ai_level, u8 speed_level, u8 handicap_p1, u8 handicap_p2)
{
	u8 *raw = (u8 *)vs;
	u16 raw_index;
	/* Clear BA_Versus tail padding as well as both game states. */
	for (raw_index = 0u; raw_index < (u16)sizeof(*vs); raw_index++) {
		raw[raw_index] = 0u;
	}
	BA_GameNew(&vs->p1, seed, 1u, 0u, ai_level, speed_level, handicap_p1);
	BA_GameNew(&vs->p2, seed, 1u, p2_ai, ai_level, speed_level, handicap_p2);
	/* Stagger the two 50 ms scans across native 60 Hz frames.  P1 first scans
	 * on frame 3 after GO; P2 first scans on frame 1. */
	BA_SchedSetMatch(&vs->p1, BA_MATCH_SCAN_RELOAD);
	BA_SchedSetMatch(&vs->p2, 0u);
	vs->finished = 0u;
	vs->winner = 0u;
}

static void BA_SetPlayerWon(BA_Game *g)
{
	if (!g->game_over || !g->won) {
		g->game_ended_after = g->ticks - g->game_started_at;
	}
	g->game_over = 1u;
	g->won = 1u;
	g->draw = 0u;
	g->event_flags |= BA_GAME_EVENT_WIN;
}

static void BA_SetDraw(BA_Game *g)
{
	g->game_over = 1u;
	g->won = 0u;
	g->draw = 1u;
	g->event_flags |= BA_GAME_EVENT_DRAW;
}

static void BA_SetGameOver(BA_Game *g)
{
	if (!g->game_over) {
		g->game_ended_after = g->ticks - g->game_started_at;
	}
	g->game_over = 1u;
	g->event_flags |= BA_GAME_EVENT_GAME_OVER;
}

static void BA_RecordPop(BA_Game *g, u8 x, u8 y, u8 color)
{
	if (g->pop_count >= BA_POP_EVENT_MAX) {
		return;
	}
	g->pop_x[g->pop_count] = x;
	g->pop_y[g->pop_count] = y;
	g->pop_color[g->pop_count] = (u8)(color & 7u);
	g->pop_count++;
}

static void BA_QueueGarbage(BA_Game *g, u8 width, u8 height, u8 grey)
{
	if (g->send_count >= BA_GARBAGE_QUEUE_MAX) {
		return;
	}
	BA_GarbageSetGrey(&g->send_queue[g->send_count], grey);
	g->send_queue[g->send_count].width = width;
	g->send_queue[g->send_count].height = height;
	BA_GarbageSetDelay(&g->send_queue[g->send_count], BA_GARBAGE_DELAY_COUNTER_MAX);
	g->send_count++;
}

static void BA_QueueComboGarbage(BA_Game *g, u8 combo)
{
	/*
	 * Use the original TA combo table, including the larger multi-row sends for
	 * 13+ clears. Splitting full-width attacks into 6x1 chunks keeps the AVR
	 * staging path small while preserving the delivered shape/count.
	 */
	switch (combo) {
	case 4u:
		BA_QueueGarbage(g, 3u, 1u, 0u);
		break;
	case 5u:
		BA_QueueGarbage(g, 4u, 1u, 0u);
		break;
	case 6u:
		BA_QueueGarbage(g, 5u, 1u, 0u);
		break;
	case 7u:
		BA_QueueGarbage(g, 6u, 1u, 0u);
		break;
	case 8u:
		BA_QueueGarbage(g, 3u, 1u, 0u);
		BA_QueueGarbage(g, 4u, 1u, 0u);
		break;
	case 9u:
		BA_QueueGarbage(g, 4u, 1u, 0u);
		BA_QueueGarbage(g, 4u, 1u, 0u);
		break;
	case 10u:
		BA_QueueGarbage(g, 5u, 1u, 0u);
		BA_QueueGarbage(g, 5u, 1u, 0u);
		break;
	case 11u:
		BA_QueueGarbage(g, 5u, 1u, 0u);
		BA_QueueGarbage(g, 6u, 1u, 0u);
		break;
	case 12u:
		BA_QueueGarbage(g, 6u, 1u, 0u);
		BA_QueueGarbage(g, 6u, 1u, 0u);
		break;
	case 13u:
		BA_QueueGarbage(g, 6u, 1u, 0u);
		BA_QueueGarbage(g, 6u, 1u, 0u);
		BA_QueueGarbage(g, 6u, 1u, 0u);
		break;
	default:
		if (combo >= 27u) {
			u8 rows;
			for (rows = 0u; rows < 8u; rows++) BA_QueueGarbage(g, 6u, 1u, 0u);
		}
		else if (combo >= 20u) {
			u8 rows;
			for (rows = 0u; rows < 6u; rows++) BA_QueueGarbage(g, 6u, 1u, 0u);
		}
		else if (combo >= 14u) {
			u8 rows;
			for (rows = 0u; rows < 4u; rows++) BA_QueueGarbage(g, 6u, 1u, 0u);
		}
		break;
	}
}

static void BA_RecordPendingCombo(BA_Game *g, u8 combo)
{
	if (combo < 4u) {
		return;
	}
	if (g->pending_combo_count >= BA_PENDING_COMBO_MAX) {
		return;
	}
	g->pending_combo_values[g->pending_combo_count] = combo;
	g->pending_combo_count++;
}

static void BA_FlushPendingComboGarbage(BA_Game *g)
{
	u8 i;
	for (i = 0u; i < g->pending_combo_count; i++) {
		BA_QueueComboGarbage(g, g->pending_combo_values[i]);
		g->pending_combo_values[i] = 0u;
	}
	g->pending_combo_count = 0u;
}

static u8 BA_FindGarbageStart(const BA_Game *g, u8 height, u8 *start_position)
{
	u8 start;
	u8 row;

	/*
	 * Row BA_ROWS-1 remains an empty overflow/sentinel row.  A garbage object
	 * may use rows 12..BA_ROWS-2, but every row in its requested height must be
	 * empty.  Looking only at the first row allowed a tall new object to
	 * overwrite an older staged object in the next row.
	 */
	for (start = BA_VISIBLE_ROWS; (u16)start + height <= (u16)(BA_ROWS - 1u); start++) {
		u8 clear = 1u;
		for (row = start; row < (u8)(start + height); row++) {
			if (!BA_LineEmpty(g, row)) {
				clear = 0u;
				break;
			}
		}
		if (clear) {
			*start_position = start;
			return 1u;
		}
	}
	return 0u;
}

static u8 BA_CreateGarbage(BA_Game *g, u8 wide, u8 height)
{
	u8 start_position;
	u8 start;
	u8 end;
	u8 i;
	u8 j;
	if (wide == 0u || height == 0u) {
		return 0u;
	}
	if (wide > BA_PLAY_COLS) {
		wide = BA_PLAY_COLS;
	}
	if (height > BA_VISIBLE_ROWS) {
		height = BA_VISIBLE_ROWS;
	}
	if (!BA_FindGarbageStart(g, height, &start_position)) {
		return 0u;
	}
	/* Classic TA width-specific garbage drop columns. The low three bits hold
	 * the placement phase; bit 7 is borrowed for previous-frame active rise-lock. */
	{
		u8 phase = (u8)(g->garbage_drop_phase & BA_GARBAGE_DROP_PHASE_MASK);
		switch (wide) {
		case 1u: start = phase; break;
		case 2u: start = (u8)((phase % 3u) * 2u); break;
		case 3u: start = (u8)((phase & 1u) * 3u); break;
		case 4u: start = (u8)(phase % 3u); break;
		case 5u: start = (u8)(phase & 1u); break;
		default: start = 0u; break;
		}
		phase++;
		if (phase >= 6u) phase = 0u;
		g->garbage_drop_phase = (u8)((g->garbage_drop_phase & (u8)~BA_GARBAGE_DROP_PHASE_MASK) | phase);
	}
	end = (u8)(start + wide);
	for (i = start_position; i < start_position + height; i++) {
		for (j = start; j < end; j++) {
			g->board[j][i] = BA_MakeGarbage(BA_GARBAGE_NORMAL, g->next_garbage_number);
		}
	}
	g->next_garbage_number++;
	if (g->next_garbage_number > BA_GARBAGE_ID_MAX) {
		g->next_garbage_number = 10u;
	}
	g->event_flags |= BA_GAME_INTERNAL_GARBAGE_FALLING;
	return 1u;
}

static u8 BA_CreateGreyGarbage(BA_Game *g)
{
	u8 start_position;
	u8 j;
	if (!BA_FindGarbageStart(g, 1u, &start_position)) {
		return 0u;
	}
	for (j = 0u; j < BA_PLAY_COLS; j++) {
		g->board[j][start_position] = BA_MakeGarbage(BA_GARBAGE_GRAY, g->next_garbage_number);
	}
	g->next_garbage_number++;
	if (g->next_garbage_number > BA_GARBAGE_ID_MAX) {
		g->next_garbage_number = 10u;
	}
	g->event_flags |= BA_GAME_INTERNAL_GARBAGE_FALLING;
	return 1u;
}

static u8 BA_PlaceGarbageItem(BA_Game *g, const BA_Garbage *item)
{
	if (BA_GarbageIsGrey(item)) {
		return BA_CreateGreyGarbage(g) ? BA_GARBAGE_PLACE_PLACED : BA_GARBAGE_PLACE_BLOCKED;
	}
	if (item->width == 0u || item->height == 0u) {
		return BA_GARBAGE_PLACE_INVALID;
	}
	return BA_CreateGarbage(g, item->width, item->height) ?
		BA_GARBAGE_PLACE_PLACED : BA_GARBAGE_PLACE_BLOCKED;
}

void BA_GamePushGarbage(BA_Game *g, const BA_Garbage *items, u8 count)
{
	u8 i;
	for (i = 0u; i < count; i++) {
		u8 result = BA_PlaceGarbageItem(g, &items[i]);
		if (result == BA_GARBAGE_PLACE_BLOCKED) {
			/* Preserve item ordering: do not let a later, smaller attack jump
			 * ahead of an earlier item that is waiting for staging space. */
			break;
		}
	}
}

u8 BA_GamePopSendGarbage(BA_Game *g, BA_Garbage *dst, u8 max_count)
{
	u8 i;
	u8 count = g->send_count;
	u8 remaining;
	if (count > max_count) {
		count = max_count;
	}
	for (i = 0u; i < count; i++) {
		dst[i] = g->send_queue[i];
	}

	/*
	 * Preserve queue entries that did not fit in this bounded pop.  The old
	 * implementation reset send_count unconditionally, silently discarding
	 * every item after max_count.  Versus mode normally drains the full queue,
	 * but partial pops are useful for paced garbage delivery and are part of
	 * this public API's contract.
	 */
	remaining = (u8)(g->send_count - count);
	for (i = 0u; i < remaining; i++) {
		g->send_queue[i] = g->send_queue[(u8)(i + count)];
	}
	g->send_count = remaining;
	return count;
}

static inline __attribute__((always_inline)) u8 BA_ExpandHorizontalMask(u8 seeds, u8 allowed)
{
	u16 base = (u16)((u16)allowed << 3u);
	u8 lo = pgm_read_byte(&ba_expand_horizontal_lo_lut[base | (seeds & 0x07u)]);
	u8 hi = pgm_read_byte(&ba_expand_horizontal_hi_lut[base | (seeds >> 3u)]);
	return (u8)(lo | hi);
}

static inline __attribute__((always_inline)) u8 BA_GarbageRowMaskForId(
	const BA_Game *g, u8 y, BA_Cell id_bits)
{
	u8 x;
	u8 mask = 0u;
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		BA_Cell cell = g->board[x][y];
		if (BA_CellGarbageFast(cell) == BA_GARBAGE_NORMAL &&
			(cell & BA_CELL_GARBAGE_ID_MASK) == id_bits) {
			mask |= (u8)(1u << x);
		}
	}
	return mask;
}

static u8 BA_ApplyMarkedRowMask(u8 *marks, u8 y, u8 mask)
{
	u8 old = marks[y];
	marks[y] = (u8)(old | (mask & BA_MARK_ROW_MASK));
	return (u8)(marks[y] != old);
}

/* Expand only through the touched garbage object's ID. This preserves the
 * constant-stack iterative traversal without allowing adjacent separately
 * created garbage objects to join the clear merely because their edges touch. */
static void BA_ExpandGarbageMarksById(BA_Game *g, BA_Cell id_bits)
{
	u8 y;
	u8 changed;
	for (y = 0u; y < BA_ROWS; y++) {
		ba_garbage_row_masks[y] = BA_GarbageRowMaskForId(g, y, id_bits);
	}
	do {
		u8 adjacent_allowed = 0u;
		changed = 0u;
		for (y = 0u; y < BA_ROWS; y++) {
			u8 allowed = ba_garbage_row_masks[y];
			u8 seeds = (u8)(ba_garbage_to_be_cleared[y] & allowed);
			if (y > 0u) seeds |= (u8)(ba_garbage_to_be_cleared[y - 1u] & adjacent_allowed);
			seeds = BA_ExpandHorizontalMask(seeds, allowed);
			changed |= BA_ApplyMarkedRowMask(ba_garbage_to_be_cleared, y, seeds);
			adjacent_allowed = allowed;
		}
		adjacent_allowed = 0u;
		for (y = BA_ROWS; y > 0u; y--) {
			u8 row = (u8)(y - 1u);
			u8 allowed = ba_garbage_row_masks[row];
			u8 seeds = (u8)(ba_garbage_to_be_cleared[row] & allowed);
			if (row + 1u < BA_ROWS) seeds |= (u8)(ba_garbage_to_be_cleared[row + 1u] & adjacent_allowed);
			seeds = BA_ExpandHorizontalMask(seeds, allowed);
			changed |= BA_ApplyMarkedRowMask(ba_garbage_to_be_cleared, row, seeds);
			adjacent_allowed = allowed;
		}
	} while (changed);
}

/*
 * Clear one exposed horizontal line of a garbage object and discard marks for
 * the same object's cells above it.  This is the iterative equivalent of the
 * old right/down recursion.  Requiring an actual garbage cell also prevents a
 * packed basic block whose timer/chain bits happen to resemble the garbage ID
 * from being converted accidentally.
 */
static s8 BA_GarbageClearer(BA_Game *g, s8 x, s8 y, u16 number, u8 a_line_to_clear, u8 chain)
{
	u8 row;
	u8 frontier;
	BA_Cell id_bits = (BA_Cell)((number & BA_GARBAGE_ID_MAX) << BA_CELL_GARBAGE_ID_SHIFT);
	if (x < 0 || x >= (s8)BA_COLS || y < 0 || y >= (s8)BA_ROWS) return -1;
	{
		BA_Cell first = g->board[(u8)x][(u8)y];
		if (BA_CellGarbageFast(first) == 0u ||
			(first & BA_CELL_GARBAGE_ID_MASK) != id_bits) return -1;
	}

	frontier = (u8)(1u << (u8)x);
	for (row = (u8)y; row < BA_ROWS && frontier != 0u; row++) {
		u8 object_mask = 0u;
		u8 reached;
		u8 column;

		for (column = 0u; column < BA_PLAY_COLS; column++) {
			BA_Cell cell = g->board[column][row];
			if (BA_CellGarbageFast(cell) != 0u &&
				(cell & BA_CELL_GARBAGE_ID_MASK) == id_bits) {
				object_mask |= (u8)(1u << column);
			}
		}

		reached = (u8)(frontier & object_mask);
		do {
			u8 previous = reached;
			reached |= (u8)((reached << 1u) & object_mask);
			if (reached == previous) break;
		} while (1);

		/* Clear every reached mark with one row-mask operation. */
		ba_garbage_to_be_cleared[row] &= (u8)~reached;
		if (a_line_to_clear && row == (u8)y) {
			u8 reveal_rank = 0u;
			u8 reveal_colors[BA_PLAY_COLS];
			u8 have_left = 0u;
			u8 left_color = 0u;

			/* Garbage conversion has its own RNG stream, but it follows the same
			 * classic color-denial rules as ordinary generated panels.  Generate the
			 * row left-to-right first, then reveal it right-to-left.  That keeps the
			 * visual TA order without allowing garbage RNG to manufacture an immediate
			 * horizontal/vertical ghost match. */
			for (column = 0u; column < BA_PLAY_COLS; column++) {
				if (reached & (u8)(1u << column)) {
					u8 color;
					u8 below_valid = 0u;
					u8 below_color = 0u;
					if (row > 0u && BA_CellIsBasic(g->board[column][row - 1u])) {
						below_valid = 1u;
						below_color = BA_GetCellColor(g->board[column][row - 1u]);
					}
					do {
						color = BA_Mod6(BA_GarbageRand2(g));
					} while ((below_valid && color == below_color) ||
						(have_left && color == left_color));
					reveal_colors[column] = color;
					have_left = 1u;
					left_color = color;
				}
				else if (BA_CellIsBasic(g->board[column][row])) {
					have_left = 1u;
					left_color = BA_GetCellColor(g->board[column][row]);
				}
				else {
					have_left = 0u;
				}
			}

			/* TA garbage pops right-to-left.  Keep the same single traversal and
			 * encode the reveal schedule in the existing six-bit hanging timer. */
			for (column = BA_PLAY_COLS; column > 0u; column--) {
				u8 cx = (u8)(column - 1u);
				if (reached & (u8)(1u << cx)) {
					u8 timer = (u8)(BA_HANGTIME + BA_GARBAGE_REVEAL_STAGGER_STEPS * (reveal_rank + 1u));
					if (timer > 63u) timer = 63u;
					g->board[cx][row] = BA_MakeBasic(reveal_colors[cx], BA_CELL_STATE_HANGING, timer, chain);
					reveal_rank++;
				}
			}
		}
		frontier = reached;
	}
	return 1;
}

static s8 BA_FirstGarbageMarker(BA_Game *g, s8 x, s8 y)
{
	u8 garbage;
	if (x < 0 || x >= (s8)BA_COLS || y < 0 || y >= (s8)BA_ROWS) return -1;
	if (BA_MarkGet(ba_garbage_to_be_cleared, (u8)x, (u8)y)) return 1;
	garbage = BA_CellGarbageFast(g->board[(u8)x][(u8)y]);
	if (garbage == BA_GARBAGE_GRAY) {
		ba_garbage_to_be_cleared[(u8)y] = BA_MARK_ROW_MASK;
	}
	else if (garbage == BA_GARBAGE_NORMAL) {
		BA_Cell cell = g->board[(u8)x][(u8)y];
		BA_Cell id_bits = (BA_Cell)(cell & BA_CELL_GARBAGE_ID_MASK);
		BA_MarkSet(ba_garbage_to_be_cleared, (u8)x, (u8)y);
		BA_ExpandGarbageMarksById(g, id_bits);
	}
	return 1;
}

static void BA_HOT_CLEAR_ATTR BA_ClearBlocks(BA_Game *g)
{
	u8 i;
	u8 j;
	u8 combo;
	u8 startvalue;
	u8 match_limit;
	u8 grey;
	u8 has_timed = 0u;
	u8 has_chain_cell = 0u;
	u8 matched_any = 0u;
	u8 still_timed = 0u;
	u16 elapsed_steps;

	/* Event timers share this 50 ms cadence.  Runtime scans are spaced exactly
	 * three frames apart, so the overwhelmingly common delta is 0 or 1 event
	 * step.  Avoid a 32-bit divide on AVR for those cases while preserving the
	 * generic catch-up behavior used by replay/tests. */
	{
		u32 elapsed_frames = g->ticks - (BA_FRAMELENGTH * (u32)g->hang_ticks);
		if (elapsed_frames < BA_FRAMELENGTH) elapsed_steps = 0u;
		else if (elapsed_frames < (2UL * BA_FRAMELENGTH)) elapsed_steps = 1u;
		else elapsed_steps = (u16)(elapsed_frames / BA_FRAMELENGTH);
	}
	/* tower_height is the first completely empty active row.  Garbage staging
	 * may live far above it, but normal panel/timer/chain state above that gap
	 * cannot affect the active stack.  A stale height after a pop is conservative
	 * (too high), never too low, until gravity recomputes it. */
	match_limit = g->tower_height;
	if (match_limit > BA_ROWS) match_limit = BA_ROWS;
	/* Only rows below match_limit can be written or inspected by this scan.
	 * Clearing exactly that prefix is safe even if old marks exist above it: a
	 * future taller scan clears its newly included rows before using them. */
	BA_MatchMarksResetRows(match_limit);

	for (i = 0u; i < BA_COLS; i++) {
		u8 falling = 0u;
		for (j = 0u; j < BA_ROWS; j++) {
			BA_Cell block = g->board[i][j];
			u8 basic = (u8)((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR);
			u8 state = basic ? (u8)(block & BA_CELL_STATE_MASK) : 0xffu;
			u8 timed = (u8)(basic && (state == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) ||
				state == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)));

			if (basic && (block & BA_CELL_CHAIN_MASK) != 0u) has_chain_cell = 1u;
			if (timed) has_timed = 1u;

			if (falling && basic && state == 0u) {
				/* Safety discovery only: native 60 Hz active physics owns the actual
				 * hover/fall movement from the next frame onward. */
				block = BA_BlockWithStateTimer(block, BA_CELL_STATE_FALLING, BA_CLASSIC_HOVER_FRAMES);
				state = (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT);
				BA_ActiveMarkRow(g, j);
			}

			if (!(basic && state == 0u)) falling = 1u;
			if (timed || BA_CellGarbageFast(block) != 0u) falling = 0u;
			if (basic && (state == (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT) ||
				state == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT))) BA_ActiveMarkRow(g, j);
			g->board[i][j] = block;

		}
	}

	/*
	 * Logical row 0 is the incoming row.  It is deliberately non-matchable for
	 * its entire smooth-rise phase.  A run of N>=3 is exactly the union of all
	 * matching triples inside that run, so a rolling three-cell comparison avoids
	 * the generic run counter and its inner mark loops.  Compare the same packed
	 * stable value as the legacy code (chain ID removed), preserving semantics.
	 */
	startvalue = 1u;
	for (j = 0u; j < BA_PLAY_COLS; j++) {
		BA_Cell prev2 = 0xffffu;
		BA_Cell prev1 = 0xffffu;
		for (i = startvalue; i < match_limit; i++) {
			BA_Cell block = g->board[j][i];
			BA_Cell value = 0xffffu;
			if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR &&
				(block & BA_CELL_STATE_MASK) == 0u) {
				value = (BA_Cell)(block & (BA_Cell)~BA_CELL_CHAIN_MASK);
			}
			if (value != 0xffffu && value == prev1 && value == prev2) {
				u8 bit = (u8)(1u << j);
				ba_to_be_cleared[i] |= bit;
				ba_to_be_cleared[i - 1u] |= bit;
				ba_to_be_cleared[i - 2u] |= bit;
			}
			prev2 = prev1;
			prev1 = value;
		}
	}

	g->chain = 0u;
	/* WAITING countdown/pop is serviced every native 60 Hz frame by
	 * BA_ServiceActivePanels(); the 50 ms scan only recognizes new matches. */

	for (i = startvalue; i < match_limit; i++) {
		BA_Cell v0;
		BA_Cell v1;
		BA_Cell v2;
		BA_Cell v3;
		BA_Cell v4;
		BA_Cell v5;
		u8 row_marks = 0u;
#define BA_MATCH_ROW_VALUE(cell_) \
		((((cell_) & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR && \
		  ((cell_) & BA_CELL_STATE_MASK) == 0u) ? \
		 (BA_Cell)((cell_) & (BA_Cell)~BA_CELL_CHAIN_MASK) : (BA_Cell)0xffffu)
		v0 = BA_MATCH_ROW_VALUE(g->board[0][i]);
		v1 = BA_MATCH_ROW_VALUE(g->board[1][i]);
		v2 = BA_MATCH_ROW_VALUE(g->board[2][i]);
		v3 = BA_MATCH_ROW_VALUE(g->board[3][i]);
		v4 = BA_MATCH_ROW_VALUE(g->board[4][i]);
		v5 = BA_MATCH_ROW_VALUE(g->board[5][i]);
		if (v0 != 0xffffu && v0 == v1 && v0 == v2) row_marks |= 0x07u;
		if (v1 != 0xffffu && v1 == v2 && v1 == v3) row_marks |= 0x0eu;
		if (v2 != 0xffffu && v2 == v3 && v2 == v4) row_marks |= 0x1cu;
		if (v3 != 0xffffu && v3 == v4 && v3 == v5) row_marks |= 0x38u;
#undef BA_MATCH_ROW_VALUE
		ba_to_be_cleared[i] |= row_marks;
	}

	for (i = 0u; i < match_limit; i++) {
		if (ba_to_be_cleared[i] != 0u) {
			matched_any = 1u;
			break;
		}
	}

	combo = 0u;
	g->chain = 0u;
	grey = 0u;
	if (matched_any) {
		BA_GarbageMarksReset();
		for (i = 0u; i < match_limit; i++) {
			u8 marks = ba_to_be_cleared[i];
			while (marks != 0u) {
				BA_Cell cell;
				u8 block_chain;
				j = pgm_read_byte(&ba_first_set6_lut[marks]);
				marks &= (u8)(marks - 1u);
				BA_FirstGarbageMarker(g, (s8)(j - 1u), (s8)i);
				BA_FirstGarbageMarker(g, (s8)(j + 1u), (s8)i);
				BA_FirstGarbageMarker(g, (s8)j, (s8)(i - 1u));
				BA_FirstGarbageMarker(g, (s8)j, (s8)(i + 1u));
				cell = g->board[j][i];
				if ((cell & (BA_Cell)~BA_CELL_CHAIN_MASK) == 6u) grey++;
				if (g->vs_mode && grey > 2u && (cell & (BA_Cell)~BA_CELL_CHAIN_MASK) == 6u) {
					BA_QueueGarbage(g, 6u, 1u, 1u);
				}
				if ((cell & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR &&
					(cell & BA_CELL_STATE_MASK) == 0u) {
					u8 wait_frames = (g->waiting_count == 0u && combo == 0u) ?
						BA_CLASSIC_FIRST_POP_FRAMES : BA_WAITING_UNARMED_TIMER;
					cell = BA_BlockWithStateTimer(cell, BA_CELL_STATE_WAITING, wait_frames);
					g->board[j][i] = cell;
					BA_ActiveMarkRow(g, i);
					if (g->waiting_count != 0xffu) g->waiting_count++;
				}
				block_chain = (u8)((cell & BA_CELL_CHAIN_MASK) >> BA_CELL_CHAIN_SHIFT);
				if (g->chain_size[block_chain] > g->chain_size[g->chain]) g->chain = block_chain;
				combo++;
				g->score += 10u;
				if (combo > 3u) g->score += (u32)(3u * combo);
			}
		}

		/*
		 * Chain IDs only describe a real clear sequence.  Allocating one on an
		 * idle scan consumed chain slots every gameplay tick and eventually made
		 * unrelated later clears reuse a still-marked slot.
		 */
		if (combo > 0u) {
			/*
			 * Preserve the actual simultaneous-clear size for the renderer.  The
			 * field existed in BA_Game but was never assigned, so combo indicators
			 * could never appear.  Latch it for 600 ms rather than clearing it on
			 * the next idle match scan, which may occur before the 60 Hz frontend
			 * draws another frame.
			 */
			g->combo = combo;
			g->combo_ticks = BA_COMBO_DISPLAY_TICKS;
			g->score += (u32)(g->chain_size[g->chain] * 100u);
			if (g->chain == 0u) {
				g->chain = BA_FirstUnusedChain(g);
				if (g->chain != 0u) {
					g->chain_size[g->chain] = 0u;
					BA_ChainSetUsed(g, g->chain);
				}
			}
			if (g->chain != 0u) {
				u8 was_chain_link = (u8)(g->chain_size[g->chain] != 0u);
				g->chain_size[g->chain]++;
				if (combo > 3u || was_chain_link) {
					u16 award = (g->tower_height > BA_VISIBLE_ROWS) ?
						BA_CLASSIC_STOP_DANGER_FRAMES :
						(was_chain_link ? BA_CLASSIC_STOP_CHAIN_FRAMES : BA_CLASSIC_STOP_COMBO_FRAMES);
					BA_AwardStopMax(g, award);
				}
			}
			g->event_flags |= BA_GAME_INTERNAL_PRESTOP;
		}

		for (i = 0u; i < match_limit; i++) {
			u8 marks = ba_to_be_cleared[i];
			while (marks != 0u) {
				j = pgm_read_byte(&ba_first_set6_lut[marks]);
				marks &= (u8)(marks - 1u);
				g->board[j][i] = BA_BlockWithChain(g->board[j][i], g->chain);
			}
		}

		if (g->vs_mode) {
			BA_RecordPendingCombo(g, combo);
		}

		for (i = 0u; i < BA_ROWS; i++) {
			while (ba_garbage_to_be_cleared[i] != 0u) {
				BA_Cell cell;
				j = pgm_read_byte(&ba_first_set6_lut[ba_garbage_to_be_cleared[i]]);
				cell = g->board[j][i];
				if (BA_CellGarbageFast(cell) == 0u ||
					BA_GarbageClearer(g, (s8)j, (s8)i,
						(u16)((cell & BA_CELL_GARBAGE_ID_MASK) >> BA_CELL_GARBAGE_ID_SHIFT),
						1u, g->chain) < 0) {
					BA_MarkClear(ba_garbage_to_be_cleared, j, i);
				}
			}
		}
	}

	/*
	 * Common idle case: the first falling-state pass plus the two match scans
	 * are sufficient.  With no timed cells, no pop/match mutation and no live
	 * chain there is nothing for the expensive post-match/timer traversals to
	 * change.  Keep the 50 ms timer epoch caught up and return.
	 */
	if (!matched_any && !has_timed && !has_chain_cell && !BA_AnyChainUsed(g)) {
		g->hang_ticks = (u16)(g->hang_ticks + elapsed_steps);
		g->chain = 0u;
		g->event_flags &= (u8)~(BA_GAME_INTERNAL_STATIC_CHAIN | BA_GAME_INTERNAL_PRESTOP);
		return;
	}

	g->chain = 0u;
	g->event_flags &= (u8)~BA_GAME_INTERNAL_STATIC_CHAIN;
	for (i = 0u; i < BA_COLS; i++) {
		u8 falling = 0u;
		for (j = 0u; j < BA_ROWS; j++) {
			BA_Cell block = g->board[i][j];
			u8 basic = (u8)((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR);
			u8 state = basic ? (u8)(block & BA_CELL_STATE_MASK) : 0xffu;
			u8 timed;
			u8 age_hanging;

			if (falling && basic && state == 0u) {
				block = BA_BlockWithStateTimer(block, BA_CELL_STATE_FALLING, BA_CLASSIC_HOVER_FRAMES);
				state = (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT);
				BA_ActiveMarkRow(g, j);
			}

			/* Landed, untimed panels no longer carry a chain ID.  The old code
			 * computed the strongest ID here but discarded it before the following
			 * chain-depth scan, so only stripping the ID is observable. */
			if (!falling && basic && (block & BA_CELL_CHAIN_MASK) != 0u &&
				state != (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) &&
				state != (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT) &&
				state != (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT)) {
				block = (BA_Cell)(block & (BA_Cell)~BA_CELL_CHAIN_MASK);
			}

			if (!(basic && state == 0u)) falling = 1u;
			timed = (u8)(basic && (state == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) ||
				state == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)));
			age_hanging = (u8)(basic && state == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT));
			if (timed || BA_CellGarbageFast(block) != 0u) falling = 0u;

			/* Only legacy garbage-reveal HANGING timers age on the 50 ms lattice.
			 * WAITING timers are exact native-frame countdowns. */
			if (elapsed_steps > 0u && age_hanging) {
				u8 timer = (u8)((block & BA_CELL_TIMER_MASK) >> BA_CELL_TIMER_SHIFT);
				if (timer <= elapsed_steps) {
					if (state == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT)) {
						/* Garbage-converted panels use the shorter classic four-frame
						 * hover before normal native-frame falling/landing. */
						state = (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT);
						timer = BA_CLASSIC_GARBAGE_HOVER_FRAMES;
						BA_ActiveMarkRow(g, j);
					}
					else {
						timer = 0u;
					}
				}
				else {
					timer = (u8)(timer - elapsed_steps);
				}
				block = (BA_Cell)((block & (BA_Cell)~(BA_CELL_STATE_MASK | BA_CELL_TIMER_MASK)) |
					((BA_Cell)state & BA_CELL_STATE_MASK) |
					((BA_Cell)timer << BA_CELL_TIMER_SHIFT));
			}

			g->board[i][j] = block;
			if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR &&
				((block & BA_CELL_STATE_MASK) == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) ||
				 (block & BA_CELL_STATE_MASK) == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)) &&
				(block & BA_CELL_TIMER_MASK) != 0u) {
				still_timed = 1u;
			}
			if (basic && (state == (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT) ||
				state == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT))) BA_ActiveMarkRow(g, j);

			/* This used to be a second 6x30 traversal immediately after this one. */
			if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR) {
				u8 block_chain = (u8)((block & BA_CELL_CHAIN_MASK) >> BA_CELL_CHAIN_SHIFT);
				if (g->chain_size[block_chain] > g->chain) {
					g->chain = g->chain_size[block_chain];
				}
				if (j >= 1u && j < 13u && block_chain != 0u) {
					g->event_flags |= BA_GAME_INTERNAL_STATIC_CHAIN;
				}
			}
		}
	}
	g->hang_ticks = (u16)(g->hang_ticks + elapsed_steps);
	if (!still_timed && g->waiting_count == 0u) {
		g->event_flags &= (u8)~BA_GAME_INTERNAL_PRESTOP;
	}

	if (g->chain == 0u) {
		for (i = 0u; i < BA_NUMBER_OF_CHAINS; i++) {
			if (BA_ChainIsUsed(g, i)) {
				if (g->vs_mode && g->chain_size[i] > 1u) {
					BA_QueueGarbage(g, 6u, (u8)(g->chain_size[i] - 1u), 0u);
				}
				if (g->chain_size[i] > 4u) {
					g->event_flags |= BA_GAME_EVENT_LONG_CHAIN;
				}
				BA_ChainClearUsed(g, i);
			}
		}
		if (g->vs_mode && g->pending_combo_count != 0u) {
			BA_FlushPendingComboGarbage(g);
		}
	}
}

static s8 BA_FallBlock(BA_Game *g, u8 x, u8 y, BA_Cell number)
{
	u8 i;
	u8 j;
	u8 can_fall = 1u;
	if (y == 0u) {
		return -1;
	}
	if (x > 0u && g->board[x - 1u][y] == number) {
		return -1;
	}
	i = x;
	while (i < BA_PLAY_COLS && g->board[i][y] == number && can_fall) {
		if (g->board[i][y - 1u] != BA_CELL_EMPTY) {
			can_fall = 0u;
		}
		i++;
	}
	if (can_fall) {
		for (j = x; j < i; j++) {
			g->board[j][y - 1u] = g->board[j][y];
			g->board[j][y] = BA_CELL_EMPTY;
		}
		return 1;
	}
	return 0;
}

static u8 BA_GarbageFallMasked(BA_Game *g)
{
	u8 row;
	u8 moved = 0u;
	for (row = 0u; row < BA_ROWS; row++) {
		u8 mask = ba_garbage_row_masks[row];
		u8 x;
		if (mask == 0u) continue;
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			if (mask & (u8)(1u << x)) {
				BA_Cell cell = g->board[x][row];
				/* The row mask describes the pre-fall board.  Earlier rows can only
				 * move downward, so this source cell is still the same object here. */
				if (BA_CellGarbageFast(cell) != 0u && BA_FallBlock(g, x, row, cell) > 0) moved = 1u;
			}
		}
	}
	return moved;
}

static u8 BA_GarbageShakeFramesForCells(u8 cells)
{
	if (cells <= 4u) return BA_GARBAGE_SHAKE_1_TO_4_FRAMES;
	if (cells == 5u) return BA_GARBAGE_SHAKE_5_FRAMES;
	if (cells <= 11u) return BA_GARBAGE_SHAKE_6_TO_11_FRAMES;
	if (cells <= 23u) return BA_GARBAGE_SHAKE_12_TO_23_FRAMES;
	return BA_GARBAGE_SHAKE_24_PLUS_FRAMES;
}

static void BA_FallDown(BA_Game *g)
{
	u8 i;
	u8 j;
	u8 has_garbage = 0u;
	u8 falling_object_cells = 0u;
	u16 falling_id;
	BA_Cell falling_id_bits;
	falling_id = (g->next_garbage_number == 10u) ? BA_GARBAGE_ID_MAX : (u16)(g->next_garbage_number - 1u);
	falling_id_bits = (BA_Cell)(falling_id << BA_CELL_GARBAGE_ID_SHIFT);
	for (i = 0u; i < BA_ROWS; i++) ba_garbage_row_masks[i] = 0u;
	/* Basic-panel gravity is independent between columns.  Traverse the actual
	 * column-major storage contiguously instead of hopping six arrays per row. */
	for (j = 0u; j < BA_PLAY_COLS; j++) {
		u8 bit = (u8)(1u << j);
		for (i = 0u; i < BA_ROWS - 1u; i++) {
			BA_Cell here = g->board[j][i];
			BA_Cell above = g->board[j][i + 1u];
			if (here == BA_CELL_EMPTY && BA_CellIsStableBasic(above)) {
				/* This pass is only a sparse-safety discovery path for basic panels.
				 * Native active physics performs the actual one-row-per-frame fall. */
				g->board[j][i + 1u] = BA_BlockWithStateTimer(above, BA_CELL_STATE_FALLING,
					BA_CLASSIC_HOVER_FRAMES);
				BA_ActiveMarkRow(g, (u8)(i + 1u));
				above = g->board[j][i + 1u];
			}
			if (BA_CellGarbageFast(here) != 0u) {
				ba_garbage_row_masks[i] |= bit;
				has_garbage = 1u;
				if ((here & BA_CELL_GARBAGE_ID_MASK) == falling_id_bits && falling_object_cells != 0xffu) {
					falling_object_cells++;
				}
			}
			if (BA_CellGarbageFast(above) != 0u) {
				ba_garbage_row_masks[i + 1u] |= bit;
				has_garbage = 1u;
			}
		}
	}
	if (has_garbage) {
		u8 moved = BA_GarbageFallMasked(g);
		if (moved) {
			g->event_flags |= BA_GAME_INTERNAL_GARBAGE_FALLING;
		}
		else if (g->event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) {
			g->event_flags &= (u8)~BA_GAME_INTERNAL_GARBAGE_FALLING;
			g->garbage_shake_frames = BA_GarbageShakeFramesForCells(
				falling_object_cells ? falling_object_cells : 1u);
		}
	}
	else {
		g->event_flags &= (u8)~BA_GAME_INTERNAL_GARBAGE_FALLING;
	}
	BA_FindTowerHeight(g);
}

void BA_GameMoveCursor(BA_Game *g, char way)
{
	if (g->game_over) {
		return;
	}
	if (way == 'N' &&
		g->cursor_y < (u8)(BA_VISIBLE_ROWS - 1u) &&
		(g->cursor_y < (u8)(BA_VISIBLE_ROWS - 2u) ||
		 g->tower_height > BA_VISIBLE_ROWS ||
		 ((g->pixels == BA_BSIZE || g->pixels == 0u) &&
		  g->cursor_y < (u8)(BA_VISIBLE_ROWS - 1u)))) {
		g->cursor_y++;
	}
	if (way == 'S' && g->cursor_y > 0u) {
		g->cursor_y--;
	}
	if (way == 'W' && g->cursor_x > 0u) {
		g->cursor_x--;
	}
	if (way == 'E' && g->cursor_x < 4u) {
		g->cursor_x++;
	}
}

static u8 BA_CellMatchesColor(const BA_Game *g, u8 x, u8 y, u8 color)
{
	BA_Cell cell;
	/* Logical row 0 is still scrolling in. Match recognition ignores it, so
	 * the cheap swap guard must ignore it too; otherwise rows 1/2 can be
	 * incorrectly reserved by a not-yet-eligible vertical triple. */
	if (x >= BA_PLAY_COLS || y == 0u || y >= BA_ROWS) {
		return 0u;
	}
	cell = g->board[x][y];
	return BA_CellIsStableBasic(cell) && BA_GetCellColor(cell) == color;
}

static u8 BA_CellInImmediateMatch(const BA_Game *g, u8 x, u8 y)
{
	u8 color;
	u8 count;
	u8 step;
	BA_Cell cell = g->board[x][y];
	if (!BA_CellIsStableBasic(cell)) {
		return 0u;
	}
	color = BA_GetCellColor(cell);
	count = 1u;
	for (step = 1u; step <= 2u && x >= step; step++) {
		if (!BA_CellMatchesColor(g, (u8)(x - step), y, color)) break;
		count++;
	}
	for (step = 1u; step <= 2u && (u8)(x + step) < BA_PLAY_COLS; step++) {
		if (!BA_CellMatchesColor(g, (u8)(x + step), y, color)) break;
		count++;
	}
	if (count >= 3u) {
		return 1u;
	}
	count = 1u;
	for (step = 1u; step <= 2u && y >= step; step++) {
		if (!BA_CellMatchesColor(g, x, (u8)(y - step), color)) break;
		count++;
	}
	for (step = 1u; step <= 2u && (u8)(y + step) < BA_ROWS; step++) {
		if (!BA_CellMatchesColor(g, x, (u8)(y + step), color)) break;
		count++;
	}
	return count >= 3u;
}

static u8 BA_CellReadyForSwap(const BA_Game *g, u8 x, u8 y)
{
	BA_Cell cell = g->board[x][y];
	if (BA_CellIsEmpty(cell)) {
		return 1u;
	}
	if (!BA_CellIsStableBasic(cell)) {
		return 0u;
	}
	/* Do not allow a panel that has become unsupported between 50 ms scans. */
	if (y > 0u && BA_CellIsEmpty(g->board[x][y - 1u])) {
		return 0u;
	}
	/* A panel already belonging to a latent match is reserved for that clear. */
	return !BA_CellInImmediateMatch(g, x, y);
}

static u8 BA_GarbageRowCanFallAt(const BA_Game *g, u8 x, u8 row)
{
	BA_Cell number;
	u8 left;
	u8 right;
	u8 i;
	if (row == 0u || row >= BA_ROWS || x >= BA_PLAY_COLS) return 0u;
	number = g->board[x][row];
	if (BA_CellGarbageFast(number) == 0u) return 0u;
	left = x;
	while (left > 0u && g->board[left - 1u][row] == number) left--;
	right = x;
	while (right + 1u < BA_PLAY_COLS && g->board[right + 1u][row] == number) right++;
	for (i = left; i <= right; i++) {
		if (!BA_CellIsEmpty(g->board[i][row - 1u])) return 0u;
	}
	return 1u;
}

static inline __attribute__((always_inline)) void BA_RearmGarbageAboveVacated(BA_Game *g, u8 x, u8 row)
{
	if (row + 1u < BA_ROWS && BA_GarbageRowCanFallAt(g, x, (u8)(row + 1u))) {
		g->event_flags |= BA_GAME_INTERNAL_GARBAGE_FALLING;
	}
}

u8 BA_GameTrySwitchAtCursor(BA_Game *g)
{
	BA_Cell temp;
	u8 x;
	u8 y;

	if (g->game_over || g->game_started_at >= g->ticks) {
		return 0u;
	}
	x = g->cursor_x;
	y = (u8)(g->cursor_y + 1u);

	/*
	 * Swapping used to force BA_ClearBlocks(), a several-pass 6x30 traversal,
	 * before every human or CPU swap.  That created a large single-frame spike.
	 * Only the two selected cells matter to swap legality, so validate their
	 * transient/support/match state locally and leave global recognition on the
	 * staggered 50 ms board-scan schedule.
	 */
	if (!BA_CellReadyForSwap(g, x, y) || !BA_CellReadyForSwap(g, (u8)(x + 1u), y)) {
		return 0u;
	}
	temp = g->board[x][y];
	g->board[x][y] = g->board[x + 1u][y];
	g->board[x + 1u][y] = temp;
	if (BA_CellIsEmpty(g->board[x][y])) BA_RearmGarbageAboveVacated(g, x, y);
	if (BA_CellIsEmpty(g->board[x + 1u][y])) BA_RearmGarbageAboveVacated(g, (u8)(x + 1u), y);
	/* Native 60 Hz active physics owns swap timing.  FALLING with a nonzero
	 * timer is a compact non-matchable transient: four frames for the swap,
	 * plus the classic nine-frame hover when the destination is unsupported. */
	{
		u8 sx;
		for (sx = x; sx <= (u8)(x + 1u); sx++) {
			BA_Cell cell = g->board[sx][y];
			if (BA_CellIsBasic(cell)) {
				u8 timer = BA_CLASSIC_SWAP_FRAMES;
				if (y > 0u && BA_CellIsEmpty(g->board[sx][y - 1u])) {
					timer = (u8)(timer + BA_CLASSIC_HOVER_FRAMES);
				}
				cell = (BA_Cell)(cell & (BA_Cell)~BA_CELL_CHAIN_MASK);
				g->board[sx][y] = BA_BlockWithStateTimer(cell, BA_CELL_STATE_FALLING, timer);
				BA_ActiveMarkRow(g, y);
			}
		}
	}
	return 1u;
}

void BA_GameSwitchAtCursor(BA_Game *g)
{
	(void)BA_GameTrySwitchAtCursor(g);
}

static u8 BA_ArmNextWaitingPanel(BA_Game *g)
{
	u8 y;
	for (y = 1u; y < 16u && y < BA_ROWS; y++) {
		u8 x;
		if (!(g->active_rows & (u16)(1u << y))) continue;
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			BA_Cell cell = g->board[x][y];
			if (BA_IsWaiting(cell) && BA_GetCellEventTimer(cell) == BA_WAITING_UNARMED_TIMER) {
				g->board[x][y] = BA_BlockWithStateTimer(cell, BA_CELL_STATE_WAITING,
					BA_CLASSIC_POP_INTERVAL_FRAMES);
				return 1u;
			}
		}
	}
	return 0u;
}

static void BA_PropagatePoppedColumn(BA_Game *g, u8 x, u8 y, u8 chain_id)
{
	u8 row;
	for (row = (u8)(y + 1u); row < BA_ROWS; row++) {
		BA_Cell cell = g->board[x][row];
		if (BA_CellIsEmpty(cell)) break;
		if (BA_CellIsBasic(cell)) {
			cell = BA_BlockWithChain(cell, chain_id);
			if (BA_CellIsStableBasic(cell)) {
				cell = BA_BlockWithStateTimer(cell, BA_CELL_STATE_FALLING, BA_CLASSIC_HOVER_FRAMES);
				BA_ActiveMarkRow(g, row);
			}
			g->board[x][row] = cell;
		}
	}
}

/* Service only rows known to contain native-frame transient panels.  The field
 * is normally sparse, so this replaces the old 6x30 gravity work with at most
 * six cell checks per active row while preserving a 50 ms full scan as a
 * conservative safety net. */
static void BA_ServiceActivePanels(BA_Game *g)
{
	u16 old_rows = g->active_rows;
	u8 popped = 0u;
	u8 y;
	if (old_rows != 0u) g->garbage_drop_phase |= BA_GARBAGE_PREV_ACTIVE_FLAG;
	else g->garbage_drop_phase &= (u8)~BA_GARBAGE_PREV_ACTIVE_FLAG;
	g->active_rows = 0u;

	for (y = 0u; y < 16u && y < BA_ROWS; y++) {
		u8 x;
		if (!(old_rows & (u16)(1u << y))) continue;
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			BA_Cell cell = g->board[x][y];
			u8 state;
			u8 timer;
			if (!BA_CellIsBasic(cell)) continue;
			state = (u8)(cell & BA_CELL_STATE_MASK);
			timer = BA_GetCellEventTimer(cell);

			if (state == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)) {
				if (timer == BA_WAITING_UNARMED_TIMER) {
					BA_ActiveMarkRow(g, y);
					continue;
				}
				if (timer > 0u) {
					timer--;
					cell = BA_BlockWithStateTimer(cell, BA_CELL_STATE_WAITING, timer);
					g->board[x][y] = cell;
				}
				if (timer == 0u && !popped) {
					u8 chain_id = BA_GetBlockChain(cell);
					BA_RecordPop(g, x, y, BA_GetCellColor(cell));
					BA_OnPanelPopped(g);
					g->event_flags |= BA_GAME_EVENT_POP;
					g->board[x][y] = BA_CELL_EMPTY;
					BA_RearmGarbageAboveVacated(g, x, y);
					if (g->waiting_count > 0u) g->waiting_count--;
					BA_PropagatePoppedColumn(g, x, y, chain_id);
					popped = 1u;
				}
				else if (timer != 0u || BA_IsWaiting(g->board[x][y])) {
					BA_ActiveMarkRow(g, y);
				}
				continue;
			}

			if (state != (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT)) continue;
			if (timer > 0u) {
				timer--;
				cell = BA_BlockWithStateTimer(cell, BA_CELL_STATE_FALLING, timer);
				g->board[x][y] = cell;
				if (timer > 0u) {
					BA_ActiveMarkRow(g, y);
					continue;
				}
			}

			/* Hover/swap is complete. Unsupported panels descend exactly one row
			 * per display frame; supported panels land and become matchable now. */
			if (y > 0u && BA_CellIsEmpty(g->board[x][y - 1u])) {
				g->board[x][y - 1u] = BA_BlockWithStateTimer(cell, BA_CELL_STATE_FALLING, 0u);
				g->board[x][y] = BA_CELL_EMPTY;
				BA_RearmGarbageAboveVacated(g, x, y);
				BA_ActiveMarkRow(g, (u8)(y - 1u));
			}
			else {
				BA_Cell landed = BA_BlockWithStateTimer(cell, BA_CELL_STATE_STABLE, 0u);
				g->board[x][y] = landed;
				if (BA_CellInImmediateMatch(g, x, y)) {
					/* The local 5-cell check is cheap. Only a real landing/swap match
					 * requests the existing full recognizer on this same frame. */
					BA_SchedSetMatch(g, 0u);
				}
				else if (landed & BA_CELL_CHAIN_MASK) {
					g->board[x][y] = (BA_Cell)(landed & (BA_Cell)~BA_CELL_CHAIN_MASK);
				}
			}
		}
	}

	if (popped) {
		(void)BA_ArmNextWaitingPanel(g);
		BA_FindTowerHeight(g);
		if (g->waiting_count == 0u) g->event_flags &= (u8)~BA_GAME_INTERNAL_PRESTOP;
	}
}

static u32 BA_PixelsFromNow(const BA_Game *g, u32 now_time)
{
	u32 elapsed_frames;
	if (now_time <= g->game_started_at || g->speed_q8 == 0u) {
		return 0UL;
	}
	elapsed_frames = now_time - g->game_started_at;
	/* 60 Hz frame = 50/3 ms. speed_q8 remains Q8 ms/pixel, so this is
	 * floor(elapsed_ms * 256 / speed_q8) without a millisecond clock. */
	return ((elapsed_frames * 50UL) << 8) / (3UL * g->speed_q8);
}

static inline __attribute__((always_inline)) u8 BA_RisePixelDueElapsed(
	const BA_Game *g, u32 elapsed_x50, u16 pixel_index)
{
	u32 threshold_ms = ((u32)pixel_index * g->speed_q8) >> 8;
	/* elapsed_x50 is (elapsed simulation frames * 50).  Keeping it outside
	 * the catch-up loop avoids repeating a 32-bit subtract/multiply for every
	 * pixel at the fastest rise settings. */
	return (u8)(elapsed_x50 > (threshold_ms * 3UL));
}

u8 BA_GameTryPushLine(BA_Game *g)
{
	u8 i;
	u8 j;
	u8 colors[BA_PLAY_COLS];
	u8 pushed = 0u;
	if (!g->game_over && g->tower_height < 13u && g->game_started_at < g->ticks && g->chain == 0u &&
		g->active_rows == 0u && !BA_HadPreviousActive(g)) {
		/* Rise the complete gameplay/staging board.  board[col][row] is
		 * column-major, so copy one contiguous column at a time. */
		for (j = 0u; j < BA_PLAY_COLS; j++) {
			for (i = (u8)(BA_ROWS - 1u); i > 0u; i--) {
				g->board[j][i] = g->board[j][i - 1u];
			}
		}
		BA_GeneratePanelRow(g, colors, 1u);
		for (j = 0u; j < BA_PLAY_COLS; j++) {
			g->board[j][0] = BA_MakeBasic(colors[j], BA_CELL_STATE_STABLE, 0u, 0u);
		}
		g->score++;
		BA_GameMoveCursor(g, 'N');
		g->pixels = 0u;
		g->stop = 0;
		g->pushed_pixel_at = g->ticks;
		g->lines_cleared++;
		g->nr_pushed_pixel = (u16)BA_PixelsFromNow(g, g->pushed_pixel_at);
		pushed = 1u;
		BA_FindTowerHeight(g);
	}
	return pushed;
}

void BA_GamePushLine(BA_Game *g)
{
	(void)BA_GameTryPushLine(g);
}

u8 BA_GameGarbageRiseLocked(const BA_Game *g)
{
	return (u8)(g->garbage_shake_frames != 0u ||
		(g->event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) != 0u);
}

static u8 BA_CanManualRaise(const BA_Game *g)
{
	return (u8)(!g->game_over && g->tower_height < 13u && g->game_started_at < g->ticks &&
		g->chain == 0u && g->active_rows == 0u && !BA_HadPreviousActive(g) &&
		!BA_GameGarbageRiseLocked(g));
}

u8 BA_GameTryManualRaise(BA_Game *g, u8 *line_pushed)
{
	u8 moved = 0u;
	u8 steps;
	u8 i;
	if (line_pushed != 0) *line_pushed = 0u;
	if (!BA_CanManualRaise(g)) {
		return 0u;
	}
	if (g->stop != 0) {
		g->stop = 0;
		g->nr_pushed_pixel = (u16)BA_PixelsFromNow(g, g->ticks);
	}
	/* Approximate TA's 1 display pixel/frame manual raise using BA_BSIZE units: a
	 * 3,3,3,3,4 cadence averages 3.2 fine steps/frame, very close to 50/16. */
	steps = (u8)(((g->ticks % 5UL) == 0UL) ? 4u : 3u);
	for (i = 0u; i < steps; i++) {
		if (g->pixels < BA_BSIZE && g->tower_height < 13u) {
			g->pixels++;
			g->nr_pushed_pixel++;
			moved = 1u;
		}
		else {
			if (BA_GameTryPushLine(g)) {
				moved = 1u;
				if (line_pushed != 0) *line_pushed = 1u;
			}
			break;
		}
	}
	return moved;
}

static void BA_PushPixels(BA_Game *g)
{
	g->nr_pushed_pixel++;
	if (g->pixels < BA_BSIZE && g->tower_height < 13u) {
		g->pixels++;
	}
	else {
		BA_GamePushLine(g);
	}
	if (g->pixels > BA_BSIZE) {
		g->pixels = 0u;
	}
}

static void BA_FindTowerHeight(BA_Game *g)
{
	u8 y = 0u;
	while (y < BA_ROWS && !BA_LineEmpty(g, y)) {
		y++;
	}
	g->tower_height = y;
}

static u8 BA_AITypeMatches(BA_Cell cell, BA_Cell type)
{
	/*
	 * AI search types 0..6 mean a stable block color, not a complete packed
	 * BA_Cell value.  Special values such as BA_CELL_EMPTY remain exact cell
	 * matches.  This distinction became necessary when board cells changed
	 * from decimal state values to the packed 16-bit representation.
	 */
	if (type <= 6u) {
		return BA_CellIsStableBasic(cell) && BA_GetCellColor(cell) == (u8)type;
	}
	return cell == type;
}

static u8 BA_AIFirstTargetX(BA_Game *g, u8 line, BA_Cell type)
{
	u8 i;
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		if (BA_AITypeMatches(BA_AI_READ(g, i, line), type)) {
			return i;
		}
	}
	return 0xffu;
}

static u8 BA_AIClosestTargetX(BA_Game *g, u8 line, BA_Cell type, u8 place, u8 *result)
{
	u8 first = 0xffu;
	u8 latest = 0xffu;
	u8 i;
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		if (BA_AITypeMatches(BA_AI_READ(g, i, line), type)) {
			if (first == 0xffu) first = i;
			if (i <= place) latest = i;
		}
	}
	if (first == 0xffu) {
		return 0u;
	}
	if (first > place) {
		*result = (u8)(first - 1u);
		return 1u;
	}
	if (latest == 0xffu) {
		return 0u;
	}
	*result = latest;
	return 1u;
}

/* Find an adjacent swap which immediately produces a horizontal triple of
 * target_type.  row_color uses 0..6 for panels, 0xfe for empty and 0xff for
 * blocked/animated cells.  The helper mutates only the caller's scratch row. */
static u8 BA_AI_FindHoriSwap(u8 *row_color, u8 target_type)
{
	u8 i;
	for (i = 0u; i + 1u < BA_PLAY_COLS; i++) {
		u8 a = row_color[i];
		u8 b = row_color[i + 1u];
		u8 j;
		if (a == 0xffu || b == 0xffu || (a == 0xfeu && b == 0xfeu) || a == b) continue;
		row_color[i] = b;
		row_color[i + 1u] = a;
		for (j = 0u; j + 2u < BA_PLAY_COLS; j++) {
			if (row_color[j] == target_type &&
				row_color[j + 1u] == target_type &&
				row_color[j + 2u] == target_type) {
				row_color[i] = a;
				row_color[i + 1u] = b;
				return i;
			}
		}
		row_color[i] = a;
		row_color[i + 1u] = b;
	}
	return 0xffu;
}

static void BA_AI_ResetThink(BA_Game *g);

static void BA_AI_StartFallback(BA_Game *g)
{
	u8 top = g->tower_height;
	if (top == 0u) top = 1u;
	if (top > BA_AI_MAX_SWAP_ROW) top = BA_AI_MAX_SWAP_ROW;
	g->ai_status = 0u;
	g->ai_think_phase = BA_AI_THINK_FALLBACK;
	g->ai_scan_line = (s8)top;
	g->ai_scan_color = 0u;   /* best score */
	g->ai_scan_flags = 0u;   /* bit0=candidate, bit1=previous-row cache valid */
	g->ai_line_to_clear = -1;/* best row */
	g->ai_line_offset = -1;  /* best x */
	g->ai_color_to_clear = -1;
}

static void BA_AI_AbortPlan(BA_Game *g)
{
	/* A stale direct plan on a stable board used to reset to the beginning of
	 * planning, where the same plan was immediately rediscovered forever.  If
	 * panels are currently animating, simply wait for the board to settle;
	 * otherwise switch to the bounded proactive-swap fallback. */
	if (g->waiting_count != 0u || (g->event_flags & BA_GAME_INTERNAL_STATIC_CHAIN)) {
		g->ai_status = 0u;
		BA_AI_ResetThink(g);
		return;
	}
	BA_AI_StartFallback(g);
}

static void BA_AI_ClearTower(BA_Game *g)
{
	u8 gap = 0xffu;
	u8 target_mask = 0u;
	u8 target_empty = 0u;
	u8 target_garbage = 0u;
	u8 first_target = 0xffu;
	u8 xplace = 0xffu;
	u8 lower_line;
	u8 target_line;
	u8 i;
	if (g->ai_line_to_clear <= 0 || g->ai_line_to_clear > (s8)BA_AI_MAX_SWAP_ROW) {
		BA_AI_AbortPlan(g);
		return;
	}
	lower_line = (u8)(g->ai_line_to_clear - 1);
	target_line = (u8)g->ai_line_to_clear;

	/* One bounded pass over the two rows replaces several repeated helpers. */
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		BA_Cell lower = BA_AI_READ(g, i, lower_line);
		BA_Cell target = BA_AI_READ(g, i, target_line);
		if (gap == 0xffu && BA_CellIsEmpty(lower)) gap = i;
		if (BA_CellIsStableBasic(target)) {
			target_mask |= (u8)(1u << i);
			if (first_target == 0xffu) first_target = i;
		}
		if (BA_CellIsEmpty(target)) target_empty++;
		if (BA_GetCellGarbage(target) != 0u) target_garbage = 1u;
	}
	if (gap == 0xffu || first_target == 0xffu || target_empty == 0u || target_garbage) {
		BA_AI_AbortPlan(g);
		return;
	}
	if (first_target > gap) {
		xplace = (u8)(first_target - 1u);
	}
	else {
		for (i = 0u; i <= gap; i++) {
			if (target_mask & (u8)(1u << i)) xplace = i;
		}
	}
	if (xplace == 0xffu || xplace >= (BA_PLAY_COLS - 1u)) {
		BA_AI_AbortPlan(g);
		return;
	}
	/* A block already directly above the gap should be left for gravity. */
	if (xplace == gap && (target_mask & (u8)(1u << xplace))) {
		BA_AI_AbortPlan(g);
		return;
	}
	if (g->cursor_y + 1u < target_line) {
		BA_GameMoveCursor(g, 'N');
	}
	else if (g->cursor_y + 1u > target_line) {
		BA_GameMoveCursor(g, 'S');
	}
	else if (g->cursor_x < xplace) {
		BA_GameMoveCursor(g, 'E');
	}
	else if (g->cursor_x > xplace) {
		BA_GameMoveCursor(g, 'W');
	}
	else {
		if (!BA_GameTrySwitchAtCursor(g)) BA_AI_AbortPlan(g);
	}
}

static void BA_AI_ClearHori(BA_Game *g)
{
	u8 lowest_line;
	u8 i;
	u8 count = 0u;
	u8 left = 0u;
	u8 right = 0u;
	u8 mask = 0u;
	u8 xplace = 0xffu;
	u8 row_color[BA_PLAY_COLS];
	BA_Cell target_type;
	if (g->ai_line_to_clear <= 0 || g->ai_line_to_clear > (s8)BA_AI_MAX_SWAP_ROW ||
		g->ai_color_to_clear < 0 || g->ai_color_to_clear > 6) {
		BA_AI_AbortPlan(g);
		return;
	}
	lowest_line = (u8)g->ai_line_to_clear;
	target_type = (BA_Cell)(u8)g->ai_color_to_clear;

	/* One six-cell read builds every statistic needed by this action. */
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		BA_Cell cell = BA_AI_READ(g, i, lowest_line);
		if (BA_CellIsStableBasic(cell)) row_color[i] = BA_GetCellColor(cell);
		else if (BA_CellIsEmpty(cell)) row_color[i] = 0xfeu;
		else row_color[i] = 0xffu;
		if (BA_AITypeMatches(cell, target_type)) {
			mask |= (u8)(1u << i);
			count++;
			if (i < 3u) left++; else right++;
		}
	}
	if (count <= 2u) {
		BA_AI_AbortPlan(g);
		return;
	}
	if (g->cursor_y > lowest_line - 1u) {
		BA_GameMoveCursor(g, 'S');
		return;
	}
	if (g->cursor_y < lowest_line - 1u) {
		BA_GameMoveCursor(g, 'N');
		return;
	}

	/* First look for a one-swap completion, including the extremely common
	 * panel-into-empty-space case. */
	xplace = BA_AI_FindHoriSwap(row_color, (u8)target_type);
	if (xplace == 0xffu && left < right) {
		for (i = 0u; i < 4u; i++) {
			if ((mask & (u8)(1u << i)) && (i == 0u || !(mask & (u8)(1u << (i + 1u))))) {
				xplace = i;
				break;
			}
		}
	}
	else if (xplace == 0xffu) {
		for (i = 3u; i < BA_PLAY_COLS; i++) {
			if ((mask & (u8)(1u << i)) && !(mask & (u8)(1u << (i - 1u)))) {
				xplace = (u8)(i - 1u);
				break;
			}
		}
	}
	if (xplace == 0xffu || xplace >= (BA_PLAY_COLS - 1u)) {
		BA_AI_AbortPlan(g);
		return;
	}
	if (g->cursor_x < xplace) BA_GameMoveCursor(g, 'E');
	else if (g->cursor_x > xplace) BA_GameMoveCursor(g, 'W');
	else if (!BA_GameTrySwitchAtCursor(g)) BA_AI_AbortPlan(g);
}

static void BA_AI_ClearVertical(BA_Game *g)
{
	u8 place_to_center;
	u8 to_align[3];
	u8 active_row;
	u8 x_target;
	u8 i;
	BA_Cell target_type;
	if (g->ai_line_to_clear <= 0 ||
		g->ai_line_to_clear > (s8)BA_AI_MAX_VERTICAL_BASE_ROW ||
		g->ai_color_to_clear < 0 || g->ai_color_to_clear > 6 ||
		g->ai_line_offset < 0 || g->ai_line_offset >= (s8)BA_PLAY_COLS) {
		BA_AI_AbortPlan(g);
		return;
	}
	target_type = (BA_Cell)(u8)g->ai_color_to_clear;
	place_to_center = (u8)g->ai_line_offset;

	/* Three fixed reads validate the cached target column and alignment. */
	for (i = 0u; i < 3u; i++) {
		BA_Cell cell = BA_AI_READ(g, place_to_center, (u8)(g->ai_line_to_clear + (s8)i));
		if (BA_GetCellGarbage(cell) != 0u) {
			g->ai_status = 0u;
			return;
		}
		to_align[i] = BA_AITypeMatches(cell, target_type) ? 0u : 1u;
	}
	if (!to_align[0] && !to_align[1] && !to_align[2]) {
		BA_AI_AbortPlan(g);
		return;
	}
	if (g->cursor_y + 1u > (u8)(g->ai_line_to_clear + 2)) {
		BA_GameMoveCursor(g, 'S');
		return;
	}
	if (g->cursor_y + 1u < (u8)g->ai_line_to_clear) {
		BA_GameMoveCursor(g, 'N');
		return;
	}
	active_row = (u8)(g->cursor_y + 1u);
	i = (u8)(active_row - (u8)g->ai_line_to_clear);
	if (!to_align[i]) {
		if (i == 0u) BA_GameMoveCursor(g, 'N');
		else if (i == 2u) BA_GameMoveCursor(g, 'S');
		else if (to_align[2]) BA_GameMoveCursor(g, 'N');
		else BA_GameMoveCursor(g, 'S');
		return;
	}
	/* At most one six-cell row search per action; never call it twice. */
	if (!BA_AIClosestTargetX(g, active_row, target_type, place_to_center, &x_target) ||
		x_target >= (BA_PLAY_COLS - 1u)) {
		BA_AI_AbortPlan(g);
		return;
	}
	if (g->cursor_x > x_target) BA_GameMoveCursor(g, 'W');
	else if (g->cursor_x < x_target) BA_GameMoveCursor(g, 'E');
	else if (!BA_GameTrySwitchAtCursor(g)) BA_AI_AbortPlan(g);
}

static void BA_AI_ResetThink(BA_Game *g)
{
	u8 i;
	g->ai_think_phase = BA_AI_THINK_NONE;
	g->ai_scan_line = 0;
	g->ai_scan_color = 0u;
	g->ai_scan_flags = 0u;
	for (i = 0u; i < 7u; i++) {
		g->ai_scan_colors[i] = 0u;
	}
}

static void BA_AI_StartThink(BA_Game *g)
{
	u8 i;
	if (g->tower_height < 6u) {
		g->ai_status = 1u;
		BA_AI_ResetThink(g);
		return;
	}
	g->ai_think_phase = BA_AI_THINK_HORI;
	g->ai_scan_line = (s8)BA_AI_MAX_SWAP_ROW;
	g->ai_scan_color = 0u;
	g->ai_scan_flags = 0u;
	for (i = 0u; i < 7u; i++) {
		g->ai_scan_colors[i] = 0u;
	}
}

static void BA_AI_PlanFound(BA_Game *g, u8 status)
{
	g->ai_status = status;
	if (status == 5u) {
		g->ai_first_line_created = 0u;
	}
	BA_AI_ResetThink(g);
}

static u8 BA_AI_ThinkRowStep(BA_Game *g)
{
	u8 counts[7] = {0u, 0u, 0u, 0u, 0u, 0u, 0u};
	u8 line;
	u8 best_color = 0u;
	u8 best_count = 0u;
	u8 row_color[BA_PLAY_COLS];
	u8 current_mask = 0u;
	u8 prev1_mask = 0u;
	u8 prev2_mask = 0u;
	u8 cache_depth;
	u8 x_vertical = 0xffu;
	u8 i;

	/*
	 * One six-cell row read services horizontal counting, exact one-swap
	 * detection and the general three-row vertical search.  ai_scan_colors[0..5]
	 * cache the two previously scanned rows as color nibbles; [6] is cache depth.
	 * This preserves the <=6 reads per micro-step ceiling while making exact
	 * vertical clears visible to the planner.
	 */
	if (g->ai_scan_line <= 0) {
		if (g->ai_scan_flags & 0x02u) {
			/* No horizontal target was found.  Use the first cached vertical
			 * three-row candidate discovered during the row-summary pass. */
			g->ai_line_to_clear = g->ai_line_offset;
			g->ai_color_to_clear = (s8)g->ai_scan_color;
			g->ai_line_offset = 0;
			g->ai_scan_flags = 0u;
			g->ai_think_phase = BA_AI_THINK_VERT_CENTER;
			return 0u;
		}
		g->ai_think_phase = BA_AI_THINK_TOWER;
		g->ai_scan_line = 0;
		g->ai_scan_flags = 0u;
		return 0u;
	}

	line = (u8)g->ai_scan_line;
	cache_depth = g->ai_scan_colors[6];
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		BA_Cell cell = BA_AI_READ(g, i, line);
		if (BA_CellIsStableBasic(cell)) {
			u8 color = BA_GetCellColor(cell);
			counts[color]++;
			row_color[i] = color;
			current_mask |= (u8)(1u << color);
		}
		else if (BA_CellIsEmpty(cell)) row_color[i] = 0xfeu;
		else row_color[i] = 0xffu;
	}

	for (i = 0u; i < 7u; i++) {
		if (counts[i] > best_count) {
			best_count = counts[i];
			best_color = i;
		}
	}

	if (cache_depth >= 2u) {
		/* The low nibble is the row immediately above; the high nibble is the
		 * row two above.  Presence masks preserve the original general vertical
		 * search for every difficulty. */
		for (i = 0u; i < BA_PLAY_COLS; i++) {
			u8 packed = g->ai_scan_colors[i];
			u8 p1 = (u8)(packed & 0x0fu);
			u8 p2 = (u8)(packed >> 4);
			if (p1 < 7u) prev1_mask |= (u8)(1u << p1);
			if (p2 < 7u) prev2_mask |= (u8)(1u << p2);
		}
		if (g->scheduler_state & BA_SCHED_AI_EXPERT) {
			/* Expert AI also sees exact one-swap vertical completions from those
			 * cached rows without any additional board reads. */
			for (i = 0u; i + 1u < BA_PLAY_COLS; i++) {
				u8 a = row_color[i];
				u8 b = row_color[i + 1u];
				u8 left_cache = g->ai_scan_colors[i];
				u8 right_cache = g->ai_scan_colors[i + 1u];
				if (a == 0xffu || b == 0xffu || (a == 0xfeu && b == 0xfeu) || a == b) continue;
				if ((b < 7u && b == (u8)(left_cache & 0x0fu) && b == (u8)(left_cache >> 4)) ||
					(a < 7u && a == (u8)(right_cache & 0x0fu) && a == (u8)(right_cache >> 4))) {
					x_vertical = i;
					break;
				}
			}
		}
	}

	/* Exact one-swap clears are preferable to generic shuffling on the same
	 * row.  Horizontal keeps priority when both forms are immediately ready. */
	if (best_count > 2u) {
		u8 xplace = BA_AI_FindHoriSwap(row_color, best_color);
		g->ai_color_to_clear = (s8)best_color;
		g->ai_line_to_clear = g->ai_scan_line;
		if (xplace != 0xffu) {
			g->ai_line_offset = (s8)xplace;
			BA_AI_PlanFound(g, 6u);
			return 1u;
		}
		if (x_vertical != 0xffu) {
			g->ai_line_offset = (s8)x_vertical;
			BA_AI_PlanFound(g, 6u);
			return 1u;
		}
		g->ai_line_offset = 0;
		BA_AI_PlanFound(g, 3u);
		return 1u;
	}
	if (x_vertical != 0xffu) {
		g->ai_line_to_clear = g->ai_scan_line;
		g->ai_line_offset = (s8)x_vertical;
		g->ai_color_to_clear = -1;
		BA_AI_PlanFound(g, 6u);
		return 1u;
	}

	/* Preserve the prior general vertical criterion: a color present anywhere
	 * in three consecutive rows is a candidate for alignment.  Presence masks
	 * are derived from the same two cached rows rather than seven run counters. */
	if (cache_depth >= 2u && !(g->ai_scan_flags & 0x02u)) {
		u8 common = (u8)(current_mask & prev1_mask & prev2_mask);
		if (common != 0u) {
			for (i = 0u; i < 7u; i++) {
				if (common & (u8)(1u << i)) {
					g->ai_scan_flags |= 0x02u;
					g->ai_line_offset = g->ai_scan_line;
					g->ai_scan_color = i;
					break;
				}
			}
		}
	}

	/* Advance the two-row cache after all decisions that use the old values. */
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		u8 encoded = (row_color[i] < 7u) ? row_color[i] : 7u;
		u8 prev1 = (cache_depth != 0u) ? (u8)(g->ai_scan_colors[i] & 0x0fu) : 7u;
		g->ai_scan_colors[i] = (u8)((prev1 << 4) | encoded);
	}
	if (cache_depth < 2u) g->ai_scan_colors[6] = (u8)(cache_depth + 1u);
	g->ai_scan_line--;
	return 1u;
}

static inline __attribute__((always_inline)) u8 BA_Div3_0_15(u8 value)
{
	/* ai_line_offset is a sum of three 0..5 columns, therefore 0..15.
	 * floor(value/3) == (value*11)>>5 over that complete domain. */
	return (u8)(((u8)(value * 11u)) >> 5u);
}

static u8 BA_AI_ThinkVertCenterStep(BA_Game *g)
{
	u8 row;
	u8 first;
	BA_Cell target_type = (BA_Cell)(u8)g->ai_color_to_clear;
	if (g->ai_scan_flags >= 3u) {
		g->ai_line_offset = (s8)BA_Div3_0_15((u8)g->ai_line_offset);
		g->ai_scan_color = 0u;
		g->ai_think_phase = BA_AI_THINK_VERT_COLUMN;
		return 0u;
	}
	row = (u8)(g->ai_line_to_clear + (s8)g->ai_scan_flags);
	first = BA_AIFirstTargetX(g, row, target_type);
	if (first == 0xffu) {
		BA_AI_ResetThink(g);
		return 1u;
	}
	g->ai_line_offset = (s8)(g->ai_line_offset + (s8)first);
	g->ai_scan_flags++;
	if (g->ai_scan_flags >= 3u) {
		g->ai_line_offset = (s8)BA_Div3_0_15((u8)g->ai_line_offset);
		g->ai_scan_color = 0u;
		g->ai_think_phase = BA_AI_THINK_VERT_COLUMN;
	}
	return 1u;
}

static u8 BA_AI_ThinkVertColumnStep(BA_Game *g)
{
	u8 candidate;
	u8 i;
	if (g->ai_scan_color >= BA_PLAY_COLS) {
		g->ai_think_phase = BA_AI_THINK_TOWER;
		g->ai_scan_line = 0;
		g->ai_scan_flags = 0u;
		return 0u;
	}
	candidate = (u8)((u8)g->ai_line_offset + g->ai_scan_color);
	if (candidate >= BA_PLAY_COLS) candidate = (u8)(candidate - BA_PLAY_COLS);
	for (i = 0u; i < 3u; i++) {
		if (BA_GetCellGarbage(BA_AI_READ(g, candidate, (u8)(g->ai_line_to_clear + (s8)i))) != 0u) {
			g->ai_scan_color++;
			return 1u; /* at most three board reads */
		}
	}
	g->ai_line_offset = (s8)candidate;
	BA_AI_PlanFound(g, 4u);
	return 1u;
}

static u8 BA_AI_ThinkTowerStep(BA_Game *g)
{
	u8 line;
	u8 real_count = 0u;
	u8 empty_count = 0u;
	u8 has_garbage = 0u;
	u8 i;
	if (g->ai_scan_line > 12) {
		/* Feeding is only an action below six rows.  The old planner used <7
		 * here while BA_AI_Move used <6, creating a permanent no-op loop at
		 * exactly six rows.  At six or above, proactively rearrange instead. */
		if (g->tower_height < 6u) {
			BA_AI_PlanFound(g, 1u);
			return 0u;
		}
		BA_AI_StartFallback(g);
		return 0u;
	}
	line = (u8)g->ai_scan_line;
	/* Previously this state rescanned the same row up to four times. */
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		BA_Cell cell = BA_AI_READ(g, i, line);
		if (BA_CellIsStableBasic(cell)) real_count++;
		if (BA_CellIsEmpty(cell)) empty_count++;
		if (BA_GetCellGarbage(cell) != 0u) has_garbage = 1u;
	}
	if (g->ai_scan_flags && real_count > 0u && empty_count > 0u) {
		/* Garbage rows cannot be swapped by BA_AI_ClearTower().  The old
		 * fallback pushed two fresh rows here, which often killed a CPU that
		 * was already under garbage pressure.  Skip the unsafe row and keep
		 * searching for a movable block/gap relationship instead. */
		if (!has_garbage) {
			g->ai_line_to_clear = (s8)line;
			BA_AI_PlanFound(g, 2u);
			return 1u;
		}
	}
	g->ai_scan_flags = (empty_count > 0u) ? 1u : 0u;
	g->ai_scan_line++;
	return 1u;
}

static u8 BA_AI_ThinkFallbackStep(BA_Game *g)
{
	u8 colors[BA_PLAY_COLS];
	u8 swappable[BA_PLAY_COLS];
	u8 line;
	u8 before_links = 0u;
	u8 before_vertical = 0u;
	u8 x;
	u8 i;

	if (g->ai_scan_line <= 0) {
		if ((g->ai_scan_flags & 0x01u) && g->ai_line_to_clear > 0 &&
			g->ai_line_offset >= 0 && g->ai_line_offset < (s8)(BA_PLAY_COLS - 1u)) {
			BA_AI_PlanFound(g, 6u);
			return 0u;
		}
		/* With no legal swap at all, only feed while there is comfortable
		 * headroom.  A garbage-locked/high tower must wait for board state to
		 * change rather than blindly killing itself. */
		if (g->tower_height < 6u) {
			BA_AI_PlanFound(g, 1u);
			return 0u;
		}
		BA_AI_ResetThink(g);
		return 1u;
	}

	line = (u8)g->ai_scan_line;
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		BA_Cell cell = BA_AI_READ(g, i, line);
		if (BA_CellIsStableBasic(cell)) {
			swappable[i] = 1u;
			colors[i] = BA_GetCellColor(cell);
		}
		else if (BA_CellIsEmpty(cell)) {
			swappable[i] = 1u;
			colors[i] = 0xfeu;
		}
		else {
			swappable[i] = 0u;
			colors[i] = 0xffu;
		}
	}
	for (i = 0u; i + 1u < BA_PLAY_COLS; i++) {
		if (colors[i] < 7u && colors[i + 1u] < 7u && colors[i] == colors[i + 1u]) before_links++;
	}
	/* ai_scan_colors[] caches the previously scanned row (one row above this
	 * one because fallback scans downward).  Rewarding vertical adjacency here
	 * costs no additional board reads and gives the fallback a reason to build
	 * useful structure instead of merely shuffling unequal panels. */
	if ((g->ai_scan_flags & 0x02u) && (g->scheduler_state & BA_SCHED_AI_EXPERT)) {
		for (i = 0u; i < BA_PLAY_COLS; i++) {
			if (colors[i] < 7u && g->ai_scan_colors[i] < 7u &&
				colors[i] == g->ai_scan_colors[i]) before_vertical++;
		}
		before_links = (u8)(before_links + (u8)(before_vertical * 2u));
	}

	for (x = 0u; x + 1u < BA_PLAY_COLS; x++) {
		u8 after_links = 0u;
		u8 triples = 0u;
		u8 vertical_pair = 0u;
		u8 old_vertical_pair = 0u;
		u8 score;
		u8 a;
		u8 b;
		u8 code;
		if (!swappable[x] || !swappable[x + 1u] ||
			(colors[x] == 0xfeu && colors[x + 1u] == 0xfeu) || colors[x] == colors[x + 1u]) continue;
		a = colors[x];
		b = colors[x + 1u];
		colors[x] = b;
		colors[x + 1u] = a;
		for (i = 0u; i + 1u < BA_PLAY_COLS; i++) {
			if (colors[i] < 7u && colors[i + 1u] < 7u && colors[i] == colors[i + 1u]) after_links++;
		}
		if ((g->ai_scan_flags & 0x02u) && (g->scheduler_state & BA_SCHED_AI_EXPERT)) {
			/* Only the two swapped columns can change vertical adjacency.  Keep
			 * the cached whole-row count and replace those two contributions. */
			if (a < 7u && g->ai_scan_colors[x] < 7u && a == g->ai_scan_colors[x]) old_vertical_pair++;
			if (b < 7u && g->ai_scan_colors[x + 1u] < 7u && b == g->ai_scan_colors[x + 1u]) old_vertical_pair++;
			if (b < 7u && g->ai_scan_colors[x] < 7u && b == g->ai_scan_colors[x]) vertical_pair++;
			if (a < 7u && g->ai_scan_colors[x + 1u] < 7u && a == g->ai_scan_colors[x + 1u]) vertical_pair++;
			after_links = (u8)(after_links +
				(u8)((before_vertical - old_vertical_pair + vertical_pair) * 2u));
		}
		for (i = 0u; i + 2u < BA_PLAY_COLS; i++) {
			if (colors[i] < 7u && colors[i] == colors[i + 1u] && colors[i] == colors[i + 2u]) triples++;
		}
		colors[x] = a;
		colors[x + 1u] = b;

		/* Base score keeps a legal escape available, while link deltas reward
		 * both horizontal and vertical setup.  Breaking useful adjacency is now
		 * explicitly worse than a neutral swap. */
		score = 8u;
		if (after_links > before_links) {
			u8 gain = (g->scheduler_state & BA_SCHED_AI_EXPERT) ? 16u : 4u;
			score = (u8)(score + (u8)((after_links - before_links) * gain));
		}
		else if (before_links > after_links) {
			u8 penalty = (u8)((before_links - after_links) * 3u);
			score = (score > penalty) ? (u8)(score - penalty) : 1u;
		}
		if (triples) score = (u8)(score + (u8)(triples * 16u));
		if (vertical_pair > 1u) score = (u8)(score + 20u);
		code = (u8)((line << 3) | x);
		/* Prefer a different equally useful action to immediately undoing the
		 * last fallback swap.  A real triple can still override this penalty. */
		if (code == g->ai_first_line_created && !triples) {
			score = (score > 2u) ? (u8)(score - 2u) : 1u;
		}
		if (!(g->ai_scan_flags & 0x01u) || score > g->ai_scan_color) {
			g->ai_scan_flags |= 0x01u;
			g->ai_scan_color = score;
			g->ai_line_to_clear = (s8)line;
			g->ai_line_offset = (s8)x;
		}
	}
	for (i = 0u; i < BA_PLAY_COLS; i++) {
		g->ai_scan_colors[i] = (colors[i] < 7u) ? colors[i] : 0xffu;
	}
	g->ai_scan_flags |= 0x02u;
	g->ai_scan_line--;
	return 1u; /* exactly one six-cell board row */
}

static u8 BA_AI_Think(BA_Game *g, u8 budget)
{
	u8 transition_guard = 12u;
	u8 used = 0u;
	if (g->ai_status != 0u) {
		BA_AI_ResetThink(g);
		return 0u;
	}
	if (g->ai_think_phase == BA_AI_THINK_NONE) BA_AI_StartThink(g);
	while (budget && g->ai_status == 0u && transition_guard--) {
		u8 consumed = 0u;
		switch (g->ai_think_phase) {
		case BA_AI_THINK_ROWS: consumed = BA_AI_ThinkRowStep(g); break;
		case BA_AI_THINK_VERT_CENTER: consumed = BA_AI_ThinkVertCenterStep(g); break;
		case BA_AI_THINK_VERT_COLUMN: consumed = BA_AI_ThinkVertColumnStep(g); break;
		case BA_AI_THINK_TOWER: consumed = BA_AI_ThinkTowerStep(g); break;
		case BA_AI_THINK_FALLBACK: consumed = BA_AI_ThinkFallbackStep(g); break;
		default: BA_AI_StartThink(g); break;
		}
		if (consumed) {
			budget--;
			used++;
		}
	}
	return used;
}

static void BA_AI_Move(BA_Game *g)
{
	switch (g->ai_status) {
	case 1:
		/* Feed one row, then re-evaluate.  The old status remained active and
		 * could blindly push several rows before planning again. */
		if (g->tower_height < 6u) BA_GamePushLine(g);
		g->ai_status = 0u;
		break;
	case 2: BA_AI_ClearTower(g); break;
	case 3: BA_AI_ClearHori(g); break;
	case 4: BA_AI_ClearVertical(g); break;
	case 5:
		/* Legacy two-row feed plans are now defensive and one-shot. */
		if (g->tower_height < 6u) BA_GamePushLine(g);
		g->ai_first_line_created = 0u;
		g->ai_status = 0u;
		break;
	case 6: {
		u8 row;
		u8 x;
		if (g->ai_line_to_clear <= 0 || g->ai_line_to_clear > (s8)BA_AI_MAX_SWAP_ROW ||
			g->ai_line_offset < 0 || g->ai_line_offset >= (s8)(BA_PLAY_COLS - 1u)) {
			BA_AI_StartFallback(g);
			break;
		}
		row = (u8)g->ai_line_to_clear;
		x = (u8)g->ai_line_offset;
		if (g->cursor_y + 1u < row) BA_GameMoveCursor(g, 'N');
		else if (g->cursor_y + 1u > row) BA_GameMoveCursor(g, 'S');
		else if (g->cursor_x < x) BA_GameMoveCursor(g, 'E');
		else if (g->cursor_x > x) BA_GameMoveCursor(g, 'W');
		else {
			if (BA_GameTrySwitchAtCursor(g)) {
				g->ai_first_line_created = (u8)((row << 3) | x);
				g->ai_status = 0u;
				BA_AI_ResetThink(g);
			}
			else {
				g->ai_first_line_created = (u8)((row << 3) | x);
				BA_AI_StartFallback(g);
			}
		}
		break;
	}

	default:
		g->ai_status = 0u;
		BA_AI_ResetThink(g);
		break;
	}
}

static void BA_AI_AddDeferred(u8 *deferred, u8 amount)
{
	if (deferred != 0 && amount != 0u) {
		u8 room;
		if (*deferred >= 8u) {
			*deferred = 8u;
			return;
		}
		room = (u8)(8u - *deferred);
		/* A large backlog is stale by definition; keeping a few slices is enough
		 * to move work into the next genuinely light display frames. */
		*deferred = (amount >= room) ? 8u : (u8)(*deferred + amount);
	}
}

static u8 BA_AI_ServiceBudgeted(BA_Game *g, u8 allow_work, u8 plan_budget, u8 *deferred)
{
	u8 countdown;
	u8 planned_work = 0u;
	if (g->game_over) {
		g->ai_status = 0u;
		BA_AI_ResetThink(g);
		if (deferred != 0) *deferred = 0u;
		return 0u;
	}
	if (!g->ai_enabled) {
		if (deferred != 0) *deferred = 0u;
		return 0u;
	}
	/* Once a plan exists, old deferred search work is obsolete. */
	if (deferred != 0 && g->ai_status != 0u) *deferred = 0u;

	countdown = BA_SchedGetAI(g);
	if (countdown > 0u) {
		BA_SchedSetAI(g, (u8)(countdown - 1u));
	}
	else if (allow_work) {
		if (g->ai_status == 0u) {
			u8 desired = BA_AIThinkBudget(g);
			u8 budget = desired;
			if (budget > plan_budget) budget = plan_budget;
			if (budget != 0u) planned_work = BA_AI_Think(g, budget);
			if (deferred != 0) {
				if (g->ai_status != 0u) *deferred = 0u;
				else if (planned_work < desired)
					BA_AI_AddDeferred(deferred, (u8)(desired - planned_work));
			}
		}
		BA_SchedSetAI(g, BA_AIThinkReload(g));
	}
	/* A board-scan-owned tick leaves a zero countdown and retries on the next
	 * simulation frame. A frame-budget-owned slice is instead represented by the
	 * deferred counter above, so it can be repaid on a later light frame. */
	if (allow_work && !planned_work && g->ai_status != 0u) {
		u32 now_q10 = g->ticks * 10UL;
		u32 due_q10 = g->last_ai_move + (u32)g->ai_move_speed;
		if (now_q10 >= due_q10) {
			BA_AI_Move(g);
			/* Keep the sub-frame phase when the only lateness is 60 Hz
			 * quantization, but never accumulate a multi-action backlog after a
			 * plan was unavailable for a long time. */
			if (now_q10 >= due_q10 + (u32)g->ai_move_speed)
				g->last_ai_move = now_q10;
			else
				g->last_ai_move = due_q10;
			if (deferred != 0) *deferred = 0u;
		}
	}
	return planned_work;
}

/* Preserve the original internal helper for unit tests and every caller that
 * wants the full native-frame planner budget. */
static void BA_AI_Service(BA_Game *g, u8 allow_work)
{
	(void)BA_AI_ServiceBudgeted(g, allow_work, 0xffu, 0);
}

static u8 BA_AI_RunDeferred(BA_Game *g, u8 budget, u8 *deferred)
{
	u8 request;
	u8 used;
	if (deferred == 0 || *deferred == 0u || budget == 0u) return 0u;
	if (g->game_over || !g->ai_enabled || g->ai_status != 0u) {
		*deferred = 0u;
		return 0u;
	}
	request = (*deferred < budget) ? *deferred : budget;
	used = BA_AI_Think(g, request);
	if (g->ai_status != 0u) *deferred = 0u;
	else *deferred = (used >= *deferred) ? 0u : (u8)(*deferred - used);
	return used;
}

#define BA_GAME_WORK_MATCH 0x01u
#define BA_GAME_WORK_GRAVITY 0x02u
#define BA_GAME_WORK_PUSH 0x04u

static u8 BA_GameUpdateOne(BA_Game *g, u8 ai_step_budget, u8 *ai_steps_used, u8 *deferred,
	u8 allow_gravity, u8 *frame_heavy)
{
	u32 now_time = g->ticks;
	u16 lines_before = g->lines_cleared;
	u8 did_match_scan = 0u;
	u8 work_flags = 0u;
	*ai_steps_used = 0u;

	if (g->combo_ticks > 0u) {
		g->combo_ticks--;
		if (g->combo_ticks == 0u) {
			g->combo = 0u;
		}
	}
	else {
		g->combo = 0u;
	}

	/* Sparse native-frame physics runs before rise/stop decisions so swaps,
	 * hover, falling and WAITING pops lock the stack on their exact frames. */
	BA_ServiceActivePanels(g);

	/* Classic stop time is measured directly in 60 Hz frames.  Match/pre-stop
	 * animation freezes it; other rise locks (garbage fall/shake, chain hover)
	 * block the stack but do not preserve earned stop. */
	if (g->garbage_shake_frames > 0u) g->garbage_shake_frames--;
	if (g->stop > 0 && !(g->event_flags & BA_GAME_INTERNAL_PRESTOP)) {
		g->stop--;
		if (g->stop < 0) g->stop = 0;
	}
	{
		u8 rise_locked = (u8)((g->event_flags &
			(BA_GAME_INTERNAL_PRESTOP | BA_GAME_INTERNAL_STATIC_CHAIN | BA_GAME_INTERNAL_GARBAGE_FALLING)) != 0u ||
			g->garbage_shake_frames != 0u || g->chain != 0u ||
			g->active_rows != 0u || BA_HadPreviousActive(g));
		if (!g->game_over && now_time > g->game_started_at && g->speed_q8 != 0u) {
			if (g->stop > 0 || rise_locked || g->tower_height > BA_VISIBLE_ROWS) {
				/* Freeze the absolute rise phase so no passive backlog bursts when a
				 * clear, shake, or stop period ends. */
				g->nr_pushed_pixel = (u16)BA_PixelsFromNow(g, now_time);
			}
			else {
				u32 elapsed_x50 = (now_time - g->game_started_at) * 50UL;
				while (BA_RisePixelDueElapsed(g, elapsed_x50, g->nr_pushed_pixel)) {
					BA_PushPixels(g);
				}
			}
		}
	}
	/*
	 * BA_ClearBlocks() is the heaviest regular gameplay pass.  P1 and P2 use
	 * different 50 ms phases so the two traversals are staggered across 60 Hz
	 * simulation frames.  AI work is also skipped on its own clear-scan frame.
	 */
	if (!g->game_over) {
		u8 match_countdown = BA_SchedGetMatch(g);
		if (match_countdown == 0u) {
			BA_ClearBlocks(g);
			BA_SchedSetMatch(g, BA_MATCH_SCAN_RELOAD);
			did_match_scan = 1u;
			work_flags |= BA_GAME_WORK_MATCH;
			if (frame_heavy != 0) *frame_heavy = 1u;
		}
		else {
			BA_SchedSetMatch(g, (u8)(match_countdown - 1u));
		}
	}
	if (BA_ENABLE_AI && ai_step_budget == 0xffu) {
		BA_AI_Service(g, (u8)!did_match_scan);
	}
	else if (BA_ENABLE_AI) {
		*ai_steps_used = BA_AI_ServiceBudgeted(g, (u8)!did_match_scan, ai_step_budget, deferred);
	}
	/* A whole-row rise (automatic or AI-requested) is itself a heavy board
	 * operation, so do not follow it with gravity in the same display frame. */
	if (g->lines_cleared != lines_before) {
		work_flags |= BA_GAME_WORK_PUSH;
		if (frame_heavy != 0) *frame_heavy = 1u;
	}
	/* Native basic-panel falling is handled above from the sparse active-row mask.
	 * Garbage creation sets BA_GAME_INTERNAL_GARBAGE_FALLING immediately, so only
	 * that comparatively rare state needs the legacy full-board garbage mover. */
	if (!g->game_over && now_time > g->game_started_at &&
		(g->event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) && g->waiting_count == 0u &&
		allow_gravity) {
		BA_FallDown(g);
		work_flags |= BA_GAME_WORK_GRAVITY;
		if (frame_heavy != 0) *frame_heavy = 1u;
	}
	/* Classic presets use maxHealth=1.  Check only on the match-scan frame so a
	 * just-formed clear gets its pre-stop before an unprotected top-out loses. */
	if (!g->game_over && did_match_scan && now_time > g->game_started_at &&
		g->tower_height > BA_VISIBLE_ROWS && g->stop == 0 &&
		!(g->event_flags & (BA_GAME_INTERNAL_PRESTOP | BA_GAME_INTERNAL_STATIC_CHAIN |
			BA_GAME_INTERNAL_GARBAGE_FALLING)) && g->garbage_shake_frames == 0u && g->chain == 0u &&
		g->active_rows == 0u && !BA_HadPreviousActive(g)) {
		BA_SetGameOver(g);
	}
	return work_flags;
}

void BA_GamePrimeStartDelay(BA_Game *g)
{
	/*
	 * The frontend countdown is deliberately outside gameplay simulation.
	 * Starting the internal clock at game_started_at means calls to
	 * BA_GameUpdateTo() with 0..BA_START_DELAY_FRAMES are no-ops, so no AI, match
	 * scans, gravity, or rise logic consumes CPU during 3-2-1.
	 */
	g->ticks = g->game_started_at;
	g->hang_ticks = (u16)(g->game_started_at / BA_FRAMELENGTH);
	g->last_ai_move = g->game_started_at * 10UL;
}

static u8 BA_GameUpdateToScheduled(BA_Game *g, u32 new_tick, u8 ai_step_budget,
	u8 *deferred, u8 *remaining_budget, u8 allow_gravity, u8 *frame_heavy)
{
	u8 work_flags = 0u;
	/* Runtime callers advance new_tick by exactly one for every successful video
	 * frame.  The loop remains only so tests/replay-style callers may catch up
	 * deterministically; there is no 10 ms sub-frame simulation anymore. */
	while (new_tick > g->ticks) {
		u8 used = 0u;
		g->ticks++;
		work_flags |= BA_GameUpdateOne(g, ai_step_budget, &used, deferred, allow_gravity, frame_heavy);
		if (ai_step_budget != 0xffu) {
			ai_step_budget = (used >= ai_step_budget) ? 0u : (u8)(ai_step_budget - used);
		}
	}
	if (remaining_budget != 0) *remaining_budget = ai_step_budget;
	return work_flags;
}

void BA_GameUpdateTo(BA_Game *g, u32 new_tick)
{
	(void)BA_GameUpdateToScheduled(g, new_tick, 0xffu, 0, 0, 1u, 0);
}

static void BA_TickGarbageQueue(BA_Game *g)
{
	u8 i;
	u8 phase = (u8)((g->garbage_drop_phase & BA_GARBAGE_DELAY_PHASE_MASK) >>
		BA_GARBAGE_DELAY_PHASE_SHIFT);
	phase++;
	if (phase >= 6u) phase = 0u;
	g->garbage_drop_phase = (u8)((g->garbage_drop_phase & (u8)~BA_GARBAGE_DELAY_PHASE_MASK) |
		(phase << BA_GARBAGE_DELAY_PHASE_SHIFT));

	/* Five decrements per six native frames: 125 packed ticks = 150 frames.
	 * This captures classic attack+telegraph+drop latency with zero queue growth. */
	if (phase == 5u) return;
	for (i = 0u; i < g->send_count; i++) {
		u8 delay = BA_GarbageGetDelay(&g->send_queue[i]);
		if (delay > 0u) BA_GarbageSetDelay(&g->send_queue[i], (u8)(delay - 1u));
	}
}

static u8 BA_TargetBusyForIncomingGarbage(const BA_Game *g)
{
	/* Native active_rows already tracks swap/hover/fall/pop state, so the old
	 * 12x6 transient scan at every ready garbage delivery is unnecessary. */
	return (u8)(g->waiting_count != 0u || g->chain != 0u ||
		BA_GameGarbageRiseLocked(g) || g->active_rows != 0u || BA_HadPreviousActive(g));
}

void BA_GameTickOutgoing(BA_Game *g)
{
	BA_TickGarbageQueue(g);
}

u8 BA_GameTakeOutgoing(BA_Game *g)
{
	BA_Garbage item;
	if (!g->send_count || BA_GarbageGetDelay(g->send_queue)) return 0u;
	(void)BA_GamePopSendGarbage(g, &item, 1u);
	return BA_GarbageIsGrey(&item) ? 0x80u : (u8)((item.height << 3) | item.width);
}

u8 BA_GameAcceptIncoming(BA_Game *g, u8 packed)
{
	BA_Garbage item;
	if (g->game_over || BA_TargetBusyForIncomingGarbage(g)) return 0u;
	item.grey = packed & 0x80u;
	item.width = packed & 7u;
	item.height = (packed >> 3) & 15u;
	return BA_PlaceGarbageItem(g, &item) == BA_GARBAGE_PLACE_PLACED;
}

static void BA_DeliverQueuedGarbage(BA_Game *source, BA_Game *target)
{
	u8 processed = 0u;
	u8 remaining;
	u8 i;

	/*
	 * Garbage becomes eligible after the compact 150-frame classic attack /
	 * telegraph / final-delay pipeline, then only one object may enter while the
	 * receiver is free of active panel or garbage resolution.
	 */
	while (processed < source->send_count) {
		u8 result;
		if (BA_GarbageGetDelay(&source->send_queue[processed]) != 0u) {
			break;
		}
		if (BA_TargetBusyForIncomingGarbage(target)) {
			break;
		}
		result = BA_PlaceGarbageItem(target, &source->send_queue[processed]);
		if (result == BA_GARBAGE_PLACE_BLOCKED) {
			break;
		}
		processed++;
		if (result == BA_GARBAGE_PLACE_PLACED) {
			break;
		}
	}

	remaining = (u8)(source->send_count - processed);
	for (i = 0u; i < remaining; i++) {
		source->send_queue[i] = source->send_queue[(u8)(i + processed)];
	}
	source->send_count = remaining;
}

void BA_VersusExchangeGarbage(BA_Versus *vs)
{
	/* Once a round has a winner/draw, freeze the attack queues as part of the
	 * final deterministic state.  A death-frame attack must not mutate the losing
	 * or winning board after the result has already been decided. */
	if (vs->finished) return;
	BA_TickGarbageQueue(&vs->p1);
	BA_TickGarbageQueue(&vs->p2);
	BA_DeliverQueuedGarbage(&vs->p1, &vs->p2);
	BA_DeliverQueuedGarbage(&vs->p2, &vs->p1);
}

void BA_VersusCheckWin(BA_Versus *vs)
{
	if (vs->finished) {
		return;
	}
	if (vs->p1.game_over && vs->p2.game_over && !vs->p1.won && !vs->p2.won) {
		/* Simultaneous top-out is a draw; score/handicap must not retroactively
		 * decide a VS round that ended on the same simulation frame. */
		BA_SetDraw(&vs->p1);
		BA_SetDraw(&vs->p2);
		vs->winner = 0u;
		vs->finished = 1u;
	}
	else if (vs->p1.game_over) {
		BA_SetPlayerWon(&vs->p2);
		vs->finished = 1u;
		vs->winner = 2u;
	}
	else if (vs->p2.game_over) {
		BA_SetPlayerWon(&vs->p1);
		vs->finished = 1u;
		vs->winner = 1u;
	}
}

void BA_VersusUpdateP1Only(BA_Versus *vs, u32 tick)
{
	/* Training/bring-up mode: P2 remains a completely static reference well. */
	BA_GameUpdateTo(&vs->p1, tick);
	BA_VersusCheckWin(vs);
}

void BA_VersusUpdateSmoothOffline(BA_Versus *vs, u32 tick, u8 p1_heavy_input,
	u8 *ai_deferred_steps)
{
	u8 p2_budget = 4u;
	u8 p2_remaining;
	u8 p2_work;
	u8 frame_heavy = p1_heavy_input;
	u8 p2_heavy = 0u;
	/* Track P1 heavy work in this one native simulation/display frame.
	 * A manual row raise arrives pre-marked through p1_heavy_input. */
	(void)BA_GameUpdateToScheduled(&vs->p1, tick, 0xffu, 0, 0, 1u, &frame_heavy);
	/* Light frames may spend four tiny planner micro-steps, matching the legacy
	 * planner throughput without a second physics tick.  If the human field
	 * already performed a full-board operation, reserve headroom and cap at three. */
	if (frame_heavy) p2_budget = 3u;
	p2_work = BA_GameUpdateToScheduled(&vs->p2, tick, p2_budget,
		ai_deferred_steps, &p2_remaining, (u8)!frame_heavy, &p2_heavy);
	/* This is the actual "move work to light frames" stage.  A planner slice
	 * deferred by an earlier 2/3-credit frame may use otherwise idle credit only
	 * when neither field performed a full-board operation in this display frame. */
	if (BA_ENABLE_AI && !frame_heavy &&
		!(p2_work & (BA_GAME_WORK_MATCH | BA_GAME_WORK_GRAVITY | BA_GAME_WORK_PUSH)) &&
		p2_remaining != 0u) {
		(void)BA_AI_RunDeferred(&vs->p2, p2_remaining, ai_deferred_steps);
	}
	BA_VersusCheckWin(vs);
	BA_VersusExchangeGarbage(vs);
}

void BA_VersusUpdate(BA_Versus *vs, u32 tick)
{
	BA_GameUpdateTo(&vs->p1, tick);
	BA_GameUpdateTo(&vs->p2, tick);
	BA_VersusCheckWin(vs);
	BA_VersusExchangeGarbage(vs);
}
