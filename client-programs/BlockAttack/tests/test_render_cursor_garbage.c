#include <assert.h>
#include "../ba_render.h"
#include "../ba_video.h"

BA_VideoState ba_video;
void BA_ParticlesDraw(void) {}
void BA_ParticlesSpawnBlock(u8 x, u8 y, u8 color) { (void)x; (void)y; (void)color; }

static BA_Cell make_basic(u8 color, u8 state, u8 timer, u8 chain)
{
	return (BA_Cell)((color & 7u) |
		((BA_Cell)(state & 3u) << BA_CELL_STATE_SHIFT) |
		((BA_Cell)(timer & 63u) << BA_CELL_TIMER_SHIFT) |
		((BA_Cell)(chain & 31u) << BA_CELL_CHAIN_SHIFT));
}

static BA_Cell make_garbage(u8 subtype, u16 id)
{
	return (BA_Cell)(BA_CELL_SPECIAL_COLOR |
		((BA_Cell)(subtype == BA_GARBAGE_GRAY ? BA_CELL_SPECIAL_GRAY : BA_CELL_SPECIAL_GARBAGE) << BA_CELL_SPECIAL_SHIFT) |
		((BA_Cell)(id & BA_GARBAGE_ID_MAX) << BA_CELL_GARBAGE_ID_SHIFT));
}

int main(void)
{
	BA_Game g = {0};
	u8 q;
	u8 x;
	u8 y;

	for (x = 0u; x < BA_PLAY_COLS; x++) {
		for (y = 0u; y < BA_ROWS; y++) g.board[x][y] = BA_CELL_EMPTY;
	}
	g.game_over = 0u;
	g.cursor_x = 2u;
	g.cursor_y = 3u; /* board row 4 */
	g.board[2][4] = 3u;
	g.board[3][4] = 3u;

	/* Cursor no longer changes background tile selection at all. */
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTileAt(&g, 2u, 4u, q) == BA_BLOCK_TILE(3u, q));
		assert(BA_RenderCellQuadTileAt(&g, 3u, 4u, q) == BA_BLOCK_TILE(3u, q));
	}

	/* Matched/pre-pop art is identical with or without cursor coverage. */
	g.board[2][4] = make_basic(4u, BA_CELL_STATE_WAITING, 10u, 0u);
	g.board[3][4] = make_basic(4u, BA_CELL_STATE_WAITING, 10u, 0u);
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTile(g.board[2][4], q) == BA_BLOCK_MATCH_TILE(4u, q));
		assert(BA_RenderCellQuadTileAt(&g, 2u, 4u, q) == BA_BLOCK_MATCH_TILE(4u, q));
		assert(BA_RenderCellQuadTileAt(&g, 3u, 4u, q) == BA_BLOCK_MATCH_TILE(4u, q));
	}

	/* The final pre-pop steps blink normal/matched but finish on matched art. */
	g.board[2][4] = make_basic(4u, BA_CELL_STATE_WAITING, 3u, 0u);
	g.board[3][4] = make_basic(4u, BA_CELL_STATE_WAITING, 2u, 0u);
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTile(g.board[2][4], q) == BA_BLOCK_TILE(4u, q));
		assert(BA_RenderCellQuadTile(g.board[3][4], q) == BA_BLOCK_MATCH_TILE(4u, q));
	}
	g.board[2][4] = make_basic(4u, BA_CELL_STATE_WAITING, 0u, 0u);
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTile(g.board[2][4], q) == BA_BLOCK_MATCH_TILE(4u, q));
	}

	/* Newly exposed garbage panels flash briefly, then use normal artwork. */
	g.board[4][7] = make_basic(2u, BA_CELL_STATE_HANGING, BA_HANGTIME, 0u);
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTile(g.board[4][7], q) == BA_BLOCK_MATCH_TILE(2u, q));
	}
	g.board[4][7] = make_basic(2u, BA_CELL_STATE_HANGING, 10u, 0u);
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTile(g.board[4][7], q) == BA_BLOCK_TILE(2u, q));
	}

	g.board[2][4] = BA_CELL_EMPTY;
	g.board[3][4] = BA_CELL_EMPTY;
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTileAt(&g, 2u, 4u, q) == BA_TILE_EMPTY);
		assert(BA_RenderCellQuadTileAt(&g, 3u, 4u, q) == BA_TILE_EMPTY);
	}

	g.board[0][8] = make_garbage(BA_GARBAGE_NORMAL, 7u);
	g.board[1][8] = make_garbage(BA_GARBAGE_GRAY, 8u);
	for (q = 0u; q < 4u; q++) {
		assert(BA_RenderCellQuadTileAt(&g, 0u, 8u, q) == BA_GARBAGE_TILE(BA_TILE_GARBAGE_BASE, q));
		assert(BA_RenderCellQuadTileAt(&g, 1u, 8u, q) == BA_GARBAGE_TILE(BA_TILE_GREY_GARBAGE_BASE, q));
	}

	/* Same-ID normal garbage is one continuous slab, not a grid of 16x16 boxes. */
	g.board[0][10] = make_garbage(BA_GARBAGE_NORMAL, 11u);
	g.board[1][10] = make_garbage(BA_GARBAGE_NORMAL, 11u);
	g.board[2][10] = make_garbage(BA_GARBAGE_NORMAL, 11u);
	assert(BA_RenderCellQuadTileAt(&g, 0u, 10u, BA_BLOCK_QUAD_UR) == BA_TILE_GARBAGE_EDGE_TOP);
	assert(BA_RenderCellQuadTileAt(&g, 1u, 10u, BA_BLOCK_QUAD_UL) == BA_TILE_GARBAGE_EDGE_TOP);
	assert(BA_RenderCellQuadTileAt(&g, 1u, 10u, BA_BLOCK_QUAD_BL) == BA_TILE_GARBAGE_EDGE_BOTTOM);
	assert(BA_RenderCellQuadTileAt(&g, 2u, 10u, BA_BLOCK_QUAD_UL) == BA_TILE_GARBAGE_EDGE_TOP);
	assert(BA_RenderCellQuadTileAt(&g, 2u, 10u, BA_BLOCK_QUAD_BL) == BA_TILE_GARBAGE_EDGE_BOTTOM);
	/* A 2-row object gets true patterned fill in its interior quadrants. */
	g.board[0][11] = make_garbage(BA_GARBAGE_NORMAL, 11u);
	g.board[1][11] = make_garbage(BA_GARBAGE_NORMAL, 11u);
	g.board[2][11] = make_garbage(BA_GARBAGE_NORMAL, 11u);
	assert(BA_RenderCellQuadTileAt(&g, 1u, 10u, BA_BLOCK_QUAD_UL) == BA_TILE_GARBAGE_FILL);
	assert(BA_RenderCellQuadTileAt(&g, 1u, 11u, BA_BLOCK_QUAD_BL) == BA_TILE_GARBAGE_FILL);
	return 0;
}
