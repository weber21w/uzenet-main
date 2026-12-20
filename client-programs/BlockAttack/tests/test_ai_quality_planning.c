#include <assert.h>
#define BA_AI_PROFILE_BOARD_READS 1
#include "../ba_game.c"

static void prepare(BA_Game *g)
{
	u8 x;
	BA_GameNew(g, 77UL, 0u, 1u, 9u, 2u, 0u);
	BA_ClearBoard(g);
	g->ticks = 300UL;
	g->game_started_at = 180UL;
	g->tower_height = 6u;
	g->ai_status = 0u;
	g->ai_think_phase = BA_AI_THINK_ROWS;
	g->ai_scan_line = 4;
	g->ai_scan_flags = 0u;
	g->ai_scan_color = 0u;
	for (x = 0u; x < 7u; x++) g->ai_scan_colors[x] = 0u;
}

int main(void)
{
	BA_Game g;
	u8 x;

	/* Nine levels preserve the old three planning tiers: 1..5 normal/easy,
	 * 6..7 hard-budget, and 8..9 expert lookahead. */
	BA_GameNew(&g, 1UL, 0u, 1u, 5u, 2u, 0u);
	assert((g.scheduler_state & (BA_SCHED_AI_HARD | BA_SCHED_AI_EXPERT)) == 0u);
	BA_GameNew(&g, 1UL, 0u, 1u, 6u, 2u, 0u);
	assert((g.scheduler_state & BA_SCHED_AI_HARD) != 0u);
	assert((g.scheduler_state & BA_SCHED_AI_EXPERT) == 0u);
	BA_GameNew(&g, 1UL, 0u, 1u, 8u, 2u, 0u);
	assert((g.scheduler_state & (BA_SCHED_AI_HARD | BA_SCHED_AI_EXPERT)) ==
		(BA_SCHED_AI_HARD | BA_SCHED_AI_EXPERT));

	/* The planner itself now identifies an exact horizontal one-swap clear,
	 * avoiding a second row scan in the generic horizontal action. */
	prepare(&g);
	g.board[0][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][4] = BA_CELL_EMPTY;
	g.board[2][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[5][4] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	ba_ai_profile_board_reads = 0u;
	assert(BA_AI_ThinkRowStep(&g) == 1u);
	assert(ba_ai_profile_board_reads == 6u);
	assert(g.ai_status == 6u);
	assert(g.ai_line_to_clear == 4);
	assert(g.ai_line_offset == 0);

	/* Two cached rows expose a vertical one-swap clear with no extra board
	 * reads.  Swapping x0/x1 moves color 5 under two cached color-5 panels. */
	prepare(&g);
	g.board[0][4] = BA_MakeBasic(5u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][4] = BA_CELL_EMPTY;
	g.board[2][4] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[3][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[4][4] = BA_MakeBasic(3u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[5][4] = BA_MakeBasic(4u, BA_CELL_STATE_STABLE, 0u, 0u);
	for (x = 0u; x < BA_PLAY_COLS; x++) g.ai_scan_colors[x] = 0x77u;
	g.ai_scan_colors[1] = 0x55u;
	g.ai_scan_colors[6] = 2u;
	ba_ai_profile_board_reads = 0u;
	assert(BA_AI_ThinkRowStep(&g) == 1u);
	assert(ba_ai_profile_board_reads == 6u);
	assert(g.ai_status == 6u);
	assert(g.ai_line_to_clear == 4);
	assert(g.ai_line_offset == 0);

	/* Fallback scoring uses the cached row above.  The x0 swap aligns the
	 * entire current row vertically and must beat swaps which destroy links. */
	prepare(&g);
	g.ai_think_phase = BA_AI_THINK_FALLBACK;
	g.ai_scan_line = 4;
	g.ai_scan_flags = 0x02u;
	g.ai_scan_color = 0u;
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g.ai_scan_colors[x] = x;
		g.board[x][4] = BA_MakeBasic(x, BA_CELL_STATE_STABLE, 0u, 0u);
	}
	g.board[0][4] = BA_MakeBasic(1u, BA_CELL_STATE_STABLE, 0u, 0u);
	g.board[1][4] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
	ba_ai_profile_board_reads = 0u;
	assert(BA_AI_ThinkFallbackStep(&g) == 1u);
	assert(ba_ai_profile_board_reads == 6u);
	assert(g.ai_line_to_clear == 4);
	assert(g.ai_line_offset == 0);

	return 0;
}
