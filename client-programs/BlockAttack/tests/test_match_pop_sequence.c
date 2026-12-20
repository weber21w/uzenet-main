#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u32 frame;

	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 2u, 0u);
	BA_ClearBoard(&g);
	g.game_started_at = 0u;
	g.ticks = 0u;
	g.pixels = 1u;
	g.board[0][0] = 0u;
	g.board[1][0] = 1u;
	g.board[2][0] = 4u;
	g.board[0][1] = 2u;
	g.board[1][1] = 2u;
	g.board[2][1] = 2u;
	BA_FindTowerHeight(&g);

	/* Normal match scan is still the 50 ms safety/recognition lattice. */
	BA_GameUpdateTo(&g, 3u);
	assert(g.waiting_count == 3u);
	assert(BA_GetCellEventTimer(g.board[0][1]) == BA_CLASSIC_FIRST_POP_FRAMES);
	assert(BA_GetCellEventTimer(g.board[1][1]) == BA_WAITING_UNARMED_TIMER);
	assert(BA_GetCellEventTimer(g.board[2][1]) == BA_WAITING_UNARMED_TIMER);

	/* Once recognized, WAITING is native-frame exact: 57 frames to the first
	 * pop and exactly eight frames between subsequent panels. */
	for (frame = 4u; frame < 60u; frame++) {
		BA_GameUpdateTo(&g, frame);
		assert(g.pop_count == 0u);
	}
	BA_GameUpdateTo(&g, 60u);
	assert(g.pop_count == 1u);
	assert(g.pop_x[0] == 0u && g.pop_y[0] == 1u && g.pop_color[0] == 2u);
	assert(g.waiting_count == 2u);
	g.pop_count = 0u;

	BA_GameUpdateTo(&g, 67u);
	assert(g.pop_count == 0u);
	BA_GameUpdateTo(&g, 68u);
	assert(g.pop_count == 1u && g.pop_x[0] == 1u);
	assert(g.waiting_count == 1u);
	g.pop_count = 0u;

	BA_GameUpdateTo(&g, 75u);
	assert(g.pop_count == 0u);
	BA_GameUpdateTo(&g, 76u);
	assert(g.pop_count == 1u && g.pop_x[0] == 2u);
	assert(g.waiting_count == 0u);

	return 0;
}
