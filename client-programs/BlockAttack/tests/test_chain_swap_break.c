#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	BA_Cell chained;
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0u;
	g.ticks = 1u;
	g.cursor_x = 0u;
	g.cursor_y = 0u;
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][0] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	chained = BA_BlockWithChain(BA_MakeBasic(4u, BA_CELL_STATE_STABLE, 0u, 3u), 3u);
	g.board[0][1] = chained;
	g.board[1][1] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	assert(BA_GameTrySwitchAtCursor(&g));
	assert((g.board[1][1] & BA_CELL_CHAIN_MASK) == 0u);
	assert((g.board[0][1] & BA_CELL_CHAIN_MASK) == 0u);
	return 0;
}
