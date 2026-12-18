#include <assert.h>
#include "../ba_video.h"
#include "../ba_render.h"
#include "bg_test_helper.h"
#include "../ba_menu.h"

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
	BA_Versus vs = {0};
	ClearVram();
	BA_VideoInit();
	BA_VideoBeginGameplay();
	SetTile(0u, 8u, BA_TILE_FRAME);
	vs.p1.tower_height = 8u;
	vs.p2.tower_height = 8u;
	BA_VideoDrawCenterStatus(&vs);
	assert(tile(13u, 10u) == bg(13u, 10u));
	assert(tile(16u, 13u) == bg(16u, 13u));

	BA_VideoDrawPauseMenu(1u, BA_PAUSE_ITEM_CONTINUE);
	/* Pause menu is now entirely inside P1's well; the center background is untouched. */
	assert(tile(5u, 8u) == BA_TILE_GLYPH_P);
	assert(tile(9u, 8u) == BA_TILE_GLYPH_E);
	assert(tile(4u, 10u) == BA_TILE_GLYPH_GT);
	assert(tile(5u, 10u) == BA_TILE_GLYPH_B);
	assert(tile(8u, 10u) == BA_TILE_GLYPH_K);
	assert(tile(4u, 12u) == BA_TILE_EMPTY);
	assert(tile(5u, 12u) == BA_TILE_GLYPH_Q);
	assert(tile(8u, 12u) == BA_TILE_GLYPH_T);
	assert(tile(14u, 10u) == bg(14u, 10u));
	assert(tile(0u, 8u) == BA_TILE_FRAME);

	BA_VideoDrawPauseMenu(1u, BA_PAUSE_ITEM_TITLE);
	assert(tile(4u, 10u) == BA_TILE_EMPTY);
	assert(tile(4u, 12u) == BA_TILE_GLYPH_GT);

	/* Hiding pause invalidates the field for normal dirty restoration and does
	 * not disturb the stationary center/background. */
	BA_VideoDrawPauseMenu(0u, BA_PAUSE_ITEM_TITLE);
	assert(tile(14u, 10u) == bg(14u, 10u));
	assert(tile(0u, 8u) == BA_TILE_FRAME);
	return 0;
}
