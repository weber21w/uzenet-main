#include "amoebax_render.h"
#include "amoebax_network.h"
#include "data/amoebax_tiles.h"
#include "amoebax_sd.h"
#include "amoebax_timing.h"
#include <string.h>

#define AX_FIELD_Y 1u
#define AX_P1_X 1u
#define AX_P2_X 17u
#define AX_CENTER_X 13u
#define AX_CENTER_W 4u
#define AX_VRAM_W 30u
#define AX_VRAM_H 26u

#ifndef RAM_TILES_COUNT
#define RAM_TILES_COUNT 0
#endif
#ifndef VRAM_TILES_H
#define VRAM_TILES_H AX_VRAM_W
#endif

#define AX_CONN_TOP 1u
#define AX_CONN_RIGHT 2u
#define AX_CONN_BOTTOM 4u
#define AX_CONN_LEFT 8u

#define AX_ANIM_STRETCH 0u
#define AX_ANIM_SQUISH 1u
#define AX_ANIM_HIGHLIGHT 2u

#ifndef AX_LAND_DOUBLE_JIGGLE
#define AX_LAND_DOUBLE_JIGGLE 1
#endif

#define AX_CENTER_INVALID 0u
#define AX_CENTER_QUEUE 1u
#define AX_CENTER_PAUSE 2u
#define AX_CENTER_RESULT 3u
#define AX_CENTER_CLEAN 4u
#define AX_CENTER_COUNTDOWN 5u

#define AX_ATTACK_FX_PHASE_FIRST 0u
#define AX_ATTACK_FX_PHASE_HOLD 1u
#define AX_ATTACK_FX_PHASE_SECOND 2u
#define AX_ATTACK_FX_HOLD_FRAMES 3u
#define AX_ATTACK_FX_TRAVEL_STEPS 32u
#define AX_ATTACK_FX_ARC_NUM 3u /* step*(32-step)*3>>4 peaks at 48 pixels */
#define AX_ATTACK_FX_ARC_SHIFT 4u

/* Clear particles follow BlockAttack's lightweight ballistic tile-chunk model:
 * each 16x16 amoeba bursts into its four real 8x8 quadrants. Positions move
 * in Q4 pixel space, then map to Mode 3 tiles for drawing. Chunks may cross
 * the center/HUD/other well and only bounce from the left/right screen edges. */
#if AX_NET
#define AX_PARTICLE_MAX 8u
#else
#define AX_PARTICLE_MAX 16u
#endif
#ifndef AX_PARTICLES_ENABLE
#define AX_PARTICLES_ENABLE 1
#endif
#define AX_PARTICLE_LIFE 38u
#define AX_PARTICLE_HORIZ_MIN_Q4 24u
#define AX_PARTICLE_HORIZ_RANGE_Q4 28u
#define AX_PARTICLE_VERT_MIN_Q4 36u
#define AX_PARTICLE_VERT_RANGE_Q4 36u
#define AX_PARTICLE_GRAVITY_Q4 4
#define AX_PARTICLE_DRAW_MASK 0x03ffu
#define AX_PARTICLE_DRAW_INVALID AX_PARTICLE_DRAW_MASK
#define AX_PARTICLE_LIFE_SHIFT 10u
#define AX_PARTICLE_RNG_FALLBACK 0x9e37u

static u8 ax_title_drawn = 0u;
static u8 ax_title_sel_cache = 0xffu;
static u8 ax_title_ai_cache = 0xffu;
static u8 ax_board_revision_cache[2];
static u8 ax_board_visual_token_cache[2];
static u8 ax_board_force_full[2];

typedef struct {
	/* geometry: bit0 active, bits1-3 x, bits4-7 y, bits8-9 rotation,
	 * bit10 half-cell offset. appearance: bits0-1 visual state, bits2-4
	 * main color, bits5-7 satellite color, bit8 pivot blink. */
	u16 geometry;
	u16 appearance;
} AX_ActiveRenderState;

#define AX_ACTIVE_GEOM_ACTIVE 0x0001u
#define AX_ACTIVE_APP_BLINK   0x0100u

static inline u8 AX_ActiveIsActive(const AX_ActiveRenderState *p) { return (u8)(p->geometry & AX_ACTIVE_GEOM_ACTIVE); }
static inline s8 AX_ActiveX(const AX_ActiveRenderState *p) { return (s8)((p->geometry >> 1) & 7u); }
static inline s8 AX_ActiveY(const AX_ActiveRenderState *p) { return (s8)((p->geometry >> 4) & 15u); }
static inline u8 AX_ActiveRotation(const AX_ActiveRenderState *p) { return (u8)((p->geometry >> 8) & 3u); }
static inline u8 AX_ActiveHalfOffset(const AX_ActiveRenderState *p) { return (u8)((p->geometry >> 10) & 1u); }
static inline u8 AX_ActiveVisualState(const AX_ActiveRenderState *p) { return (u8)(p->appearance & 3u); }
static inline u8 AX_ActiveMainColor(const AX_ActiveRenderState *p) { return (u8)((p->appearance >> 2) & 7u); }
static inline u8 AX_ActiveSatelliteColor(const AX_ActiveRenderState *p) { return (u8)((p->appearance >> 5) & 7u); }
static inline u8 AX_ActiveBlink(const AX_ActiveRenderState *p) { return (u8)((p->appearance >> 8) & 1u); }

static AX_ActiveRenderState ax_active_cache[2];
static u16 ax_hud_garbage[2];
static u8 ax_hud_chain[2];
static u8 ax_center_state;
static u8 ax_center_pause_sel;
static u16 ax_center_pair_index[2];
static u32 ax_center_seed;
#define AX_CENTER_BG_Y0 1u
#define AX_CENTER_BG_Y1 18u
#define AX_CENTER_BG_PILLAR_Y0 9u
/* Pass 2y removes the mutable center-background SRAM cache entirely.  The
 * supplied eight backgrounds have a ROM-blank center at y=1..8 and a fixed
 * four-tile RAM-backed pillar at y=9..18.  The pillar references are generated
 * from the SD bundle into flash, so a queue refresh after the first lock can no
 * longer flush a damaged SRAM cache into VRAM. */
static u8 ax_center_bg_theme;
#ifdef __AVR__
#define AX_PGM_U8(p) pgm_read_byte(p)
#define AX_PGM_U16(p) pgm_read_word(p)
#else
#define AX_PGM_U8(p) (*(p))
#define AX_PGM_U16(p) (*(p))
#endif
#include "data/amoebax_center_bg.inc"
#if AX_VIDEO_DIAG
#include "data/amoebax_video_diag.inc"
#endif

typedef struct {
	u8 event;
	u8 route;
	u8 phase;
	u8 step;
	u8 hold;
	u8 active;
	u8 source_x;
	u8 source_y;
} AX_AttackFxState;

static AX_AttackFxState ax_attack_fx[2];
static u8 ax_compositor_dirty;

#if AX_PARTICLES_ENABLE
typedef struct {
	s16 x_q4;
	s16 y_q4;
	s8 vx_q4;
	s8 vy_q4;
	/* Bits 0..9 hold the previous VRAM cell (0..779, 0x3ff=none); bits
	 * 10..15 hold life (0..63). Packing these three former u8 fields into
	 * one u16 saves one SRAM byte per particle without reducing the 16-particle
	 * effect. */
	u16 draw_life;
	u8 tile;
	u8 under_tile; /* raw VRAM byte hidden by the last particle draw */
} AX_Particle;

static inline u8 AX_ParticleLife(const AX_Particle *p)
{
	return (u8)(p->draw_life >> AX_PARTICLE_LIFE_SHIFT);
}

static inline void AX_ParticleSetLife(AX_Particle *p, u8 life)
{
	p->draw_life = (u16)((p->draw_life & AX_PARTICLE_DRAW_MASK) |
		((u16)(life & 0x3fu) << AX_PARTICLE_LIFE_SHIFT));
}

static inline u16 AX_ParticleDrawIndex(const AX_Particle *p)
{
	return (u16)(p->draw_life & AX_PARTICLE_DRAW_MASK);
}

static inline void AX_ParticleSetDrawIndex(AX_Particle *p, u16 index)
{
	p->draw_life = (u16)((p->draw_life & (u16)~AX_PARTICLE_DRAW_MASK) |
		(index & AX_PARTICLE_DRAW_MASK));
}

static AX_Particle ax_particles[AX_PARTICLE_MAX];
static u16 ax_particle_rng = AX_PARTICLE_RNG_FALLBACK;
static u8 ax_particle_active_count;
static u8 ax_particle_span;
static u8 ax_particle_replace;
#endif
static u8 ax_particle_clear_armed[2];

/* Non-scrolling Mode 3 uses a linear VRAM. SetTile() adds RAM_TILES_COUNT for
 * ROM tiles; direct writes must do the same conversion explicitly. */
static inline void AX_PutTile(u8 x, u8 y, u8 tile)
{
	vram[(u16)y * (u16)VRAM_TILES_H + x] = (u8)(tile + RAM_TILES_COUNT);
}

#define AX_ATTACK_SPRITES_PER_ORB 4u

/* Pass 2t uses Mode 3's manual sprite-blit path instead of the global
 * sprites[] array / automatic VSync processor.  RestoreBackground() both
 * repairs the previous frame's temporary compositor tiles and resets the
 * compositor allocation to begin after the 15 protected background tiles. */
static inline void AX_BeginVideoFrame(void)
{
	/* Manual orb blits are the only users of Mode 3 compositor RAM tiles.
	 * RestoreBackground() is therefore unnecessary on the overwhelmingly common
	 * no-orb frame.  Skipping it also avoids touching the restore-list state in
	 * the renderer's hottest path. */
	if (ax_compositor_dirty) {
		RestoreBackground();
		ax_compositor_dirty = 0u;
	}
}

void AX_RenderPrepareScratch(void)
{
	AX_BeginVideoFrame();
}

/* Some Uzebox trees have the Mode 3 header advertising the manual BlitSprite()
 * path while their videoMode3.c does not actually export that symbol when
 * SPRITES_AUTO_PROCESS=0.  Keep Pass 2u independent of that kernel C mismatch:
 * on AVR, use the always-exported Mode 3 BlitSpritePart primitive and perform
 * the small non-scrolling compositor wrapper locally.  Host tests continue to
 * route through the stub BlitSprite() so blit-count diagnostics are preserved. */
#ifdef __AVR__
extern u8 free_tile_index;
extern u8 user_ram_tiles_c;
extern u8 user_ram_tiles_c_tmp;
#if (RTLIST_ENABLE != 0)
extern struct BgRestoreStruct ram_tiles_restore[];
#endif
extern void BlitSpritePart(u8 ramtileno, u16 flidx, u16 xy, u16 dxdy);

