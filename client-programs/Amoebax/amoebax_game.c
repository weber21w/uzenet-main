#include "amoebax_game.h"
#include "amoebax_ai.h"
#include "amoebax_timing.h"

#if AX_RAMTILE_DIAG
extern void AX_DiagGameCheckpoint(u8 stage);
#define AX_DIAG_GAME_P1   4u
#define AX_DIAG_GAME_P2   5u
#define AX_DIAG_GAME_XFER 6u
#define AX_DIAG_GAME_CHECK(stage) AX_DiagGameCheckpoint(stage)
#else
#define AX_DIAG_GAME_CHECK(stage) ((void)0)
#endif
#include <string.h>

#if AX_VIDEO_DIAG
volatile u8 ax_diag_game_trace;
static u8 ax_diag_trace_player;
#define AX_TRACE(v) do { ax_diag_game_trace = (u8)(ax_diag_trace_player | (u8)(v)); } while (0)
#define AX_TRACE_RESET() do { ax_diag_game_trace = 0u; ax_diag_trace_player = 0u; } while (0)
#define AX_TRACE_PLAYER2() do { ax_diag_trace_player = 0x80u; } while (0)
#else
#define AX_TRACE(v) ((void)0)
#define AX_TRACE_RESET() ((void)0)
#define AX_TRACE_PLAYER2() ((void)0)
#endif

#ifndef AX_DIAG_CPU_ENABLE
#define AX_DIAG_CPU_ENABLE 1
#endif

#define AX_NORMAL_HALFSTEP_FRAMES 30u
#define AX_FAST_HALFSTEP_FRAMES 3u
#define AX_LAND_FRAMES 8u
#define AX_CLEAR_FRAMES 36u
#define AX_GRAVITY_STEP_FRAMES 5u
#define AX_GRAVITY_LAND_FRAMES 5u
#define AX_INPUT_REPEAT_DELAY 14u
#define AX_INPUT_REPEAT_RATE 4u

#ifndef __AVR__
u8 ax_work_bits[AX_MASK_BYTES];
u8 ax_work_group_bits[AX_MASK_BYTES];
u8 ax_work_pending_rows[AX_BOARD_H];
#endif

/* AVR-GCC 5.x is the target compiler.  Keep the small resolver clears as
 * explicit volatile stores rather than allowing the optimizer/libc memset path
 * to choose pointer/register machinery for 12/15-byte writes.  The volatile
 * destination prevents this loop from being folded back into memset. */
/* Hardware-verified AVR fix: do not route these 12/15-byte resolver clears
 * through memset().  On the target AVR-GCC 5.4.0 build, that path repeatedly
 * wrote into physical Mode 3 RAM tile 8 after the first resolve.  Explicit
 * volatile stores eliminate the corruption; an A/B build using memset
 * reproduced the exact same byte pattern. */
static __attribute__((noinline)) void AX_ZeroBytes(volatile u8 *dst, u8 count)
{
	while (count != 0u) {
		*dst++ = 0u;
		count--;
	}
}
#define AX_SMALL_CLEAR(dst,count) AX_ZeroBytes((dst),(count))

/* Four-entry direct-mapped deterministic pair cache. The preview window is
 * four pairs long and advances by one, so after the initial fill three preview
 * pairs plus the next spawn are cache hits; only the new far preview needs the
 * two relatively expensive 32-bit hash rounds. */
static u32 ax_pair_cache_seed;
static u16 ax_pair_cache_index[4];
static u8 ax_pair_cache_main[4];
static u8 ax_pair_cache_satellite[4];
static u8 ax_pair_cache_valid_mask;
/* The pair stream normally advances sequentially. Cache index*K so a new
 * queue entry uses one 32-bit add instead of an AVR 32-bit multiply. Arbitrary
 * indices still fall back to the exact multiply, preserving the public helper. */
static u16 ax_pair_term_index;
static u32 ax_pair_term;
static u8 ax_pair_term_valid;

static inline void AX_MarkBoardVisualChanged(AX_Board *b)
{
	b->render_revision++;
}

static inline u8 AX_IsColor(u8 v)
{
	return (u8)(v >= AX_RED && v <= AX_PURPLE);
}

/* Mark one changed logical cell for the incremental renderer. If a colored
 * cell appeared/disappeared/moved, its orthogonal neighbours also need new
 * connection masks; garbage-only changes affect only their own metatile. */
static inline void AX_MarkRenderDirty(AX_Board *b, u8 x, u8 y, u8 connections)
{
	u8 bit;
	if (y >= AX_BOARD_H || x >= AX_BOARD_W) return;
	bit = (u8)(1u << x);
	b->render_dirty_rows[y] |= bit;
	b->render_dirty_row_bits |= (u16)(1u << y);
	if (!connections) return;
	if (x > 0u) b->render_dirty_rows[y] |= (u8)(bit >> 1);
	if (x + 1u < AX_BOARD_W) b->render_dirty_rows[y] |= (u8)(bit << 1);
	if (y > 0u) {
		b->render_dirty_rows[y - 1u] |= bit;
		b->render_dirty_row_bits |= (u16)(1u << (y - 1u));
	}
	if (y + 1u < AX_BOARD_H) {
		b->render_dirty_rows[y + 1u] |= bit;
		b->render_dirty_row_bits |= (u16)(1u << (y + 1u));
	}
}

static void AX_MarkRenderDirtyPosOnly(AX_Board *b, u8 pos)
{
	u8 y = 0u;
	while (pos >= AX_BOARD_W) { pos = (u8)(pos - AX_BOARD_W); y++; }
	b->render_dirty_rows[y] |= (u8)(1u << pos);
	b->render_dirty_row_bits |= (u16)(1u << y);
}

static void AX_MarkClearRowsRenderDirty(AX_Board *b)
{
	u16 rows = b->clear_row_bits;
	u8 y = 0u;
	while (rows != 0u) {
		if (rows & 1u) {
			u8 bits = b->clear_rows[y];
			u8 x = 0u;
			u8 pos = (u8)(y * AX_BOARD_W);
			while (bits != 0u) {
				if (bits & 1u) AX_MarkRenderDirty(b, x, y, AX_IsColor(b->cells[(u8)(pos + x)]));
				bits >>= 1;
				x++;
			}
		}
		rows >>= 1;
		y++;
	}
}

static u32 AX_Mix32(u32 x)
{
	x ^= x >> 16;
	x *= 0x7feb352dUL;
	x ^= x >> 15;
	x *= 0x846ca68bUL;
	x ^= x >> 16;
	return x;
}

