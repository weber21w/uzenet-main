#include <assert.h>
#include <string.h>
#include "amoebax_render.h"
#include "data/amoebax_tiles.h"
#include "amoebax_sd.h"

static void blank_match(AX_Match *m)
{
	AX_RenderBeginMatch(0u);
	memset(m, 0, sizeof(*m));
	m->winner = AX_WINNER_NONE;
	m->seed = 1u;
	m->board[0].phase = AX_PHASE_GARBAGE;
	m->board[1].phase = AX_PHASE_GARBAGE;
}

static void test_basic_ui(void)
{
	AX_Match m;
	AX_RenderInit();
	AX_SDInit();
	assert(AX_SDReady());
	AX_RenderTitle(0u,3u);
	assert(GetTile(11u,4u)!=AX_TILE_BLANK);
	AX_MatchInit(&m,123u,AX_MODE_VERSUS,3u);
	AX_RenderBeginMatch(2u);
	AX_RenderMatch(&m,0u,0u);
	/* Outer border is a raw reserved user-RAM tile from the SD dependency,
	 * while the 6x12 well starts one tile in from that border. */
	assert(vram[1u*30u+0u] < AX_SD_BG_USER_TILES);
	assert(GetTile(1u,1u)==AX_TILE_WELL_BASE);
	/* NEXT is player-local: P1 owns x=13..14 and P2 x=15..16. The
	 * top preview is at y=1/3 and the second-next preview at y=5/7. */
	assert(GetTile(13u,1u)>=AX_TILE_PREVIEW_BASE);  /* P1 next main */
	assert(GetTile(13u,3u)>=AX_TILE_PREVIEW_BASE);  /* P1 next satellite */
	assert(GetTile(15u,1u)>=AX_TILE_PREVIEW_BASE);  /* P2 next main */
	assert(GetTile(15u,3u)>=AX_TILE_PREVIEW_BASE);  /* P2 next satellite */
	assert(GetTile(13u,5u)>=AX_TILE_PREVIEW_BASE);  /* P1 second-next main */
	assert(GetTile(13u,7u)>=AX_TILE_PREVIEW_BASE);  /* P1 second-next satellite */
	assert(GetTile(15u,5u)>=AX_TILE_PREVIEW_BASE);  /* P2 second-next main */
	assert(GetTile(15u,7u)>=AX_TILE_PREVIEW_BASE);  /* P2 second-next satellite */
	assert(GetTile(8u,0u)==AX_TILE_GARBAGE_ICON);
}

static void test_raised_preview_background_restore(void)
{
	AX_Match m;
	u8 bg_top_left, bg_top_right;
	AX_RenderInit();
	AX_SDInit();
	AX_MatchInit(&m, 0x12345678UL, AX_MODE_VERSUS, 3u);
	AX_RenderBeginMatch(2u);
	bg_top_left = vram[1u * 30u + 13u];
	bg_top_right = vram[1u * 30u + 15u];
	AX_RenderMatch(&m, 0u, 0u);
	assert(vram[1u * 30u + 13u] != bg_top_left);
	assert(vram[1u * 30u + 15u] != bg_top_right);
	/* Switching center state must restore the newly used y=1 rows too. */
	AX_RenderMatch(&m, 1u, 0u);
	assert(vram[1u * 30u + 13u] == bg_top_left);
	assert(vram[1u * 30u + 15u] == bg_top_right);
}

static void test_player_local_preview_indices(void)
{
	AX_Match m;
	u8 a0,s0,a1,s1;
	AX_MatchInit(&m,0x11223344UL,AX_MODE_VERSUS,3u);
	AX_RenderBeginMatch(0u);
	m.board[0].pair_index = 5u;
	m.board[1].pair_index = 9u;
	AX_RenderMatch(&m,0u,0u);
	AX_BoardPairColors(m.seed,5u,&a0,&s0);
	AX_BoardPairColors(m.seed,9u,&a1,&s1);
	assert(GetTile(13u,1u) == (u8)(AX_TILE_PREVIEW_BASE + (a0-AX_RED)*AX_TILE_PREVIEW_STRIDE));
	assert(GetTile(15u,1u) == (u8)(AX_TILE_PREVIEW_BASE + (a1-AX_RED)*AX_TILE_PREVIEW_STRIDE));
	/* Changing only P2's queue index must invalidate/redraw the center queue. */
	m.board[1].pair_index = 10u;
	AX_RenderMatch(&m,0u,0u);
	AX_BoardPairColors(m.seed,10u,&a1,&s1);
	assert(GetTile(15u,1u) == (u8)(AX_TILE_PREVIEW_BASE + (a1-AX_RED)*AX_TILE_PREVIEW_STRIDE));
}

