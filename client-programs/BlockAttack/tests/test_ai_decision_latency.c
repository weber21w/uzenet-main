#include <assert.h>
#define BA_AI_PROFILE_BOARD_READS 1
#include "../ba_game.c"

static void prepare_vertical_candidate(BA_Game *g)
{
    u8 y;
    BA_GameNew(g, 123UL, 0u, 1u, 9u, 2u, 0u);
    BA_ClearBoard(g);
    g->tower_height = 10u;
    g->ticks = 0UL;
    g->game_started_at = 0UL;
    g->last_ai_move = 0UL;
    g->ai_status = 0u;
    BA_AI_ResetThink(g);
    BA_SchedSetAI(g, 0u);

    /* No row has a horizontal triple.  Color 2 appears in three consecutive
     * rows, forcing the planner to find a vertical opportunity. */
    for (y = 1u; y <= BA_AI_MAX_SWAP_ROW; y++) {
        g->board[0][y] = BA_MakeBasic((u8)(y % 7u), BA_CELL_STATE_STABLE, 0u, 0u);
        g->board[3][y] = BA_MakeBasic((u8)((y + 3u) % 7u), BA_CELL_STATE_STABLE, 0u, 0u);
    }
    g->board[1][3] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    g->board[2][4] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
    g->board[4][5] = BA_MakeBasic(2u, BA_CELL_STATE_STABLE, 0u, 0u);
}

int main(void)
{
    BA_Game g;
    u32 tick;
    u16 total_reads = 0u;

    prepare_vertical_candidate(&g);
    for (tick = 1UL; tick <= 8UL && g.ai_status == 0u; tick++) {
        g.ticks = tick;
        ba_ai_profile_board_reads = 0u;
        BA_AI_Service(&g, 1u);
        /* Preserve the native-frame hard-AI ceiling. */
        assert(ba_ai_profile_board_reads <= 24u);
        total_reads = (u16)(total_reads + ba_ai_profile_board_reads);
    }
    assert(g.ai_status == 4u);
    assert(tick <= 7UL);
    /* Unified row summaries should stay far below the former hundreds of
     * repeated color-specific board reads. */
    assert(total_reads <= 120u);

    /* No-plan high towers must not manufacture rows as a fallback. */
    BA_GameNew(&g, 321UL, 0u, 1u, 9u, 2u, 0u);
    BA_ClearBoard(&g);
    g.tower_height = 10u;
    BA_AI_ResetThink(&g);
    BA_AI_StartThink(&g);
    while (g.ai_status == 0u && g.ai_think_phase != BA_AI_THINK_NONE) {
        (void)BA_AI_Think(&g, 2u);
    }
    assert(g.ai_status == 0u);
    assert(g.lines_cleared == 0u);

    return 0;
}