static u16 AX_Rng16Step(u16 x)
{
	/* xorshift16 is more than sufficient for the six-column garbage shuffle
	 * and avoids two 32-bit multiplies for every incoming garbage cell. */
	if (x == 0u) x = 0xace1u;
	x ^= (u16)(x << 7);
	x ^= (u16)(x >> 9);
	x ^= (u16)(x << 8);
	return x;
}

/* Exact constant divisors implemented with reciprocal multiplies. avr-gcc
 * versions commonly used with Uzebox otherwise emit the generic 16-bit
 * division helper here. AX_Div7Attack only receives values <=22534. */
static inline u16 AX_Div7Attack(u16 x)
{
	return (u16)(((u32)x * 18725UL) >> 17);
}

static inline u8 AX_Mod6_16(u16 x)
{
	u16 q = (u16)(((u32)x * 43691UL) >> 18);
	return (u8)(x - (u16)(q * 6u));
}

static u8 AX_Mod5_32(u32 x)
{
	const u8 *p = (const u8 *)&x;
	u8 r = 0u, i;
	/* 16 == 1 (mod 5), so x mod 5 is the sum of its eight nibbles mod 5.
	 * This avoids libgcc-style 32-bit division on AVR while remaining exact. */
	for (i = 0u; i < 4u; ++i) {
		u8 b = p[i];
		r = (u8)(r + (b & 15u) + (b >> 4));
	}
	r = (u8)((r & 15u) + (r >> 4));
	r = (u8)((r & 15u) + (r >> 4));
	if (r >= 10u) r = (u8)(r - 10u);
	if (r >= 5u) r = (u8)(r - 5u);
	return r;
}

static u32 AX_PairIndexTerm(u16 index)
{
	const u32 step = 0x9e3779b9UL;
	if (ax_pair_term_valid) {
		if (index == ax_pair_term_index) return ax_pair_term;
		/* Do not treat the u16 wrap as +1/-1: index*K is defined from the
		 * wrapped 16-bit index, not from an unbounded sequence counter. */
		if (ax_pair_term_index != 0xffffu && index == (u16)(ax_pair_term_index + 1u))
			ax_pair_term += step;
		else if (index != 0xffffu && ax_pair_term_index == (u16)(index + 1u))
			ax_pair_term -= step;
		else
			ax_pair_term = (u32)index * step;
	}
	else {
		ax_pair_term = (u32)index * step;
		ax_pair_term_valid = 1u;
	}
	ax_pair_term_index = index;
	return ax_pair_term;
}

void AX_BoardPairColors(u32 seed, u16 index, u8 *main_color, u8 *satellite_color)
{
	u32 x;
	u8 slot = (u8)(index & 3u);
	u8 bit = (u8)(1u << slot);
	if (ax_pair_cache_seed != seed) {
		ax_pair_cache_seed = seed;
		ax_pair_cache_valid_mask = 0u;
	}
	if ((ax_pair_cache_valid_mask & bit) && ax_pair_cache_index[slot] == index) {
		*main_color = ax_pair_cache_main[slot];
		*satellite_color = ax_pair_cache_satellite[slot];
		return;
	}
	x = AX_Mix32(seed ^ AX_PairIndexTerm(index));
	*main_color = (u8)(AX_RED + AX_Mod5_32(x));
	x = AX_Mix32(x + 0x6d2b79f5UL);
	*satellite_color = (u8)(AX_RED + AX_Mod5_32(x));
	ax_pair_cache_index[slot] = index;
	ax_pair_cache_main[slot] = *main_color;
	ax_pair_cache_satellite[slot] = *satellite_color;
	ax_pair_cache_valid_mask |= bit;
}

u8 AX_BoardGetCell(const AX_Board *b, u8 x, u8 y)
{
	if (x >= AX_BOARD_W || y >= AX_BOARD_H) return AX_EMPTY;
	return b->cells[(u8)(y * AX_BOARD_W + x)];
}

/* Internal writes can batch render_revision updates when several cells change
 * in one gameplay operation. This keeps the public setter semantics while
 * avoiding repeated revision increments during pair lock and garbage staging. */
static inline u8 AX_SetCellNoRevision(AX_Board *b, u8 x, u8 y, u8 value)
{
	u8 pos;
	/* Internal callers normally arrive with collision-checked coordinates, but
	 * keep the write primitive itself bounded. In particular this makes an
	 * impossible CPU/rotation coordinate harmless instead of turning a signed
	 * -1 cast into an arbitrary AX_Board write. */
	if (x >= AX_BOARD_W || y >= AX_BOARD_H) return 0u;
	pos = (u8)(y * AX_BOARD_W + x);
	u8 old = b->cells[pos];
	if (old == value) return 0u;
	b->cells[pos] = value;
	AX_MarkRenderDirty(b, x, y, (u8)(AX_IsColor(old) || AX_IsColor(value)));
	return 1u;
}

void AX_BoardSetCell(AX_Board *b, u8 x, u8 y, u8 value)
{
	if (x < AX_BOARD_W && y < AX_BOARD_H && AX_SetCellNoRevision(b, x, y, value))
		AX_MarkBoardVisualChanged(b);
}

static void AX_SatelliteXY(const AX_FallingPair *p, s8 *x, s8 *y)
{
	static const s8 dx[4] = {0, 1, 0, -1};
	static const s8 dy[4] = {-1, 0, 1, 0};
	*x = (s8)(p->x + dx[p->rotation & 3u]);
	*y = (s8)(p->y + dy[p->rotation & 3u]);
}

static u8 AX_CellFree(const AX_Board *b, s8 x, s8 y)
{
	if (x < 0 || x >= (s8)AX_BOARD_W || y < 0 || y >= (s8)AX_BOARD_H)
		return 0u;
	return b->cells[(u8)y * AX_BOARD_W + (u8)x] == AX_EMPTY;
}

static u8 AX_PairFits(const AX_Board *b, s8 x, s8 y, u8 rotation)
{
	static const s8 dx[4] = {0, 1, 0, -1};
	static const s8 dy[4] = {-1, 0, 1, 0};
	u8 r = (u8)(rotation & 3u);
	s8 sx = (s8)(x + dx[r]);
	s8 sy = (s8)(y + dy[r]);
	if (!AX_CellFree(b, x, y)) return 0u;
	return AX_CellFree(b, sx, sy);
}

static u8 AX_PairFitsFractional(const AX_Board *b, s8 x, s8 y, u8 rotation)
{
	static const s8 dx[4] = {0, 1, 0, -1};
	static const s8 dy[4] = {-1, 0, 1, 0};
	u8 r = (u8)(rotation & 3u);
	s8 sx = (s8)(x + dx[r]);
	s8 sy = (s8)(y + dy[r]);

	/* At the 8-pixel half-step each 16-pixel amoeba overlaps both its
	 * logical row and the row below it. A vertical pair therefore occupies
	 * three board rows for lateral collision purposes. */
	if (!AX_CellFree(b, x, y)) return 0u;
	if (b->pair.half_offset && !AX_CellFree(b, x, (s8)(y + 1))) return 0u;
	if (!AX_CellFree(b, sx, sy)) return 0u;
	if (b->pair.half_offset && !AX_CellFree(b, sx, (s8)(sy + 1))) return 0u;
	return 1u;
}

