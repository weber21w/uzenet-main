#include <assert.h>

/* Include the implementation to exercise private garbage traversal helpers. */
#include "../ba_game.c"


static u32 test_rand = 1UL;

static u8 next_test_rand(void)
{
	test_rand = test_rand * 1103515245UL + 12345UL;
	return (u8)(test_rand >> 24);
}

static void verify_random_component(BA_Game *g)
{
	u8 expected[BA_COLS][BA_ROWS] = {{0u}};
	u8 queue_x[BA_COLS * BA_ROWS];
	u8 queue_y[BA_COLS * BA_ROWS];
	u8 head = 0u;
	u8 tail = 0u;
	u8 seed_x = (u8)(next_test_rand() % BA_PLAY_COLS);
	u8 seed_y = (u8)(next_test_rand() % BA_ROWS);
	u8 x;
	u8 y;

	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			if ((next_test_rand() & 3u) != 0u) {
				g->board[x][y] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 40u);
			}
			else {
				g->board[x][y] = BA_CELL_EMPTY;
			}
		}
	}
	g->board[seed_x][seed_y] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 40u);

	expected[seed_x][seed_y] = 1u;
	queue_x[tail] = seed_x;
	queue_y[tail] = seed_y;
	tail++;
	while (head < tail) {
		s8 cx = (s8)queue_x[head];
		s8 cy = (s8)queue_y[head];
		static const s8 dx[4] = {-1, 1, 0, 0};
		static const s8 dy[4] = {0, 0, -1, 1};
		u8 direction;
		head++;
		for (direction = 0u; direction < 4u; direction++) {
			s8 nx = (s8)(cx + dx[direction]);
			s8 ny = (s8)(cy + dy[direction]);
			if (nx >= 0 && nx < (s8)BA_PLAY_COLS && ny >= 0 && ny < (s8)BA_ROWS &&
				!expected[(u8)nx][(u8)ny] &&
				BA_GetCellGarbage(g->board[(u8)nx][(u8)ny]) == BA_GARBAGE_NORMAL) {
				expected[(u8)nx][(u8)ny] = 1u;
				queue_x[tail] = (u8)nx;
				queue_y[tail] = (u8)ny;
				tail++;
			}
		}
	}

	BA_MarksReset();
	assert(BA_FirstGarbageMarker(g, (s8)seed_x, (s8)seed_y) == 1);
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			assert(BA_MarkGet(ba_garbage_to_be_cleared, x, y) == expected[x][y]);
		}
	}
}

static void fill_normal(BA_Game *g, u16 id)
{
	u8 x;
	u8 y;
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			g->board[x][y] = BA_MakeGarbage(BA_GARBAGE_NORMAL, id);
		}
	}
}

int main(void)
{
	BA_Game g;
	u8 x;
	u8 y;
	BA_Cell lookalike;
	u16 trial;

	BA_GameNew(&g, 1UL, 1u, 0u, 3u, 0u, 0u);
	BA_ClearBoard(&g);

	for (trial = 0u; trial < 250u; trial++) {
		verify_random_component(&g);
	}

	/* Worst-case connected component: all 180 cells, with constant stack use. */
	fill_normal(&g, 10u);
	BA_MarksReset();
	assert(BA_FirstGarbageMarker(&g, 0, 0) == 1);
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			assert(BA_MarkGet(ba_garbage_to_be_cleared, x, y));
		}
	}


	/* Touching one normal garbage object must not absorb an adjacent object with
	 * a different creation ID. */
	BA_ClearBoard(&g);
	BA_MarksReset();
	for (x = 0u; x < 3u; x++) g.board[x][5] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 50u);
	for (x = 3u; x < 6u; x++) g.board[x][5] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 51u);
	assert(BA_FirstGarbageMarker(&g, 2, 5) == 1);
	for (x = 0u; x < 3u; x++) assert(BA_MarkGet(ba_garbage_to_be_cleared, x, 5u));
	for (x = 3u; x < 6u; x++) assert(!BA_MarkGet(ba_garbage_to_be_cleared, x, 5u));

	/* Only the exposed row converts; higher rows remain garbage. */
	BA_ClearBoard(&g);
	BA_MarksReset();
	for (y = 5u; y <= 7u; y++) {
		for (x = 1u; x <= 4u; x++) {
			g.board[x][y] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 22u);
			BA_MarkSet(ba_garbage_to_be_cleared, x, y);
		}
	}
	assert(BA_GarbageClearer(&g, 1, 5, 22u, 1u, 3u) == 1);
	for (x = 1u; x <= 4u; x++) {
		assert(BA_IsHanging(g.board[x][5]));
		assert(BA_GetBlockChain(g.board[x][5]) == 3u);
		assert(BA_GetCellGarbage(g.board[x][6]) == BA_GARBAGE_NORMAL);
		assert(BA_GetCellGarbage(g.board[x][7]) == BA_GARBAGE_NORMAL);
	}
	for (y = 5u; y <= 7u; y++) {
		for (x = 1u; x <= 4u; x++) {
			assert(!BA_MarkGet(ba_garbage_to_be_cleared, x, y));
		}
	}

	/* Packed timer/chain bits may numerically resemble an object ID. */
	BA_ClearBoard(&g);
	BA_MarksReset();
	g.board[0][5] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 10u);
	lookalike = BA_MakeBasic(2u, BA_CELL_STATE_HANGING, 10u, 0u);
	assert(BA_GetGarbageId(lookalike) == 10u);
	g.board[1][5] = lookalike;
	BA_MarkSet(ba_garbage_to_be_cleared, 0u, 5u);
	assert(BA_GarbageClearer(&g, 0, 5, 10u, 1u, 1u) == 1);
	assert(g.board[1][5] == lookalike);

	/* A marked gray row must not seed unrelated normal-garbage expansion. */
	BA_ClearBoard(&g);
	BA_MarksReset();
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][5] = BA_MakeGarbage(BA_GARBAGE_GRAY, 30u);
		g.board[x][6] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 31u);
	}
	assert(BA_FirstGarbageMarker(&g, 0, 5) == 1);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		assert(BA_MarkGet(ba_garbage_to_be_cleared, x, 5u));
		assert(!BA_MarkGet(ba_garbage_to_be_cleared, x, 6u));
	}

	return 0;
}
