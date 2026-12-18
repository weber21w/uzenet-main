#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0u;
	g.ticks = 1u;
	g.cursor_x = 0u;
	g.cursor_y = 0u; /* swap logical row 1 */
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][0] = BA_CELL_EMPTY;
	g.board[0][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][1] = BA_CELL_EMPTY;
	assert(BA_GameTrySwitchAtCursor(&g));
	assert(BA_CellIsEmpty(g.board[0][1]));
	assert(BA_GetCellColor(g.board[1][1]) == 2u);
	assert(BA_IsFalling(g.board[1][1]));
	assert(BA_GetCellEventTimer(g.board[1][1]) == (u8)(BA_CLASSIC_SWAP_FRAMES + BA_CLASSIC_HOVER_FRAMES));
	/* A swapped panel cannot match while its compact swap/hover state is live. */
	assert(!BA_CellInImmediateMatch(&g, 1u, 1u));
	return 0;
}
