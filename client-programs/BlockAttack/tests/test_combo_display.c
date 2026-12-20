#include <assert.h>

/* Include the implementation so this regression test can exercise the
 * internal clear pass without widening the production API. */
#include "../ba_game.c"

int main(void)
{
	BA_Game g;

	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);
	BA_ClearBoard(&g);
	g.pixels = 1u;
	/* Fully entered support row keeps the row-1 clear stable. */
	g.board[0][0] = 0u;
	g.board[1][0] = 1u;
	g.board[2][0] = 4u;
	g.board[0][1] = 2;
	g.board[1][1] = 2;
	g.board[2][1] = 2;

	BA_ClearBlocks(&g);
	assert(g.combo == 3u);
	assert(g.combo_ticks == BA_COMBO_DISPLAY_TICKS);

	/* The indicator must survive 35 native simulation frames. */
	BA_GameUpdateTo(&g, 35UL);
	assert(g.combo == 3u);
	assert(g.combo_ticks == 1u);

	BA_GameUpdateTo(&g, 36UL);
	assert(g.combo == 0u);
	assert(g.combo_ticks == 0u);

	return 0;
}