static void AX_BlitSprite(u8 flags, u8 sprindex, u8 xpos, u8 ypos)
{
	u8 bx, by, dx, dy, tx, ty, x, y, wx, wy, bt;
	u16 ram_ptr;

	if ((flags & SPRITE_OFF) != 0u) return;

	/* This project is fixed to non-scrolling 8x8 Mode 3.  Match the stock
	 * compositor's clipping / overlap calculation exactly for that case. */
	bx = (u8)(((u8)(xpos + TILE_WIDTH) / TILE_WIDTH) - 1u);
	by = (u8)(((u8)(ypos + TILE_HEIGHT) / TILE_HEIGHT) - 1u);
	dx = (u8)(xpos % TILE_WIDTH);
	dy = (u8)(ypos % TILE_HEIGHT);
	tx = (u8)(1u + (dx != 0u));
	ty = (u8)(1u + (dy != 0u));

	for (y = 0u; y < ty; ++y) {
		wy = (u8)(by + y);
		if (wy >= VRAM_TILES_V) continue;
		for (x = 0u; x < tx; ++x) {
			wx = (u8)(bx + x);
			if (wx >= VRAM_TILES_H) continue;

			ram_ptr = (u16)wy * (u16)VRAM_TILES_H + wx;
			bt = vram[ram_ptr];

			if ((((bt >= RAM_TILES_COUNT) || (bt < user_ram_tiles_c))) &&
			    (free_tile_index < RAM_TILES_COUNT)) {
				if (bt >= RAM_TILES_COUNT)
					CopyFlashTile((u8)(bt - RAM_TILES_COUNT), free_tile_index);
				else
					CopyRamTile(bt, free_tile_index);
#if (RTLIST_ENABLE != 0)
				ram_tiles_restore[free_tile_index].addr = &vram[ram_ptr];
				ram_tiles_restore[free_tile_index].tileIndex = bt;
#endif
				vram[ram_ptr] = free_tile_index;
				bt = free_tile_index++;
			}

			if ((bt < RAM_TILES_COUNT) && (bt >= user_ram_tiles_c)) {
				BlitSpritePart(bt,
				               (u16)(((u16)flags << 8) | sprindex),
				               (u16)(((u16)y << 8) | x),
				               (u16)(((u16)dy << 8) | dx));
			}
		}
	}
}
/* Attack-orb rendering is the only place that needs the compositor during
 * gameplay.  The generic Mode 3 wrapper above supports arbitrary sub-tile
 * positions, which makes a 16x16 orb touch as many as 3x3 background tiles.
 * Pass 2bd snaps only the PRESENTATION position to the 8-pixel grid and uses a
 * dedicated aligned blitter on AVR.  The flight state itself remains full
 * precision, so route duration and gameplay timing are unchanged.  Four
 * background copies + four sprite parts replace the old worst-case nine copies
 * + sixteen sprite parts. */
static inline u8 AX_AttackFxSnapCoord(u8 v)
{
	return (u8)((v + 4u) & 0xf8u);
}

static void AX_BlitAttackOrbAligned(u8 tile, u8 xpos, u8 ypos)
{
	u8 i;
	u8 bx = (u8)(xpos >> 3u);
	u8 by = (u8)(ypos >> 3u);

	for (i = 0u; i < AX_ATTACK_SPRITES_PER_ORB; ++i) {
		u8 wx = (u8)(bx + (i & 1u));
		u8 wy = (u8)(by + (i >> 1u));
		u16 ram_ptr;
		u8 bt;
		if (wx >= VRAM_TILES_H || wy >= VRAM_TILES_V) continue;

		ram_ptr = (u16)wy * (u16)VRAM_TILES_H + wx;
		bt = vram[ram_ptr];
		if ((((bt >= RAM_TILES_COUNT) || (bt < user_ram_tiles_c))) &&
		    (free_tile_index < RAM_TILES_COUNT)) {
			if (bt >= RAM_TILES_COUNT)
				CopyFlashTile((u8)(bt - RAM_TILES_COUNT), free_tile_index);
			else
				CopyRamTile(bt, free_tile_index);
#if (RTLIST_ENABLE != 0)
			ram_tiles_restore[free_tile_index].addr = &vram[ram_ptr];
			ram_tiles_restore[free_tile_index].tileIndex = bt;
#endif
			vram[ram_ptr] = free_tile_index;
			bt = free_tile_index++;
		}

		if ((bt < RAM_TILES_COUNT) && (bt >= user_ram_tiles_c)) {
			BlitSpritePart(bt,
			               (u16)(((u16)SPRITE_BANK0 << 8) | (u8)(tile + i)),
			               0u, 0u);
		}
	}
}
#else
#define AX_BlitSprite BlitSprite
static inline u8 AX_AttackFxSnapCoord(u8 v)
{
	return (u8)((v + 4u) & 0xf8u);
}
static void AX_BlitAttackOrbAligned(u8 tile, u8 xpos, u8 ypos)
{
	u8 i;
	for (i = 0u; i < AX_ATTACK_SPRITES_PER_ORB; ++i) {
		u8 qx = (u8)((i & 1u) << 3u);
		u8 qy = (u8)((i >> 1u) << 3u);
		AX_BlitSprite(SPRITE_BANK0, (u8)(tile + i),
		              (u8)(xpos + qx), (u8)(ypos + qy));
	}
}
#endif

static u8 AX_FontTile(char c)
{
	if (c >= '0' && c <= '9') return (u8)(AX_TILE_FONT_BASE + 2u + (c - '0'));
	if (c == '?') return (u8)(AX_TILE_FONT_BASE + 12u);
	if (c == '!') return (u8)(AX_TILE_FONT_BASE + 13u);
	if (c >= 'A' && c <= 'L') return (u8)(AX_TILE_FONT_BASE + 16u + (c - 'A'));
	if (c >= 'M' && c <= 'Z') return (u8)(AX_TILE_FONT_BASE + 28u + (c - 'M'));
	return AX_TILE_BLANK;
}

void AX_DrawText(u8 x, u8 y, const char *s)
{
	u8 *dst;
	if (y >= AX_VRAM_H || x >= AX_VRAM_W) return;
	dst = &vram[(u16)y * (u16)VRAM_TILES_H + x];
	while (*s && x++ < AX_VRAM_W) *dst++ = (u8)(AX_FontTile(*s++) + RAM_TILES_COUNT);
}

static inline void AX_DrawDigit(u8 x, u8 y, u8 digit)
{
	AX_PutTile(x, y, (u8)(AX_TILE_FONT_BASE + 2u + digit));
}

static void AX_DrawTwoDigits(u8 x, u8 y, u8 v)
{
	u8 tens = 0u;
	while (v >= 10u) { v = (u8)(v - 10u); tens++; }
	AX_DrawDigit(x, y, tens);
	AX_DrawDigit((u8)(x + 1u), y, v);
}

static void AX_DrawLastDigit(u8 x, u8 y, u8 v)
{
	while (v >= 10u) v = (u8)(v - 10u);
	AX_DrawDigit(x, y, v);
}

static void AX_DrawFourTiles(u8 tx, u8 ty, u8 tl, u8 tr, u8 bl, u8 br)
{
	u8 *dst;
	if (tx + 1u >= AX_VRAM_W || ty + 1u >= AX_VRAM_H) return;
	dst = &vram[(u16)ty * (u16)VRAM_TILES_H + tx];
	dst[0] = (u8)(tl + RAM_TILES_COUNT);
	dst[1] = (u8)(tr + RAM_TILES_COUNT);
	dst[VRAM_TILES_H] = (u8)(bl + RAM_TILES_COUNT);
	dst[VRAM_TILES_H + 1u] = (u8)(br + RAM_TILES_COUNT);
}

static inline u8 AX_ConnectedQuadTile(u8 color, u8 mask, u8 quad)
{
	u8 base = (u8)(AX_TILE_CONN_BASE + (color - AX_RED) * AX_TILE_CONN_STRIDE);
	if (quad == 0u) return (u8)(base + (mask & 1u) + ((mask >> 2) & 2u));
	if (quad == 1u) return (u8)(base + 4u + (mask & 3u));
	if (quad == 2u) return (u8)(base + 8u + ((mask >> 2) & 3u));
	return (u8)(base + 12u + ((mask >> 2) & 1u) + (mask & 2u));
}

static void AX_DrawConnectedPiece(u8 tx, u8 ty, u8 color, u8 mask)
{
	if (color < AX_RED || color > AX_PURPLE) return;
	AX_DrawFourTiles(tx, ty,
		AX_ConnectedQuadTile(color, mask, 0u),
		AX_ConnectedQuadTile(color, mask, 1u),
		AX_ConnectedQuadTile(color, mask, 2u),
		AX_ConnectedQuadTile(color, mask, 3u));
}

static void AX_DrawAnimPiece(u8 tx, u8 ty, u8 color, u8 anim)
{
	u8 base;
	if (color >= AX_RED && color <= AX_PURPLE) {
		base = (u8)(AX_TILE_ANIM_BASE + (color - AX_RED) * AX_TILE_ANIM_STRIDE + anim * 4u);
		AX_DrawFourTiles(tx, ty, base, (u8)(base + 1u), (u8)(base + 2u), (u8)(base + 3u));
	} else if (color == AX_GHOST || color == AX_HARD) {
		base = (color == AX_HARD) ? AX_TILE_HARD_BASE : AX_TILE_GHOST_BASE;
		AX_DrawFourTiles(tx, ty, base, (u8)(base + 1u), (u8)(base + 2u), (u8)(base + 3u));
	}
}

static void AX_ClearMetatile(u8 tx, u8 ty)
{
	AX_DrawFourTiles(tx, ty, AX_TILE_WELL_BASE, (u8)(AX_TILE_WELL_BASE + 1u),
	                 (u8)(AX_TILE_WELL_BASE + 2u), (u8)(AX_TILE_WELL_BASE + 3u));
}

static u8 AX_ConnectionMask(const AX_Board *b, u8 pos, u8 x, u8 y, u8 color)
{
	u8 mask = 0u;
	u8 gravity = (u8)(b->phase == AX_PHASE_GRAVITY);
	/* x/y are already range-checked by the surrounding branch. Read the six-bit
	 * movement row masks directly instead of calling the bounds-checking public
	 * AX_ClearTestXY helper for every connected neighbour. */
#define AX_MOVING(nx,ny) (b->clear_rows[(ny)] & (u8)(1u << (nx)))
#define AX_CONNECTED(np,nx,ny) (b->cells[(np)] == color && (!gravity || !AX_MOVING((nx),(ny))))
	if (y > 0u && AX_CONNECTED((u8)(pos - AX_BOARD_W), x, (u8)(y - 1u))) mask |= AX_CONN_TOP;
	if (x + 1u < AX_BOARD_W && AX_CONNECTED((u8)(pos + 1u), (u8)(x + 1u), y)) mask |= AX_CONN_RIGHT;
	if (y + 1u < AX_BOARD_H && AX_CONNECTED((u8)(pos + AX_BOARD_W), x, (u8)(y + 1u))) mask |= AX_CONN_BOTTOM;
	if (x > 0u && AX_CONNECTED((u8)(pos - 1u), (u8)(x - 1u), y)) mask |= AX_CONN_LEFT;
#undef AX_CONNECTED
#undef AX_MOVING
	return mask;
}

static u8 AX_BoardVisualToken(const AX_Board *b)
{
	/* Only clear-flash boundaries and gravity stretch/squish transitions can
	 * change settled visuals without changing cell contents. */
	if (b->phase == AX_PHASE_CLEAR)
		return (u8)(0x10u | ((b->phase_timer / 3u) & 1u));
	if (b->phase == AX_PHASE_GRAVITY)
		return (u8)(0x20u | ((b->gravity_landing & AX_GRAVITY_FLAG_LANDING) ? 1u : 0u));
	return b->phase;
}

