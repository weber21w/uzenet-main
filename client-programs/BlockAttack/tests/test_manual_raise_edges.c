#include <assert.h>
#include "../ba_game.c"

static void Prepare(BA_Game *g)
{
	u8 x, y;
	BA_GameNew(g, 3UL, 0u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(g);
	for (x = 0u; x < BA_PLAY_COLS; x++)
		for (y = 0u; y < 4u; y++)
			g->board[x][y] = BA_MakeBasic((u8)((x + y) % 6u), BA_CELL_STATE_STABLE, 0u, 0u);
	g->tower_height = 4u;
	g->game_started_at = 0u;
	g->ticks = 100u;
	g->active_rows = 0u;
	g->garbage_drop_phase &= (u8)~BA_GARBAGE_PREV_ACTIVE_FLAG;
}

int main(void)
{
	BA_Game g;
	u8 pushed;
	Prepare(&g);
	assert(BA_GameTryManualRaise(&g, &pushed));
	assert(!pushed);

	Prepare(&g);
	g.event_flags |= BA_GAME_INTERNAL_GARBAGE_FALLING;
	assert(BA_GameGarbageRiseLocked(&g));
	assert(!BA_GameTryManualRaise(&g, &pushed));

	Prepare(&g);
	g.garbage_shake_frames = 18u;
	assert(BA_GameGarbageRiseLocked(&g));
	assert(!BA_GameTryManualRaise(&g, &pushed));
	return 0;
}