static u8 AX_PairCanDrop(const AX_Board *b)
{
	return AX_PairFits(b, b->pair.x, (s8)(b->pair.y + 1), b->pair.rotation);
}

void AX_BoardMoveLeft(AX_Board *b)
{
	if (b->phase == AX_PHASE_FALLING && b->pair.active &&
	    b->pair.visual_state != AX_PAIR_VIS_LAND &&
	    AX_PairFitsFractional(b, (s8)(b->pair.x - 1), b->pair.y, b->pair.rotation)) {
		b->pair.x--;
		b->pair.support_dirty = 1u;
	}
}

void AX_BoardMoveRight(AX_Board *b)
{
	if (b->phase == AX_PHASE_FALLING && b->pair.active &&
	    b->pair.visual_state != AX_PAIR_VIS_LAND &&
	    AX_PairFitsFractional(b, (s8)(b->pair.x + 1), b->pair.y, b->pair.rotation)) {
		b->pair.x++;
		b->pair.support_dirty = 1u;
	}
}

static void AX_BoardRotate(AX_Board *b, s8 dir)
{
	u8 nr;
	if (b->phase != AX_PHASE_FALLING || !b->pair.active ||
	    b->pair.visual_state == AX_PAIR_VIS_LAND) return;
	nr = (u8)((b->pair.rotation + (dir > 0 ? 1u : 3u)) & 3u);
	if (AX_PairFitsFractional(b, b->pair.x, b->pair.y, nr)) {
		b->pair.rotation = nr;
		b->pair.support_dirty = 1u;
		return;
	}
	/* Compact wall kicks. They preserve Amoebax's useful side-kick behavior. */
	if (AX_PairFitsFractional(b, (s8)(b->pair.x - 1), b->pair.y, nr)) {
		b->pair.x--;
		b->pair.rotation = nr;
		b->pair.support_dirty = 1u;
	}
	else if (AX_PairFitsFractional(b, (s8)(b->pair.x + 1), b->pair.y, nr)) {
		b->pair.x++;
		b->pair.rotation = nr;
		b->pair.support_dirty = 1u;
	}
}

void AX_BoardRotateCW(AX_Board *b) { AX_BoardRotate(b, 1); }
void AX_BoardRotateCCW(AX_Board *b) { AX_BoardRotate(b, -1); }

static void AX_CompressColumns(AX_Board *b)
{
	u8 x, changed = 0u;
	for (x = 0u; x < AX_BOARD_W; ++x) {
		s8 write = (s8)AX_BOARD_H - 1;
		s8 y;
		for (y = (s8)AX_BOARD_H - 1; y >= 0; --y) {
			u8 pos = (u8)y * AX_BOARD_W + x;
			u8 v = b->cells[pos];
			if (v != AX_EMPTY) {
				if (write != y) {
					u8 dst = (u8)write * AX_BOARD_W + x;
					b->cells[dst] = v;
					b->cells[pos] = AX_EMPTY;
					AX_MarkRenderDirty(b, x, (u8)y, AX_IsColor(v));
					AX_MarkRenderDirty(b, x, (u8)write, AX_IsColor(v));
					changed = 1u;
				}
				write--;
			}
		}
		while (write >= 0) {
			u8 pos = (u8)write * AX_BOARD_W + x;
			if (b->cells[pos] != AX_EMPTY) {
				u8 old = b->cells[pos];
				b->cells[pos] = AX_EMPTY;
				AX_MarkRenderDirty(b, x, (u8)write, AX_IsColor(old));
				changed = 1u;
			}
			write--;
		}
	}
	if (changed) AX_MarkBoardVisualChanged(b);
}

static void AX_StartClear(AX_Board *b);

static u8 AX_FloodColorGroup(const AX_Board *b, u8 sx, u8 sy, u8 color)
{
	u8 count = 0u;
	u8 scan_y = sy;
	u8 start = (u8)(sy * AX_BOARD_W + sx);
	if (AX_MaskTest(ax_work_bits, start) || b->cells[start] != color) return 0u;

	/* Process each connected cell exactly once.  The old SRAM-saving flood
	 * repeatedly rescanned all 90 board cells while the component grew, which
	 * was cheap in memory but expensive enough to overrun a scoring frame on
	 * hardware. Six columns fit in one byte, so a 15-byte row queue avoids both
	 * the repeated board scans and /6,%6 position decoding. The queue storage is
	 * shared with the CPU simulator because gameplay resolution and AI planning
	 * never run concurrently. */
	AX_SMALL_CLEAR(ax_work_group_bits, AX_MASK_BYTES);
	AX_SMALL_CLEAR(ax_work_pending_rows, AX_BOARD_H);
	ax_work_pending_rows[sy] = (u8)(1u << sx);
	for (;;) {
		u8 bits;
		u8 x;
		u8 y;
		u8 pos;
		u8 tries = AX_BOARD_H;
		while (tries-- != 0u && ax_work_pending_rows[scan_y] == 0u) {
			scan_y++;
			if (scan_y >= AX_BOARD_H) scan_y = 0u;
		}
		bits = ax_work_pending_rows[scan_y];
		if (bits == 0u) break;
		y = scan_y;
		x = 0u;
		while ((bits & 1u) == 0u) { bits >>= 1u; x++; }
		ax_work_pending_rows[y] &= (u8)~(1u << x);
		pos = (u8)(y * AX_BOARD_W + x);
		if (AX_MaskTest(ax_work_group_bits, pos)) continue;
		AX_MaskSet(ax_work_group_bits, pos);
		AX_MaskSet(ax_work_bits, pos);
		count++;
#define AX_CLEAR_QUEUE(nx,ny,np) do { \
		u8 n_ = (np); \
		if (!AX_MaskTest(ax_work_group_bits, n_) && b->cells[n_] == color) \
			ax_work_pending_rows[(ny)] |= (u8)(1u << (nx)); \
	} while (0)
		if (x > 0u) AX_CLEAR_QUEUE((u8)(x - 1u), y, (u8)(pos - 1u));
		if (x + 1u < AX_BOARD_W) AX_CLEAR_QUEUE((u8)(x + 1u), y, (u8)(pos + 1u));
		if (y > 0u) AX_CLEAR_QUEUE(x, (u8)(y - 1u), (u8)(pos - AX_BOARD_W));
		if (y + 1u < AX_BOARD_H) AX_CLEAR_QUEUE(x, (u8)(y + 1u), (u8)(pos + AX_BOARD_W));
#undef AX_CLEAR_QUEUE
	}
	return count;
}