static u8 AX_CellVisualKey(const AX_Board *b, u8 pos, u8 x, u8 y, u8 clear_flash)
{
	u8 v = b->cells[pos];
	u8 marked = (u8)(b->clear_rows[y] & (u8)(1u << x));
	if (v == AX_EMPTY) return 0u;
	if (b->phase == AX_PHASE_CLEAR && marked && clear_flash) {
		if (v >= AX_RED && v <= AX_PURPLE) return (u8)(81u + (v - AX_RED));
		return 0u;
	}
	if (b->phase == AX_PHASE_GRAVITY && marked) {
		if (v >= AX_RED && v <= AX_PURPLE)
			return (u8)(((b->gravity_landing & AX_GRAVITY_FLAG_LANDING) ? 91u : 86u) + (v - AX_RED));
		return (v == AX_HARD) ? 97u : 96u;
	}
	if (v == AX_GHOST) return 96u;
	if (v == AX_HARD) return 97u;
	if (v >= AX_RED && v <= AX_PURPLE)
		return (u8)(1u + (v - AX_RED) * 16u + AX_ConnectionMask(b, pos, x, y, v));
	return 0u;
}

/* The visual key already contains the color, connection mask, and animation
 * state. Drawing from it avoids recomputing AX_ConnectionMask() after a dirty
 * cell has been detected. */
static void AX_DrawBoardCellFromKey(u8 field_x, u8 x, u8 vy, u8 key)
{
	u8 tx = (u8)(field_x + x * 2u);
	u8 ty = (u8)(AX_FIELD_Y + vy * 2u);
	if (key == 0u) {
		AX_ClearMetatile(tx, ty);
	} else if (key <= 80u) {
		u8 k = (u8)(key - 1u);
		AX_DrawConnectedPiece(tx, ty, (u8)(AX_RED + (k >> 4)), (u8)(k & 15u));
	} else if (key <= 85u) {
		AX_DrawAnimPiece(tx, ty, (u8)(AX_RED + key - 81u), AX_ANIM_HIGHLIGHT);
	} else if (key <= 90u) {
		AX_DrawAnimPiece(tx, ty, (u8)(AX_RED + key - 86u), AX_ANIM_STRETCH);
	} else if (key <= 95u) {
		AX_DrawAnimPiece(tx, ty, (u8)(AX_RED + key - 91u), AX_ANIM_SQUISH);
	} else if (key == 96u) {
		AX_DrawAnimPiece(tx, ty, AX_GHOST, AX_ANIM_STRETCH);
	} else {
		AX_DrawAnimPiece(tx, ty, AX_HARD, AX_ANIM_STRETCH);
	}
}

#if AX_PARTICLES_ENABLE
static u8 AX_ParticleRand8(void)
{
	u16 x = ax_particle_rng;
	x ^= (u16)(x << 7u);
	x ^= (u16)(x >> 9u);
	x ^= (u16)(x << 8u);
	if (x == 0u) x = AX_PARTICLE_RNG_FALLBACK;
	ax_particle_rng = x;
	return (u8)x;
}

static void AX_ParticlesReset(void)
{
	ax_particle_replace=0u;
	u8 i;
	for (i = 0u; i < AX_PARTICLE_MAX; ++i) {
		ax_particles[i].draw_life = AX_PARTICLE_DRAW_INVALID;
	}
	ax_particle_active_count = 0u;
	ax_particle_span = 0u;
	ax_particle_clear_armed[0] = 1u;
	ax_particle_clear_armed[1] = 1u;
}

static AX_Particle *AX_ParticleAlloc(void)
{
	u8 i;
	for (i = 0u; i < ax_particle_span; ++i) {
		if (AX_ParticleLife(&ax_particles[i]) == 0u &&
		    AX_ParticleDrawIndex(&ax_particles[i]) == AX_PARTICLE_DRAW_INVALID)
			return &ax_particles[i];
	}
	if (ax_particle_span < AX_PARTICLE_MAX) return &ax_particles[ax_particle_span++];
	return &ax_particles[(ax_particle_replace++)&(AX_PARTICLE_MAX-1u)];
}

static s8 AX_ParticleHorizontalVelocity(u8 right)
{
	u8 magnitude = (u8)(AX_PARTICLE_HORIZ_MIN_Q4 +
		(u8)(((u16)AX_ParticleRand8() * AX_PARTICLE_HORIZ_RANGE_Q4) >> 8));
	return right ? (s8)magnitude : (s8)-(s8)magnitude;
}

static s8 AX_ParticleVerticalVelocity(void)
{
	return (s8)-(s8)(AX_PARTICLE_VERT_MIN_Q4 +
		(u8)(((u16)AX_ParticleRand8() * AX_PARTICLE_VERT_RANGE_Q4) >> 8));
}

static void AX_ParticleStart(u8 x_px, u8 y_px, s8 vx_q4, s8 vy_q4, u8 tile)
{
	AX_Particle *p = AX_ParticleAlloc();
	u8 was_active = (u8)(AX_ParticleLife(p) != 0u);
	p->x_q4 = (s16)x_px << 4;
	p->y_q4 = (s16)y_px << 4;
	p->vx_q4 = vx_q4;
	p->vy_q4 = vy_q4;
	p->draw_life = (u16)(AX_PARTICLE_DRAW_INVALID |
		((u16)AX_PARTICLE_LIFE << AX_PARTICLE_LIFE_SHIFT));
	p->tile = tile;
	p->under_tile = 0u;
	if (!was_active && ax_particle_active_count < AX_PARTICLE_MAX) ax_particle_active_count++;
}

static void AX_ParticlesSpawnBlock(u8 screen_x_px, u8 screen_y_px,
                                   u8 tl, u8 tr, u8 bl, u8 br)
{
	AX_ParticleStart(screen_x_px, screen_y_px,
		AX_ParticleHorizontalVelocity(0u), AX_ParticleVerticalVelocity(), tl);
	AX_ParticleStart((u8)(screen_x_px + 8u), screen_y_px,
		AX_ParticleHorizontalVelocity(1u), AX_ParticleVerticalVelocity(), tr);
	AX_ParticleStart(screen_x_px, (u8)(screen_y_px + 8u),
		AX_ParticleHorizontalVelocity(0u), AX_ParticleVerticalVelocity(), bl);
	AX_ParticleStart((u8)(screen_x_px + 8u), (u8)(screen_y_px + 8u),
		AX_ParticleHorizontalVelocity(1u), AX_ParticleVerticalVelocity(), br);
}

static void AX_ParticlesRestorePrevious(void)
{
	/* Restore in reverse draw order. If two chunks occupied the same tile, the
	 * later chunk saved the earlier chunk as its under-tile; reverse restoration
	 * therefore peels the stack back to the exact original VRAM byte. This also
	 * lets particles roam over the center, HUD, borders, and the other well. */
	u8 i = ax_particle_span;
	while (i != 0u) {
		AX_Particle *p = &ax_particles[--i];
		u16 draw_index = AX_ParticleDrawIndex(p);
		if (draw_index == AX_PARTICLE_DRAW_INVALID) continue;
		if (draw_index < (u16)(AX_VRAM_W * AX_VRAM_H))
			vram[draw_index] = p->under_tile;
		AX_ParticleSetDrawIndex(p, AX_PARTICLE_DRAW_INVALID);
	}
}

static void AX_ParticlesUpdate(void)
{
	u8 i;
	if (ax_particle_active_count == 0u) return;
	for (i = 0u; i < ax_particle_span; ++i) {
		AX_Particle *p = &ax_particles[i];
		const s16 min_x_q4 = 0;
		const s16 max_x_q4 = (s16)((AX_VRAM_W * 8u - 8u) << 4);
		const s16 bottom_q4 = (s16)(AX_VRAM_H * 8u) << 4;
		u8 life = AX_ParticleLife(p);
		if (life == 0u) continue;
		p->x_q4 += p->vx_q4;
		p->y_q4 += p->vy_q4;
		p->vy_q4 += AX_PARTICLE_GRAVITY_Q4;
		/* Only the physical left/right edges contain the burst. Particles are
		 * intentionally free to fly above the visible image and fall through the
		 * bottom; neither player's well is a collision boundary. */
		if (p->x_q4 < min_x_q4) { p->x_q4 = min_x_q4; p->vx_q4 = (s8)-p->vx_q4; }
		if (p->x_q4 > max_x_q4) { p->x_q4 = max_x_q4; p->vx_q4 = (s8)-p->vx_q4; }
		if (p->y_q4 >= bottom_q4) {
			AX_ParticleSetLife(p, 0u);
			if (ax_particle_active_count != 0u) ax_particle_active_count--;
			continue;
		}
		life--;
		AX_ParticleSetLife(p, life);
		if (life == 0u && ax_particle_active_count != 0u) ax_particle_active_count--;
	}
	while (ax_particle_span != 0u &&
	       AX_ParticleLife(&ax_particles[ax_particle_span - 1u]) == 0u &&
	       AX_ParticleDrawIndex(&ax_particles[ax_particle_span - 1u]) == AX_PARTICLE_DRAW_INVALID)
		ax_particle_span--;
}

static void AX_ParticlesDraw(void)
{
	u8 i;
	if (ax_particle_active_count == 0u) return;
	for (i = 0u; i < ax_particle_span; ++i) {
		AX_Particle *p = &ax_particles[i];
		s16 px, py;
		u8 tx, ty;
		if (AX_ParticleLife(p) == 0u) continue;
		px = (s16)(p->x_q4 >> 4);
		py = (s16)(p->y_q4 >> 4);
		if (px < 0 || py < 0) continue;
		tx = (u8)((u16)px >> 3u);
		ty = (u8)((u16)py >> 3u);
		if (tx >= AX_VRAM_W || ty >= AX_VRAM_H) continue;
		p->under_tile = vram[(u16)ty * VRAM_TILES_H + tx];
		AX_PutTile(tx, ty, p->tile);
		AX_ParticleSetDrawIndex(p, (u16)ty * VRAM_TILES_H + tx);
	}
}

#else
static void AX_ParticlesReset(void)
{
	ax_particle_clear_armed[0] = 1u;
	ax_particle_clear_armed[1] = 1u;
}
static void AX_ParticlesRestorePrevious(void) { }
static void AX_ParticlesUpdate(void) { }
static void AX_ParticlesDraw(void) { }
#endif

static void AX_AttackFxCaptureClearCenter(const AX_Board *b, u8 player, u8 field_x)
{
	u16 rows = (u16)(b->clear_row_bits >> AX_HIDDEN_ROWS);
	u8 y = AX_HIDDEN_ROWS;
	u16 sum_x = 0u, sum_y = 0u;
	u8 count = 0u;
	while (rows != 0u) {
		if (rows & 1u) {
			u8 bits = b->clear_rows[y];
			u8 x = 0u;
			u8 pos = (u8)(y * AX_BOARD_W);
			while (bits != 0u) {
				if ((bits & 1u) && b->cells[(u8)(pos + x)] >= AX_RED &&
				    b->cells[(u8)(pos + x)] <= AX_PURPLE) {
					/* Sum actual cell centers, not the bounding-box midpoint. This puts
					 * the 16x16 effect over the visible center of irregular clear shapes. */
					sum_x = (u16)(sum_x + (u16)field_x * 8u + (u16)x * 16u + 8u);
					sum_y = (u16)(sum_y + (u16)AX_FIELD_Y * 8u +
					                (u16)(y - AX_HIDDEN_ROWS) * 16u + 8u);
					count++;
				}
				bits >>= 1u;
				x++;
			}
		}
		rows >>= 1u;
		y++;
	}
	if (count != 0u) {
		u16 cx = (u16)(sum_x / count);
		u16 cy = (u16)(sum_y / count);
		ax_attack_fx[player].source_x = (u8)(cx >= 8u ? cx - 8u : 0u);
		ax_attack_fx[player].source_y = (u8)(cy >= 8u ? cy - 8u : 0u);
	}
}

