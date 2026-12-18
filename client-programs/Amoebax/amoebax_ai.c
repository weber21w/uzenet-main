#include "amoebax_ai.h"
#include "amoebax_timing.h"

/* CPU goals for the AVR port:
 *  - never spend a whole video frame searching all 24 placements;
 *  - build useful groups instead of firing every nuisance clear;
 *  - release a modest chain before the well becomes dangerous.
 *
 * Up to two cheap candidates are considered per 60 Hz frame. A fresh pair takes
 * 30 frames to make its first natural half-step, so all 24 candidates are
 * normally scored before the piece has moved down a full cell. Only candidates
 * that really trigger a clear pay for full cascade simulation; setup moves use
 * a bounded two-cell overlay flood whose tiny components are each visited once. */

#define AX_AI_PLAN_CANDIDATES 24u
#define AX_AI_CLEAR_MARK 0x80u
#define AX_AI_HARD_MARK  0x40u
#define AX_AI_VALUE_MASK 0x0fu

#ifdef __AVR__
/* Mode 3 already reserves RAM tiles AX_USER_RAM_TILES..RAM_TILES_COUNT-1 as
 * transient compositor storage. main.c restores any previous orb blit before
 * AX_MatchStep(), so the CPU's exact 90-cell simulation reuses the first 90
 * bytes of that otherwise-idle 576-byte region. amoebax_game.h places the
 * shared 39-byte gameplay flood workspace immediately after it. Pass 2ba also
 * borrows another 90 bytes for the exact-AI component queue. This is still
 * transient Mode 3 RAM, not persistent .bss, and is discarded before render. */
extern u8 ram_tiles[];
#ifndef AX_USER_RAM_TILES
#define AX_USER_RAM_TILES 15u
#endif
#define ax_ai_sim (&ram_tiles[(u16)AX_USER_RAM_TILES * 64u])
#define AX_AI_QUEUE_OFFSET (AX_CELL_COUNT + AX_MASK_BYTES + AX_MASK_BYTES + AX_BOARD_H)
#define ax_ai_queue (&ram_tiles[(u16)AX_USER_RAM_TILES * 64u + AX_AI_QUEUE_OFFSET])
#else
static u8 ax_ai_sim[AX_CELL_COUNT];
static u8 ax_ai_queue[AX_CELL_COUNT];
#endif
static s16 ax_ai_plan_best;
static u8 ax_ai_plan_candidate;
static u8 ax_ai_plan_best_x;
static u8 ax_ai_plan_best_rot;
static u8 ax_ai_plan_active;
static u8 ax_ai_plan_top[AX_BOARD_W];
static u8 ax_ai_plan_base_max;
static u8 ax_ai_plan_base_middle;
static u8 ax_ai_plan_heavy_pending;
static u8 ax_ai_plan_heavy_candidate;

/* Pass 2az: an exact cascade may contain several full-board resolve passes.
 * Keep only a nibble-packed settled simulation between video frames; the hot
 * 90-byte board is still unpacked into Mode 3 compositor scratch while the AI
 * is running. 90 cells * 4 bits = 45 persistent bytes instead of permanently
 * consuming another 90 bytes of scarce AVR SRAM. */
#define AX_AI_PACKED_CELLS (AX_CELL_COUNT / 2u)
static u8 ax_ai_heavy_sim[AX_AI_PACKED_CELLS];
static u8 ax_ai_heavy_h[AX_BOARD_W];
static u8 ax_ai_heavy_attack;
static u8 ax_ai_heavy_chain;
static u16 ax_ai_heavy_pending_garbage;

static __attribute__((noinline)) void AX_AI_ZeroBytes(volatile u8 *dst, u8 count)
{
	while (count != 0u) { *dst++ = 0u; count--; }
}

static u8 AX_AI_CellOverlay(const AX_Board *b, u8 pos,
                            u8 p0, u8 c0, u8 p1, u8 c1)
{
	if (pos == p0) return c0;
	if (pos == p1) return c1;
	return b->cells[pos];
}

/* Flood only the connected group touched by a proposed new cell. The settled
 * board is stable between pairs, so any new clear must include p0 or p1. */
/* Cheap overlay flood.  The evaluator only needs exact sizes 1..3 and the
 * distinction "4 or more", so stop as soon as a clear is proven.  Unlike the
 * old implementation this never rescans all 90 cells on every expansion. */