static void test_connected_quadrants(void)
{
	AX_Match m;
	blank_match(&m);
	/* Bottom red has only a top connection. */
	AX_BoardSetCell(&m.board[0],0u,13u,AX_RED);
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_CONN_BASE+1u);      /* TL: vertical */
	assert(GetTile(2u,23u)==AX_TILE_CONN_BASE+5u);      /* TR: vertical */
	assert(GetTile(1u,24u)==AX_TILE_CONN_BASE+8u);      /* BL: normal */
	assert(GetTile(2u,24u)==AX_TILE_CONN_BASE+12u);     /* BR: normal */

	/* A horizontal pair exercises the left/right half synthesis. */
	memset(m.board[0].cells,0,sizeof(m.board[0].cells));
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);
	AX_BoardSetCell(&m.board[0],1u,14u,AX_RED);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_CONN_BASE+0u);      /* TL normal */
	assert(GetTile(2u,23u)==AX_TILE_CONN_BASE+6u);      /* TR horizontal */
	assert(GetTile(1u,24u)==AX_TILE_CONN_BASE+8u);      /* BL normal */
	assert(GetTile(2u,24u)==AX_TILE_CONN_BASE+14u);     /* BR horizontal */
}

static void test_motion_frames(void)
{
	AX_Match m;
	blank_match(&m);
	m.board[0].phase=AX_PHASE_FALLING;
	m.board[0].pair.active=1u;
	m.board[0].pair.x=0;
	m.board[0].pair.y=3;
	m.board[0].pair.rotation=1u;
	m.board[0].pair.main_color=AX_RED;
	m.board[0].pair.satellite_color=AX_BLUE;
	m.board[0].pair.half_offset=1u;
	m.board[0].pair.visual_state=AX_PAIR_VIS_STRETCH;
	m.frame=4u; /* blink-off half: stretch remains visible */
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,2u)==AX_TILE_ANIM_BASE);          /* red stretch, +8 px */

	m.board[0].pair.half_offset=0u;
	m.board[0].pair.visual_state=AX_PAIR_VIS_LAND;
	m.board[0].pair.visual_timer=8u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_ANIM_BASE+4u);       /* squish */
	m.board[0].pair.visual_timer=6u;
	AX_RenderMatch(&m,0u,0u);
#if AX_LAND_DOUBLE_JIGGLE
	assert(GetTile(1u,1u)==AX_TILE_CONN_BASE);          /* rebound */
#else
	assert(GetTile(1u,1u)==AX_TILE_ANIM_BASE+4u);       /* static diagnostic squish */
#endif
	m.board[0].pair.visual_timer=4u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_ANIM_BASE+4u);       /* second squish / held squish */
	m.board[0].pair.visual_timer=2u;
	AX_RenderMatch(&m,0u,0u);
#if AX_LAND_DOUBLE_JIGGLE
	assert(GetTile(1u,1u)==AX_TILE_CONN_BASE);          /* final rebound */
#else
	assert(GetTile(1u,1u)==AX_TILE_ANIM_BASE+4u);       /* static diagnostic squish */
#endif

	m.board[0].pair.visual_state=AX_PAIR_VIS_NORMAL;
	m.board[0].pair.visual_timer=0u;
	m.frame=4u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_CONN_BASE);          /* blink-off half */

	/* Keep the original staccato cadence continuously: four frames highlighted,
	 * four frames normal, including across half-step STRETCH poses. */
	m.frame=0u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_ANIM_BASE+8u);
	assert(GetTile(3u,1u)==AX_TILE_CONN_BASE+AX_TILE_CONN_STRIDE);
	m.frame=3u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_ANIM_BASE+8u);
	m.frame=4u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_CONN_BASE);
	m.frame=7u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,1u)==AX_TILE_CONN_BASE);
	m.board[0].pair.half_offset=1u;
	m.board[0].pair.visual_state=AX_PAIR_VIS_STRETCH;
	m.frame=8u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,2u)==AX_TILE_ANIM_BASE+8u);       /* blink continues through stretch */
}

