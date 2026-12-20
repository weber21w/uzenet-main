#include <assert.h>
#include "../ba_game.c"

static u8 ColumnHeight(const BA_Game *g, u8 x)
{
	u8 y;
	u8 h = 0u;
	for (y = 0u; y < 7u; y++) {
		if (BA_CellIsBasic(g->board[x][y])) h++;
	}
	return h;
}

int main(void)
{
	BA_Game g;
	u8 x, y;
	u8 total = 0u;

	/* Seed 1 exercises repeated trimming of the same column.  The old artificial
	 * four-cut cap could never produce a height-2 opening column. */
	BA_GameNew(&g, 1UL, 1u, 0u, 3u, 1u, 0u);
	for (x = 0u; x < BA_PLAY_COLS; x++) total = (u8)(total + ColumnHeight(&g, x));
	assert(total == 30u); /* seven full rows minus exactly twelve cuts */
	assert(ColumnHeight(&g, 1u) == 2u);

	/* Every surviving source panel obeys classic Normal's full adjacent denial
	 * and differs from the generated source panel directly below. */
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		for (y = 0u; y < 7u; y++) {
			if (!BA_CellIsBasic(g.board[x][y])) continue;
			if (x > 0u && BA_CellIsBasic(g.board[x - 1u][y]))
				assert(BA_GetCellColor(g.board[x][y]) != BA_GetCellColor(g.board[x - 1u][y]));
			if (y > 0u && BA_CellIsBasic(g.board[x][y - 1u]))
				assert(BA_GetCellColor(g.board[x][y]) != BA_GetCellColor(g.board[x][y - 1u]));
		}
	}

	/* Garbage conversion has an independent RNG, but follows the same local
	 * horizontal/vertical denial when choosing the replacement colors. */
	BA_ClearBoard(&g);
	g.garbage_random_number = 0x12345678UL;
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][1] = BA_MakeBasic(x, BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][2] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 10u);
	}
	assert(BA_GarbageClearer(&g, 0, 2, 10u, 1u, 0u) == 1);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		assert(BA_CellIsBasic(g.board[x][2]));
		assert(BA_GetCellColor(g.board[x][2]) != BA_GetCellColor(g.board[x][1]));
		if (x > 0u)
			assert(BA_GetCellColor(g.board[x][2]) != BA_GetCellColor(g.board[x - 1u][2]));
	}
	return 0;
}
