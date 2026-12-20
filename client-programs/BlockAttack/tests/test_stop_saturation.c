#include <assert.h>
#include "../ba_game.c"

static void PrepareBlankGame(BA_Game *g)
{
	BA_GameNew(g, 1UL, 0u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(g);
	g->ticks = 240UL;
	g->game_started_at = 180UL;
	g->stop = 0;
}

static void TestClassicStopMax(void)
{
	BA_Game g;
	PrepareBlankGame(&g);
	BA_AwardStopMax(&g, BA_CLASSIC_STOP_COMBO_FRAMES);
	assert(g.stop == BA_CLASSIC_STOP_COMBO_FRAMES);
	BA_AwardStopMax(&g, 60u);
	assert(g.stop == BA_CLASSIC_STOP_COMBO_FRAMES);
	BA_AwardStopMax(&g, BA_CLASSIC_STOP_DANGER_FRAMES);
	assert(g.stop == BA_CLASSIC_STOP_DANGER_FRAMES);
}

static void TestLargeComboAwardsConstant(void)
{
	BA_Game g;
	u8 x, y;
	PrepareBlankGame(&g);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][0] = BA_MakeBasic((u8)(x % 6u), BA_CELL_STATE_STABLE, 0u, 0u);
		for (y = 1u; y <= 4u; y++) g.board[x][y] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	}
	BA_FindTowerHeight(&g);
	BA_ClearBlocks(&g);
	assert(g.combo == 24u);
	assert(g.stop == BA_CLASSIC_STOP_COMBO_FRAMES);
	assert(g.event_flags & BA_GAME_INTERNAL_PRESTOP);
}

static void TestTimerReductionVisitsEveryColumn(void)
{
	BA_Game g;
	PrepareBlankGame(&g);
	g.ticks = BA_FRAMELENGTH;
	g.hang_ticks = 0u;
	g.board[0][1] = BA_MakeBasic(1u, BA_CELL_STATE_HANGING, 10u, 0u);
	g.board[5][1] = BA_MakeBasic(2u, BA_CELL_STATE_HANGING, 10u, 0u);
	BA_FindTowerHeight(&g);
	BA_ClearBlocks(&g);
	assert(BA_GetCellEventTimer(g.board[0][1]) == 9u);
	assert(BA_GetCellEventTimer(g.board[5][1]) == 9u);
}

int main(void)
{
	TestClassicStopMax();
	TestLargeComboAwardsConstant();
	TestTimerReductionVisitsEveryColumn();
	return 0;
}
