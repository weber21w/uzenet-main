#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0u;
	g.ticks = 0u;
	g.stop = 10;
	BA_GameUpdateTo(&g, 1u);
	assert(g.stop == 9);
	g.event_flags |= BA_GAME_INTERNAL_PRESTOP;
	g.waiting_count = 1u;
	g.board[0][1] = BA_MakeBasic(1u, BA_CELL_STATE_WAITING, 10u, 0u);
	BA_GameUpdateTo(&g, 5u);
	assert(g.stop == 9); /* real pre-stop/timed clear freezes earned stop */
	g.event_flags &= (u8)~BA_GAME_INTERNAL_PRESTOP;
	g.waiting_count = 0u;
	g.board[0][1] = BA_CELL_EMPTY;
	BA_GameUpdateTo(&g, 6u);
	assert(g.stop == 8);
	return 0;
}