static u8 AX_AI_OverlayFlood(const AX_Board *b, u8 start_x, u8 start_y, u8 color,
                            u8 p0, u8 c0, u8 p1, u8 c1)
{
	/* Setup scoring only needs group sizes 1,2,3 or "4+".  Queue entries pack
	 * y in bits 7..3 and x in bits 2..0, so the AVR never divides a cell index
	 * by six in this hot path. */
	u8 queue[4];
	u8 head = 0u;
	u8 tail = 1u;
	u8 start = (u8)(start_y * AX_BOARD_W + start_x);
	AX_AI_ZeroBytes(ax_work_bits, AX_MASK_BYTES);
	queue[0] = (u8)((start_y << 3u) | start_x);
	AX_MaskSet(ax_work_bits, start);
	while (head < tail) {
		u8 packed = queue[head++];
		u8 x = (u8)(packed & 7u);
		u8 y = (u8)(packed >> 3u);
		u8 pos = (u8)(y * AX_BOARD_W + x);
#define AX_AI_OVERLAY_ADD(nx,ny,npos) do { \
	u8 n_ = (npos); \
	if (!AX_MaskTest(ax_work_bits, n_) && AX_AI_CellOverlay(b,n_,p0,c0,p1,c1) == color) { \
		AX_MaskSet(ax_work_bits,n_); \
		if (tail >= 3u) return 4u; \
		queue[tail++] = (u8)(((ny) << 3u) | (nx)); \
	} \
} while (0)
		if (x > 0u) AX_AI_OVERLAY_ADD((u8)(x-1u), y, (u8)(pos-1u));
		if (x + 1u < AX_BOARD_W) AX_AI_OVERLAY_ADD((u8)(x+1u), y, (u8)(pos+1u));
		if (y > 0u) AX_AI_OVERLAY_ADD(x, (u8)(y-1u), (u8)(pos-AX_BOARD_W));
		if (y + 1u < AX_BOARD_H) AX_AI_OVERLAY_ADD(x, (u8)(y+1u), (u8)(pos+AX_BOARD_W));
#undef AX_AI_OVERLAY_ADD
	}
	return tail;
}

static void AX_AI_CopyBoard(const AX_Board *b)
{
	u8 i;
	for (i = 0u; i < AX_CELL_COUNT; ++i) ax_ai_sim[i] = b->cells[i];
}

static void AX_AI_SaveHeavySim(void)
{
	u8 i;
	for (i = 0u; i < AX_AI_PACKED_CELLS; ++i) {
		u8 p = (u8)(i << 1u);
		ax_ai_heavy_sim[i] = (u8)((ax_ai_sim[p] & AX_AI_VALUE_MASK) |
		                              ((ax_ai_sim[(u8)(p + 1u)] & AX_AI_VALUE_MASK) << 4u));
	}
}

static void AX_AI_LoadHeavySim(void)
{
	u8 i;
	for (i = 0u; i < AX_AI_PACKED_CELLS; ++i) {
		u8 p = (u8)(i << 1u);
		u8 v = ax_ai_heavy_sim[i];
		ax_ai_sim[p] = (u8)(v & AX_AI_VALUE_MASK);
		ax_ai_sim[(u8)(p + 1u)] = (u8)(v >> 4u);
	}
}