#if AX_PARTICLES_ENABLE
static void AX_ParticlesSpawnClearBoard(const AX_Board *b, u8 field_x)
{
	u16 rows = (u16)(b->clear_row_bits >> AX_HIDDEN_ROWS);
	u8 y = AX_HIDDEN_ROWS;
	while (rows != 0u) {
		if (rows & 1u) {
			u8 bits = b->clear_rows[y];
			u8 x = 0u;
			u8 rowpos = (u8)(y * AX_BOARD_W);
			while (bits != 0u) {
				if (bits & 1u) {
					u8 pos = (u8)(rowpos + x);
					u8 color = b->cells[pos];
					if (color >= AX_RED && color <= AX_PURPLE) {
						u8 mask = AX_ConnectionMask(b, pos, x, y, color);
						u8 px = (u8)((field_x + x * 2u) * 8u);
						u8 py = (u8)((AX_FIELD_Y + (y - AX_HIDDEN_ROWS) * 2u) * 8u);
						AX_ParticlesSpawnBlock(px, py,
							AX_ConnectedQuadTile(color, mask, 0u),
							AX_ConnectedQuadTile(color, mask, 1u),
							AX_ConnectedQuadTile(color, mask, 2u),
							AX_ConnectedQuadTile(color, mask, 3u));
					}
				}
				bits >>= 1u;
				x++;
			}
		}
		rows >>= 1u;
		y++;
	}
}

#endif

static void AX_ParticlesSpawnPendingClears(const AX_Match *m)
{
	u8 p;
	for (p = 0u; p < 2u; ++p) {
		const AX_Board *b = &m->board[p];
		if (b->phase != AX_PHASE_CLEAR) {
			ax_particle_clear_armed[p] = 1u;
			continue;
		}
		if (b->phase_timer <= 1u && ax_particle_clear_armed[p]) {
			u8 field_x = p ? AX_P2_X : AX_P1_X;
			AX_AttackFxCaptureClearCenter(b, p, field_x);
#if AX_PARTICLES_ENABLE
			AX_ParticlesSpawnClearBoard(b, field_x);
#endif
			ax_particle_clear_armed[p] = 0u;
		}
	}
}

static void AX_RestoreLogicalCell(const AX_Board *b, u8 field_x,
                                  s8 x, s8 y, u8 clear_flash)
{
	u8 vy, key;
	if (x < 0 || x >= (s8)AX_BOARD_W || y < (s8)AX_HIDDEN_ROWS || y >= (s8)AX_BOARD_H) return;
	vy = (u8)(y - (s8)AX_HIDDEN_ROWS);
	key = AX_CellVisualKey(b, (u8)((u8)y * AX_BOARD_W + (u8)x), (u8)x, (u8)y, clear_flash);
	/* This cell may currently contain pixels from the old active pair even if
	 * its settled visual key did not change, so restoration is unconditional. */
	AX_DrawBoardCellFromKey(field_x, (u8)x, vy, key);
}

static void AX_RestoreActiveFootprint(const AX_Board *b, u8 field_x,
                                      const AX_ActiveRenderState *p, u8 clear_flash)
{
	static const s8 dx[4] = {0, 1, 0, -1};
	static const s8 dy[4] = {-1, 0, 1, 0};
	s8 px, py, sx, sy;
	u8 r, half;
	if (!AX_ActiveIsActive(p)) return;
	px = AX_ActiveX(p);
	py = AX_ActiveY(p);
	r = AX_ActiveRotation(p);
	half = AX_ActiveHalfOffset(p);
	sx = (s8)(px + dx[r]);
	sy = (s8)(py + dy[r]);

	/* At a half-step a vertical pair covers three logical cells, not four;
	 * avoid restoring the shared middle row twice. Horizontal pairs really do
	 * cover four cells at the half-step. */
	if (r == 0u) {
		AX_RestoreLogicalCell(b, field_x, sx, sy, clear_flash);
		AX_RestoreLogicalCell(b, field_x, px, py, clear_flash);
		if (half) AX_RestoreLogicalCell(b, field_x, px, (s8)(py + 1), clear_flash);
	} else if (r == 2u) {
		AX_RestoreLogicalCell(b, field_x, px, py, clear_flash);
		AX_RestoreLogicalCell(b, field_x, sx, sy, clear_flash);
		if (half) AX_RestoreLogicalCell(b, field_x, sx, (s8)(sy + 1), clear_flash);
	} else {
		AX_RestoreLogicalCell(b, field_x, px, py, clear_flash);
		AX_RestoreLogicalCell(b, field_x, sx, sy, clear_flash);
		if (half) {
			AX_RestoreLogicalCell(b, field_x, px, (s8)(py + 1), clear_flash);
			AX_RestoreLogicalCell(b, field_x, sx, (s8)(sy + 1), clear_flash);
		}
	}
}


static void AX_DrawActivePiece(u8 tx, u8 ty, u8 color, u8 visual_state, u8 pivot_blink)
{
	if (visual_state == AX_PAIR_VIS_LAND) AX_DrawAnimPiece(tx, ty, color, AX_ANIM_SQUISH);
	else if (pivot_blink) AX_DrawAnimPiece(tx, ty, color, AX_ANIM_HIGHLIGHT);
	else if (visual_state == AX_PAIR_VIS_STRETCH) AX_DrawAnimPiece(tx, ty, color, AX_ANIM_STRETCH);
	else AX_DrawConnectedPiece(tx, ty, color, 0u);
}

static void AX_DrawActivePivot(const AX_ActiveRenderState *p, u8 field_x)
{
	s8 px, py;
	u8 half, visual;
	if (!AX_ActiveIsActive(p)) return;
	px = AX_ActiveX(p);
	py = AX_ActiveY(p);
	if (py < (s8)AX_HIDDEN_ROWS) return;
	half = AX_ActiveHalfOffset(p);
	visual = AX_ActiveVisualState(p);
	AX_DrawActivePiece((u8)(field_x + (u8)px * 2u),
		(u8)(AX_FIELD_Y + (u8)(py - AX_HIDDEN_ROWS) * 2u + half),
		AX_ActiveMainColor(p), visual, AX_ActiveBlink(p));
}

static void AX_DrawActivePair(const AX_ActiveRenderState *p, u8 field_x)
{
	static const s8 dx[4] = {0, 1, 0, -1};
	static const s8 dy[4] = {-1, 0, 1, 0};
	s8 px, py, sx, sy;
	u8 r, half, visual;
	if (!AX_ActiveIsActive(p)) return;
	px = AX_ActiveX(p);
	py = AX_ActiveY(p);
	r = AX_ActiveRotation(p);
	half = AX_ActiveHalfOffset(p);
	visual = AX_ActiveVisualState(p);
	sx = (s8)(px + dx[r]);
	sy = (s8)(py + dy[r]);
	if (py >= (s8)AX_HIDDEN_ROWS)
		AX_DrawActivePiece((u8)(field_x + (u8)px * 2u),
			(u8)(AX_FIELD_Y + (u8)(py - AX_HIDDEN_ROWS) * 2u + half),
			AX_ActiveMainColor(p), visual, AX_ActiveBlink(p));
	if (sy >= (s8)AX_HIDDEN_ROWS)
		AX_DrawActivePiece((u8)(field_x + (u8)sx * 2u),
			(u8)(AX_FIELD_Y + (u8)(sy - AX_HIDDEN_ROWS) * 2u + half),
			AX_ActiveSatelliteColor(p), visual, 0u);
}

/* Redraw only cells represented by the resolver animation mask. Clear flashes
 * and gravity stretch/squish transitions change no other settled visuals, so
 * this replaces the former 72-cell full scan at every animation boundary. */
static void AX_RenderMaskedCells(const AX_Board *b, u8 field_x, u8 clear_flash)
{
	u16 rows = (u16)(b->clear_row_bits >> AX_HIDDEN_ROWS);
	u8 y = AX_HIDDEN_ROWS;
	while (rows != 0u) {
		if (rows & 1u) {
			u8 bits = b->clear_rows[y];
			u8 x = 0u;
			u8 pos = (u8)(y * AX_BOARD_W);
			while (bits != 0u) {
				if (bits & 1u) {
					u8 key = AX_CellVisualKey(b, (u8)(pos + x), x, y, clear_flash);
					AX_DrawBoardCellFromKey(field_x, x, (u8)(y - AX_HIDDEN_ROWS), key);
				}
				bits >>= 1;
				x++;
			}
		}
		rows >>= 1;
		y++;
	}
}

/* Landing lasts eight video ticks, rendered as four two-frame poses:
 * squish -> normal -> squish -> normal. The gameplay state remains LAND for
 * the whole interval, so this costs no extra AX_FallingPair state/RAM. */
static u8 AX_LandingVisualState(const AX_FallingPair *pair)
{
#if AX_LAND_DOUBLE_JIGGLE
	u8 phase;
	if (pair->visual_state != AX_PAIR_VIS_LAND) return pair->visual_state;
	if (pair->visual_timer == 0u) return AX_PAIR_VIS_NORMAL;
	phase = (u8)((pair->visual_timer - 1u) >> 1u);
	return (phase & 1u) ? AX_PAIR_VIS_LAND : AX_PAIR_VIS_NORMAL;
#else
	/* Diagnostic A/B: preserve the exact eight-tick LAND gameplay delay but
	 * render the pre-Pass-2p single compressed pose for the whole interval.
	 * This removes the three extra active-footprint restore/redraw transitions
	 * introduced by squish->normal->squish->normal. */
	return pair->visual_state;
#endif
}

