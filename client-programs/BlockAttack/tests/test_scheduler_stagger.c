#include <assert.h>
#include "../ba_game.c"

static void make_latent_match(BA_Game *g)
{
	u8 x;
	BA_ClearBoard(g);
	g->game_started_at = 0UL;
	g->ticks = 0UL;
	g->stop = 30000;
	g->pixels = 1u;
	for (x = 0u; x < BA_PLAY_COLS; x++)
		g->board[x][0] = BA_MakeBasic((u8)((x + 1u) % 6u), BA_CELL_STATE_STABLE, 0u, 0u);
	for (x = 0u; x < 3u; x++)
		g->board[x][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	BA_FindTowerHeight(g);
}

int main(void)
{
	BA_Versus vs;
	BA_NewVersus(&vs, 7UL, 0u, 3u, 2u, 0u, 0u);
	make_latent_match(&vs.p1);
	make_latent_match(&vs.p2);
	BA_SchedSetMatch(&vs.p1, BA_MATCH_SCAN_RELOAD);
	BA_SchedSetMatch(&vs.p2, 0u);

	/* P2 owns frame 1 (~16.7 ms); P1 must still be untouched. */
	BA_GameUpdateTo(&vs.p1, 1UL);
	BA_GameUpdateTo(&vs.p2, 1UL);
	assert(BA_CellIsStableBasic(vs.p1.board[0][1]));
	assert(BA_IsWaiting(vs.p2.board[0][1]));

	/* P1's first heavy slot arrives on frame 3 = 50 ms. */
	BA_GameUpdateTo(&vs.p1, 3UL);
	assert(BA_IsWaiting(vs.p1.board[0][1]));
	return 0;
}
