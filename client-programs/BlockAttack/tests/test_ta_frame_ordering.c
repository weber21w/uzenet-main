#include <assert.h>
#include "../ba_game.c"

static void Prepare(BA_Game *g)
{
	BA_GameNew(g, 7UL, 1u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(g);
	g->game_started_at = 0u;
	g->ticks = 0u;
	g->pixels = 1u;
	g->stop = 0;
	g->active_rows = 0u;
	g->event_flags = 0u;
	BA_SchedSetMatch(g, BA_MATCH_SCAN_RELOAD);
}

int main(void)
{
	BA_Game g;
	u8 x;

	/* Three chain-tagged panels land together.  The last local landing check must
	 * request recognition on this same frame, and one surviving chain tag is
	 * sufficient to continue the existing chain. */
	Prepare(&g);
	for (x = 0u; x < 3u; x++) {
		g.board[x][0] = BA_MakeBasic((u8)(x + 3u), BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][1] = BA_MakeBasic((u8)(x + 1u), BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][2] = BA_MakeBasic(4u, BA_CELL_STATE_FALLING, 0u, 1u);
	}
	g.chain_size[1] = 1u;
	BA_ChainSetUsed(&g, 1u);
	g.active_rows = (u16)(1u << 2u);
	BA_FindTowerHeight(&g);
	BA_GameUpdateTo(&g, 1u);
	assert(g.waiting_count == 3u);
	assert(g.chain_size[1] == 2u);

	/* If stop expires on exactly the frame that the next chain link lands, the
	 * newly-recognized chain replaces it before top-out/rise decisions can lose
	 * the protection. */
	Prepare(&g);
	for (x = 0u; x < 3u; x++) {
		g.board[x][0] = BA_MakeBasic((u8)(x + 3u), BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][1] = BA_MakeBasic((u8)(x + 1u), BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][2] = BA_MakeBasic(5u, BA_CELL_STATE_FALLING, 0u, 1u);
	}
	g.chain_size[1] = 1u;
	BA_ChainSetUsed(&g, 1u);
	g.active_rows = (u16)(1u << 2u);
	g.stop = 1;
	BA_FindTowerHeight(&g);
	BA_GameUpdateTo(&g, 1u);
	assert(g.chain_size[1] == 2u);
	assert(g.stop == BA_CLASSIC_STOP_CHAIN_FRAMES);

	/* Bottom-up active servicing lets an upper falling panel follow a lower panel
	 * into the cell it vacated on the same native frame. */
	Prepare(&g);
	g.board[0][1] = BA_MakeBasic(2u, BA_CELL_STATE_FALLING, 0u, 0u);
	g.board[0][2] = BA_MakeBasic(3u, BA_CELL_STATE_FALLING, 0u, 0u);
	g.active_rows = (u16)((1u << 1u) | (1u << 2u));
	BA_GameUpdateTo(&g, 1u);
	assert(BA_GetCellColor(g.board[0][0]) == 2u);
	assert(BA_GetCellColor(g.board[0][1]) == 3u);
	assert(BA_CellIsEmpty(g.board[0][2]));
	return 0;
}