static void test_highlight_frame(void)
{
	AX_Match m;
	blank_match(&m);
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);
	m.board[0].phase=AX_PHASE_CLEAR;
	m.board[0].phase_timer=3u; /* flash-on half of the cadence */
	AX_ClearSetXY(&m.board[0],0u,14u);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_ANIM_BASE+8u);      /* red frame 7 */
	/* phase_timer alone changes the flash token; no cell revision is needed. */
	m.board[0].phase_timer=2u;
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_CONN_BASE);
}


static void test_cached_active_restore(void)
{
	AX_Match m;
	blank_match(&m);
	m.board[0].phase = AX_PHASE_FALLING;
	m.board[0].pair.active = 1u;
	m.board[0].pair.x = 0;
	m.board[0].pair.y = 4;
	m.board[0].pair.rotation = 0u;
	m.board[0].pair.main_color = AX_RED;
	m.board[0].pair.satellite_color = AX_BLUE;
	m.board[0].pair.visual_state = AX_PAIR_VIS_NORMAL;
	m.frame = 4u;
	AX_RenderMatch(&m, 0u, 0u);
	assert(GetTile(1u, 3u) == AX_TILE_CONN_BASE);
	m.board[0].pair.x = 1;
	AX_RenderMatch(&m, 0u, 0u);
	assert(GetTile(1u, 3u) == AX_TILE_WELL_BASE);
	assert(GetTile(3u, 3u) == AX_TILE_CONN_BASE);
}


static void test_settled_revision_redraw(void)
{
	AX_Match m;
	blank_match(&m);
	AX_RenderMatch(&m,0u,0u); /* establish revision/token caches */
	AX_BoardSetCell(&m.board[0],2u,14u,AX_GREEN);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(5u,23u)==AX_TILE_CONN_BASE+2u*AX_TILE_CONN_STRIDE);
}

static void test_hard_garbage_art(void)
{
	AX_Match m;
	blank_match(&m);
	AX_BoardSetCell(&m.board[0],0u,14u,AX_HARD);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_HARD_BASE);
}





static void test_incremental_connection_neighbour_redraw(void)
{
	AX_Match m;
	blank_match(&m);
	AX_RenderMatch(&m,0u,0u); /* establish full-scan caches */
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(2u,23u)==AX_TILE_CONN_BASE+4u); /* normal TR quadrant */
	AX_BoardSetCell(&m.board[0],1u,14u,AX_RED);
	AX_RenderMatch(&m,0u,0u);
	/* Adding the neighbour dirties the already-present left amoeba too. */
	assert(GetTile(2u,23u)==AX_TILE_CONN_BASE+6u);
	AX_BoardSetCell(&m.board[0],1u,14u,AX_EMPTY);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(2u,23u)==AX_TILE_CONN_BASE+4u);
}

static void test_gravity_old_animation_cell_restored(void)
{
	AX_Match m;
	blank_match(&m);
	m.board[0].phase=AX_PHASE_GRAVITY;
	m.board[0].phase_timer=1u;
	m.board[0].gravity_columns=(u8)((1u<<0)|(1u<<1));
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);   /* already settled this step */
	AX_BoardSetCell(&m.board[0],1u,12u,AX_BLUE);  /* still has two rows to fall */
	AX_ClearSetXY(&m.board[0],0u,14u);
	AX_ClearSetXY(&m.board[0],1u,12u);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_ANIM_BASE); /* previous-step stretch */

	/* Timer reaches zero: column 0 stops, column 1 moves again. The new movement
	 * mask replaces the old one, so column 0 must be explicitly dirtied/restored. */
	AX_MatchStep(&m,0u,0u);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_CONN_BASE);
}

