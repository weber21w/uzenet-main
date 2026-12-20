#include <assert.h>

/* Exercise internal chain propagation without widening the production API. */
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u32 frame;

	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 2u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0UL;
	g.ticks = 0UL;
	g.pixels = 1u;

	/* Row 0 is the non-matchable incoming floor.  Build the same five-panel T
	 * one row higher.  The three color-3 panels then fall onto row 1 and must
	 * continue the same chain as 2x. */
	g.board[0][0] = 0u; g.board[1][0] = 1u; g.board[2][0] = 4u;
	g.board[3][0] = 0u; g.board[4][0] = 1u; g.board[5][0] = 4u;
	g.board[0][1] = 2u;
	g.board[1][1] = 2u;
	g.board[2][1] = 2u;
	g.board[1][2] = 2u;
	g.board[1][3] = 2u;
	g.board[0][2] = 3u;
	g.board[1][4] = 3u;
	g.board[2][2] = 3u;

	for (frame = 1UL; frame <= 220UL && g.chain_size[1] < 2u; frame++) {
		BA_GameUpdateTo(&g, frame);
		/* Frontend normally consumes pop events every displayed frame. */
		g.pop_count = 0u;
		g.event_flags &= (u8)~BA_GAME_EVENT_POP;
	}

	assert(g.chain_size[1] == 2u);
	assert(g.chain == 2u);
	assert(g.combo == 3u);
	assert(g.combo_ticks == BA_COMBO_DISPLAY_TICKS);
	/* Classic Normal flash/pop/hover timing moves the second link later. */
	assert(g.ticks == 96UL);

	return 0;
}
