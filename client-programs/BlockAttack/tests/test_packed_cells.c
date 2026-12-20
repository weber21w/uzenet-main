#include <assert.h>

/* Include the implementation to exercise private packed-cell helpers. */
#include "../ba_game.c"

int main(void)
{
	BA_Cell block;
	BA_Cell garbage;
	BA_Game g;

	assert(BA_CELL_EMPTY != BA_CELL_POPPED);
	assert(!BA_CellIsBasic(BA_CELL_EMPTY));
	assert(BA_CellIsEmpty(BA_CELL_EMPTY));
	assert(BA_GetCellGarbage(BA_CELL_EMPTY) == 0u);

	block = BA_MakeBasic(6u, BA_CELL_STATE_HANGING, 40u, 31u);
	assert(BA_CellIsBasic(block));
	assert(!BA_CellIsStableBasic(block));
	assert(BA_GetCellColor(block) == 6u);
	assert(BA_IsHanging(block));
	assert(!BA_IsWaiting(block));
	assert(BA_GetCellEventTimer(block) == 40u);
	assert(BA_GetBlockChain(block) == 31u);

	block = BA_BlockWithStateTimer(block, BA_CELL_STATE_WAITING, 20u);
	assert(BA_IsWaiting(block));
	assert(BA_GetCellEventTimer(block) == 20u);
	assert(BA_GetBlockChain(block) == 31u);

	block = BA_GetBlockWithoutChain(block);
	assert(BA_GetBlockChain(block) == 0u);
	assert(BA_IsWaiting(block));
	assert(BA_GetCellEventTimer(block) == 20u);

	garbage = BA_MakeGarbage(BA_GARBAGE_NORMAL, BA_GARBAGE_ID_MAX);
	assert(!BA_CellIsBasic(garbage));
	assert(BA_GetCellGarbage(garbage) == BA_GARBAGE_NORMAL);
	assert(BA_GetGarbageId(garbage) == BA_GARBAGE_ID_MAX);
	garbage = BA_MakeGarbage(BA_GARBAGE_GRAY, 1234u);
	assert(BA_GetCellGarbage(garbage) == BA_GARBAGE_GRAY);
	assert(BA_GetGarbageId(garbage) == 1234u);

	/* A chained color-zero block must not retain a stale chain after landing. */
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);
	BA_ClearBoard(&g);
	g.pixels = 1u;
	g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[0][1] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 3u);
	BA_ClearBlocks(&g);
	assert(BA_GetBlockChain(g.board[0][1]) == 0u);

	return 0;
}
