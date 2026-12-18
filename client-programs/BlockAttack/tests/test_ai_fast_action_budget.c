#include <assert.h>
#define BA_AI_PROFILE_BOARD_READS 1
#include "../ba_game.c"

static void blank(BA_Game *g, u8 level)
{
    BA_GameNew(g, 9UL, 0u, 1u, level, 2u, 0u);
    BA_ClearBoard(g);
    g->ticks = 0UL;
    g->game_started_at = 0UL;
    g->last_ai_move = 0UL;
    g->tower_height = 8u;
    g->cursor_x = 2u;
    g->cursor_y = 3u;
    g->ai_status = 0u;
    BA_AI_ResetThink(g);
    BA_SchedSetAI(g, 0u);
}

int main(void)
{
    BA_Game g;
    u8 old_x, old_y;

    BA_GameNew(&g, 1UL, 0u, 1u, 1u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL1_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 2u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL2_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 3u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL3_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 4u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL4_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 5u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL5_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 6u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL6_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 7u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL7_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 8u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL8_Q10);
    BA_GameNew(&g, 1UL, 0u, 1u, 9u, 2u, 0u); assert(g.ai_move_speed == BA_AI_MOVE_LEVEL9_Q10);

    BA_GameNew(&g, 1UL, 0u, 1u, 5u, 2u, 0u); assert(BA_AIThinkBudget(&g) == 1u);
    BA_GameNew(&g, 1UL, 0u, 1u, 6u, 2u, 0u); assert(BA_AIThinkBudget(&g) == 4u);
    BA_GameNew(&g, 1UL, 0u, 1u, 9u, 2u, 0u); assert(BA_AIThinkBudget(&g) == 4u);

    /* Hard planning has a strict four-micro-step / twenty-four-read ceiling. */
    blank(&g, 9u);
    ba_ai_profile_board_reads = 0u;
    g.ticks = 1UL;
    BA_AI_Service(&g, 1u);
    assert(ba_ai_profile_board_reads <= 24u);

    /* If planning finds a plan on a tick where movement is already due, the
     * cursor must still wait until the next tick.  This prevents planner +
     * movement worst-case work from stacking in one frame. */
    blank(&g, 9u);
    g.ai_think_phase = BA_AI_THINK_HORI;
    g.ai_scan_line = 12;
    g.board[0][12] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    g.board[2][12] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    g.board[5][12] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    old_x = g.cursor_x;
    old_y = g.cursor_y;
    g.ticks = 6UL;
    ba_ai_profile_board_reads = 0u;
    BA_AI_Service(&g, 1u);
    assert(g.ai_status == 3u);
    assert(g.cursor_x == old_x && g.cursor_y == old_y);
    assert(ba_ai_profile_board_reads <= 24u);

    g.ticks = 7UL;
    BA_AI_Service(&g, 1u);
    assert(g.cursor_x != old_x || g.cursor_y != old_y);

    /* Intended action threshold is inclusive: level 9 retains the old maximum
     * 30 ms action cadence, so adding four intermediate levels does not raise
     * the CPU's per-frame work ceiling. */
    blank(&g, 9u);
    g.ai_status = 3u;
    g.ai_line_to_clear = 4;
    g.ai_color_to_clear = 2;
    g.cursor_y = 3u;
    g.board[0][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    g.board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    g.board[5][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    old_x = g.cursor_x;
    g.ticks = 2UL;
    BA_AI_Service(&g, 1u);
    assert(g.cursor_x != old_x || g.ai_status == 0u);

    return 0;
}