static void AX_RenderBoard(AX_Board *b, u8 player, u8 field_x, u8 frame)
{
	AX_ActiveRenderState cur;
	u8 active_changed, blink_only;
	u8 visual_token = AX_BoardVisualToken(b);
	u8 revision_changed = (u8)(ax_board_revision_cache[player] != b->render_revision);
	u8 token_changed = (u8)(ax_board_visual_token_cache[player] != visual_token);
	u8 full_scan = ax_board_force_full[player];
	u8 partial_scan = (u8)(revision_changed && !full_scan);
	u8 mask_scan = (u8)(token_changed && !full_scan &&
	                         (b->phase == AX_PHASE_CLEAR || b->phase == AX_PHASE_GRAVITY));
	u8 board_redraw = (u8)(full_scan || partial_scan || mask_scan);
	u8 clear_flash = (u8)(b->phase == AX_PHASE_CLEAR && (visual_token & 1u));

	if (b->phase == AX_PHASE_FALLING && b->pair.active) {
		u8 visual = AX_LandingVisualState(&b->pair);
		/* Preserve the original rapid four-on/four-off planetary blink throughout
		 * the controllable fall. Do not gate it on the normal half-step pose: that
		 * produced a few staccato flashes followed by a long pause during STRETCH.
		 * LAND keeps its explicit squash/rebound sequence. */
		u8 blink = (u8)(b->pair.visual_state != AX_PAIR_VIS_LAND && ((frame & 7u) < 4u));
		cur.geometry = (u16)(AX_ACTIVE_GEOM_ACTIVE |
			((u16)(u8)b->pair.x << 1) | ((u16)(u8)b->pair.y << 4) |
			((u16)(b->pair.rotation & 3u) << 8) | ((u16)(b->pair.half_offset & 1u) << 10));
		cur.appearance = (u16)((visual & 3u) |
			((u16)(b->pair.main_color & 7u) << 2) |
			((u16)(b->pair.satellite_color & 7u) << 5) | ((u16)blink << 8));
	}
	else {
		cur.geometry = 0u;
		cur.appearance = 0u;
	}
	{
		u16 geom_diff = (u16)(cur.geometry ^ ax_active_cache[player].geometry);
		u16 app_diff = (u16)(cur.appearance ^ ax_active_cache[player].appearance);
		active_changed = (u8)((geom_diff | app_diff) != 0u);
		blink_only = (u8)(active_changed && geom_diff == 0u && app_diff == AX_ACTIVE_APP_BLINK);
	}

	/* Blink changes are opaque, position-preserving pivot redraws. They do not
	 * need a footprint restore or satellite redraw. */
	if (blink_only && !board_redraw) {
		AX_DrawActivePivot(&cur, field_x);
		ax_active_cache[player] = cur;
		return;
	}

	/* Always erase/restore the OLD active footprint when its non-blink state
	 * changes, even if the settled board is also dirty. */
	if (active_changed && !blink_only)
		AX_RestoreActiveFootprint(b, field_x, &ax_active_cache[player], clear_flash);

	if (full_scan) {
		u8 vy, x;
		u8 pos = (u8)(AX_HIDDEN_ROWS * AX_BOARD_W);
		for (vy = 0u; vy < AX_VISIBLE_H; ++vy) {
			u8 iy = (u8)(vy + AX_HIDDEN_ROWS);
			for (x = 0u; x < AX_BOARD_W; ++x, ++pos) {
				u8 key = AX_CellVisualKey(b, pos, x, iy, clear_flash);
				AX_DrawBoardCellFromKey(field_x, x, vy, key);
			}
		}
	}
	else if (partial_scan) {
		u16 rows = (u16)(b->render_dirty_row_bits >> AX_HIDDEN_ROWS);
		u8 iy = AX_HIDDEN_ROWS;
		/* Skip untouched rows as well as untouched cells. Most resolver steps
		 * dirty only one or two rows. */
		while (rows != 0u) {
			if (rows & 1u) {
				u8 bits = b->render_dirty_rows[iy];
				u8 x = 0u;
				u8 pos = (u8)(iy * AX_BOARD_W);
				while (bits != 0u) {
					if (bits & 1u) {
						u8 key = AX_CellVisualKey(b, (u8)(pos + x), x, iy, clear_flash);
						AX_DrawBoardCellFromKey(field_x, x, (u8)(iy - AX_HIDDEN_ROWS), key);
					}
					bits >>= 1;
					x++;
				}
			}
			rows >>= 1;
			iy++;
		}
	}


	/* A content revision and an animation-token transition may happen on the
	 * same frame (for example hard garbage degrading as a clear begins). Dirty
	 * rows repair the content changes; the sparse mask pass still has to apply
	 * the new flash/stretch state to all animated cells. */
	if (mask_scan) AX_RenderMaskedCells(b, field_x, clear_flash);

	if (board_redraw) {
		if (full_scan || partial_scan) {
			u16 rows = b->render_dirty_row_bits;
			u8 y = 0u;
			/* Sparse clear avoids a 15-byte memset after one-cell updates. */
			while (rows != 0u) {
				if (rows & 1u) b->render_dirty_rows[y] = 0u;
				rows >>= 1;
				y++;
			}
			b->render_dirty_row_bits = 0u;
			ax_board_revision_cache[player] = b->render_revision;
		}
		if (full_scan || token_changed) ax_board_visual_token_cache[player] = visual_token;
		ax_board_force_full[player] = 0u;
	}

	/* A settled-field redraw can overwrite the active pair, so overlay it again
	 * after any board redraw even when the pair itself did not move. */
	if (active_changed || board_redraw) AX_DrawActivePair(&cur, field_x);
	ax_active_cache[player] = cur;
}

static void AX_DrawPreviewPiece(u8 tx, u8 ty, u8 color)
{
	u8 base;
	if (color < AX_RED || color > AX_PURPLE) return;
	base = (u8)(AX_TILE_PREVIEW_BASE + (color - AX_RED) * AX_TILE_PREVIEW_STRIDE);
	AX_DrawFourTiles(tx, ty, base, (u8)(base + 1u), (u8)(base + 2u), (u8)(base + 3u));
}

static void AX_DrawPreviewPairVertical(u8 tx, u8 ty, u8 main_color, u8 satellite_color)
{
	/* Each player owns one two-tile-wide half of the center pillar. A pair is
	 * therefore shown vertically: main on top, satellite directly below. */
	AX_DrawPreviewPiece(tx, ty, main_color);
	AX_DrawPreviewPiece(tx, (u8)(ty + 2u), satellite_color);
}

static void AX_DrawTitleGraphics(void)
{
	/* Simple decorative title art using existing connected-piece graphics,
	 * keeping ROM/tile usage unchanged while improving the presentation. */
	AX_DrawConnectedPiece(2u, 3u, AX_RED, 0u);
	AX_DrawConnectedPiece(4u, 5u, AX_BLUE, 0u);
	AX_DrawConnectedPiece(22u, 3u, AX_GREEN, 0u);
	AX_DrawConnectedPiece(24u, 5u, AX_ORANGE, 0u);
	AX_DrawConnectedPiece(13u, 6u, AX_PURPLE, 0u);
	AX_DrawConnectedPiece(8u, 16u, AX_GREEN, 0u);
	AX_DrawConnectedPiece(20u, 16u, AX_BLUE, 0u);
	AX_DrawText(7u, 8u, "MATCH FOUR");
	AX_DrawText(9u, 9u, "BATTLE");
}

static u8 AX_CenterBackgroundLoad(u8 y, u8 xoff)
{
	if (y < AX_CENTER_BG_PILLAR_Y0) return (u8)RAM_TILES_COUNT;
	return AX_PGM_U8(&ax_center_bg_flash[ax_center_bg_theme]
	                 [(u8)((y - AX_CENTER_BG_PILLAR_Y0) * AX_CENTER_W + xoff)]);
}

static void AX_RestoreCenterSpan(u8 y, u8 xoff, u8 count)
{
	u8 i;
	if (y < AX_CENTER_BG_Y0 || y > AX_CENTER_BG_Y1 || xoff >= AX_CENTER_W) return;
	if ((u8)(xoff + count) > AX_CENTER_W) count = (u8)(AX_CENTER_W - xoff);
	for (i = 0u; i < count; ++i)
		vram[(u16)y * VRAM_TILES_H + AX_CENTER_X + xoff + i] =
			AX_CenterBackgroundLoad(y, (u8)(xoff + i));
}

static u8 AX_AttackFxOwnCounterPx(u8 player)
{
	return (u8)((player ? 18u : 8u) * 8u - 4u);
}

static u8 AX_AttackFxEnemyCounterPx(u8 player)
{
	return (u8)((player ? 8u : 18u) * 8u - 4u);
}

static u8 AX_AttackFxLerpCoord(u8 from, u8 to, u8 step)
{
	s16 delta = (s16)to - (s16)from;
	s16 v = (s16)from + (s16)((delta * step) >> 5u);
	if (v < 0) return 0u;
	if (v > 255) return 255u;
	return (u8)v;
}

static u8 AX_AttackFxArcY(u8 from_y, u8 to_y, u8 step)
{
	s16 y = AX_AttackFxLerpCoord(from_y, to_y, step);
	u8 arc = (u8)(((u16)step * (AX_ATTACK_FX_TRAVEL_STEPS - step) * AX_ATTACK_FX_ARC_NUM) >> AX_ATTACK_FX_ARC_SHIFT);
	/* Clears launch upward into a pronounced arc toward the HUD. A counter-send
	 * second leg begins and ends at the top HUD, so bow that leg downward into
	 * the visible field instead of sending the sprite off-screen. */
	if (from_y <= 8u && to_y <= 8u) y += arc;
	else y -= arc;
	if (y < 0) y = 0;
	if (y > (s16)(AX_VRAM_H * 8u - 16u)) y = (s16)(AX_VRAM_H * 8u - 16u);
	return (u8)y;
}

static void AX_AttackFxStartIfNeeded(const AX_Match *m, u8 player)
{
	AX_AttackFxState *fx = &ax_attack_fx[player];
	u8 event = m->board[player].attack_fx_event;
	if (fx->event == event) return;
	fx->event = event;
	fx->route = (u8)(event & AX_ATTACK_FX_ROUTE_MASK);
	fx->phase = AX_ATTACK_FX_PHASE_FIRST;
	fx->step = 0u;
	fx->hold = 0u;
	fx->active = (u8)(fx->route != AX_ATTACK_FX_NONE);
}

static void AX_AttackFxDrawOne(const AX_Match *m, u8 player, u8 draw)
{
	AX_AttackFxState *fx = &ax_attack_fx[player];
	u8 from_x, from_y, to_x, to_y, x, y;

	AX_AttackFxStartIfNeeded(m, player);
	if (!fx->active) return;

	if (fx->phase == AX_ATTACK_FX_PHASE_HOLD) {
		x = AX_AttackFxOwnCounterPx(player);
		y = 0u;
	}
	else {
		if (fx->phase == AX_ATTACK_FX_PHASE_SECOND) {
			from_x = AX_AttackFxOwnCounterPx(player);
			from_y = 0u;
			to_x = AX_AttackFxEnemyCounterPx(player);
			to_y = 0u;
		}
		else {
			from_x = fx->source_x;
			from_y = fx->source_y;
			to_x = (fx->route == AX_ATTACK_FX_DIRECT) ?
			       AX_AttackFxEnemyCounterPx(player) : AX_AttackFxOwnCounterPx(player);
			to_y = 0u;
		}
		x = AX_AttackFxLerpCoord(from_x, to_x, fx->step);
		y = AX_AttackFxArcY(from_y, to_y, fx->step);
	}

	/* 16x16 two-frame metasprite, with unrestricted pixel alignment. One fully
	 * unaligned footprint can touch at most 3x3 background tiles. Since player
	 * ownership alternates by video-frame parity, nine compositor RAM tiles are
	 * sufficient and the same four hardware sprites serve both players. */
	if (draw) {
		u8 frame = (u8)((fx->step >> 2u) & 1u);
		u8 tile = (u8)(AX_TILE_ATTACK_ORB_BASE + frame * AX_TILE_ATTACK_ORB_TILES_PER_FRAME);
		/* Quantize only the displayed orb.  Aligned 8x8 quadrants never overlap
		 * background cells, so the AVR fast path needs exactly four compositor
		 * tiles instead of the old arbitrary-position 3x3 footprint. */
		x = AX_AttackFxSnapCoord(x);
		y = AX_AttackFxSnapCoord(y);
		ax_compositor_dirty = 1u;
		AX_BlitAttackOrbAligned(tile, x, y);
	}

	if (fx->phase == AX_ATTACK_FX_PHASE_HOLD) {
		if (++fx->hold >= AX_ATTACK_FX_HOLD_FRAMES) {
			fx->phase = AX_ATTACK_FX_PHASE_SECOND;
			fx->step = 0u;
		}
		return;
	}

	if (fx->step < AX_ATTACK_FX_TRAVEL_STEPS) fx->step++;
	else {
		if (fx->phase == AX_ATTACK_FX_PHASE_FIRST && fx->route == AX_ATTACK_FX_COUNTER_SEND) {
			fx->phase = AX_ATTACK_FX_PHASE_HOLD;
			fx->hold = 0u;
		}
		else fx->active = 0u;
	}
}

