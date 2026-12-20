#include <assert.h>
#include "../ba_game.c"

static void Prepare(BA_Game *g)
{
	BA_GameNew(g, 1UL, 0u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(g);
	g->game_started_at = 0u;
	g->ticks = 1u;
	g->pixels = 1u;
}

int main(void)
{
	BA_Game g;
	u32 frame;

	/* Supported swap is non-matchable for exactly four native frames. */
	Prepare(&g);
	g.cursor_x = 0u;
	g.cursor_y = 0u;
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][0] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[0][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][1] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	BA_FindTowerHeight(&g);
	assert(BA_GameTrySwitchAtCursor(&g));
	assert(BA_IsFalling(g.board[0][1]));
	assert(BA_GetCellEventTimer(g.board[0][1]) == 4u);
	BA_GameUpdateTo(&g, 4u);
	assert(BA_IsFalling(g.board[0][1]));
	assert(BA_GetCellEventTimer(g.board[0][1]) == 1u);
	BA_GameUpdateTo(&g, 5u);
	assert(BA_CellIsStableBasic(g.board[0][1]));
	assert(BA_CellIsStableBasic(g.board[1][1]));

	/* A swap-created match is recognized on the same frame the four-frame swap
	 * ends: local detection requests the existing full recognizer only then. */
	Prepare(&g);
	g.cursor_x = 0u;
	g.cursor_y = 0u;
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][0] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][0] = BA_MakeBasic(4u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][0] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[0][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][1] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	BA_FindTowerHeight(&g);
	assert(BA_GameTrySwitchAtCursor(&g));
	BA_GameUpdateTo(&g, 4u);
	assert(g.waiting_count == 0u);
	BA_GameUpdateTo(&g, 5u);
	assert(g.waiting_count == 3u);
	assert(BA_IsWaiting(g.board[1][1]));
	assert(BA_IsWaiting(g.board[2][1]));
	assert(BA_IsWaiting(g.board[3][1]));

	/* Unsupported native falling moves exactly one board row each frame. */
	Prepare(&g);
	g.ticks = 0u;
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[0][3] = BA_MakeBasic(5u, BA_CELL_STATE_FALLING, 0u, 0u);
	g.active_rows = (u16)(1u << 3u);
	BA_FindTowerHeight(&g);
	BA_GameUpdateTo(&g, 1u);
	assert(BA_GetCellColor(g.board[0][2]) == 5u);
	BA_GameUpdateTo(&g, 2u);
	assert(BA_GetCellColor(g.board[0][1]) == 5u);
	BA_GameUpdateTo(&g, 3u);
	assert(BA_CellIsStableBasic(g.board[0][1]));

	/* A panel exposed by a pop hovers for nine frames, then makes its first
	 * one-row fall on the ninth subsequent native update. */
	Prepare(&g);
	g.ticks = 0u;
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][0] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][0] = BA_MakeBasic(4u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[0][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][1] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[0][2] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	BA_FindTowerHeight(&g);
	for (frame = 1u; frame <= 60u; frame++) {
		BA_GameUpdateTo(&g, frame);
		g.pop_count = 0u;
	}
	assert(BA_IsFalling(g.board[0][2]));
	assert(BA_GetCellEventTimer(g.board[0][2]) == 9u);
	BA_GameUpdateTo(&g, 68u);
	assert(BA_GetCellColor(g.board[0][2]) == 5u);
	assert(BA_GetCellEventTimer(g.board[0][2]) == 1u);
	BA_GameUpdateTo(&g, 69u);
	assert(BA_GetCellColor(g.board[0][1]) == 5u);

	return 0;
}
