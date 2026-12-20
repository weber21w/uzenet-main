#include <assert.h>
#include "../ba_game.c"

static void AssertSameBoard(const BA_Game *a, const BA_Game *b)
{
	u8 x, y;
	for (x = 0u; x < BA_PLAY_COLS; x++)
		for (y = 0u; y < 8u; y++)
			assert(a->board[x][y] == b->board[x][y]);
}

int main(void)
{
	BA_Versus vs;
	BA_Game control;
	BA_Game disturbed;
	u8 x;

	BA_NewVersus(&vs, 0x12345678UL, 1u, 5u, 1u, 0u, 0u);
	AssertSameBoard(&vs.p1, &vs.p2);
	assert(vs.p1.next_random_number == vs.p2.next_random_number);
	assert(vs.p1.panel_source_row == vs.p2.panel_source_row);

	BA_GameNew(&control, 0x42424242UL, 1u, 0u, 3u, 1u, 0u);
	BA_GameNew(&disturbed, 0x42424242UL, 1u, 0u, 3u, 1u, 0u);
	/* Garbage conversion consumes only the independent garbage RNG. */
	for (x = 0u; x < 24u; x++) (void)BA_GarbageRand2(&disturbed);
	assert(control.next_random_number == disturbed.next_random_number);
	assert(control.garbage_random_number != disturbed.garbage_random_number);

	control.game_started_at = disturbed.game_started_at = 0u;
	control.ticks = disturbed.ticks = 1u;
	control.tower_height = disturbed.tower_height = 6u;
	assert(BA_GameTryPushLine(&control));
	assert(BA_GameTryPushLine(&disturbed));
	for (x = 0u; x < BA_PLAY_COLS; x++)
		assert(control.board[x][0] == disturbed.board[x][0]);
	return 0;
}