static u8 AX_AI_FloodSim(u8 sx, u8 sy, u8 color)
{
	u8 count = 0u;
	u8 head = 0u;
	u8 tail = 1u;
	u8 first0 = 0u, first1 = 0u, first2 = 0u;
	/* Pass 2ba: use the otherwise-idle Mode 3 compositor workspace as a true
	 * packed-x/y FIFO. The previous row-bit queue had to clear 15 bytes for
	 * every component and then repeatedly search up to 15 rows for the next
	 * pending bit. A no-clear exact generation visits every component on the
	 * board, so that bookkeeping became the remaining hardware peak.
	 *
	 * Queue entries pack y in bits 7..3 and x in bits 2..0. ax_work_bits remains
	 * the generation-wide visited set, preserving row-major component discovery
	 * while the order inside one connected component is irrelevant to the exact
	 * clear/garbage result. No queue clear is needed: head/tail delimit live data. */
	ax_ai_queue[0] = (u8)((sy << 3u) | sx);
	AX_MaskSet(ax_work_bits, (u8)(sy * AX_BOARD_W + sx));
	while (head < tail) {
		u8 packed = ax_ai_queue[head++];
		u8 x = (u8)(packed & 7u);
		u8 y = (u8)(packed >> 3u);
		u8 pos = (u8)(y * AX_BOARD_W + x);
		count++;
		if (count == 1u) first0 = pos;
		else if (count == 2u) first1 = pos;
		else if (count == 3u) first2 = pos;
		else {
			if (count == 4u) {
				ax_ai_sim[first0] |= AX_AI_CLEAR_MARK;
				ax_ai_sim[first1] |= AX_AI_CLEAR_MARK;
				ax_ai_sim[first2] |= AX_AI_CLEAR_MARK;
			}
			ax_ai_sim[pos] |= AX_AI_CLEAR_MARK;
		}
#define AX_AI_SIM_QUEUE(nx,ny,np) do { \
	u8 n_=(np); \
	u8 v_=(u8)(ax_ai_sim[n_] & AX_AI_VALUE_MASK); \
	if (!AX_MaskTest(ax_work_bits,n_) && v_ == color) { \
		AX_MaskSet(ax_work_bits,n_); \
		ax_ai_queue[tail++] = (u8)(((ny) << 3u) | (nx)); \
	} \
} while (0)
		if (x > 0u) AX_AI_SIM_QUEUE((u8)(x-1u), y, (u8)(pos-1u));
		if (x + 1u < AX_BOARD_W) AX_AI_SIM_QUEUE((u8)(x+1u), y, (u8)(pos+1u));
		if (y > 0u) AX_AI_SIM_QUEUE(x, (u8)(y-1u), (u8)(pos-AX_BOARD_W));
		if (y + 1u < AX_BOARD_H) AX_AI_SIM_QUEUE(x, (u8)(y+1u), (u8)(pos+AX_BOARD_W));
#undef AX_AI_SIM_QUEUE
	}
	return count;
}

static void AX_AI_Compress(u8 h[AX_BOARD_W])
{
	u8 x;
	for (x = 0u; x < AX_BOARD_W; ++x) {
		s8 y;
		s8 dst = (s8)AX_BOARD_H - 1;
		s8 top = (s8)(AX_BOARD_H - h[x]);
		u8 height = 0u;
		/* Fold clear removal and hard-garbage normalization into gravity.  The
		 * previous implementation walked the occupied rows once to erase markers
		 * and then immediately walked every column again to compact them. */
		for (y = (s8)AX_BOARD_H - 1; y >= top; --y) {
			u8 src = (u8)y * AX_BOARD_W + x;
			u8 v = ax_ai_sim[src];
			if (v & AX_AI_CLEAR_MARK) {
				ax_ai_sim[src] = AX_EMPTY;
				continue;
			}
			if (v & AX_AI_HARD_MARK) v = AX_GHOST;
			if (v != AX_EMPTY) {
				u8 out = (u8)dst * AX_BOARD_W + x;
				ax_ai_sim[out] = v;
				if (dst != y) ax_ai_sim[src] = AX_EMPTY;
				else ax_ai_sim[src] = v;
				dst--;
				height++;
			}
		}
		while (dst >= top) {
			ax_ai_sim[(u8)dst * AX_BOARD_W + x] = AX_EMPTY;
			dst--;
		}
		h[x] = height;
	}
}

typedef struct {
	u8 attack;
	u8 chain_depth;
	u8 max_height;
	u8 middle_height;
	u8 total_height;
	u8 roughness;
} AX_AISimResult;

static void AX_AI_MarkAdjacentGarbage(u8 top_y)
{
	u8 y;
	for (y = top_y; y < AX_BOARD_H; ++y) {
		u8 x;
		u8 pos = (u8)(y * AX_BOARD_W);
		for (x = 0u; x < AX_BOARD_W; ++x, ++pos) {
			u8 v = ax_ai_sim[pos];
			u8 base = (u8)(v & AX_AI_VALUE_MASK);
			if (!(v & AX_AI_CLEAR_MARK) || base < AX_RED || base > AX_PURPLE) continue;
#define AX_AI_TOUCH(np) do { \
	u8 p_=(np); u8 raw_=ax_ai_sim[p_]; u8 g_=(u8)(raw_ & AX_AI_VALUE_MASK); \
	if (g_ == AX_GHOST && !(raw_ & AX_AI_HARD_MARK)) ax_ai_sim[p_]=(u8)(raw_ | AX_AI_CLEAR_MARK); \
	else if (g_ == AX_HARD) ax_ai_sim[p_]=(u8)(AX_GHOST | AX_AI_HARD_MARK); \
} while (0)
			if (x > 0u) AX_AI_TOUCH((u8)(pos - 1u));
			if (x + 1u < AX_BOARD_W) AX_AI_TOUCH((u8)(pos + 1u));
			if (y > 0u) AX_AI_TOUCH((u8)(pos - AX_BOARD_W));
			if (y + 1u < AX_BOARD_H) AX_AI_TOUCH((u8)(pos + AX_BOARD_W));
#undef AX_AI_TOUCH
		}
	}
}