static void AX_DrawAttackFx(const AX_Match *m)
{
	u8 draw_player = (u8)(m->frame & 1u);
	/* Attacks are rare compared with ordinary falling frames. If neither FX
	 * state nor event serial is active, do not invoke the compositor at all. */
	if (!ax_attack_fx[0].active && !ax_attack_fx[1].active &&
	    ax_attack_fx[0].event == m->board[0].attack_fx_event &&
	    ax_attack_fx[1].event == m->board[1].attack_fx_event) return;

	/* Both FX state machines advance every video tick, but only the parity owner
	 * is manually blitted. P1 is visible on even frames and P2 on odd frames. */
	AX_AttackFxDrawOne(m, 0u, (u8)(draw_player == 0u));
	AX_AttackFxDrawOne(m, 1u, (u8)(draw_player == 1u));
}

static void AX_ClearCenter(void)
{
	u8 y;
	for (y = AX_CENTER_BG_Y0; y <= AX_CENTER_BG_Y1; ++y)
		AX_RestoreCenterSpan(y, 0u, AX_CENTER_W);
}

static void AX_DrawCenterQueue(const AX_Match *m)
{
	u8 player, lookahead, a, s;
	u8 queue_live = (u8)(ax_center_state == AX_CENTER_QUEUE && ax_center_seed == m->seed);
	u8 changed0 = (u8)(!queue_live || ax_center_pair_index[0] != m->board[0].pair_index);
	u8 changed1 = (u8)(!queue_live || ax_center_pair_index[1] != m->board[1].pair_index);

	if (!changed0 && !changed1) return;
	if (ax_center_state == AX_CENTER_PAUSE) {
		/* The pause selector briefly occupies x=12, the right half of P1 column 5.
		 * Force one settled-field redraw when gameplay resumes to repair it. */
		ax_board_force_full[0] = 1u;
	}
	/* While the queue is already visible, each player's preview owns an opaque
	 * 2x8-tile rectangle (x=13..14 or 15..16, y=1..8). A newly spawned pair can
	 * therefore replace only that player's rectangle in place. The old path
	 * restored all 72 center-background cells and redrew both players, turning a
	 * one-player spawn into 104 VRAM writes. This common path now needs only the
	 * 16 tile writes for the changed player's four preview amoebas. */
	if (!queue_live && ax_center_state != AX_CENTER_CLEAN) AX_ClearCenter();

	/* NEXT is player-local, because one side can be resolving a chain while the
	 * other has already spawned another pair. Left two tiles are P1; right two
	 * are P2. For each player the upper two amoebas are the next pair and the
	 * lower two are the pair after that. */
	for (player = 0u; player < 2u; ++player) {
		u8 changed = player ? changed1 : changed0;
		u8 tx;
		if (!changed) continue;
		tx = (u8)(AX_CENTER_X + player * 2u);
		for (lookahead = 0u; lookahead < 2u; ++lookahead) {
			/* Top preview: y=1/3. Bottom preview: y=5/7. Together these
			 * four opaque metatiles replace the player's complete old queue. */
			u8 ty = lookahead ? 5u : 1u;
			AX_BoardPairColors(m->seed,
			                   (u16)(m->board[player].pair_index + lookahead), &a, &s);
			AX_DrawPreviewPairVertical(tx, ty, a, s);
		}
		ax_center_pair_index[player] = m->board[player].pair_index;
	}
	ax_center_seed = m->seed;
	ax_center_state = AX_CENTER_QUEUE;
}

static void AX_DrawFrame(u8 x,u8 y,u8 width,u8 height)
{
	u8 dx,dy;
	u8 base=(u8)(AX_TILE_WELL_BASE+4u);
	for (dy=0u; dy<height; ++dy)
		for (dx=0u; dx<width; ++dx) {
			u8 tile=AX_TILE_BLANK;
			u8 side=(u8)(dx==0u || dx==width-1u), edge=(u8)(dy==0u || dy==height-1u);
			if (side && edge) tile=(u8)(base+2u+(dx!=0u)+(dy!=0u)*2u);
			else if (side) tile=(u8)(base+1u);
			else if (edge) tile=base;
			AX_PutTile((u8)(x+dx),(u8)(y+dy),tile);
		}
}

static void AX_DrawPauseCenter(u8 pause_selected)
{
	u8 owner=(u8)(pause_selected>>1), selection=(u8)(pause_selected&1u);
	u8 x=(u8)((owner?AX_P2_X:AX_P1_X)+1u);
	if (ax_center_state == AX_CENTER_PAUSE && ax_center_pause_sel == pause_selected) return;
	if (ax_center_state != AX_CENTER_CLEAN) AX_ClearCenter();
	AX_DrawFrame(x,9u,10u,10u);
	AX_DrawText((u8)(x+2u),11u,"PAUSED");
	AX_DrawText((u8)(x+3u),14u,"BACK");
	AX_DrawText((u8)(x+3u),16u,"QUIT");
	AX_PutTile((u8)(x+1u),(u8)(14u+selection*2u),AX_TILE_ARROW);
	ax_center_pause_sel = pause_selected;
	ax_center_state = AX_CENTER_PAUSE;
}

static void AX_DrawResultCenter(const AX_Match *m, u8 selected)
{
	if (ax_center_state == AX_CENTER_RESULT) {
		if(ax_center_pause_sel!=selected) {
			AX_PutTile(10u,(u8)(16u+ax_center_pause_sel*2u),AX_TILE_BLANK);
			AX_PutTile(10u,(u8)(16u+selected*2u),AX_TILE_ARROW);
			ax_center_pause_sel=selected;
		}
		return;
	}
	if (ax_center_state != AX_CENTER_CLEAN) AX_ClearCenter();
	AX_DrawFrame(9u,10u,12u,11u);
	if (m->winner == AX_WINNER_DRAW) AX_DrawText(12u, 13u, "DRAW");
	else if (m->winner == 0u) AX_DrawText(12u, 13u, "P1 WIN");
	else AX_DrawText(12u, 13u, "P2 WIN");
	AX_DrawText(11u, 16u, "CONTINUE");
	AX_DrawText(11u, 18u, "QUIT");
	AX_PutTile(10u,(u8)(16u+selected*2u),AX_TILE_ARROW);
	ax_center_pause_sel=selected;
	ax_center_state = AX_CENTER_RESULT;
}

static void AX_DrawGarbageCount(u8 player, u16 count)
{
	u8 x = player ? 20u : 10u;
	if (count > 99u) count = 99u;
	AX_DrawTwoDigits(x, 0u, (u8)count);
}

static void AX_DrawHud(const AX_Match *m)
{
	u8 player;
	for (player = 0u; player < 2u; ++player) {
		const AX_Board *b = &m->board[player];
		/* Keep the top strip deliberately sparse: only the incoming-garbage
		 * counters live there. Score is still maintained by gameplay for results
		 * and attack calculation, but no longer consumes top-row tiles or renderer
		 * cache RAM. */
		if (ax_hud_garbage[player] != b->pending_garbage) {
			AX_DrawGarbageCount(player, b->pending_garbage);
			ax_hud_garbage[player] = b->pending_garbage;
		}
		if (ax_hud_chain[player] != b->chain_step) {
			u8 xoff = player ? 2u : 0u;
			AX_RestoreCenterSpan(12u, xoff, 2u);
			if (b->chain_step > 1u) {
				AX_DrawText((u8)(AX_CENTER_X + xoff), 12u, "X");
				AX_DrawLastDigit((u8)(AX_CENTER_X + xoff + 1u), 12u, b->chain_step);
			}
			ax_hud_chain[player] = b->chain_step;
		}
	}
}

static void AX_RenderCommon(AX_Match *m)
{
	AX_RenderBoard(&m->board[0], 0u, AX_P1_X, m->frame);
	AX_RenderBoard(&m->board[1], 1u, AX_P2_X, m->frame);
	AX_DrawHud(m);
}

static void AX_ResetRenderCaches(void)
{
	u8 p;
	for (p = 0u; p < 2u; ++p) {
		ax_active_cache[p].geometry = 0u;
		ax_active_cache[p].appearance = 0u;
		ax_hud_garbage[p] = 0xffffu;
		ax_hud_chain[p] = 0xffu;
		ax_board_revision_cache[p] = 0u;
		ax_board_visual_token_cache[p] = 0u;
		ax_board_force_full[p] = 1u;
		ax_attack_fx[p].event = 0u;
		ax_attack_fx[p].route = AX_ATTACK_FX_NONE;
		ax_attack_fx[p].phase = AX_ATTACK_FX_PHASE_FIRST;
		ax_attack_fx[p].step = 0u;
		ax_attack_fx[p].hold = 0u;
		ax_attack_fx[p].active = 0u;
		ax_attack_fx[p].source_x = (u8)((p ? 25u : 4u) * 8u);
		ax_attack_fx[p].source_y = 0u;
	}
	ax_center_state = AX_CENTER_INVALID;
	ax_center_pair_index[0] = 0xffffu;
	ax_center_pair_index[1] = 0xffffu;
	ax_center_seed = 0xffffffffUL;
	ax_center_pause_sel = 0xffu;
	AX_ParticlesReset();
}

void AX_RenderInit(void)
{
	SetTileTable(amoebax_tiles);
	SetSpritesTileBank(0u, amoebax_tiles);
	SetUserRamTilesCount(AX_SD_BG_USER_TILES);
	/* SetUserRamTilesCount() supplies the requested count; one real restore is
	 * required to make it the active compositor boundary before gameplay. */
	RestoreBackground();
	ax_compositor_dirty = 0u;
	ClearVram();
	AX_ResetRenderCaches();
	ax_title_drawn = 0u;
}

void AX_RenderBeginMatch(u8 theme)
{
	u8 x, y;
	/* Load the selected stage's 15 tile pixels and 30x26 map from the packrom
	 * dependency. If the UZE/SD image is unavailable, retain a clean black
	 * fallback so gameplay remains usable. */
	if (theme >= AX_SD_BG_THEME_COUNT) theme = 0u;
	ax_center_bg_theme = theme;
	/* Restore any temporary orb compositor tiles before replacing background
	 * pixels. SetUserRamTilesCount() remains a one-time mode configuration. */
	AX_BeginVideoFrame();
	if (!AX_SDLoadBackground(theme))
		ClearVram();

	/* The supplied backgrounds are authored around the original 6-cell wells:
	 * 1-tile outer border, 12-tile P1 well, 4-tile center, 12-tile P2 well,
	 * 1-tile outer border. Vertically row 0 and row 25 remain the artwork. */
	for (y = AX_FIELD_Y; y < 25u; y = (u8)(y + 2u)) {
		for (x = AX_P1_X; x < AX_P1_X + 12u; x = (u8)(x + 2u)) AX_ClearMetatile(x, y);
		for (x = AX_P2_X; x < AX_P2_X + 12u; x = (u8)(x + 2u)) AX_ClearMetatile(x, y);
	}
	AX_PutTile(8u, 0u, AX_TILE_GARBAGE_ICON);
	AX_DrawText(9u, 0u, "X");
	AX_PutTile(18u, 0u, AX_TILE_GARBAGE_ICON);
	AX_DrawText(19u, 0u, "X");
	AX_ResetRenderCaches();
#if AX_PARTICLES_ENABLE
	ax_particle_rng = (u16)(AX_PARTICLE_RNG_FALLBACK ^ ((u16)theme << 8u) ^ theme);
	if (ax_particle_rng == 0u) ax_particle_rng = AX_PARTICLE_RNG_FALLBACK;
#endif
	ax_center_state = AX_CENTER_CLEAN;
	ax_title_drawn = 0u;
}

