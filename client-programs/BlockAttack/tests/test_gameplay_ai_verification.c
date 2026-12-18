#include <assert.h>
#include <string.h>

/* Include the implementation so private AI planning helpers are testable. */
#include "../ba_game.c"

static void PrepareBlankGame(BA_Game *g)
{
	BA_GameNew(g, 1UL, 0u, 1u, 4u, 0u, 0u);
	BA_ClearBoard(g);
	g->ticks = 240UL;
	g->game_started_at = 180UL;
	g->last_ai_move = 0UL;
	g->stop = 30000;
	g->cursor_x = 2u;
	g->cursor_y = 3u;
}

static u16 CountGarbage(const BA_Game *g, u16 id)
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

static void TestAIPlansOnlyReachableRows(void)
{
	BA_Game g;
	u8 x;

	PrepareBlankGame(&g);
	g.tower_height = 13u;
	for (x = 0u; x < 3u; x++) {
		g.board[x][13] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][12] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	}

	BA_AI_StartThink(&g);
	assert(g.ai_scan_line == (s8)BA_VISIBLE_ROWS);
	BA_AI_ThinkRowStep(&g);
	assert(g.ai_status == 3u);
	assert(g.ai_line_to_clear == (s8)BA_VISIBLE_ROWS);

	/* Stale or corrupted plans outside the cursor's swap range are rejected. */
	g.ai_status = 3u;
	g.ai_line_to_clear = (s8)(BA_VISIBLE_ROWS + 1u);
	BA_AI_ClearHori(&g);
	assert(g.ai_status == 0u);
	g.ai_status = 4u;
	g.ai_line_to_clear = (s8)(BA_AI_MAX_VERTICAL_BASE_ROW + 1u);
	g.ai_color_to_clear = 2;
	BA_AI_ClearVertical(&g);
	assert(g.ai_status == 0u);
}

static void TestStaleTowerPlanResets(void)
{
	BA_Game g;
	u8 x;

	PrepareBlankGame(&g);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][1] = BA_MakeBasic((u8)(x % 5u), BA_CELL_STATE_STABLE, 0u, 0u);
	}
	g.board[3][2] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][2] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[5][2] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.ai_status = 2u;
	g.ai_line_to_clear = 2;
	g.cursor_x = 3u;
	g.cursor_y = 1u;

	/* The lower row no longer has the gap used when this plan was made. */
	BA_AI_ClearTower(&g);
	assert(g.ai_status == 0u);
	assert(BA_GetCellColor(g.board[3][2]) == 0u);
	assert(BA_GetCellColor(g.board[4][2]) == 0u);
}

static void TestTowerPlanMakesProgress(void)
{
	BA_Game g;
	u8 x;

	PrepareBlankGame(&g);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][0] = BA_MakeBasic((u8)((x + 2u) % 5u), BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][1] = BA_MakeBasic((u8)((x + 1u) % 5u), BA_CELL_STATE_STABLE, 0u, 0u);
	}
	g.board[3][1] = BA_CELL_EMPTY;
	g.board[0][2] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][2] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][2] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.ai_status = 2u;
	g.ai_line_to_clear = 2;
	g.cursor_x = 2u;
	g.cursor_y = 1u;

	BA_AI_ClearTower(&g);
	assert(g.board[2][2] == BA_CELL_EMPTY);
	assert(BA_CellIsBasic(g.board[3][2]));
	assert((g.board[3][2] & BA_CELL_STATE_MASK) == (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT));
	assert(BA_GetCellColor(g.board[3][2]) == 2u);
}

static void TestFeedPlansAreOneShotAndDefensive(void)
{
	BA_Game g;

	PrepareBlankGame(&g);
	g.tower_height = 5u;
	BA_AI_PlanFound(&g, 5u);
	BA_AI_Move(&g);
	assert(g.lines_cleared == 1u);
	assert(g.ai_status == 0u);

	/* A stale feed plan must never add another row to a dangerous tower. */
	g.tower_height = 9u;
	BA_AI_PlanFound(&g, 5u);
	BA_AI_Move(&g);
	assert(g.lines_cleared == 1u);
	assert(g.ai_status == 0u);
}

static void TestThirtyRowRisePreservesTallGarbage(void)
{
	BA_Game g;
	BA_Garbage garbage;
	u8 x;
	u8 y;
	u16 id;

	PrepareBlankGame(&g);
	g.ai_enabled = 0u;
	g.tower_height = 0u;
	garbage.grey = 0u;
	garbage.width = BA_PLAY_COLS;
	garbage.height = BA_VISIBLE_ROWS;
	BA_GamePushGarbage(&g, &garbage, 1u);
	id = 10u;
	assert(CountGarbage(&g, id) == (u16)(BA_PLAY_COLS * BA_VISIBLE_ROWS));

	BA_GamePushLine(&g);
	assert(CountGarbage(&g, id) == (u16)(BA_PLAY_COLS * BA_VISIBLE_ROWS));
	for (y = 13u; y <= 24u; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			assert(BA_GetCellGarbage(g.board[x][y]) == BA_GARBAGE_NORMAL);
			assert(BA_GetGarbageId(g.board[x][y]) == id);
		}
	}
}

int main(void)
{
	TestAIPlansOnlyReachableRows();
	TestStaleTowerPlanResets();
	TestTowerPlanMakesProgress();
	TestFeedPlansAreOneShotAndDefensive();
	TestThirtyRowRisePreservesTallGarbage();
	return 0;
}