static u8 AX_AI_ResolveStep(AX_AISimResult *r, u8 final_h[AX_BOARD_W],
                            u8 seeded,
                            u8 seed_x0, u8 seed_y0, u8 seed_x1, u8 seed_y1)
{
	u8 sy, sx;
	u8 top_y = AX_BOARD_H;
	u8 any = 0u;
	u8 colored = 0u;
	u8 chain = r->chain_depth;
	/* One call performs at most one match/garbage/compress generation. The old
	 * exact evaluator looped through every generation in one 60 Hz interval;
	 * a real two-chain is enough to exceed the hardware deadline even after the
	 * hot-path pruning in 2ay. Slicing at the settled-board boundary keeps the
	 * exact result and makes peak CPU time independent of total chain depth. */
	for (sx = 0u; sx < AX_BOARD_W; ++sx) {
		u8 y = (u8)(AX_BOARD_H - final_h[sx]);
		if (y < top_y) top_y = y;
	}
	AX_AI_ZeroBytes(ax_work_bits, AX_MASK_BYTES);
	if (seeded) {
		/* A falling board is already resolved. Before the first cascade step,
		 * the only components that can newly reach four are the two components
		 * touched by the proposed pair. */
		u8 pos = (u8)(seed_y0 * AX_BOARD_W + seed_x0);
		u8 color = (u8)(ax_ai_sim[pos] & AX_AI_VALUE_MASK);
		u8 n = 0u;
		if (color >= AX_RED && color <= AX_PURPLE)
			n = AX_AI_FloodSim(seed_x0, seed_y0, color);
		if (n >= 4u) { any = 1u; colored = (u8)(colored + n); }
		pos = (u8)(seed_y1 * AX_BOARD_W + seed_x1);
		if (!AX_MaskTest(ax_work_bits,pos)) {
			color = (u8)(ax_ai_sim[pos] & AX_AI_VALUE_MASK);
			if (color >= AX_RED && color <= AX_PURPLE) {
				n = AX_AI_FloodSim(seed_x1, seed_y1, color);
				if (n >= 4u) { any = 1u; colored = (u8)(colored + n); }
			}
		}
	}
	else {
		for (sy = top_y; sy < AX_BOARD_H; ++sy) {
			for (sx = 0u; sx < AX_BOARD_W; ++sx) {
				u8 pos = (u8)(sy * AX_BOARD_W + sx);
				u8 color = (u8)(ax_ai_sim[pos] & AX_AI_VALUE_MASK);
				u8 n;
				if (color < AX_RED || color > AX_PURPLE || AX_MaskTest(ax_work_bits,pos)) continue;
				n = AX_AI_FloodSim(sx,sy,color);
				if (n < 4u) continue;
				any = 1u;
				colored = (u8)(colored + n);
			}
		}
	}
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_RESOLVE_SCAN, (u8)(ax_ai_plan_candidate - 1u), chain);
	if (!any) return 0u;
	AX_AI_MarkAdjacentGarbage(top_y);
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_RESOLVE_MARK, (u8)(ax_ai_plan_candidate - 1u), chain);
	/* Clear-mark removal and hard-garbage normalization are fused into
	 * AX_AI_Compress(); retain the marker so timing diagnostics stay readable. */
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_RESOLVE_CLEAR, (u8)(ax_ai_plan_candidate - 1u), chain);
	{
		u16 units = (u16)(2u * colored - 4u);
		u16 a;
		units <<= (chain < 8u) ? chain : 7u;
		a = (u16)(((u32)(units + 6u) * 18725UL) >> 17);
		if ((u16)r->attack + a > 255u) r->attack = 255u;
		else r->attack = (u8)(r->attack + a);
	}
	chain++;
	r->chain_depth = chain;
	AX_AI_Compress(final_h);
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_RESOLVE_COMP, (u8)(ax_ai_plan_candidate - 1u), chain);
	return 1u;
}

static void AX_AI_BoardShapeFromHeights(const u8 h[AX_BOARD_W], AX_AISimResult *r)
{
	u8 x;
	u8 rough = 0u;
	r->max_height = 0u;
	r->middle_height = h[3];
	r->total_height = 0u;
	for (x = 0u; x < AX_BOARD_W; ++x) {
		r->total_height = (u8)(r->total_height + h[x]);
		if (h[x] > r->max_height) r->max_height = h[x];
		if (x != 0u) rough = (u8)(rough + (h[x] > h[x-1u] ? h[x]-h[x-1u] : h[x-1u]-h[x]));
	}
	r->roughness = rough;
}