static void test_top_row_is_garbage_only(void)
{
	AX_Match m;
	u8 before_left[5], before_right[5], i;
	blank_match(&m);
	AX_RenderMatch(&m, 0u, 0u);
	for (i = 0u; i < 5u; ++i) {
		before_left[i] = vram[(u16)(2u + i)];
		before_right[i] = vram[(u16)(23u + i)];
	}

	/* Score still changes internally but no longer owns any top-row graphics. */
	m.board[0].score = 123456u;
	m.board[1].score = 654321u;
	AX_RenderMatch(&m, 0u, 0u);
	for (i = 0u; i < 5u; ++i) {
		assert(vram[(u16)(2u + i)] == before_left[i]);
		assert(vram[(u16)(23u + i)] == before_right[i]);
	}

	/* The garbage counters remain live. */
	m.board[0].pending_garbage = 12u;
	m.board[1].pending_garbage = 34u;
	AX_RenderMatch(&m, 0u, 0u);
	assert(GetTile(8u,0u) == AX_TILE_GARBAGE_ICON);
	assert(GetTile(18u,0u) == AX_TILE_GARBAGE_ICON);
	assert(GetTile(10u,0u) == AX_TILE_FONT_BASE + 2u + 1u);
	assert(GetTile(11u,0u) == AX_TILE_FONT_BASE + 2u + 2u);
	assert(GetTile(20u,0u) == AX_TILE_FONT_BASE + 2u + 3u);
	assert(GetTile(21u,0u) == AX_TILE_FONT_BASE + 2u + 4u);
}

static void test_clear_particles_burst_and_restore(void)
{
	AX_Match m;
	u8 names[30];
	u8 tx, ty, i;
	u8 saw_fragment = 0u;
	u8 crossed_well = 0u;
	blank_match(&m);
	AX_RenderInit();
	AX_RenderBeginMatch(0u);
	AX_RenderPlayerName(0u,"Alice");
	AX_RenderPlayerName(1u,"LONGOPPONENT123");
	memcpy(names,vram+25u*30u,sizeof(names));
	AX_BoardSetCell(&m.board[0], 2u, 14u, AX_RED);
	m.board[0].phase = AX_PHASE_CLEAR;
	m.board[0].phase_timer = 1u;
	AX_ClearSetXY(&m.board[0], 2u, 14u);
	AX_RenderMatch(&m, 0u, 0u); /* arms four real quadrant chunks */

	/* Model the following gameplay frame where the cleared amoeba has vanished.
	 * The particle renderer must restore the old footprint and let fragments
	 * roam beyond P1's well into the center/other screen regions. */
	AX_BoardSetCell(&m.board[0], 2u, 14u, AX_EMPTY);
	memset(m.board[0].clear_rows, 0, sizeof(m.board[0].clear_rows));
	m.board[0].clear_row_bits = 0u;
	m.board[0].phase = AX_PHASE_GARBAGE;
	for (i = 0u; i < 42u; ++i) {
		AX_RenderMatch(&m, 0u, 0u);
		for (ty = 0u; ty < 26u; ++ty) {
			for (tx = 0u; tx < 30u; ++tx) {
				u8 t = GetTile(tx, ty);
				if (t >= AX_TILE_CONN_BASE && t < AX_TILE_CONN_BASE + AX_TILE_CONN_STRIDE) {
					saw_fragment = 1u;
					if (tx >= 13u) crossed_well = 1u;
				}
			}
		}
	}
	assert(saw_fragment);
	assert(crossed_well);

	/* Once the bounded BlockAttack-style lifetime expires, every particle
	 * overlay must restore exactly, including center/HUD/background tiles. */
	for (i = 0u; i < 10u; ++i) AX_RenderMatch(&m, 0u, 0u);
	assert(!memcmp(names,vram+25u*30u,sizeof(names)));
	for (ty = 0u; ty < 26u; ++ty)
		for (tx = 0u; tx < 30u; ++tx) {
			u8 t = GetTile(tx, ty);
			assert(!(t >= AX_TILE_CONN_BASE && t < AX_TILE_CONN_BASE + AX_TILE_CONN_STRIDE));
		}
}


