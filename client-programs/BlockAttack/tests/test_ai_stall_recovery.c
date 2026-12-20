#include <assert.h>
#define BA_AI_PROFILE_BOARD_READS 1
#include "../ba_game.c"

static void stable_support(BA_Game *g)
{
	u8 x, y;
	for (y = 1u; y <= 3u; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			g->board[x][y] = BA_MakeBasic((u8)((x + y) % 6u), BA_CELL_STATE_STABLE, 0u, 0u);
		}
	}
}

int main(void)
{
	BA_Game g;
	u8 i;

	BA_GameNew(&g, 29UL, 0u, 1u, 9u, 2u, 0u);
	BA_ClearBoard(&g);
	g.ticks = 300UL;
	g.game_started_at = 180UL;
	g.tower_height = 6u;
	stable_support(&g);
	/* Reproduces the former oscillation: [5, empty, 5, 5, 2, 3].  The
	 * one-swap solution is x=0, moving the first 5 into the gap. */
	g.board[0][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][4] = BA_CELL_EMPTY;
	g.board[2][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[5][4] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.cursor_x = 3u;
	g.cursor_y = 3u;
	g.ai_status = 3u;
	g.ai_line_to_clear = 4;
	g.ai_color_to_clear = 5;
	for (i = 0u; i < 4u; i++) BA_AI_ClearHori(&g);
	assert(g.cursor_x == 0u);
	BA_AI_ClearHori(&g);
	assert(BA_CellIsEmpty(g.board[0][4]));
	assert(BA_GetCellColor(g.board[1][4]) == 5u);
	assert(BA_GetCellColor(g.board[2][4]) == 5u);
	assert(BA_GetCellColor(g.board[3][4]) == 5u);

	/* Exactly six rows used to plan a feed action that BA_AI_Move refused to
	 * execute.  No-plan height six now enters the proactive fallback. */
	BA_GameNew(&g, 334UL, 0u, 1u, 9u, 2u, 0u);
	BA_ClearBoard(&g);
	g.tower_height = 6u;
	g.ai_think_phase = BA_AI_THINK_TOWER;
	g.ai_scan_line = 13;
	g.ai_status = 0u;
	assert(BA_AI_ThinkTowerStep(&g) == 0u);
	assert(g.ai_status == 0u);
	assert(g.ai_think_phase == BA_AI_THINK_FALLBACK);

	/* Fallback itself remains one-row / six-read bounded and recognizes empty
	 * cells as useful swap partners. */
	g.ai_scan_line = 4;
	g.board[0][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][4] = BA_CELL_EMPTY;
	g.board[2][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[5][4] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	ba_ai_profile_board_reads = 0u;
	assert(BA_AI_ThinkFallbackStep(&g) == 1u);
	assert(ba_ai_profile_board_reads == 6u);
	assert(g.ai_line_to_clear == 4);
	assert(g.ai_line_offset == 0);
	return 0;
}