static void AX_MarkFloodClear(AX_Board *b)
{
	u8 y;
	for (y = 0u; y < AX_BOARD_H; ++y) {
		u8 x;
		u8 pos = (u8)(y * AX_BOARD_W);
		for (x = 0u; x < AX_BOARD_W; ++x, ++pos) {
			if (AX_MaskTest(ax_work_group_bits, pos)) AX_ClearSetXY(b, x, y);
		}
	}
}

static u8 AX_FinalizeClears(AX_Board *b, u8 any, u8 colored)
{
	u8 board_changed = 0u;
	if (any) {
		u8 y;
		/* Row masks are already in board coordinates, so clear adjacency no
		 * longer decodes packed positions back into x/y. ax_work_bits was cleared
		 * before the color search and only colored cells were set by the flood, so
		 * every hard-garbage bit is still zero and can be reused for de-duplication
		 * without another 12-byte memset. */
		{
			u16 rows = b->clear_row_bits;
			y = 0u;
			while (rows != 0u) {
				u8 bits = (rows & 1u) ? b->clear_rows[y] : 0u;
				u8 x = 0u;
				u8 rowpos = (u8)(y * AX_BOARD_W);
				while (bits != 0u) {
				if ((bits & 1u) && AX_IsColor(b->cells[(u8)(rowpos + x)])) {
#define AX_TOUCH_GARBAGE_XY(nx,ny) do { \
				u8 tx_ = (nx), ty_ = (ny); \
				u8 n_ = (u8)(ty_ * AX_BOARD_W + tx_); \
				u8 gv_ = b->cells[n_]; \
				if (gv_ == AX_GHOST) AX_ClearSetXY(b, tx_, ty_); \
				else if (gv_ == AX_HARD && !AX_MaskTest(ax_work_bits, n_)) { \
					AX_MaskSet(ax_work_bits, n_); \
				} \
			} while (0)
					if (x > 0u) AX_TOUCH_GARBAGE_XY((u8)(x - 1u), y);
					if (x + 1u < AX_BOARD_W) AX_TOUCH_GARBAGE_XY((u8)(x + 1u), y);
					if (y > 0u) AX_TOUCH_GARBAGE_XY(x, (u8)(y - 1u));
					if (y + 1u < AX_BOARD_H) AX_TOUCH_GARBAGE_XY(x, (u8)(y + 1u));
#undef AX_TOUCH_GARBAGE_XY
				}
					bits >>= 1;
					x++;
				}
				rows >>= 1;
				y++;
			}
		}
		/* A hard block touched from multiple sides degrades only once.  Hard
		 * cells are distinguishable from the colored cells already present in
		 * ax_work_bits, so a compact board scan replaces the old byte queue. */
		{
			u8 hp;
			for (hp = 0u; hp < AX_CELL_COUNT; ++hp) {
				if (b->cells[hp] == AX_HARD && AX_MaskTest(ax_work_bits, hp)) {
					b->cells[hp] = AX_GHOST;
					AX_MarkRenderDirtyPosOnly(b, hp);
					board_changed = 1u;
				}
			}
		}
	}
	if (board_changed) AX_MarkBoardVisualChanged(b);
	b->clear_colored_count = colored;
	return any;
}

static u8 AX_FindClearsFull(AX_Board *b)
{
	u8 sy, sx;
	u8 any = 0u, colored = 0u;
	AX_SMALL_CLEAR(b->clear_rows, AX_BOARD_H);
	b->clear_row_bits = 0u;
	AX_SMALL_CLEAR(ax_work_bits, AX_MASK_BYTES);
	for (sy = 0u; sy < AX_BOARD_H; ++sy) {
		for (sx = 0u; sx < AX_BOARD_W; ++sx) {
			u8 start = (u8)(sy * AX_BOARD_W + sx);
			u8 color = b->cells[start];
			u8 n;
			if (color < AX_RED || color > AX_PURPLE || AX_MaskTest(ax_work_bits, start)) continue;
			n = AX_FloodColorGroup(b, sx, sy, color);
			if (n >= 4u) {
				any = 1u;
				colored = (u8)(colored + n);
				AX_MarkFloodClear(b);
			}
		}
	}
	return AX_FinalizeClears(b, any, colored);
}

/* A completed resolver never leaves a 4+ color group behind, therefore any
 * newly-created clear must contain a colored cell that moved or was just
 * locked. Keep those exact cells as six-bit row masks and flood only from them.
 * Compared with the old changed-column seed, this avoids up to 15 cell probes
 * per affected column at the end of every cascade. */
static u8 AX_FindClearsSeeded(AX_Board *b)
{
	u8 sy = 0u;
	u8 any = 0u, colored = 0u;
	u16 rows = b->resolve_row_bits;
	AX_SMALL_CLEAR(b->clear_rows, AX_BOARD_H);
	b->clear_row_bits = 0u;
	AX_SMALL_CLEAR(ax_work_bits, AX_MASK_BYTES);

	/* Resolve seeds normally occupy only one or two rows. Skip all other row
	 * entries instead of probing the full 15-row array after every landing. */
	b->resolve_row_bits = 0u;
	while (rows != 0u) {
		if (rows & 1u) {
			u8 bits = b->resolve_rows[sy];
			u8 sx = 0u;
			b->resolve_rows[sy] = 0u;
			while (bits != 0u) {
				if (bits & 1u) {
					u8 pos = (u8)(sy * AX_BOARD_W + sx);
					u8 color = b->cells[pos];
					if (color >= AX_RED && color <= AX_PURPLE && !AX_MaskTest(ax_work_bits, pos)) {
						u8 n = AX_FloodColorGroup(b, sx, sy, color);
						if (n >= 4u) {
							any = 1u;
							colored = (u8)(colored + n);
							AX_MarkFloodClear(b);
						}
					}
				}
				bits >>= 1;
				sx++;
			}
		}
		rows >>= 1;
		sy++;
	}
	return AX_FinalizeClears(b, any, colored);
}

