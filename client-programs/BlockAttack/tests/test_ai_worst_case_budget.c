#include <assert.h>
#define BA_AI_PROFILE_BOARD_READS 1
#include "../ba_game.c"

static void blank(BA_Game *g)
{
	BA_GameNew(g, 7UL, 0u, 1u, 9u, 2u, 0u);
	BA_ClearBoard(g);
	g->ticks = 300UL;
	g->game_started_at = 180UL;
	g->tower_height = 8u;
	g->cursor_x = 2u;
	g->cursor_y = 3u;
}

static void reset_reads(void) { ba_ai_profile_board_reads = 0u; }

int main(void)
{
	BA_Game g;
	u8 x;

	blank(&g);
	g.ai_think_phase = BA_AI_THINK_ROWS;
	g.ai_scan_line = 12;
	reset_reads(); BA_AI_ThinkRowStep(&g);
	assert(ba_ai_profile_board_reads <= 6u);

	blank(&g);
	g.ai_think_phase = BA_AI_THINK_VERT_CENTER;
	g.ai_line_to_clear = 4;
	g.ai_color_to_clear = 2;
	g.ai_scan_flags = 0u;
	g.board[5][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	reset_reads(); BA_AI_ThinkVertCenterStep(&g);
	assert(ba_ai_profile_board_reads <= 6u);

	blank(&g);
	g.ai_think_phase = BA_AI_THINK_VERT_COLUMN;
	g.ai_line_to_clear = 4;
	g.ai_line_offset = 2;
	g.ai_scan_color = 0u;
	reset_reads(); BA_AI_ThinkVertColumnStep(&g);
	assert(ba_ai_profile_board_reads <= 3u);

	blank(&g);
	g.ai_think_phase = BA_AI_THINK_TOWER;
	g.ai_scan_line = 4;
	for (x = 0u; x < BA_PLAY_COLS; x++)
		g.board[x][4] = (x & 1u) ? BA_CELL_EMPTY : BA_MakeBasic(x % 6u, BA_CELL_STATE_STABLE, 0u, 0u);
	reset_reads(); BA_AI_ThinkTowerStep(&g);
	assert(ba_ai_profile_board_reads <= 6u);

	blank(&g);
	g.ai_think_phase = BA_AI_THINK_FALLBACK;
	g.ai_scan_line = 4;
	for (x = 0u; x < BA_PLAY_COLS; x++)
		g.board[x][4] = (x == 1u) ? BA_CELL_EMPTY : BA_MakeBasic(x % 3u, BA_CELL_STATE_STABLE, 0u, 0u);
	reset_reads(); BA_AI_ThinkFallbackStep(&g);
	assert(ba_ai_profile_board_reads <= 6u);

	/* Horizontal execution: one row read, no seven-color rescans. */
	blank(&g);
	g.ai_status = 3u; g.ai_line_to_clear = 4; g.ai_color_to_clear = 2; g.cursor_y = 3u;
	g.board[0][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[5][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	reset_reads(); BA_AI_ClearHori(&g);
	assert(ba_ai_profile_board_reads <= 6u);

	/* Tower execution reads exactly two six-cell rows at worst. */
	blank(&g);
	g.ai_status = 2u; g.ai_line_to_clear = 4;
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.board[x][3] = BA_MakeBasic((x + 1u) % 6u, BA_CELL_STATE_STABLE, 0u, 0u);
		g.board[x][4] = BA_MakeBasic((x + 2u) % 6u, BA_CELL_STATE_STABLE, 0u, 0u);
	}
	g.board[3][3] = BA_CELL_EMPTY;
	g.board[4][4] = BA_CELL_EMPTY;
	reset_reads(); BA_AI_ClearTower(&g);
	assert(ba_ai_profile_board_reads <= 12u);

	/* Vertical execution: three center cells plus one six-cell active-row search. */
	blank(&g);
	g.ai_status = 4u; g.ai_line_to_clear = 3; g.ai_color_to_clear = 2; g.ai_line_offset = 2;
	g.cursor_y = 2u; g.cursor_x = 0u;
	g.board[5][3] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[2][5] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	reset_reads(); BA_AI_ClearVertical(&g);
	assert(ba_ai_profile_board_reads <= 9u);

	return 0;
}
