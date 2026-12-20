#include <assert.h>
#include "../ba_game.h"

static void ValidatePackedBoard(const BA_Game *g)
{
	u8 x;
	u8 y;
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			BA_Cell cell = g->board[x][y];
			u8 color = BA_GetCellColor(cell);
			if (color == BA_CELL_SPECIAL_COLOR) {
				u8 special = (u8)((cell & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
				assert(special <= BA_CELL_SPECIAL_GRAY);
			}
			else {
				assert(color <= 6u);
			}
		}
	}
}

int main(void)
{
	static const u16 seeds[] = {15u, 83u, 127u, 130u, 151u, 205u, 313u, 409u};
	u8 seed_index;

	for (seed_index = 0u; seed_index < (u8)(sizeof(seeds) / sizeof(seeds[0])); seed_index++) {
		BA_Game g;
		u32 tick;
		BA_GameNew(&g, seeds[seed_index], 0u, 1u, 4u, 2u, 0u);

		for (tick = 0UL; tick <= 5400UL && !g.game_over; tick++) {
			BA_GameUpdateTo(&g, tick);
			assert(g.cursor_x < (BA_PLAY_COLS - 1u));
			assert(g.cursor_y < BA_VISIBLE_ROWS);
			assert(g.send_count <= BA_GARBAGE_QUEUE_MAX);
			assert(g.ai_status <= 6u);
			if (g.ai_status == 2u || g.ai_status == 3u) {
				assert(g.ai_line_to_clear > 0);
				assert(g.ai_line_to_clear <= (s8)BA_VISIBLE_ROWS);
			}
			if (g.ai_status == 4u) {
				assert(g.ai_line_to_clear > 0);
				assert(g.ai_line_to_clear + 2 <= (s8)BA_VISIBLE_ROWS);
			}
			if ((tick % 60UL) == 0UL) {
				ValidatePackedBoard(&g);
			}
		}

		/* Every known historical stall seed must still perform real work. */
		assert(g.lines_cleared > 0u);
		assert(g.score > 0u);
	}
	return 0;
}
