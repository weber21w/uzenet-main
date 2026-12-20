#include <assert.h>

#include "../ba_game.c"

int main(void)
{
	BA_Game g;

	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 2u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0UL;
	g.pixels = 1u;
	/* Incoming-row floor supports the row-1 clear without matching itself. */
	g.board[0][0] = 0u;
	g.board[1][0] = 1u;
	g.board[2][0] = 4u;
	g.board[0][1] = 2u;
	g.board[1][1] = 2u;
	g.board[2][1] = 2u;
	g.board[0][2] = 4u; /* falls into x0,row1 after the first staggered pop */

	/* Let normal update cadence detect the match and run most of its animation. */
	BA_GameUpdateTo(&g, 57UL);
	assert(g.waiting_count > 0u);
	assert(g.board[0][2] != BA_CELL_EMPTY);
	assert(BA_GetCellColor(g.board[0][2]) == 4u);

	/* Once the last panel has popped, gravity resumes on its normal 140 ms cadence. */
	BA_GameUpdateTo(&g, 87UL);
	assert(g.waiting_count == 0u);
	assert(BA_GetCellColor(g.board[0][1]) == 4u || BA_GetCellColor(g.board[0][2]) == 4u);
	/* Native falling has no accumulated gravity backlog. */
	assert(g.active_rows == 0u || (g.active_rows & (u16)0x0007u) != 0u);

	return 0;
}