static void test_background_ram_tiles_are_render_read_only(void)
{
	AX_Match m;
	u8 before[AX_SD_BG_USER_TILES * 64u];
	u8 i;

	AX_RenderInit();
	AX_SDInit();
	AX_MatchInit(&m, 0x55667788UL, AX_MODE_VERSUS, 3u);
	AX_RenderBeginMatch(4u);
	memcpy(before, GetUserRamTile(0u), sizeof(before));

	/* Exercise normal redraws, both parity-owned orbs, center queue changes,
	 * and pause-center restoration. Application rendering must never write the
	 * protected 0..14 tile pixels after AX_SDLoadBackground(). */
	m.board[0].attack_fx_event = (u8)(4u | AX_ATTACK_FX_DIRECT);
	m.board[1].attack_fx_event = (u8)(4u | AX_ATTACK_FX_COUNTER_SEND);
	for (i = 0u; i < 96u; ++i) {
		if (i == 24u) m.board[0].pair_index++;
		if (i == 40u) AX_RenderMatch(&m, 1u, 0u);
		else AX_RenderMatch(&m, 0u, 0u);
		m.frame++;
	}
	assert(memcmp(before, GetUserRamTile(0u), sizeof(before)) == 0);
}


static void test_first_lock_keeps_bg_intact_and_never_blits_orb(void)
{
	AX_Match m;
	u8 before[AX_SD_BG_USER_TILES * 64u];
	u16 guard;

	AX_RenderInit();
	AX_SDInit();
	AX_MatchInit(&m, 0x31415926UL, AX_MODE_VERSUS, 3u);
	AX_RenderBeginMatch(6u);
	AX_RenderMatch(&m, 0u, 0u);
	memcpy(before, GetUserRamTile(0u), sizeof(before));

	/* Ordinary falling/locking frames have no attack event, so Pass 2t's manual
	 * compositor must not receive even one BlitSprite() call while both boards
	 * perform their first real lock/spawn cycle. */
	for (guard = 0u; guard < 400u &&
	     (m.board[0].pair_index < 2u || m.board[1].pair_index < 2u); ++guard) {
		AX_MatchStep(&m, BTN_DOWN, BTN_DOWN);
		AX_RenderMatch(&m, 0u, 0u);
		assert(stub_blit_count == 0u);
		m.frame++;
	}
	assert(m.board[0].pair_index >= 2u);
	assert(m.board[1].pair_index >= 2u);
	assert(memcmp(before, GetUserRamTile(0u), sizeof(before)) == 0);
}


static void test_first_lock_preserves_center_pillar_refs(void)
{
	AX_Match m;
	u8 before[10u * 4u];
	u8 y, x;
	u16 guard;

	AX_RenderInit();
	AX_SDInit();
	AX_MatchInit(&m, 0x2468ace0UL, AX_MODE_VERSUS, 3u);
	AX_RenderBeginMatch(3u);
	for (y = 9u; y <= 18u; ++y)
		for (x = 0u; x < 4u; ++x)
			before[(u8)((y - 9u) * 4u + x)] = vram[(u16)y * 30u + 13u + x];

	/* Establish the queue, then drive both boards through the first lock.  The
	 * pair-index change forces AX_ClearCenter()/queue redraw, which must restore
	 * the exact RAM-backed pillar references rather than a mutable SRAM copy. */
	AX_RenderMatch(&m, 0u, 0u);
	for (guard = 0u; guard < 400u &&
	     (m.board[0].pair_index < 2u || m.board[1].pair_index < 2u); ++guard) {
		AX_MatchStep(&m, BTN_DOWN, BTN_DOWN);
		AX_RenderMatch(&m, 0u, 0u);
		m.frame++;
	}
	assert(m.board[0].pair_index >= 2u && m.board[1].pair_index >= 2u);
	for (y = 9u; y <= 18u; ++y) {
		if (y == 12u) continue; /* chain HUD owns this row when active */
		for (x = 0u; x < 4u; ++x)
			assert(vram[(u16)y * 30u + 13u + x] == before[(u8)((y - 9u) * 4u + x)]);
	}
}