static s16 AX_AI_ShapeScore(const AX_AISimResult *r)
{
	s16 score = 0;
	/* Survival comes first. Column 3 is the spawn/death column. Begin taking the
	 * warning seriously well before it reaches the hidden rows; a human player
	 * normally cashes a modest chain here rather than greedily filling the well. */
	score -= (s16)r->total_height * 3;
	score -= (s16)r->roughness * 9;
	score -= (s16)r->max_height * 18;
	score -= (s16)r->middle_height * 42;
	if (r->max_height >= 12u) score -= 5000;
	else if (r->max_height == 11u) score -= 2200;
	else if (r->max_height == 10u) score -= 900;
	else if (r->max_height == 9u) score -= 300;
	if (r->middle_height >= 12u) score -= 12000;
	else if (r->middle_height == 11u) score -= 6000;
	else if (r->middle_height == 10u) score -= 2600;
	else if (r->middle_height == 9u) score -= 1000;
	else if (r->middle_height == 8u) score -= 350;
	else if (r->middle_height == 7u) score -= 100;
	return score;
}

static s16 AX_AI_SetupReward(u8 n0, u8 n1, u8 same_group, u8 level)
{
	s16 s = 0;
	/* Three-connected groups are useful trigger material, but not valuable enough
	 * to justify a dangerous tower. Avoid double-counting both halves when they
	 * belong to the same component. */
#define AX_AI_GROUP_REWARD(n) ((n)==3u ? (s16)(58 + level*4u) : ((n)==2u ? 20 : 0))
	s += AX_AI_GROUP_REWARD(n0);
	if (!same_group) s += AX_AI_GROUP_REWARD(n1);
#undef AX_AI_GROUP_REWARD
	return s;
}

static s16 AX_AI_ClearReward(u16 pending_garbage, const AX_AISimResult *r, u8 level)
{
	s16 s = 0;
	u8 danger = (u8)(ax_ai_plan_base_middle >= 7u || ax_ai_plan_base_max >= 9u || pending_garbage != 0u);
	if (r->chain_depth >= 2u) {
		/* Two- and three-chains are the normal payoff. Above that, attack already
		 * grows rapidly, so keep the extra depth term bounded. */
		s += (s16)r->attack * (s16)(38 + level * 3u);
		s += (s16)(r->chain_depth > 4u ? 4u : r->chain_depth) * (s16)(120 + level * 8u);
	}
	else if (r->chain_depth == 1u) {
		if (!danger && r->max_height <= 7u && r->middle_height <= 6u) {
			/* Do not pester the human with endless one-garbage clears while the CPU
			 * has ample room to build. */
			s -= (s16)(110 + level * 10u);
		}
		else {
			/* Once the stack reaches a sensible release height, clearing is good play
			 * even if this particular trigger only produces a single chain. */
			s += (s16)r->attack * 45;
			s += 220;
			if (ax_ai_plan_base_middle >= 8u || ax_ai_plan_base_max >= 10u) s += 300;
		}
	}
	if (pending_garbage != 0u && r->attack != 0u)
		s += (s16)(pending_garbage > 8u ? 300 : pending_garbage * 30u);
	return s;
}

static u8 AX_AI_PlacementCells(u8 x, u8 rot, u8 *p0, u8 *p1,
                               u8 *x0, u8 *y0, u8 *x1, u8 *y1,
                               u8 h[AX_BOARD_W])
{
	u8 mx=x, sx=x, my, sy;
	for (mx=0u; mx<AX_BOARD_W; ++mx) h[mx]=(u8)(AX_BOARD_H-ax_ai_plan_top[mx]);
	mx=x;
	switch (rot & 3u) {
		case 0u:
			if (ax_ai_plan_top[x] < 2u) return 0u;
			my=(u8)(ax_ai_plan_top[x]-1u); sy=(u8)(ax_ai_plan_top[x]-2u);
			h[x]=(u8)(h[x]+2u); break;
		case 1u:
			if (x+1u>=AX_BOARD_W || ax_ai_plan_top[x]<1u || ax_ai_plan_top[x+1u]<1u) return 0u;
			sx=(u8)(x+1u); my=(u8)(ax_ai_plan_top[x]-1u); sy=(u8)(ax_ai_plan_top[sx]-1u);
			h[x]++; h[sx]++; break;
		case 2u:
			if (ax_ai_plan_top[x] < 2u) return 0u;
			my=(u8)(ax_ai_plan_top[x]-2u); sy=(u8)(ax_ai_plan_top[x]-1u);
			h[x]=(u8)(h[x]+2u); break;
		default:
			if (x==0u || ax_ai_plan_top[x]<1u || ax_ai_plan_top[x-1u]<1u) return 0u;
			sx=(u8)(x-1u); my=(u8)(ax_ai_plan_top[x]-1u); sy=(u8)(ax_ai_plan_top[sx]-1u);
			h[x]++; h[sx]++; break;
	}
	*p0=(u8)(my*AX_BOARD_W+mx);
	*p1=(u8)(sy*AX_BOARD_W+sx);
	*x0=mx; *y0=my; *x1=sx; *y1=sy;
	return 1u;
}

