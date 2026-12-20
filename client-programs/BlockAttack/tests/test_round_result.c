#include <assert.h>
#include <string.h>
#include "../ba_video.h"
#include "../ba_render.h"
#include "bg_test_helper.h"

extern u8 vram[];

static u8 tile(u8 x, u8 y)
{
	return vram[(u16)y * BA_SCREEN_TILES_W + x];
}

static u8 bg(u8 x, u8 y)
{
	return ba_test_bg(0u, x, y);
}

int main(void)
{
	BA_Versus vs;
	u8 bottom_y = (u8)(BA_FIELD_TILE_Y + ((BA_VISIBLE_ROWS - 1u) * 2u));
	memset(&vs, 0, sizeof(vs));
	ClearVram();
	BA_VideoInit();
	BA_VideoBeginGameplay();
	BA_VideoUseNormalVram(1u);

	/* The result helper must not disturb countdown/live-game overlays. */
	SetTile(14u, 1u, BA_TILE_GLYPH_3);
	BA_VideoDrawResultBanner(&vs, 0u);
	assert(tile(14u, 1u) == BA_TILE_GLYPH_3);
	SetTile(14u, 1u, BA_TILE_EMPTY);

	/* P1 wins: only P2 receives the bottom-up panel fill. */
	vs.finished = 1u;
	vs.winner = 1u;
	BA_VideoDrawResultFillRow(&vs, 0u);
	assert(tile(BA_FIELD_P1_TILE_X, bottom_y) == BA_TILE_EMPTY);
	assert(tile(BA_FIELD_P2_TILE_X, bottom_y) == BA_BLOCK_TILE(3u, BA_BLOCK_QUAD_UL));
	assert(tile((u8)(BA_FIELD_P2_TILE_X + 1u), bottom_y) == BA_BLOCK_TILE(3u, BA_BLOCK_QUAD_UR));
	assert(tile(BA_FIELD_P2_TILE_X, (u8)(bottom_y - 2u)) == BA_TILE_EMPTY);

	/* Banner stays hidden during the sweep and identifies the winner afterward. */
	SetTile(14u, 0u, BA_TILE_FRAME);
	SetTile(11u, 1u, BA_TILE_FRAME);
	BA_VideoDrawResultBanner(&vs, 0u);
	assert(tile(14u, 0u) == bg(14u, 0u));
	assert(tile(11u, 1u) == bg(11u, 1u));
	BA_VideoDrawResultBanner(&vs, 1u);
	assert(tile(12u, 0u) == BA_TILE_GLYPH_P);
	assert(tile(13u, 0u) == BA_TILE_GLYPH_1);
	assert(tile(15u, 0u) == BA_TILE_GLYPH_W);
	assert(tile(16u, 0u) == BA_TILE_GLYPH_I);
	assert(tile(17u, 0u) == BA_TILE_GLYPH_N);

	/* Single-player result controls are drawn inside P1's well and advertise
	 * the already-adjusted retry difficulty. */
	BA_VideoDrawResultPrompt(1u, 6u);
	assert(tile(2u, 8u) == BA_TILE_GLYPH_T);
	assert(tile(3u, 8u) == BA_TILE_GLYPH_R);
	assert(tile(4u, 8u) == BA_TILE_GLYPH_Y);
	assert(tile(6u, 8u) == BA_TILE_GLYPH_L);
	assert(tile(10u, 8u) == BA_TILE_GLYPH_L);
	assert(tile(12u, 8u) == BA_TILE_GLYPH_6);
	assert(tile(1u, 10u) == BA_TILE_GLYPH_A);
	assert(tile(3u, 10u) == BA_TILE_GLYPH_P);
	assert(tile(6u, 10u) == BA_TILE_GLYPH_Y);
	assert(tile(12u, 10u) == BA_TILE_GLYPH_N);
	assert(tile(4u, 12u) == BA_TILE_GLYPH_B);
	assert(tile(10u, 12u) == BA_TILE_GLYPH_E);
	assert(tile(7u, 1u) == bg(7u, 1u));

	/* P2 winner reverses the losing field and the player digit. */
	ClearVram();
	vs.winner = 2u;
	BA_VideoDrawResultFillRow(&vs, 0u);
	assert(tile(BA_FIELD_P1_TILE_X, bottom_y) != BA_TILE_EMPTY);
	assert(tile(BA_FIELD_P2_TILE_X, bottom_y) == BA_TILE_EMPTY);
	BA_VideoDrawResultBanner(&vs, 1u);
	assert(tile(13u, 0u) == BA_TILE_GLYPH_2);

	/* Draws fill both fields and use the existing T/I/E glyphs. */
	ClearVram();
	vs.winner = 0u;
	BA_VideoDrawResultFillRow(&vs, 1u);
	assert(tile(BA_FIELD_P1_TILE_X, (u8)(bottom_y - 2u)) != BA_TILE_EMPTY);
	assert(tile(BA_FIELD_P2_TILE_X, (u8)(bottom_y - 2u)) != BA_TILE_EMPTY);
	BA_VideoDrawResultBanner(&vs, 1u);
	assert(tile(13u, 0u) == BA_TILE_GLYPH_T);
	assert(tile(14u, 0u) == BA_TILE_GLYPH_I);
	assert(tile(15u, 0u) == BA_TILE_GLYPH_E);
	return 0;
}
