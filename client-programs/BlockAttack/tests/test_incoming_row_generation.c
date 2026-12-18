#include <assert.h>

/* Exercise the internal row generator without widening the production API. */
#include "../ba_game.c"

static void PreparePush(BA_Game *g, u32 rng_state)
{
	u8 x;
	BA_GameNew(g, 1UL, 0u, 0u, 3u, 0u, 0u);
	BA_ClearBoard(g);
	g->ticks = 240UL;
	g->game_started_at = 180UL;
	g->tower_height = 2u;
	g->chain = 0u;
	g->next_random_number = rng_state;
	{
		u8 colors[BA_PLAY_COLS];
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			/* These become rows 1 and 2 after BA_GamePushLine(). */
			colors[x] = (u8)((x + 3u) % 6u);
			g->board[x][0] = BA_MakeBasic(colors[x], BA_CELL_STATE_STABLE, 0u, 0u);
			g->board[x][1] = g->board[x][0];
		}
		g->panel_source_row = BA_PackSourceRow(colors);
	}
}

static void AssertIncomingRowHasNoConflicts(const BA_Game *g)
{
	u8 x;
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		assert(BA_CellIsStableBasic(g->board[x][0]));
		assert(BA_GetCellColor(g->board[x][0]) != BA_GetCellColor(g->board[x][1]));
		if (x > 0u) {
			assert(BA_GetCellColor(g->board[x][0]) != BA_GetCellColor(g->board[x - 1u][0]));
		}
	}
}

int main(void)
{
	BA_Game g;
	u32 seed;

	/* RNG state 3 produces color 3 on the initial draw and both old rerolls. */
	PreparePush(&g, 3UL);
	BA_GamePushLine(&g);
	assert(BA_GetCellColor(g.board[0][1]) == 3u);
	assert(BA_GetCellColor(g.board[0][2]) == 3u);
	assert(BA_GetCellColor(g.board[0][0]) != 3u);
	AssertIncomingRowHasNoConflicts(&g);

	/* Broader deterministic coverage for both left and below constraints. */
	for (seed = 1UL; seed <= 2048UL; seed++) {
		PreparePush(&g, seed);
		BA_GamePushLine(&g);
		AssertIncomingRowHasNoConflicts(&g);
	}
	return 0;
}