static u8 AX_GravityStep(AX_Board *b)
{
	u8 columns = b->gravity_columns;
	u8 next_columns = 0u;
	u8 x, changed = 0u;

	/* Only columns known to contain a possible hole are considered. Within one
	 * such column, bottom-up gravity has a useful property: after the first
	 * empty cell is encountered, every non-empty cell above it moves down exactly
	 * one row. There is no need to re-test the cell immediately below each piece.
	 * `gaps` counts meaningful holes below the topmost moved piece; one gap is
	 * completely consumed by this step, while two or more mean the column must
	 * remain active for another gravity step. */
	for (x = 0u; x < AX_BOARD_W; ++x) {
		u8 bit = (u8)(1u << x);
		u8 seen_gap = 0u, gaps = 0u, pending_gaps = 0u, moved = 0u;
		s8 y;
		if (!(columns & bit)) continue;

		for (y = (s8)AX_BOARD_H - 1; y >= 0; --y) {
			u8 pos = (u8)y * AX_BOARD_W + x;
			u8 v = b->cells[pos];
			if (!seen_gap) {
				if (v == AX_EMPTY) { seen_gap = 1u; gaps = 1u; }
				continue;
			}
			if (v == AX_EMPTY) {
				pending_gaps++;
				continue;
			}

			/* An empty run matters only when a piece exists above it; empty rows
			 * above the column's top piece are intentionally ignored. */
			if (pending_gaps != 0u) {
				gaps = (u8)(gaps + pending_gaps);
				pending_gaps = 0u;
			}
			if (!changed) {
				AX_MarkClearRowsRenderDirty(b);
				AX_SMALL_CLEAR(b->clear_rows, AX_BOARD_H);
	b->clear_row_bits = 0u;
			}
			b->cells[pos + AX_BOARD_W] = v;
			b->cells[pos] = AX_EMPTY;
			AX_MarkRenderDirty(b, x, (u8)y, AX_IsColor(v));
			AX_MarkRenderDirty(b, x, (u8)(y + 1), AX_IsColor(v));
			AX_ClearSetXY(b, x, (u8)(y + 1));
			if (v >= AX_RED && v <= AX_PURPLE) {
				u8 sy = (u8)y;
				b->resolve_rows[sy] &= (u8)~bit;
				if (b->resolve_rows[sy] == 0u) b->resolve_row_bits &= (u16)~(u16)(1u << sy);
				b->resolve_rows[sy + 1u] |= bit;
				b->resolve_row_bits |= (u16)(1u << (sy + 1u));
			}
			moved = 1u;
			changed = 1u;
		}
		if (moved && gaps > 1u) next_columns |= bit;
	}
	b->gravity_columns = next_columns;
	if (changed) AX_MarkBoardVisualChanged(b);
	return changed;
}

static void AX_StartGravity(AX_Board *b, u8 garbage_wave)
{
	u8 moved;
	AX_TRACE(0x30u);
	b->gravity_landing = garbage_wave ? AX_GRAVITY_FLAG_GARBAGE : 0u;
	b->phase = AX_PHASE_GRAVITY;
	/* AX_GravityStep itself tells us whether anything moved. This replaces the
	 * old full-board AX_HasFloating() scan followed by a second full-board move
	 * scan, cutting resolver work roughly in half during cascades/garbage falls. */
	AX_TRACE(0x31u);
	moved = AX_GravityStep(b);
	AX_TRACE(0x32u);
	if (moved) {
		b->phase_timer = AX_GRAVITY_STEP_FRAMES;
	}
	else {
		/* Garbage audio belongs to the impact, not to staging at hidden row 0.
		 * A wave with no vertical travel still lands immediately here. */
		if (b->gravity_landing & AX_GRAVITY_FLAG_GARBAGE)
			b->sound_events |= AX_SOUND_GARBAGE_DROP;
		b->gravity_landing = 0u;
		AX_TRACE(0x33u);
		if (AX_FindClearsSeeded(b)) AX_StartClear(b);
		else b->phase = AX_PHASE_GARBAGE;
		AX_TRACE(0x34u);
	}
}

static u8 AX_CheckFilled(const AX_Board *b)
{
	/* Original Amoebax loses when column 3 reaches the last hidden row. */
	return b->cells[(AX_HIDDEN_ROWS - 1u) * AX_BOARD_W + 3u] != AX_EMPTY;
}

static void AX_SpawnPair(AX_Board *b, u32 seed)
{
	u8 a, s;
	AX_BoardPairColors(seed, b->pair_index, &a, &s);
	b->pair_index++;
	b->pair.x = 3;
	b->pair.y = 1;
	b->pair.main_color = a;
	b->pair.satellite_color = s;
	b->pair.rotation = 0u;
	b->pair.drop_timer = AX_NORMAL_HALFSTEP_FRAMES;
	b->pair.half_offset = 0u;
	b->pair.visual_state = AX_PAIR_VIS_NORMAL;
	b->pair.visual_timer = 0u;
	b->pair.active = 1u;
	b->pair.support_dirty = 1u;
	b->ai_action_timer = 0xffu;
	b->chain_step = 0u;
	AX_SMALL_CLEAR(b->resolve_rows, AX_BOARD_H);
	b->resolve_row_bits = 0u;
	b->gravity_columns = 0u;
	b->phase = AX_PHASE_FALLING;
	if (!AX_PairFits(b, b->pair.x, b->pair.y, b->pair.rotation)) {
		b->lost = 1u;
		b->phase = AX_PHASE_LOST;
		b->pair.active = 0u;
	}
}

static void AX_StartClear(AX_Board *b)
{
	b->phase = AX_PHASE_CLEAR;
	b->phase_timer = AX_CLEAR_FRAMES;
	b->sound_events |= AX_SOUND_CLEAR;
	b->sound_chain_depth = (u8)(b->chain_step + 1u);
}