static void test_attack_orb_sprite(void)
{
	AX_Match m;
	u8 i;
	blank_match(&m);
	m.frame = 10u;

	/* A single clear at logical (2,14) has pixel center (48,192), so the
	 * 16x16 metasprite starts at top-left (40,184). */
	AX_RenderInit();
	AX_RenderBeginMatch(0u);
	AX_BoardSetCell(&m.board[0], 2u, 14u, AX_RED);
	m.board[0].phase = AX_PHASE_CLEAR;
	m.board[0].phase_timer = 1u;
	AX_ClearSetXY(&m.board[0], 2u, 14u);
	AX_RenderMatch(&m, 0u, 0u);
	m.board[0].attack_fx_event = (u8)(4u | AX_ATTACK_FX_DIRECT);
	AX_RenderMatch(&m, 0u, 0u);
	assert(stub_blit_count == 4u);
	assert(stub_blits[0].x == 40u && stub_blits[0].y == 184u);
	assert(stub_blits[1].x == 48u && stub_blits[1].y == 184u);
	assert(stub_blits[2].x == 40u && stub_blits[2].y == 192u);
	assert(stub_blits[3].x == 48u && stub_blits[3].y == 192u);
	assert(stub_blits[0].tileIndex == AX_TILE_ATTACK_ORB_BASE);

	/* A P1-only orb is absent on the following odd frame, then returns on the
	 * next even frame while its flight state still advances every video tick. */
	m.frame++;
	AX_RenderMatch(&m, 0u, 0u);
	assert(stub_blit_count == 0u);
	m.frame++;
	AX_RenderMatch(&m, 0u, 0u);
	assert(stub_blit_count == 4u);

	/* Orb art alternates every four flight steps. Pass 2bd keeps the logical
	 * flight full-precision but snaps the displayed top-left to tile boundaries
	 * so the AVR compositor touches only the four 8x8 quadrant cells. */
	for (i = 0u; i < 4u; ++i) { m.frame++; AX_RenderMatch(&m, 0u, 0u); }
	assert(stub_blit_count == 4u);
	assert(stub_blits[0].tileIndex == AX_TILE_ATTACK_ORB_BASE + 4u);
	for (i = 0u; i < 16u; ++i) {
		m.frame++;
		AX_RenderMatch(&m, 0u, 0u);
		if (stub_blit_count != 0u) {
			assert((stub_blits[0].x & 7u) == 0u);
			assert((stub_blits[0].y & 7u) == 0u);
		}
	}
}

static void test_attack_orb_sprite_ram_bound(void)
{
	AX_Match m;
	u8 i, saw_p1 = 0u, saw_p2 = 0u;
	blank_match(&m);
	m.frame = 10u;
	AX_RenderInit();
	AX_RenderBeginMatch(0u);
	AX_RenderMatch(&m, 0u, 0u);
	m.board[0].attack_fx_event = (u8)(4u | AX_ATTACK_FX_DIRECT);
	m.board[1].attack_fx_event = (u8)(4u | AX_ATTACK_FX_DIRECT);
	for (i = 0u; i < 48u; ++i) {
		AX_RenderMatch(&m, 0u, 0u);
		if (stub_blit_count != 0u) {
			assert(stub_blit_count == 4u);
			/* Early in the flight P1 starts on the left and P2 on the right.
			 * The one manually blitted orb follows video-frame parity exactly. */
			if (i < 8u) {
				if ((m.frame & 1u) == 0u) { assert(stub_blits[0].x < 120u); saw_p1 = 1u; }
				else { assert(stub_blits[0].x > 120u); saw_p2 = 1u; }
			}
			assert((stub_blits[0].x & 7u) == 0u);
			assert((stub_blits[0].y & 7u) == 0u);
		}
		m.frame++;
	}
	/* Only one tile-aligned 16x16 footprint is presented per frame.  The AVR
	 * fast path therefore needs only four compositor RAM tiles. */
	assert(saw_p1 && saw_p2);
}

