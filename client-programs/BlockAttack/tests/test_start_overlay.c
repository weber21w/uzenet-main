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
	memset(&vs, 0, sizeof(vs));
	for (u8 x = 0u; x < BA_COLS; x++) {
		for (u8 y = 0u; y < BA_ROWS; y++) {
			vs.p1.board[x][y] = BA_CELL_EMPTY;
			vs.p2.board[x][y] = BA_CELL_EMPTY;
		}
	}
	ClearVram();
	BA_VideoInit();
	BA_VideoBeginGameplay();
	BA_VideoRebuildFields(&vs);

	/* 3-2-1-GO is duplicated inside the two wells and leaves the stationary
	 * center/top background untouched. */
	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_3);
	assert(tile(6u, 8u) == BA_TILE_GLYPH_3);
	assert(tile(22u, 8u) == BA_TILE_GLYPH_3);
	assert(tile(14u, 1u) == bg(14u, 1u));

	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_2);
	assert(tile(6u, 8u) == BA_TILE_GLYPH_2);
	assert(tile(22u, 8u) == BA_TILE_GLYPH_2);
	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_1);
	assert(tile(6u, 8u) == BA_TILE_GLYPH_1);
	assert(tile(22u, 8u) == BA_TILE_GLYPH_1);
	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_GO);
	assert(tile(6u, 8u) == BA_TILE_GLYPH_G);
	assert(tile(7u, 8u) == BA_TILE_GLYPH_O);
	assert(tile(22u, 8u) == BA_TILE_GLYPH_G);
	assert(tile(23u, 8u) == BA_TILE_GLYPH_O);

	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_NONE);
	assert(tile(6u, 8u) == BA_TILE_EMPTY);
	assert(tile(7u, 8u) == BA_TILE_EMPTY);
	assert(tile(22u, 8u) == BA_TILE_EMPTY);
	assert(tile(23u, 8u) == BA_TILE_EMPTY);

	/* Result/netplay PRESS START remains in the stationary top strip. */
	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_PRESS_START);
	assert(tile(9u, 1u) == BA_TILE_GLYPH_P);
	assert(tile(10u, 1u) == BA_TILE_GLYPH_R);
	assert(tile(11u, 1u) == BA_TILE_GLYPH_E);
	assert(tile(12u, 1u) == BA_TILE_GLYPH_S);
	assert(tile(13u, 1u) == BA_TILE_GLYPH_S);
	assert(tile(14u, 1u) == bg(14u, 1u));
	assert(tile(15u, 1u) == BA_TILE_GLYPH_S);
	assert(tile(16u, 1u) == BA_TILE_GLYPH_T);
	assert(tile(17u, 1u) == BA_TILE_GLYPH_A);
	assert(tile(18u, 1u) == BA_TILE_GLYPH_R);
	assert(tile(19u, 1u) == BA_TILE_GLYPH_T);
	BA_VideoDrawStartOverlay(&vs, BA_START_OVERLAY_NONE);
	for (u8 x = 9u; x <= 19u; x++) assert(tile(x, 1u) == bg(x, 1u));
	return 0;
}