static void AX_StagePendingGarbageWave(AX_Board *b)
{
	u8 bag[AX_BOARD_W];
	u8 changed = 0u;
	u8 count = (u8)(b->pending_garbage > AX_BOARD_W ? AX_BOARD_W : b->pending_garbage);
	u8 remain_in_bag = AX_BOARD_W;
	u8 hard_remainder = AX_Mod6_16(b->pending_garbage);
	u8 i, x;

	/* Incoming garbage is staged one shuffled row at a time in hidden row 0.
	 * The normal gravity resolver then drops it visibly into the well.  Because
	 * a wave contains at most one piece per column, checking row 0 is sufficient:
	 * a filled row 0 means that column has no remaining capacity, matching the
	 * old immediate-placement rule that discarded garbage above a full column. */
	for (x = 0u; x < AX_BOARD_W; ++x) bag[x] = x;
	AX_SMALL_CLEAR(b->clear_rows, AX_BOARD_H);
	b->clear_row_bits = 0u;
	b->gravity_columns = 0u;

	for (i = 0u; i < count; ++i) {
		u8 pick;
		u8 garbage;
		b->rng = AX_Rng16Step(b->rng);
		/* Multiply-high maps an 8-bit random sample into 0..remain-1 without
		 * AVR division/modulo. Fisher-Yates only needs ranges 1..6 here. */
		pick = (u8)(((u16)(u8)(b->rng >> 8) * remain_in_bag) >> 8);
		x = bag[pick];
		bag[pick] = bag[remain_in_bag - 1u];
		remain_in_bag--;

		/* Preserve pass-1e's hard-garbage distribution exactly: one hard cell
		 * at the start of each complete six-piece row beyond the first. */
		garbage = (b->pending_garbage > AX_BOARD_W && hard_remainder == 0u) ? AX_HARD : AX_GHOST;
		if (b->cells[x] == AX_EMPTY) {
			changed |= AX_SetCellNoRevision(b, x, 0u, garbage);
			b->gravity_columns |= (u8)(1u << x);
		}
		/* A piece that has no room is still consumed, as in the desktop behavior. */
		b->pending_garbage--;
		if (hard_remainder == 0u) hard_remainder = (u8)(AX_BOARD_W - 1u);
		else hard_remainder--;
	}

	if (changed) AX_MarkBoardVisualChanged(b);
	/* StartGravity performs the first one-row movement immediately, so the
	 * staged row enters from the hidden area without an extra dead pause. The
	 * small-stone PCM is raised only when this wave actually comes to rest. */
	AX_StartGravity(b, changed);
}

static void AX_FinishResolveOrSpawn(AX_Board *b, u32 seed)
{
	if (AX_CheckFilled(b)) {
		b->lost = 1u;
		b->phase = AX_PHASE_LOST;
		b->pair.active = 0u;
		return;
	}
	if (b->pending_garbage != 0u) {
		AX_StagePendingGarbageWave(b);
		return;
	}
	AX_SpawnPair(b, seed);
}

static void AX_LockPair(AX_Board *b)
{
	s8 sx, sy;
	AX_TRACE(0x20u);
	u8 py;
	u8 changed = 0u;
	/* A newly placed controllable pair always begins a fresh chain. Cascades
	 * caused by this lock increment chain_step from zero; separate moves can
	 * never inherit the previous move's score pitch. */
	b->chain_step = 0u;
	b->sound_chain_depth = 0u;
	AX_SatelliteXY(&b->pair, &sx, &sy);
	/* A controllable pair must fit before it can reach LAND. Guard this boundary
	 * anyway so neither the cell writes nor the resolve-row bit shifts can ever
	 * use a wrapped signed coordinate if a future AI/input change violates that
	 * invariant. */
	if (b->pair.x < 0 || b->pair.x >= (s8)AX_BOARD_W ||
	    b->pair.y < 0 || b->pair.y >= (s8)AX_BOARD_H ||
	    sx < 0 || sx >= (s8)AX_BOARD_W || sy < 0 || sy >= (s8)AX_BOARD_H) {
		b->lost = 1u;
		b->phase = AX_PHASE_LOST;
		b->pair.active = 0u;
		return;
	}
	py = (u8)b->pair.y;
	AX_TRACE(0x21u);
	changed |= AX_SetCellNoRevision(b, (u8)b->pair.x, py, b->pair.main_color);
	changed |= AX_SetCellNoRevision(b, (u8)sx, (u8)sy, b->pair.satellite_color);
	if (changed) AX_MarkBoardVisualChanged(b);
	AX_TRACE(0x22u);
	b->resolve_rows[py] |= (u8)(1u << (u8)b->pair.x);
	b->resolve_rows[(u8)sy] |= (u8)(1u << (u8)sx);
	b->resolve_row_bits |= (u16)((1u << py) | (1u << (u8)sy));
	b->gravity_columns = (u8)((1u << (u8)b->pair.x) | (1u << (u8)sx));
	AX_TRACE(0x23u);
	b->pair.active = 0u;
	b->pair.visual_state = AX_PAIR_VIS_NORMAL;
	b->pair.visual_timer = 0u;
	/* The falling pair has finished its landing/crunch animation and now becomes
	 * settled board cells. This is the exact visual transition to connected
	 * amoeba tiles, so the stick PCM belongs here rather than at first impact. */
	b->sound_events |= AX_SOUND_STICK;
	AX_TRACE(0x24u);
	AX_StartGravity(b, 0u);
	AX_TRACE(0x25u);
}

static void AX_ApplyClear(AX_Board *b)
{
	u8 fx_route;
	u32 step_score;
	u16 attack_units, attack;
	u16 pending_before;
	{
		u8 changed = 0u;
		u8 y = 0u;
		u16 rows = b->clear_row_bits;
		b->gravity_columns = 0u;
		/* clear_rows is already a six-bit mask per board row, and clear_row_bits
		 * skips all rows that contain no clear/garbage cells. */
		while (rows != 0u) {
			if (rows & 1u) {
				u8 bits = b->clear_rows[y];
				u8 x = 0u;
				u8 rowpos = (u8)(y * AX_BOARD_W);
				while (bits != 0u) {
					if (bits & 1u) {
						u8 pos = (u8)(rowpos + x);
						u8 old = b->cells[pos];
						if (old != AX_EMPTY) {
							b->cells[pos] = AX_EMPTY;
							AX_MarkRenderDirty(b, x, y, AX_IsColor(old));
							b->gravity_columns |= (u8)(1u << x);
							changed = 1u;
						}
					}
					bits >>= 1;
					x++;
				}
			}
			rows >>= 1;
			y++;
		}
		if (changed) AX_MarkBoardVisualChanged(b);
	}

	/* score = (2*n-4)*10*2^chain and garbage = ceil(score/70).
	 * Cancel the common factor of ten before dividing: the largest numerator is
	 * only 22,528, so this replaces a 32-bit divide-by-70 with a 16-bit /7. */
	attack_units = (u16)(2u * b->clear_colored_count - 4u);
	attack_units <<= (b->chain_step < 8u) ? b->chain_step : 7u;
	step_score = (u32)attack_units * 10u;
	b->score += step_score;
	attack = AX_Div7Attack((u16)(attack_units + 6u));
	pending_before = b->pending_garbage;

	/* Record the visual route and the sound event before mutating counters. */
	if (pending_before == 0u) fx_route = AX_ATTACK_FX_DIRECT;
	else if (attack <= pending_before) fx_route = AX_ATTACK_FX_COUNTER;
	else fx_route = AX_ATTACK_FX_COUNTER_SEND;
	b->attack_fx_event = (u8)(((b->attack_fx_event + 4u) & 0xfcu) | fx_route);
	if (fx_route == AX_ATTACK_FX_DIRECT) b->sound_events |= AX_SOUND_SEND;
	else if (fx_route == AX_ATTACK_FX_COUNTER) b->sound_events |= AX_SOUND_COUNTER;
	else b->sound_events |= (u8)(AX_SOUND_COUNTER | AX_SOUND_SEND);

	if (attack > pending_before) {
		u16 outgoing = (u16)(attack - pending_before);
		b->pending_garbage = 0u;
		b->outgoing_garbage = (u8)(outgoing > 255u ? 255u : outgoing);
	}
	else {
		b->pending_garbage = (u16)(pending_before - attack);
		b->outgoing_garbage = 0u;
	}
	b->chain_step++;
	/* Applying a clear already touches the marked cells, score/attack state and
	 * renderer dirty masks. Do not also run the first full gravity pass in that
	 * same 60 Hz frame. A dedicated phase calls AX_StartGravity() on the next
	 * resolver tick, preserving exact gravity behavior while lowering the
	 * player-side scoring-frame peak. */
	b->phase = AX_PHASE_GRAVITY_START;
}

