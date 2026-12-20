#include <assert.h>
#include "../ba_render.h"
#include "../ba_video.h"

BA_VideoState ba_video;
void BA_ParticlesDraw(void) {}
void BA_ParticlesSpawnBlock(u8 x, u8 y, u8 color) { (void)x; (void)y; (void)color; }

static void check_player(const BA_Game *g, u8 field_x, u8 first)
{
	u8 px = (u8)((field_x * 8u) + (g->cursor_x * 16u));
	u8 py = (u8)((BA_FIELD_TOP_TILE_Y * 8u) + ((BA_VISIBLE_ROWS - 1u - g->cursor_y) * 16u));
	assert(sprites[first + 0u].x == px && sprites[first + 0u].y == py && sprites[first + 0u].tileIndex == BA_TILE_CURSOR_SPRITE_UL && sprites[first + 0u].flags == SPRITE_BANK0);
	assert(sprites[first + 1u].x == (u8)(px + 24u) && sprites[first + 1u].y == py && sprites[first + 1u].tileIndex == BA_TILE_CURSOR_SPRITE_UR);
	assert(sprites[first + 2u].x == px && sprites[first + 2u].y == (u8)(py + 8u) && sprites[first + 2u].tileIndex == BA_TILE_CURSOR_SPRITE_BL);
	assert(sprites[first + 3u].x == (u8)(px + 24u) && sprites[first + 3u].y == (u8)(py + 8u) && sprites[first + 3u].tileIndex == BA_TILE_CURSOR_SPRITE_BR);
}

int main(void)
{
	BA_Versus vs = {0};
	vs.p1.cursor_x = 0u;
	vs.p1.cursor_y = 0u;
	vs.p2.cursor_x = 0u;
	vs.p2.cursor_y = 0u;
	BA_RenderUpdateCursorSprites(&vs);
	check_player(&vs.p1, BA_P1_FIELD_TILE_X, 0u);
	check_player(&vs.p2, BA_P2_FIELD_TILE_X, 4u);

	vs.p1.cursor_x = 4u;
	vs.p1.cursor_y = 11u;
	BA_RenderUpdateCursorSprites(&vs);
	check_player(&vs.p1, BA_P1_FIELD_TILE_X, 0u);
	assert(sprites[1].x == 96u);
	assert(sprites[0].y == 16u);

	vs.p1.game_over = 1u;
	BA_RenderUpdateCursorSprites(&vs);
	for (u8 i = 0u; i < 4u; i++) assert((sprites[i].flags & SPRITE_OFF) != 0u);

	BA_RenderUpdateCursorSprites(0);
	for (u8 i = 0u; i < 8u; i++) assert((sprites[i].flags & SPRITE_OFF) != 0u);
	return 0;
}