static void test_attack_orb_overcounter_second_leg(void)
{
	AX_Match m;
	u8 i;
	blank_match(&m);
	m.frame = 20u;
	AX_RenderInit();
	AX_RenderBeginMatch(0u);
	AX_RenderMatch(&m, 0u, 0u);
	m.board[0].attack_fx_event = (u8)(4u | AX_ATTACK_FX_COUNTER_SEND);

	/* The first leg uses the most recently captured clear center (the reset
	 * fallback is the old score location in this synthetic test), then a brief
	 * hold and an arcing own-counter -> enemy-counter second leg. */
	{
		u8 saw_second_leg = 0u;
		for (i = 0u; i < 80u; ++i) {
			AX_RenderMatch(&m, 0u, 0u);
			if (stub_blit_count != 0u && stub_blits[0].x > 64u &&
			    (stub_blits[0].x & 7u) == 0u && (stub_blits[0].y & 7u) == 0u) {
				saw_second_leg = 1u;
				break;
			}
			m.frame++;
		}
		assert(saw_second_leg);
	}
	assert(stub_blit_count == 4u);
	assert(stub_blits[0].tileIndex == AX_TILE_ATTACK_ORB_BASE ||
	       stub_blits[0].tileIndex == AX_TILE_ATTACK_ORB_BASE + AX_TILE_ATTACK_ORB_TILES_PER_FRAME);
}

static void test_lock_gravity_erases_old_active_overlay(void)
{
	AX_Match m;
	u8 old_tl;
	blank_match(&m);
	AX_RenderInit();
	AX_RenderBeginMatch(0u);

	/* First render an active vertical pair in the visible field. */
	m.board[0].phase = AX_PHASE_FALLING;
	m.board[0].pair.active = 1u;
	m.board[0].pair.x = 2;
	m.board[0].pair.y = 8;
	m.board[0].pair.rotation = 0u;
	m.board[0].pair.main_color = AX_RED;
	m.board[0].pair.satellite_color = AX_BLUE;
	m.board[0].pair.half_offset = 0u;
	m.board[0].pair.visual_state = AX_PAIR_VIS_LAND;
	AX_RenderMatch(&m, 0u, 0u);
	old_tl = GetTile(5u, 11u);
	assert(old_tl != AX_TILE_WELL_BASE);

	/* Model the lock resolver having immediately moved those pieces down under
	 * gravity before the next render.  The old active-overlay location is still
	 * logically empty, so its cached empty visual key has not changed. */
	m.board[0].pair.active = 0u;
	m.board[0].phase = AX_PHASE_GRAVITY;
	m.board[0].render_revision++;
	AX_BoardSetCell(&m.board[0], 2u, 10u, AX_RED);
	AX_BoardSetCell(&m.board[0], 2u, 9u, AX_BLUE);
	AX_RenderMatch(&m, 0u, 0u);

	/* The former pivot metatile must have been restored to the empty well even
	 * though a board scan happened in the same frame. */
	assert(GetTile(5u, 11u) == AX_TILE_WELL_BASE);
	assert(GetTile(6u, 11u) == AX_TILE_WELL_BASE + 1u);
}


static void test_clear_flash_with_same_frame_revision(void)
{
	AX_Match m;
	blank_match(&m);
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);
	AX_RenderMatch(&m,0u,0u); /* establish caches */
	/* Entering clear changes the animation token while an unrelated content
	 * revision is also pending. The clear cell must still receive frame 7. */
	m.board[0].phase=AX_PHASE_CLEAR;
	m.board[0].phase_timer=3u;
	AX_ClearSetXY(&m.board[0],0u,14u);
	AX_BoardSetCell(&m.board[0],5u,14u,AX_HARD);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(1u,23u)==AX_TILE_ANIM_BASE+8u);
}

