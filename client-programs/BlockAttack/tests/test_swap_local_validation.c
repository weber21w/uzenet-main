#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u8 x;
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 2u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0UL;
	g.ticks = 100UL;
	g.pixels = 1u;
	g.cursor_x = 3u;
	g.cursor_y = 0u; /* swaps row 1 */
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		u8 y;
		for (y = 0u; y < 4u; y++)
			g.board[x][y] = BA_MakeBasic((u8)((x + y + 1u) % 6u), BA_CELL_STATE_STABLE, 0u, 0u);
	}
	g.board[0][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][1] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][1] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);

	assert(BA_GameTrySwitchAtCursor(&g));
	/* An unrelated latent match is not globally scanned by one swap. */
	assert(BA_CellIsStableBasic(g.board[0][4]));
	assert(BA_GetCellColor(g.board[3][1]) == 3u);
	assert(BA_GetCellColor(g.board[4][1]) == 1u);

	BA_ClearBlocks(&g);
	assert(BA_IsWaiting(g.board[0][4]));

	/* A latent vertical triple that still depends on incoming row 0 is not a
	 * real match yet. The bottom visible panel must remain swappable until row 0
	 * is committed upward into ordinary row 1. */
	BA_ClearBoard(&g);
	g.game_started_at = 0UL;
	g.ticks = 100UL;
	g.pixels = 25u;
	g.cursor_x = 3u;
	g.cursor_y = 0u; /* swaps board row 1 */
	g.board[3][0] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][2] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][0] = BA_MakeBasic(4u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][1] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	assert(BA_GameTrySwitchAtCursor(&g));
	assert(BA_GetCellColor(g.board[3][1]) == 3u);
	assert(BA_GetCellColor(g.board[4][1]) == 2u);
	return 0;
}