static s16 AX_AI_Evaluate(const AX_Board *b, u8 x, u8 rot, u8 level, u8 *heavy)
{
	u8 p0,p1,x0,y0,x1,y1,h[AX_BOARD_W];
	u8 n0,n1,same_group=0u;
	AX_AISimResult r;
	*heavy=0u;
	if (!AX_AI_PlacementCells(x,rot,&p0,&p1,&x0,&y0,&x1,&y1,h)) return -30000;
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_PLACE, (u8)(ax_ai_plan_candidate - 1u), rot);

	n0=AX_AI_OverlayFlood(b,x0,y0,b->pair.main_color,p0,b->pair.main_color,p1,b->pair.satellite_color);
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_FLOOD0, (u8)(ax_ai_plan_candidate - 1u), n0);
	if (b->pair.main_color==b->pair.satellite_color && AX_MaskTest(ax_work_bits,p1)) {
		n1=n0; same_group=1u;
	}
	else {
		n1=AX_AI_OverlayFlood(b,x1,y1,b->pair.satellite_color,p0,b->pair.main_color,p1,b->pair.satellite_color);
		AX_TimingCheckpoint(AX_TIMING_PHASE_AI_FLOOD1, (u8)(ax_ai_plan_candidate - 1u), n1);
	}

	if (n0 >= 4u || n1 >= 4u) {
		*heavy=1u;
		return 0; /* exact cascade is deliberately deferred to a clean frame */
	}

	r.attack=0u; r.chain_depth=0u;
	AX_AI_BoardShapeFromHeights(h,&r);
	{
		s16 score = (s16)(AX_AI_ShapeScore(&r) + AX_AI_SetupReward(n0,n1,same_group,level));
		AX_TimingCheckpoint(AX_TIMING_PHASE_AI_SCORE, (u8)(ax_ai_plan_candidate - 1u), 0u);
		return score;
	}
}

static u8 AX_AI_EvaluateHeavyStep(const AX_Board *b, u8 x, u8 rot, u8 level,
                                  s16 *out_score)
{
	AX_AISimResult r;
	if (ax_ai_heavy_chain == 0u) {
		u8 p0,p1,x0,y0,x1,y1;
		if (!AX_AI_PlacementCells(x,rot,&p0,&p1,&x0,&y0,&x1,&y1,ax_ai_heavy_h)) {
			*out_score = -30000;
			return 1u;
		}
		ax_ai_heavy_pending_garbage=b->pending_garbage;
		AX_AI_CopyBoard(b);
		AX_TimingCheckpoint(AX_TIMING_PHASE_AI_COPY, ax_ai_plan_heavy_candidate, 0u);
		ax_ai_sim[p0]=b->pair.main_color;
		ax_ai_sim[p1]=b->pair.satellite_color;
		r.attack=0u;
		r.chain_depth=0u;
		if (AX_AI_ResolveStep(&r,ax_ai_heavy_h,1u,x0,y0,x1,y1)) {
			/* Save only a clean, compact board. The renderer may now reuse the
			 * 90-byte Mode 3 scratch region without destroying the simulation. */
			ax_ai_heavy_attack=r.attack;
			ax_ai_heavy_chain=r.chain_depth;
			AX_AI_SaveHeavySim();
			return 0u;
		}
		/* Defensive path: the cheap detector said this candidate clears, but keep
		 * the evaluator exact if that invariant is ever changed. */
	}
	else {
		AX_AI_LoadHeavySim();
		r.attack=ax_ai_heavy_attack;
		r.chain_depth=ax_ai_heavy_chain;
		if (AX_AI_ResolveStep(&r,ax_ai_heavy_h,0u,0u,0u,0u,0u)) {
			ax_ai_heavy_attack=r.attack;
			ax_ai_heavy_chain=r.chain_depth;
			AX_AI_SaveHeavySim();
			return 0u;
		}
	}

	/* The no-clear scan is the final exact generation. Shape/score are cheap and
	 * remain in that same frame; no additional candidate starts afterward. */
	AX_AI_BoardShapeFromHeights(ax_ai_heavy_h,&r);
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_FINAL_SHAPE, ax_ai_plan_heavy_candidate, r.chain_depth);
	*out_score=(s16)(AX_AI_ShapeScore(&r)+AX_AI_ClearReward(ax_ai_heavy_pending_garbage,&r,level));
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_SCORE, ax_ai_plan_heavy_candidate, r.chain_depth);
	return 1u;
}