static void test_round_end_and_replay(void)
{
	AX_Match m;
	u8 frame, p, x, y, cells[AX_BOARD_W*AX_BOARD_H];
	u8 saw_loser_fragment=0u;
	blank_match(&m);
	AX_BoardSetCell(&m.board[0],0u,14u,AX_RED);
	AX_BoardSetCell(&m.board[1],0u,14u,AX_BLUE);
	m.finished=1u; m.winner=0u;
	memcpy(cells,m.board[1].cells,sizeof(cells));
	AX_RenderMatch(&m,0u,0u);
	AX_RenderRoundEnd(&m,0u);
	assert(GetTile(8u,0u)==AX_TILE_BLANK);
	assert(GetTile(9u,0u)==AX_TILE_BLANK);
	assert(GetTile(18u,0u)==AX_TILE_BLANK);
	assert(GetTile(19u,0u)==AX_TILE_BLANK);
	assert(GetTile(1u,23u)==AX_TILE_ANIM_BASE+8u);
	AX_RenderRoundEnd(&m,12u);
	assert(GetTile(1u,23u)==AX_TILE_ANIM_BASE+4u);
	for (frame=13u; frame<AX_ROUND_END_FRAMES; ++frame) {
		AX_RenderRoundEnd(&m,frame);
		for (y=0u; y<26u; ++y) for (x=0u; x<30u; ++x) {
			u8 tile=GetTile(x,y);
			if (tile>=AX_TILE_CONN_BASE+AX_TILE_CONN_STRIDE && tile<AX_TILE_CONN_BASE+2u*AX_TILE_CONN_STRIDE &&
			    (x<17u || x>18u || y<23u || y>24u)) saw_loser_fragment=1u;
		}
	}
	assert(saw_loser_fragment);
	assert(GetTile(17u,23u)==AX_TILE_WELL_BASE);
	assert(memcmp(cells,m.board[1].cells,sizeof(cells))==0);
	AX_RenderResult(&m,0u);
	assert(GetTile(10u,16u)==AX_TILE_ARROW);
	AX_RenderResult(&m,1u);
	assert(GetTile(10u,16u)==AX_TILE_BLANK);
	assert(GetTile(10u,18u)==AX_TILE_ARROW);
	AX_RenderResult(&m,0u);
	assert(GetTile(10u,18u)==AX_TILE_BLANK);
	assert(GetTile(13u,11u)==AX_TILE_BLANK);
	assert(GetTile(11u,16u)!=AX_TILE_WELL_BASE+2u);
	/* The new countdown must start with clean wells, including the parts
	 * of the old replay menu that extended beyond the center pillar. */
	AX_MatchInit(&m,321u,AX_MODE_VERSUS,3u);
	AX_RenderBeginMatch(1u);
	AX_RenderCountdown(&m,3u);
	assert(GetTile(12u,10u)==AX_TILE_WELL_BASE+6u);
	AX_RenderMatch(&m,0u,0u);
	for (p=0u; p<2u; ++p) {
		u8 left=p?17u:1u;
		for (y=1u; y<25u; ++y)
			for (x=left; x<left+12u; ++x)
				assert(GetTile(x,y)==AX_TILE_WELL_BASE+((y-1u)&1u)*2u+((x-left)&1u));
	}
}

static void test_player_pause_panels(void)
{
	AX_Match m;
	blank_match(&m);
	AX_RenderMatch(&m,0u,0u);
	AX_RenderMatch(&m,1u,2u); /* P2, BACK selected. */
	assert(GetTile(18u,9u)==AX_TILE_WELL_BASE+6u);
	assert(GetTile(2u,9u)==AX_TILE_WELL_BASE+1u);
	assert(GetTile(19u,14u)==AX_TILE_ARROW);
	AX_RenderMatch(&m,1u,3u); /* P2, QUIT selected. */
	assert(GetTile(19u,14u)==AX_TILE_BLANK);
	assert(GetTile(19u,16u)==AX_TILE_ARROW);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(18u,9u)==AX_TILE_WELL_BASE+1u);
	AX_RenderMatch(&m,1u,0u); /* P1 */
	assert(GetTile(2u,9u)==AX_TILE_WELL_BASE+6u);
	AX_RenderMatch(&m,0u,0u);
	assert(GetTile(2u,9u)==AX_TILE_WELL_BASE+1u);
}

int main(void)
{
	test_basic_ui();
	test_raised_preview_background_restore();
	test_player_local_preview_indices();
	test_connected_quadrants();
	test_motion_frames();
	test_lock_gravity_erases_old_active_overlay();
	test_highlight_frame();
	test_clear_flash_with_same_frame_revision();
	test_cached_active_restore();
	test_settled_revision_redraw();
	test_incremental_connection_neighbour_redraw();
	test_gravity_old_animation_cell_restored();
	test_hard_garbage_art();
	test_top_row_is_garbage_only();
	test_clear_particles_burst_and_restore();
	test_background_ram_tiles_are_render_read_only();
	test_first_lock_keeps_bg_intact_and_never_blits_orb();
	test_first_lock_preserves_center_pillar_refs();
	test_attack_orb_sprite();
	test_attack_orb_sprite_ram_bound();
	test_attack_orb_overcounter_second_leg();
	test_round_end_and_replay();
	test_player_pause_panels();
	return 0;
}