void AX_RenderTitle(u8 selected, u8 ai_level)
{
	u8 old_sel;
	if (ax_title_drawn && ax_title_sel_cache == selected && ax_title_ai_cache == ai_level) return;
	AX_BeginVideoFrame();
	if (!ax_title_drawn) {
		ClearVram();
		AX_ResetRenderCaches();
		AX_DrawText(11u, 4u, "AMOEBAX");
		AX_DrawTitleGraphics();
		AX_DrawFrame(6u,10u,21u,8u);
		AX_DrawFrame(3u,20u,24u,5u);
#if AX_NET
		AX_DrawText(10u,12u,"VERSUS");
		AX_DrawText(10u,15u,"UZENET");
#else
		AX_DrawText(10u, 12u, "SINGLE");
		AX_DrawText(10u, 15u, "VERSUS");
#endif
		AX_DrawText(5u, 21u, "A START");
		AX_DrawText(4u, 23u, "MOUSE OR PAD");
		ax_title_sel_cache = 0xffu;
		ax_title_ai_cache = 0xffu;
	}

	old_sel = ax_title_sel_cache;
	if (old_sel != selected) {
		if (old_sel < 2u) AX_PutTile(8u, (u8)(12u + old_sel * 3u), AX_TILE_BLANK);
		AX_PutTile(8u, (u8)(12u + selected * 3u), AX_TILE_ARROW);
		/* CPU level is only visible for SINGLE; erase just that four-tile field
		 * instead of clearing/redrawing the entire 780-tile title screen. */
		if (selected != 0u) {
			u8 x;
			for (x = 20u; x < 25u; ++x) AX_PutTile(x, 12u, AX_TILE_BLANK);
		}
	}
	if (!AX_NET && selected == 0u && (old_sel != selected || ax_title_ai_cache != ai_level)) {
		AX_DrawText(20u, 12u, "CPU");
		AX_DrawLastDigit(24u, 12u, ai_level);
	}
	ax_title_sel_cache = selected;
	ax_title_ai_cache = ai_level;
	ax_title_drawn = 1u;
}

#if AX_NET
static u8 ax_net_rev_cache;
void AX_RenderNetworkStatus(u8 phase)
{
	u8 rev = AX_NetworkStatusRev();
	const char *st;
	if(ax_title_drawn==2u && ax_title_sel_cache==phase && ax_net_rev_cache==rev) return;
	AX_BeginVideoFrame();ClearVram();
	AX_DrawFrame(3u,7u,24u,13u);
	AX_DrawText(11u,9u,"UZENET");
	st = AX_NetworkStatusText();
	if(st) {
		u8 x = 5u, y = 11u;
		while(*st) {
			char c = *st++;
			if(c == '\n') {
				if(y >= 13u) break;
				y = (u8)(y + 2u);
				x = 5u;
				continue;
			}
			if(x < 25u) AX_PutTile(x++, y, AX_FontTile(c));
		}
	} else {
		AX_DrawText(5u,12u,phase==AX_NETWORK_ERROR?"CONNECTION STOPPED":
		            (phase==AX_NETWORK_ENTER?"ENTERING FIRMWARE":"WAITING FOR PLAYER"));
	}
	if(phase==AX_NETWORK_ERROR) {
		AX_DrawText(10u,15u,"ERR");
		AX_DrawTwoDigits(14u,15u,AX_NetworkError());
	}
	AX_DrawText(5u,17u,"B CANCEL");
	ax_title_drawn=2u;ax_title_sel_cache=phase;ax_net_rev_cache=rev;
}
#endif



#if AX_CPU_TIMING_DIAG
void AX_RenderCpuTimingFault(u8 phase, u8 late, u8 guard_lines, u8 frame,
                             u8 last_ai_phase, u8 last_ai_detail, u8 last_ai_extra)
{
	while (frame >= 100u) frame = (u8)(frame - 100u);
	ClearVram();
	AX_DrawText(7u, 3u, "CPU OVERRUN");
	/* Keep the profiler cheap in flash: phase IDs are the constants from
	 * amoebax_timing.h, printed as decimal rather than carrying a string table
	 * for every internal AI phase. */
	AX_DrawText(4u, 6u, "PH");
	AX_DrawTwoDigits(8u, 6u, phase);
	AX_DrawText(13u, 6u, "LAST");
	AX_DrawTwoDigits(19u, 6u, last_ai_phase);
	AX_DrawText(4u, 10u, "CAND");
	AX_DrawTwoDigits(10u, 10u, last_ai_detail);
	AX_DrawText(14u, 10u, "EX");
	AX_DrawTwoDigits(18u, 10u, last_ai_extra);
	AX_DrawText(4u, 14u, "GUARD");
	AX_DrawTwoDigits(11u, 14u, guard_lines);
	AX_DrawText(15u, 14u, "LATE");
	AX_DrawTwoDigits(21u, 14u, late);
	AX_DrawText(4u, 18u, "FRAME");
	AX_DrawTwoDigits(11u, 18u, frame);
}
#endif

#if AX_RAMTILE_DIAG
static void AX_DrawHexByte(u8 x, u8 y, u8 v)
{
	u8 hi=(u8)(v>>4), lo=(u8)(v&15u);
	char hc, lc;
	if(hi<10u) hc=(char)('0'+(char)hi);
	else hc=(char)('A'+(char)(hi-10u));
	if(lo<10u) lc=(char)('0'+(char)lo);
	else lc=(char)('A'+(char)(lo-10u));
	AX_PutTile(x,y,AX_FontTile(hc));
	AX_PutTile((u8)(x+1u),y,AX_FontTile(lc));
}

void AX_RenderRamTileFault(u8 stage, u8 front, u8 tile, u8 first_byte, u8 last_byte,
                           u8 old_byte, u8 new_byte, u8 count, u8 frame)
{
	/* Do not call AX_BeginVideoFrame() here: this screen is supposed to report
	 * the machine state at the first observation without running another
	 * RestoreBackground() first. ClearVram() makes the report ROM-font-only. */
	while(frame>=100u) frame=(u8)(frame-100u);
	ClearVram();
	AX_DrawText(6u, 3u, "RAM TILE WRITE");
	AX_DrawText(5u, 6u, "STAGE");
	switch (stage) {
	case 1u: AX_DrawText(12u, 6u, "START"); break;
	case 2u: AX_DrawText(12u, 6u, "TOP"); break;
	case 3u: AX_DrawText(12u, 6u, "INPUT"); break;
	case 4u: AX_DrawText(12u, 6u, "P1"); break;
	case 5u: AX_DrawText(12u, 6u, "P2"); break;
	case 6u: AX_DrawText(12u, 6u, "XFER"); break;
	case 7u: AX_DrawText(12u, 6u, "REND"); break;
	case 8u: AX_DrawText(12u, 6u, "SOUND"); break;
	case 9u: AX_DrawText(12u, 6u, "VSYNC"); break;
	case 10u: AX_DrawText(12u, 6u, "PLAN"); break;
	case 11u: AX_DrawText(12u, 6u, "STEER"); break;
	case 12u: AX_DrawText(12u, 6u, "DROP"); break;
	default: AX_DrawText(12u, 6u, "UNKNOWN"); break;
	}
	AX_DrawText(5u, 8u, "FRONT");
	if(front==0u) AX_DrawText(12u,8u,"TITLE");
	else if(front==1u) AX_DrawText(12u,8u,"COUNT");
	else AX_DrawText(12u,8u,"GAME");
	AX_DrawText(5u, 10u, "TILE");
	AX_DrawTwoDigits(12u,10u,tile);
	AX_DrawText(5u, 12u, "BYTE");
	AX_DrawTwoDigits(12u,12u,first_byte);
	AX_DrawText(15u,12u,"TO");
	AX_DrawTwoDigits(18u,12u,last_byte);
	AX_DrawText(5u, 14u, "COUNT");
	AX_DrawTwoDigits(12u,14u,count);
	AX_DrawText(5u, 16u, "OLD");
	AX_DrawHexByte(12u,16u,old_byte);
	AX_DrawText(16u,16u,"NEW");
	AX_DrawHexByte(20u,16u,new_byte);
	AX_DrawText(5u, 18u, "FRAME");
	AX_DrawTwoDigits(12u,18u,frame);
	AX_DrawText(3u, 22u, "POWER CYCLE AFTER TEST");
}
#endif

#if AX_STACK_DIAG
static void AX_DrawDec4(u8 x, u8 y, u16 v)
{
	u8 d;
	d = 0u; while (v >= 1000u) { v -= 1000u; d++; }
	AX_PutTile(x++, y, AX_FontTile((char)('0' + d)));
	d = 0u; while (v >= 100u) { v -= 100u; d++; }
	AX_PutTile(x++, y, AX_FontTile((char)('0' + d)));
	d = 0u; while (v >= 10u) { v -= 10u; d++; }
	AX_PutTile(x++, y, AX_FontTile((char)('0' + d)));
	AX_PutTile(x, y, AX_FontTile((char)('0' + (u8)v)));
}

void AX_RenderStackFault(u8 reason, u16 free_bytes, u8 frame)
{
	while (frame >= 100u) frame = (u8)(frame - 100u);
	ClearVram();
	if (reason == 0u) AX_DrawText(8u, 4u, "STACK LOW");
	else AX_DrawText(6u, 4u, "RAM TILE 7 WRITE");
	AX_DrawText(6u, 8u, "STACK FREE");
	AX_DrawDec4(17u, 8u, free_bytes);
	AX_DrawText(6u, 11u, "FRAME");
	AX_DrawTwoDigits(17u, 11u, frame);
	AX_DrawText(3u, 20u, "POWER CYCLE AFTER TEST");
}
#endif


#if AX_VIDEO_DIAG
static u16 AX_VideoDiagRamSignature(u8 tile)
{
	u8 i;
	u8 a = 0u, b = 0u;
	u8 *p = GetUserRamTile(tile);
	for (i = 0u; i < 64u; ++i) {
		a = (u8)(a + p[i]);
		b = (u8)(b + a);
	}
	return (u16)a | ((u16)b << 8u);
}

static void AX_VideoDiagDrawHex4(u8 x, u8 y, u16 v)
{
	u8 n;
	for (n = 0u; n < 4u; ++n) {
		u8 d = (u8)((v >> (12u - n * 4u)) & 15u);
		char c;
		if (d < 10u) c = (char)('0' + (char)d);
		else c = (char)('A' + (char)(d - 10u));
		AX_PutTile((u8)(x + n), y, AX_FontTile(c));
	}
}