static void AX_ResolveStep(AX_Board *b, u32 seed)
{
	if (b->phase == AX_PHASE_CLEAR) {
		if (b->phase_timer != 0u) b->phase_timer--;
		if (b->phase_timer == 0u) AX_ApplyClear(b);
	}
	else if (b->phase == AX_PHASE_GRAVITY_START) {
		AX_StartGravity(b, 0u);
	}
	else if (b->phase == AX_PHASE_GRAVITY) {
		if (b->phase_timer != 0u) b->phase_timer--;
		if (b->phase_timer == 0u) {
			if (b->gravity_landing & AX_GRAVITY_FLAG_LANDING) {
				/* The last moved cells are currently drawn squished. Mark just that
				 * footprint (and color neighbours) dirty before discarding the movement
				 * mask, so the renderer need not full-scan the well on phase exit. */
				AX_MarkClearRowsRenderDirty(b);
				AX_MarkBoardVisualChanged(b);
				b->gravity_landing = 0u;
				if (AX_FindClearsSeeded(b)) AX_StartClear(b);
				else b->phase = AX_PHASE_GARBAGE;
			}
			else if (AX_GravityStep(b)) {
				b->phase_timer = AX_GRAVITY_STEP_FRAMES;
			}
			else {
				/* No movement: AX_GravityStep deliberately retained the last
				 * movement mask for the short squish/landing frame. Garbage gets
				 * its PCM impact exactly at this transition. */
				if (b->gravity_landing & AX_GRAVITY_FLAG_GARBAGE)
					b->sound_events |= AX_SOUND_GARBAGE_DROP;
				b->gravity_landing = AX_GRAVITY_FLAG_LANDING;
				b->phase_timer = AX_GRAVITY_LAND_FRAMES;
			}
		}
	}
	else if (b->phase == AX_PHASE_GARBAGE) {
		AX_FinishResolveOrSpawn(b, seed);
	}
}

void AX_BoardResolveNow(AX_Board *b)
{
	u8 guard = 0u;
	AX_CompressColumns(b);
	b->chain_step = 0u;
	while (guard++ < 16u && AX_FindClearsFull(b)) {
		b->phase_timer = 0u;
		AX_ApplyClear(b);
		/* Test/helper path resolves the animation phases immediately. */
		AX_CompressColumns(b);
	}
	b->phase = AX_PHASE_GARBAGE;
}

static void AX_BoardInit(AX_Board *b, u32 seed, u8 player)
{
	memset(b, 0, sizeof(*b));
	b->rng = (u16)AX_Mix32(seed ^ (0x13579bdfUL + (u32)player * 0x2468ace1UL));
	if (b->rng == 0u) b->rng = (u16)(0xace1u ^ player);
	AX_SpawnPair(b, seed);
}

void AX_MatchInit(AX_Match *m, u32 seed, u8 mode, u8 ai_level)
{
	memset(m, 0, sizeof(*m));
	m->seed = seed ? seed : 1u;
	m->mode = mode;
	m->ai_level = (ai_level < 1u) ? 1u : (ai_level > 9u ? 9u : ai_level);
	m->winner = AX_WINNER_NONE;
	AX_BoardInit(&m->board[0], m->seed, 0u);
	AX_BoardInit(&m->board[1], m->seed, 1u);
	/* CPU planning is incremental during the first falling pair too.  The pair
	 * has 30 frames before its first natural half-step, so there is no reason to
	 * spend a large synchronous planning burst on the match-start frame. */
}

static void AX_TransferAttacks(AX_Match *m)
{
	u8 a0 = m->board[0].outgoing_garbage;
	u8 a1 = m->board[1].outgoing_garbage;
	if ((a0 | a1) == 0u) return;
	m->board[0].outgoing_garbage = 0u;
	m->board[1].outgoing_garbage = 0u;
	m->board[0].pending_garbage = (u16)(m->board[0].pending_garbage + a1);
	m->board[1].pending_garbage = (u16)(m->board[1].pending_garbage + a0);
}

static void AX_StepHumanFalling(AX_Board *b, u16 joy, u16 pressed, u8 *left_hold, u8 *right_hold)
{
	u8 move_left = 0u, move_right = 0u;
	if (pressed & BTN_A) AX_BoardRotateCCW(b);
	if (pressed & BTN_B) AX_BoardRotateCW(b);

	if (joy & BTN_LEFT) {
		if (*left_hold == 0u || (*left_hold >= AX_INPUT_REPEAT_DELAY && ((*left_hold - AX_INPUT_REPEAT_DELAY) & (AX_INPUT_REPEAT_RATE - 1u)) == 0u)) move_left = 1u;
		if (*left_hold < 255u) (*left_hold)++;
	} else *left_hold = 0u;
	if (joy & BTN_RIGHT) {
		if (*right_hold == 0u || (*right_hold >= AX_INPUT_REPEAT_DELAY && ((*right_hold - AX_INPUT_REPEAT_DELAY) & (AX_INPUT_REPEAT_RATE - 1u)) == 0u)) move_right = 1u;
		if (*right_hold < 255u) (*right_hold)++;
	} else *right_hold = 0u;
	if (move_left) AX_BoardMoveLeft(b);
	if (move_right) AX_BoardMoveRight(b);

	AX_BoardDropTick(b, (joy & BTN_DOWN) != 0u);
}

