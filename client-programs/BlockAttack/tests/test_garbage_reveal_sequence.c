#include <assert.h>

#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u8 x;
	const u16 id = 23u;

	BA_GameNew(&g, 7UL, 0u, 0u, 3u, 2u, 0u);
	BA_ClearBoard(&g);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][5] = BA_MakeGarbage(BA_GARBAGE_NORMAL, id);
	}

	assert(BA_GarbageClearer(&g, 0, 5, id, 1u, 3u) == 1);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		u8 rank_from_right = (u8)(BA_PLAY_COLS - x);
		u8 expected = (u8)(BA_HANGTIME + BA_GARBAGE_REVEAL_STAGGER_STEPS * rank_from_right);
		assert(BA_IsHanging(g.board[x][5]));
		assert(BA_GetCellEventTimer(g.board[x][5]) == expected);
		assert(BA_GetBlockChain(g.board[x][5]) == 3u);
		assert(BA_GetCellGarbage(g.board[x][5]) == 0u);
	}
	/* Rightmost panel reveals first, then proceeds right-to-left. */
	assert(BA_GetCellEventTimer(g.board[5][5]) < BA_GetCellEventTimer(g.board[4][5]));
	assert(BA_GetCellEventTimer(g.board[1][5]) < BA_GetCellEventTimer(g.board[0][5]));

	/* When a converted panel finishes its reveal, it enters the classic short
	 * four-frame garbage hover rather than the normal nine-frame hover. */
	BA_ClearBoard(&g);
	g.board[5][5] = BA_MakeBasic(2u, BA_CELL_STATE_HANGING, 1u, 3u);
	g.tower_height = 6u;
	g.ticks = BA_FRAMELENGTH;
	g.hang_ticks = 0u;
	BA_ClearBlocks(&g);
	assert(BA_IsFalling(g.board[5][5]));
	assert(BA_GetCellEventTimer(g.board[5][5]) == BA_CLASSIC_GARBAGE_HOVER_FRAMES);
	assert((g.active_rows & (u16)(1u << 5u)) != 0u);

	return 0;
}
