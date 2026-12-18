#include <assert.h>
#include "../ba_video.h"
#include "../ba_render.h"

extern u8 vram[];

static u8 tile(u8 x, u8 y)
{
	return vram[(u16)y * BA_SCREEN_TILES_W + x];
}

int main(void)
{
	BA_VideoEnterTitle();
	/* BLOCK ATTACK */
	assert(tile(9u,5u) == BA_TILE_GLYPH_B);
	assert(tile(10u,5u) == BA_TILE_GLYPH_L);
	assert(tile(20u,5u) == BA_TILE_GLYPH_K);
	/* Menu labels. */
	assert(tile(10u,10u) == BA_TILE_GLYPH_S);
	assert(tile(10u,12u) == BA_TILE_GLYPH_V);
	assert(tile(10u,14u) == BA_TILE_GLYPH_U);
	assert(tile(18u,10u) == BA_TILE_GLYPH_L);
	assert(tile(22u,10u) == BA_TILE_GLYPH_L);
	assert(tile(11u,23u) == BA_TILE_GLYPH_B);

	BA_VideoDrawTitleMenu(0u, 3u, BA_TITLE_STATUS_NONE);
	assert(tile(8u,10u) == BA_TILE_GLYPH_GT);
	assert(tile(8u,12u) != BA_TILE_GLYPH_GT);
	assert(tile(24u,10u) == BA_TILE_GLYPH_3);

	BA_VideoDrawTitleMenu(1u, 9u, BA_TITLE_STATUS_NONE);
	assert(tile(8u,10u) != BA_TILE_GLYPH_GT);
	assert(tile(8u,12u) == BA_TILE_GLYPH_GT);
	assert(tile(24u,10u) == BA_TILE_GLYPH_9);

	BA_VideoDrawTitleMenu(2u, 9u, BA_TITLE_STATUS_WAIT);
	assert(tile(13u,18u) == BA_TILE_GLYPH_W);
	assert(tile(16u,18u) == BA_TILE_GLYPH_T);
	BA_VideoDrawTitleMenu(2u, 9u, BA_TITLE_STATUS_NET_OFF);
	assert(tile(12u,18u) == BA_TILE_GLYPH_N);
	assert(tile(18u,18u) == BA_TILE_GLYPH_F);
	return 0;
}