void AX_BoardDropTick(AX_Board *b, u8 fast)
{
	u8 interval;
	if (b->phase != AX_PHASE_FALLING || !b->pair.active) return;

	if (b->pair.visual_state == AX_PAIR_VIS_LAND) {
		AX_TRACE(0x10u);
		if (b->pair.visual_timer != 0u) b->pair.visual_timer--;
		if (b->pair.visual_timer == 0u) { AX_TRACE(0x11u); AX_LockPair(b); }
		return;
	}

	/* The board is static while a pair is falling. At an aligned position the
	 * support result therefore remains valid until the pair moves sideways or
	 * rotates. Avoid repeating the same two-cell collision test every frame. */
	if (b->pair.half_offset == 0u && b->pair.support_dirty) {
		b->pair.support_dirty = 0u;
		if (!AX_PairCanDrop(b)) {
			b->pair.visual_state = AX_PAIR_VIS_LAND;
			b->pair.visual_timer = AX_LAND_FRAMES;
			b->sound_events |= AX_SOUND_LAND;
			return;
		}
	}

	interval = fast ? AX_FAST_HALFSTEP_FRAMES : AX_NORMAL_HALFSTEP_FRAMES;
	if (fast && b->pair.drop_timer > interval) b->pair.drop_timer = interval;
	if (b->pair.drop_timer != 0u) b->pair.drop_timer--;
	if (b->pair.drop_timer != 0u) return;
	b->pair.drop_timer = interval;

	if (b->pair.half_offset == 0u) {
		/* support_dirty was resolved above, so the cached result is still free. */
		b->pair.half_offset = 1u;
		b->pair.visual_state = AX_PAIR_VIS_STRETCH;
	}
	else {
		/* Complete the second half of the 16-pixel cell. */
		b->pair.half_offset = 0u;
		b->pair.y++;
		b->pair.visual_state = AX_PAIR_VIS_NORMAL;
		b->pair.support_dirty = 0u;
		if (fast) b->score++;
		if (!AX_PairCanDrop(b)) {
			b->pair.visual_state = AX_PAIR_VIS_LAND;
			b->pair.visual_timer = AX_LAND_FRAMES;
			b->sound_events |= AX_SOUND_LAND;
		}
	}
}




u8 AX_MatchStepWell(AX_Match *m, u8 player, u16 joy)
{
	AX_Board *b=&m->board[player];
	u8 attack;
	if ((joy&(BTN_A|BTN_B))==(BTN_A|BTN_B)) joy=(u16)((joy&~(BTN_A|BTN_B))|BTN_DOWN);
	u16 pressed=(u16)(joy & (u16)~m->prev_joy[player]);
	m->prev_joy[player]=joy;
	if (b->phase==AX_PHASE_FALLING)
		AX_StepHumanFalling(b,joy,pressed,&m->left_hold[player],&m->right_hold[player]);
	else AX_ResolveStep(b,m->seed);
	attack=b->outgoing_garbage; b->outgoing_garbage=0u;
	return attack;
}

void AX_MatchStep(AX_Match *m, u16 joy1, u16 joy2)
{
	AX_TRACE_RESET();
	/* Mouse LMB/RMB are translated to BTN_A/BTN_B. Treat holding both rotation
	 * buttons as DOWN during gameplay, so the same convenient soft-drop shortcut
	 * works on mouse and joypad without changing title/menu button semantics. */
	if ((joy1 & (BTN_A | BTN_B)) == (BTN_A | BTN_B))
		joy1 = (u16)((joy1 & (u16)~(BTN_A | BTN_B)) | BTN_DOWN);
	if ((joy2 & (BTN_A | BTN_B)) == (BTN_A | BTN_B))
		joy2 = (u16)((joy2 & (u16)~(BTN_A | BTN_B)) | BTN_DOWN);
	u16 pressed1 = (u16)(joy1 & (u16)~m->prev_joy[0]);
	u16 pressed2 = (u16)(joy2 & (u16)~m->prev_joy[1]);
	m->prev_joy[0] = joy1;
	m->prev_joy[1] = joy2;
	if (m->finished) return;

	/* P1 gets priority only on the known expensive resolver ticks. Pausing AI
	 * search on every visible P1 movement slowed the opponent's planning cadence
	 * too much; these few phase transitions are the frames that actually run a
	 * clear, full gravity step, or seeded clear search. */
	u8 p1_phase_before = m->board[0].phase;
	u8 p1_timer_before = m->board[0].phase_timer;
	u8 ai_plan_budget = AX_AI_PLAN_PER_FRAME;
	if (p1_phase_before == AX_PHASE_GRAVITY_START ||
	    (p1_phase_before == AX_PHASE_CLEAR && p1_timer_before <= 1u) ||
	    (p1_phase_before == AX_PHASE_GRAVITY && p1_timer_before <= 1u))
		ai_plan_budget = 0u;
	else if (p1_phase_before == AX_PHASE_GARBAGE && ai_plan_budget > 1u)
		ai_plan_budget = 1u;
	if (m->board[0].phase == AX_PHASE_FALLING)
		AX_StepHumanFalling(&m->board[0], joy1, pressed1, &m->left_hold[0], &m->right_hold[0]);
	else AX_ResolveStep(&m->board[0], m->seed);
	AX_DIAG_GAME_CHECK(AX_DIAG_GAME_P1);
	AX_TimingCheckpoint(AX_TIMING_PHASE_P1, 0u, m->board[0].phase);

	AX_TRACE_PLAYER2();
	if (m->mode == AX_MODE_SINGLE) {
#if AX_DIAG_CPU_ENABLE
		if (m->board[1].phase == AX_PHASE_FALLING) {
			AX_AIStep(&m->board[1], m->ai_level, ai_plan_budget);
		}
		else AX_ResolveStep(&m->board[1], m->seed);
#else
		/* Diagnostic only: freeze P2 completely. This gives a clean A/B for a
		 * P1 landing with no AI planner/steering/drop execution at all. */
		(void)m;
#endif
	}
	else {
		if (m->board[1].phase == AX_PHASE_FALLING)
			AX_StepHumanFalling(&m->board[1], joy2, pressed2, &m->left_hold[1], &m->right_hold[1]);
		else AX_ResolveStep(&m->board[1], m->seed);
	}
	AX_DIAG_GAME_CHECK(AX_DIAG_GAME_P2);
	AX_TimingCheckpoint(AX_TIMING_PHASE_P2, 0u, m->board[1].phase);

	AX_TransferAttacks(m);
	AX_DIAG_GAME_CHECK(AX_DIAG_GAME_XFER);
	AX_TimingCheckpoint(AX_TIMING_PHASE_TRANSFER, 0u, 0u);

	if (m->board[0].lost || m->board[1].lost) {
		m->finished = 1u;
		if (m->board[0].lost && m->board[1].lost) m->winner = AX_WINNER_DRAW;
		else m->winner = m->board[0].lost ? 1u : 0u;
		m->sound_result = (u8)((m->mode == AX_MODE_SINGLE && m->winner == 1u) ?
		                            AX_SOUND_RESULT_LOSE : AX_SOUND_RESULT_WIN);
	}
	m->frame++;
}
