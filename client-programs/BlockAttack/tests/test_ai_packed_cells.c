#include <assert.h>

/* Include the implementation so the private AI search helpers are testable. */
#include "../ba_game.c"

int main(void)
{
	BA_Game g;

	BA_GameNew(&g, 1UL, 0u, 1u, 3u, 0u, 0u);
	BA_ClearBoard(&g);
	g.pixels = 1u;

	/* Stable color matches must ignore packed chain bits. */
	g.board[0][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 7u);
	g.board[1][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_FALLING, 8u, 0u);
	g.board[3][4] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);

	assert(BA_AITypeMatches(g.board[0][4], 2u));
	assert(BA_AITypeMatches(g.board[1][4], 2u));
	assert(!BA_AITypeMatches(g.board[2][4], 2u));
	assert(!BA_AITypeMatches(g.board[3][4], 2u));
	assert(BA_AIFirstTargetX(&g, 4u, 2u) == 0u);
	{
		u8 closest = 0xffu;
		assert(BA_AIClosestTargetX(&g, 4u, 2u, 5u, &closest));
		assert(closest == 1u);
	}

	/* Special cells still use exact matching rather than low color bits. */
	g.board[4][4] = BA_CELL_POPPED;
	assert(BA_AITypeMatches(g.board[5][4], BA_CELL_EMPTY));
	assert(!BA_AITypeMatches(g.board[4][4], BA_CELL_EMPTY));
	assert(BA_AITypeMatches(g.board[4][4], BA_CELL_POPPED));

	/* Horizontal planning must recognize packed stable blocks as a color run. */
	BA_ClearBoard(&g);
	g.pixels = 1u;
	g.ai_line_to_clear = 4;
	g.ai_color_to_clear = 2;
	g.ai_status = 2u;
	g.cursor_x = 0u;
	g.cursor_y = 3u;
	g.board[0][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 1u);
	g.board[1][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 2u);
	g.board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 3u);
	BA_AI_ClearHori(&g);
	/* Already-contiguous triples need no AI swap; the 50 ms match scan owns them. */
	assert(g.ai_status == 0u);

	return 0;
}