static void AX_AIPlanBegin(const AX_Board *b)
{
	u8 x;
	ax_ai_plan_best=-32767;
	ax_ai_plan_candidate=0u;
	ax_ai_plan_best_x=3u;
	ax_ai_plan_best_rot=0u;
	ax_ai_plan_active=1u;
	ax_ai_plan_heavy_pending=0u;
	ax_ai_heavy_attack=0u;
	ax_ai_heavy_chain=0u;
	ax_ai_plan_base_max=0u;
	for (x=0u;x<AX_BOARD_W;++x) {
		u8 y;
		ax_ai_plan_top[x]=AX_BOARD_H;
		for (y=0u;y<AX_BOARD_H;++y) {
			if (b->cells[y*AX_BOARD_W+x]!=AX_EMPTY) { ax_ai_plan_top[x]=y; break; }
		}
		{
			u8 height=(u8)(AX_BOARD_H-ax_ai_plan_top[x]);
			if (height>ax_ai_plan_base_max) ax_ai_plan_base_max=height;
		}
	}
	ax_ai_plan_base_middle=(u8)(AX_BOARD_H-ax_ai_plan_top[3]);
}

static u8 AX_AIPlanChunk(AX_Board *b,u8 level,u8 budget)
{
	/* A clear-producing candidate is exact, but no longer monolithic. One
	 * settled cascade generation is performed per video frame and the compacted
	 * board is nibble-packed between frames. This bounds a 2/3/4-chain to the
	 * same peak cost as a 1-chain instead of letting chain depth multiply the
	 * 60 Hz deadline cost. */
	if (ax_ai_plan_heavy_pending) {
		u8 candidate=ax_ai_plan_heavy_candidate;
		u8 rot,x;
		s16 sc;
		if(candidate<6u){rot=0u;x=candidate;}
		else if(candidate<12u){rot=1u;x=(u8)(candidate-6u);}
		else if(candidate<18u){rot=2u;x=(u8)(candidate-12u);}
		else{rot=3u;x=(u8)(candidate-18u);}
		AX_TimingCheckpoint(AX_TIMING_PHASE_AI_BEGIN, candidate, ax_ai_heavy_chain);
		if (!AX_AI_EvaluateHeavyStep(b,x,rot,level,&sc)) return 0u;
		if(sc>ax_ai_plan_best ||
		   (sc==ax_ai_plan_best && (((u8)(x*3u+rot+(u8)b->pair_index))&1u))) {
			ax_ai_plan_best=sc; ax_ai_plan_best_x=x; ax_ai_plan_best_rot=rot;
		}
		ax_ai_plan_heavy_pending=0u;
		ax_ai_heavy_attack=0u;
		ax_ai_heavy_chain=0u;
		/* Never start another candidate in a frame that completed an exact
		 * cascade, regardless of the caller's nominal budget. */
		if(ax_ai_plan_candidate<AX_AI_PLAN_CANDIDATES) return 0u;
	}
	while (budget--!=0u && ax_ai_plan_candidate<AX_AI_PLAN_CANDIDATES) {
		u8 candidate=ax_ai_plan_candidate++;
		u8 rot,x;
		s16 sc;
		u8 heavy;
		AX_TimingCheckpoint(AX_TIMING_PHASE_AI_BEGIN, candidate, 0u);
		if(candidate<6u){rot=0u;x=candidate;}
		else if(candidate<12u){rot=1u;x=(u8)(candidate-6u);}
		else if(candidate<18u){rot=2u;x=(u8)(candidate-12u);}
		else{rot=3u;x=(u8)(candidate-18u);}
		sc=AX_AI_Evaluate(b,x,rot,level,&heavy);
		if (heavy) {
			ax_ai_plan_heavy_candidate=candidate;
			ax_ai_plan_heavy_pending=1u;
			return 0u;
		}
		if(sc>ax_ai_plan_best ||
		   (sc==ax_ai_plan_best && (((u8)(x*3u+rot+(u8)b->pair_index))&1u))) {
			ax_ai_plan_best=sc; ax_ai_plan_best_x=x; ax_ai_plan_best_rot=rot;
		}
	}
	if(ax_ai_plan_candidate<AX_AI_PLAN_CANDIDATES || ax_ai_plan_heavy_pending) return 0u;
	b->ai_target_x=ax_ai_plan_best_x;
	b->ai_target_rotation=ax_ai_plan_best_rot;
	b->ai_action_timer=1u;
	ax_ai_plan_active=0u;
	return 1u;
}

