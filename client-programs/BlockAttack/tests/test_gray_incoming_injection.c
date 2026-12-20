#include <assert.h>
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u8 x;
	u8 n;
	BA_GameNew(&g, 3UL, 1u, 0u, 3u, 1u, 0u);
	g.game_started_at = 0u;
	g.ticks = 1u;
	for (n = 0u; n < 24u; n++) {
		g.tower_height = 6u;
		assert(BA_GameTryPushLine(&g));
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			assert(BA_CellIsStableBasic(g.board[x][0]));
			assert(BA_GetCellColor(g.board[x][0]) < 6u);
		}
	}
	return 0;
}
