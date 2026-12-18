#include <assert.h>

#include "../ba_game.c"

static void TestComboTable(void)
{
	BA_Game g;
	BA_GameNew(&g, 1UL, 1u, 0u, 0u, 1u, 0u);
	g.send_count = 0u;
	BA_QueueComboGarbage(&g, 8u);
	assert(g.send_count == 2u);
	assert(g.send_queue[0].width == 3u && g.send_queue[0].height == 1u);
	assert(g.send_queue[1].width == 4u && g.send_queue[1].height == 1u);

	g.send_count = 0u;
	BA_QueueComboGarbage(&g, 11u);
	assert(g.send_count == 2u);
	assert(g.send_queue[0].width == 5u && g.send_queue[1].width == 6u);

	g.send_count = 0u;
	BA_QueueComboGarbage(&g, 20u);
	assert(g.send_count == 6u);

	g.send_count = 0u;
	BA_QueueComboGarbage(&g, 27u);
	assert(g.send_count == 8u);
}

static void FillToppedOutNoMatches(BA_Game *g)
{
	u8 x, y;
	for (y = 0u; y <= BA_VISIBLE_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			g->board[x][y] = BA_MakeBasic((u8)((x + 2u * y) % 6u), BA_CELL_STATE_STABLE, 0u, 0u);
		}
	}
	BA_FindTowerHeight(g);
	assert(g->tower_height > BA_VISIBLE_ROWS);
}

static void TestClassicTopOut(void)
{
	BA_Game g;
	BA_GameNew(&g, 1UL, 0u, 0u, 0u, 1u, 0u);
	g.game_started_at = 0u;
	g.ticks = 0u;
	FillToppedOutNoMatches(&g);
	/* Health=1 is checked on the next match-scan frame so a simultaneous clear
	 * has a chance to create pre-stop. */
	BA_GameUpdateTo(&g, 2u);
	assert(!g.game_over);
	BA_GameUpdateTo(&g, 3u);
	assert(g.game_over);

	BA_GameNew(&g, 1UL, 0u, 0u, 0u, 1u, 0u);
	g.game_started_at = 0u;
	g.ticks = 0u;
	FillToppedOutNoMatches(&g);
	g.stop = 6;
	BA_GameUpdateTo(&g, 3u);
	assert(!g.game_over);
	assert(g.stop == 3);
}

static void TestClassicNoShockPanels(void)
{
	BA_Game g;
	u8 x, n;
	BA_GameNew(&g, 7UL, 1u, 0u, 0u, 1u, 0u);
	g.game_started_at = 0u;
	g.ticks = 1u;
	for (n = 0u; n < 12u; n++) {
		g.tower_height = 6u;
		assert(BA_GameTryPushLine(&g));
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			assert(BA_GetCellColor(g.board[x][0]) < 6u);
		}
	}
}

int main(void)
{
	TestComboTable();
	TestClassicTopOut();
	TestClassicNoShockPanels();
	return 0;
}
