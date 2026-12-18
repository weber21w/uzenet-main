#include <assert.h>

/* Include implementation to test the staging allocator directly. */
#include "../ba_game.c"

static void PrepareBlankGame(BA_Game *g)
{
	BA_GameNew(g, 1UL, 1u, 0u, 3u, 0u, 0u);
	BA_ClearBoard(g);
	g->next_garbage_number = 10u;
}

static u16 CountGarbageId(const BA_Game *g, u16 id)
{
	u8 x;
	u8 y;
	u16 count = 0u;
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			if (BA_GetCellGarbage(g->board[x][y]) != 0u &&
				BA_GetGarbageId(g->board[x][y]) == id) {
				count++;
			}
		}
	}
	return count;
}

static void TestTallGarbageDoesNotOverwriteOccupiedFollowingRow(void)
{
	BA_Game g;
	u8 x;

	PrepareBlankGame(&g);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][13] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 999u);
	}

	assert(BA_CreateGarbage(&g, BA_PLAY_COLS, 2u) == 1u);
	assert(CountGarbageId(&g, 999u) == BA_PLAY_COLS);
	assert(CountGarbageId(&g, 10u) == (u16)(BA_PLAY_COLS * 2u));
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		assert(g.board[x][12] == BA_CELL_EMPTY);
		assert(BA_GetGarbageId(g.board[x][13]) == 999u);
		assert(BA_GetGarbageId(g.board[x][14]) == 10u);
		assert(BA_GetGarbageId(g.board[x][15]) == 10u);
	}
}

static void TestNoContiguousSpanLeavesBoardUntouched(void)
{
	BA_Game g;
	u8 x;
	u8 y;

	PrepareBlankGame(&g);
	for (y = BA_VISIBLE_ROWS; y < BA_ROWS - 1u; y += 2u) {
		g.board[0][y] = BA_MakeGarbage(BA_GARBAGE_NORMAL, (u16)(100u + y));
	}
	assert(BA_CreateGarbage(&g, BA_PLAY_COLS, 2u) == 0u);
	assert(g.next_garbage_number == 10u);
	assert(CountGarbageId(&g, 10u) == 0u);
	for (y = BA_VISIBLE_ROWS; y < BA_ROWS - 1u; y++) {
		for (x = 1u; x < BA_PLAY_COLS; x++) {
			assert(g.board[x][y] == BA_CELL_EMPTY);
		}
	}
}

static void TestInvalidDimensionsAreRejected(void)
{
	BA_Game g;
	PrepareBlankGame(&g);
	assert(BA_CreateGarbage(&g, 0u, 1u) == 0u);
	assert(BA_CreateGarbage(&g, 1u, 0u) == 0u);
	assert(g.next_garbage_number == 10u);
}

int main(void)
{
	TestTallGarbageDoesNotOverwriteOccupiedFollowingRow();
	TestNoContiguousSpanLeavesBoardUntouched();
	TestInvalidDimensionsAreRejected();
	return 0;
}
