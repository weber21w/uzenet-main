#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 2u, 0u);
	BA_ClearBoard(&g);
	g.pixels = 1u;
	/* Fully entered support row keeps the row-1 clear stable. */
	g.board[0][0] = 0u;
	g.board[1][0] = 1u;
	g.board[2][0] = 4u;
	g.board[0][1] = 2u;
	g.board[1][1] = 2u;
	g.board[2][1] = 2u;

	/* Frames 1-2 avoid the expensive global clear scan. */
	BA_GameUpdateTo(&g, 1UL);
	assert(!BA_IsWaiting(g.board[0][1]));
	BA_GameUpdateTo(&g, 2UL);
	assert(!BA_IsWaiting(g.board[0][1]));

	/* Frame 3 is exactly 50 ms and recognizes the match. */
	BA_GameUpdateTo(&g, 3UL);
	assert(BA_IsWaiting(g.board[0][1]));
	assert(BA_IsWaiting(g.board[1][1]));
	assert(BA_IsWaiting(g.board[2][1]));
	return 0;
}