static inline u8 AX_AIStrategyLevel(u8 skill)
{
	/* Nine public skill levels are interleaved across the already-tuned five
	 * strategy strengths. Level 5 therefore has exactly the former level-3
	 * strategic weights, while the in-between levels still differ in reaction
	 * speed. */
	if (skill < 1u) skill = 1u;
	else if (skill > 9u) skill = 9u;
	return (u8)((skill + 1u) >> 1u);
}

void AX_AIPlan(AX_Board *b,u8 level)
{
	/* Keep the synchronous/test API on the original 1..5 strategy scale.
	 * The live nine-level player maps through AX_AIStrategyLevel() in AISTep. */
	if (level < 1u) level = 1u;
	else if (level > 5u) level = 5u;
	AX_AIPlanBegin(b);
	while (!AX_AIPlanChunk(b,level,AX_AI_PLAN_CANDIDATES)) { /* synchronous API */ }
}

void AX_AIStep(AX_Board *b,u8 level,u8 plan_budget)
{
	u8 strategy=AX_AIStrategyLevel(level);
	u8 interval;
	u8 aligned;
	if (level < 1u) level = 1u;
	else if (level > 9u) level = 9u;
	/* Columns' useful lesson is that many difficulty steps do not need nine
	 * separate evaluators: reaction cadence can provide the fine gradation.
	 * 11..3 frames maps new level 5 to the old level-3 interval of seven. */
	interval=(u8)(12u-level);
	if(b->ai_action_timer==0xffu) {
		if(!ax_ai_plan_active) AX_AIPlanBegin(b);
		/* Candidate work and a visual half-cell/drop transition never share a
		 * frame. A completed plan also gets one clean drop-only frame before
		 * steering starts. The caller may further reduce plan_budget when P1 has
		 * consumed an expensive gameplay/render frame; this changes only when the
		 * same candidates are evaluated, never their scores. */
		if(b->pair.visual_state==AX_PAIR_VIS_LAND || b->pair.drop_timer<=1u || plan_budget==0u) {
			AX_TimingCheckpoint(AX_TIMING_PHASE_AI_YIELD, ax_ai_plan_candidate, plan_budget);
			AX_BoardDropTick(b,0u);
			return;
		}
		if(plan_budget>AX_AI_PLAN_PER_FRAME) plan_budget=AX_AI_PLAN_PER_FRAME;
		if(!AX_AIPlanChunk(b,strategy,plan_budget)) {
			AX_BoardDropTick(b,0u);
			return;
		}
		AX_TimingCheckpoint(AX_TIMING_PHASE_AI_PLAN_DONE, ax_ai_plan_candidate, 0u);
		AX_BoardDropTick(b,0u);
		return;
	}
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_STEER, ax_ai_plan_candidate, 0u);
	if(interval<2u) interval=2u;
	if(b->ai_action_timer>0u && b->ai_action_timer!=0xffu) b->ai_action_timer--;
	if(b->ai_action_timer==0u) {
		u8 rotate_x=b->ai_target_x;
		if(b->ai_target_rotation!=0u && rotate_x>4u) rotate_x=4u;
		if(b->pair.rotation!=b->ai_target_rotation) {
			if(b->pair.x>(s8)rotate_x) AX_BoardMoveLeft(b);
			else if(b->pair.x<(s8)rotate_x) AX_BoardMoveRight(b);
			else AX_BoardRotateCW(b);
		}
		else if(b->pair.x>(s8)b->ai_target_x) AX_BoardMoveLeft(b);
		else if(b->pair.x<(s8)b->ai_target_x) AX_BoardMoveRight(b);
		b->ai_action_timer=interval;
	}
	aligned=(u8)(b->pair.rotation==b->ai_target_rotation && b->pair.x==(s8)b->ai_target_x);
	AX_BoardDropTick(b,aligned);
	AX_TimingCheckpoint(AX_TIMING_PHASE_AI_DROP, ax_ai_plan_candidate, aligned);
}