static void AX_VideoDiagDrawHex2(u8 x, u8 y, u8 v)
{
	u8 d = (u8)(v >> 4u);
	char c = (d < 10u) ? (char)('0' + d) : (char)('A' + d - 10u);
	AX_PutTile(x, y, AX_FontTile(c));
	d = (u8)(v & 15u);
	c = (d < 10u) ? (char)('0' + d) : (char)('A' + d - 10u);
	AX_PutTile((u8)(x + 1u), y, AX_FontTile(c));
}

static void AX_VideoDiagStage(u8 stage)
{
	switch (stage) {
	case 1u: AX_DrawText(13u, 5u, "TOP"); break;
	case 2u: AX_DrawText(13u, 5u, "INPUT"); break;
	case 3u: AX_DrawText(13u, 5u, "GAME"); break;
	case 4u: AX_DrawText(13u, 5u, "REND"); break;
	case 5u: AX_DrawText(13u, 5u, "VSYNC"); break;
	default: AX_DrawText(13u, 5u, "UNKNOWN"); break;
	}
}

static void AX_RenderVideoRamFault(u8 stage, u16 expected, u16 actual, u8 frame, u8 trace)
{
	u8 i, first = 0xffu, last = 0u, count = 0u, zero_count = 0u;
	u8 expb = 0u, actb = 0u, shown = 0u;
	u8 offsets[16];
	u8 *ram = GetUserRamTile(AX_VIDEO_DIAG_TILE);
	for (i = 0u; i < 64u; ++i) {
		u8 e = AX_PGM_U8(&ax_video_diag_tile_bytes[ax_center_bg_theme][i]);
		u8 a = ram[i];
		if (e != a) {
			if (first == 0xffu) { first = i; expb = e; actb = a; }
			last = i;
			count++;
			if (a == 0u) zero_count++;
			if (shown < 16u) offsets[shown++] = i;
		}
	}
	while (frame >= 100u) frame = (u8)(frame - 100u);
	ClearVram();
	AX_DrawText(7u, 1u, "RAM PIXELS");
	AX_DrawText(3u, 3u, "STAGE");
	AX_VideoDiagStage(stage);
	AX_DrawText(3u, 5u, "TILE");
	AX_DrawTwoDigits(9u, 5u, AX_VIDEO_DIAG_TILE);
	AX_DrawText(13u, 5u, "COUNT");
	AX_DrawTwoDigits(20u, 5u, count);
	AX_DrawText(3u, 7u, "BYTE");
	AX_DrawTwoDigits(9u, 7u, first);
	AX_DrawText(12u, 7u, "TO");
	AX_DrawTwoDigits(15u, 7u, last);
	AX_DrawText(19u, 7u, "ZERO");
	AX_DrawTwoDigits(25u, 7u, zero_count);
	AX_DrawText(3u, 9u, "OFFSETS");
	for (i = 0u; i < shown && i < 8u; ++i)
		AX_VideoDiagDrawHex2((u8)(3u + i * 3u), 11u, offsets[i]);
	for (; i < shown; ++i)
		AX_VideoDiagDrawHex2((u8)(3u + (i - 8u) * 3u), 13u, offsets[i]);
	AX_DrawText(3u, 15u, "FIRST");
	AX_VideoDiagDrawHex2(10u, 15u, expb);
	AX_DrawText(14u, 15u, "TO");
	AX_VideoDiagDrawHex2(17u, 15u, actb);
#ifdef __AVR__
	AX_DrawText(3u, 17u, "U");
	AX_VideoDiagDrawHex2(5u, 17u, user_ram_tiles_c);
	AX_DrawText(9u, 17u, "F");
	AX_VideoDiagDrawHex2(11u, 17u, free_tile_index);
	AX_DrawText(15u, 17u, "T");
	AX_VideoDiagDrawHex2(17u, 17u, user_ram_tiles_c_tmp);
#endif
	AX_DrawText(3u, 19u, "SIG");
	AX_VideoDiagDrawHex4(8u, 19u, actual);
	AX_DrawText(15u, 19u, "FRAME");
	AX_DrawTwoDigits(22u, 19u, frame);
	AX_DrawText(3u, 23u, "POWER CYCLE AFTER TEST");
	(void)expected;
	(void)trace;
}

/* Pass 2ah intentionally watches only physical RAM tile 8.  Pass 2z/2aa
 * repeatedly identified that exact slot as the victim; keeping exact data for
 * all 15 tiles plus invariant VRAM references pushed the diagnostic over the
 * Uzebox ROM budget.  This retains the decisive byte-level trace at a fraction
 * of the flash cost and uses no snapshot SRAM. */
u8 AX_RenderVideoDiagCheck(u8 stage, u8 frame, u8 trace)
{
	u16 actual = AX_VideoDiagRamSignature(AX_VIDEO_DIAG_TILE);
	u16 expected = AX_PGM_U16(&ax_video_diag_tile_sig[ax_center_bg_theme]);
	if (actual != expected) {
		AX_RenderVideoRamFault(stage, expected, actual, frame, trace);
		return 1u;
	}
	return 0u;
}

#endif

void AX_RenderResetTitle(void)
{
	ax_title_drawn = 0u;
	ax_title_sel_cache = 0xffu;
	ax_title_ai_cache = 0xffu;
}

void AX_RenderCountdown(AX_Match *m, u8 number)
{
	AX_BeginVideoFrame();
	if (ax_center_state != AX_CENTER_CLEAN) AX_ClearCenter();
	AX_RenderCommon(m);
	AX_DrawFrame(12u,10u,6u,5u);
	if (number >= 1u && number <= 3u) {
		AX_DrawText(14u, 11u, " ");
		AX_DrawLastDigit(15u, 12u, number);
	} else {
		AX_DrawText(14u, 12u, "GO");
	}
	ax_center_state = AX_CENTER_COUNTDOWN;
}

void AX_RenderMatch(AX_Match *m, u8 paused, u8 pause_selected)
{
	AX_BeginVideoFrame();
	AX_ParticlesRestorePrevious();
	if (!paused) AX_ParticlesUpdate();
	if (!paused && (ax_center_state==AX_CENTER_PAUSE || ax_center_state==AX_CENTER_COUNTDOWN)) {
		ax_board_force_full[0]=ax_board_force_full[1]=1u;
		ax_active_cache[0].geometry=ax_active_cache[1].geometry=0u;
	}
	AX_RenderCommon(m);
	/* Pass 2bc adds two diagnostic-only coarse boundaries inside the renderer.
	 * They distinguish board/HUD work from center/particle-spawn work without
	 * putting a VSync read in every cell/particle hot loop. */
	AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_COMMON, 0u, 0u);
	AX_ParticlesSpawnPendingClears(m);
	if (paused) AX_DrawPauseCenter(pause_selected);
	else AX_DrawCenterQueue(m);
	AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_CENTER, 0u, 0u);
	AX_ParticlesDraw();
	AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_PARTICLES, 0u, 0u);
	AX_DrawAttackFx(m);
	AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_ATTACK, 0u, 0u);
}

void AX_RenderRoundEnd(AX_Match *m, u8 frame)
{
	u8 p, x, row;
	AX_BeginVideoFrame();
	AX_ParticlesRestorePrevious();
	AX_ParticlesUpdate();
	if (frame==0u) {
		AX_ParticlesRestorePrevious();
		AX_ParticlesReset();
		AX_RenderCommon(m);
		AX_ClearCenter();
		ax_center_state=AX_CENTER_INVALID;
		AX_DrawText(13u,11u,"END");
		for (p=0u; p<2u; ++p) {
			u8 tx=p?20u:4u;
			for (x=(p?AX_P2_X:AX_P1_X); x<(p?AX_P2_X:AX_P1_X)+12u; ++x)
				AX_PutTile(x,0u,AX_TILE_BLANK);
			AX_DrawText(tx,0u,m->winner==AX_WINNER_DRAW?"DRAW":
			            (m->winner==p?"WIN!":"LOSE"));
		}
	}
	/* Burst one losing row per three frames; the board model stays intact.
	 * A replay rebuilds both wells from the new match/background. */
	if (frame>=12u && frame<48u && (frame-12u)%3u==0u) {
		row=(u8)((frame-12u)/3u);
		for (p=0u; p<2u; ++p) {
			if (m->winner==p) continue;
			for (x=0u; x<AX_BOARD_W; ++x) {
				u8 tx=(u8)((p?AX_P2_X:AX_P1_X)+x*2u), ty=(u8)(AX_FIELD_Y+row*2u);
#if AX_PARTICLES_ENABLE
				if (m->board[p].cells[(row+AX_HIDDEN_ROWS)*AX_BOARD_W+x]!=AX_EMPTY)
					AX_ParticlesSpawnBlock((u8)(tx*8u),(u8)(ty*8u),
					    GetTile(tx,ty),GetTile(tx+1u,ty),GetTile(tx,ty+1u),GetTile(tx+1u,ty+1u));
#endif
				AX_ClearMetatile(tx,ty);
			}
		}
	}
	/* Celebrate using the existing highlight/squish art, without sprites or
	 * another persistent animation buffer. Restore connected art at the end. */
	if (m->winner<2u && (frame%12u==0u || frame==AX_ROUND_END_FRAMES-1u)) {
		const AX_Board *b=&m->board[m->winner];
		u8 field_x=m->winner?AX_P2_X:AX_P1_X;
		for (row=AX_HIDDEN_ROWS; row<AX_BOARD_H; ++row) {
			for (x=0u; x<AX_BOARD_W; ++x) {
				u8 pos=(u8)(row*AX_BOARD_W+x), color=b->cells[pos];
				u8 tx=(u8)(field_x+x*2u), ty=(u8)(AX_FIELD_Y+(row-AX_HIDDEN_ROWS)*2u);
				if (color<AX_RED || color>AX_PURPLE) continue;
				if (frame==AX_ROUND_END_FRAMES-1u)
					AX_DrawConnectedPiece(tx,ty,color,AX_ConnectionMask(b,pos,x,row,color));
				else AX_DrawAnimPiece(tx,ty,color,(frame/12u)&1u?AX_ANIM_SQUISH:AX_ANIM_HIGHLIGHT);
			}
		}
	}
	AX_ParticlesDraw();
}

void AX_RenderPlayerName(u8 player, const char *name)
{
	u8 len=0u, x=player?AX_P2_X:AX_P1_X;
	if(!name || !*name) name=player?"PLAYER 2":"PLAYER 1";
	while(len<12u && name[len]) ++len;
	for(u8 i=0u;i<12u;++i) AX_PutTile((u8)(x+i),25u,AX_TILE_BLANK);
	x+=(u8)((12u-len)/2u);
	for(u8 i=0u;i<len;++i) {
		u8 c=(u8)name[i];
		if(c>='a' && c<='z') c-=32u;
		if(c>=128u) c='?';
		char text[2]={(char)c,0};
		AX_DrawText((u8)(x+i),25u,text);
	}
}

void AX_RenderResult(AX_Match *m, u8 selected)
{
	AX_BeginVideoFrame();
	AX_ParticlesRestorePrevious();
	AX_ParticlesUpdate();
	AX_DrawResultCenter(m,selected);
	AX_ParticlesDraw();
}
