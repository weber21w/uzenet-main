#include <assert.h>

/* Include the implementation to exercise the private post-clear support scan. */
#include "../ba_game.c"

static void verify_garbage_support(u8 garbage_type)
{
	BA_Game g;
	u8 x;

	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);
	BA_ClearBoard(&g);
	g.pixels = 1u;

	/* A complete garbage row supports ordinary blocks directly above it. */
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][0] = BA_MakeGarbage(garbage_type, 17u);
		g.board[x][1] = BA_MakeBasic((u8)(x % g.basic_block_variants),
			BA_CELL_STATE_STABLE, 0u, 0u);
	}

	BA_ClearBlocks(&g);

	for (x = 0u; x < BA_PLAY_COLS; x++) {
		assert(BA_GetCellGarbage(g.board[x][0]) == garbage_type);
		assert(BA_CellIsStableBasic(g.board[x][1]));
		assert(!BA_IsFalling(g.board[x][1]));
	}
}

int main(void)
{
	verify_garbage_support(BA_GARBAGE_NORMAL);
	verify_garbage_support(BA_GARBAGE_GRAY);
	return 0;
}
