#include <assert.h>
#include "../ba_game.c"

static void PrepareQuiet(BA_Game *g, u8 speed_level)
{
    BA_GameNew(g, 1234UL, 0u, 0u, 3u, speed_level, 0u);
    BA_ClearBoard(g);
    g->game_started_at = 0UL;
    g->ticks = 0UL;
    g->pixels = 1u;
    g->stop = 0;
    g->hang_ticks = 0u;
    BA_FindTowerHeight(g);
}

int main(void)
{
    BA_Game g;
    u32 frame;
    u8 i;

    assert(BA_SIM_HZ == 60u);
    assert(BA_FRAMELENGTH == 3u);
    assert(BA_START_DELAY_FRAMES == 180UL);
    assert(BA_COMBO_DISPLAY_TICKS == 36u);

    /* Active basic panels now fall at native 60 Hz: one complete board row per
     * frame after hover, with no 140 ms gravity quantization. */
    PrepareQuiet(&g, 2u);
    g.board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
    g.board[0][3] = BA_MakeBasic(5u, BA_CELL_STATE_FALLING, 0u, 0u);
    g.active_rows = (u16)(1u << 3u);
    BA_GameUpdateTo(&g, 1UL);
    assert(BA_GetCellColor(g.board[0][2]) == 5u);
    BA_GameUpdateTo(&g, 2UL);
    assert(BA_GetCellColor(g.board[0][1]) == 5u);

    /* The 50 ms match/event lattice is exact: three frames per event step. */
    PrepareQuiet(&g, 2u);
    /* Support the match above the non-matchable incoming row. */
    g.board[0][0] = 0u;
    g.board[1][0] = 1u;
    g.board[2][0] = 4u;
    g.board[0][1] = 2u;
    g.board[1][1] = 2u;
    g.board[2][1] = 2u;
    BA_FindTowerHeight(&g);
    for (frame = 1UL; frame <= 60UL; frame++) {
        BA_GameUpdateTo(&g, frame);
        if (g.waiting_count != 0u) break;
    }
    assert(frame == 3UL); /* 50 ms */
    for (; frame <= 60UL; frame++) {
        BA_GameUpdateTo(&g, frame);
        if (g.pop_count != 0u) break;
    }
    assert(frame == 60UL); /* detected at frame 3 + exact 57-frame first-pop delay */

    /* Base rise velocities now follow the classic TA/Panel Attack 1..99 table.
     * At one second of wall clock time, the early classic levels have only
     * advanced a few BA fine-rise steps, which is exactly the slower VS feel
     * we want. */
    {
        static const u32 speed_q8_expected[6] = {
            80384UL, 83883UL, 71509UL, 67413UL, 64427UL, 59307UL
        };
        static const u16 pushed_after_1s[6] = {4u, 4u, 4u, 4u, 4u, 5u};
        for (i = 0u; i < 6u; i++) {
            PrepareQuiet(&g, (u8)(i + 1u));
            assert(g.speed_q8 == speed_q8_expected[i]);
            BA_GameUpdateTo(&g, 60UL);
            assert(g.nr_pushed_pixel == pushed_after_1s[i]);
        }
    }

    /* Classic versus speed progression is driven by cleared panels, not wall clock. */
    PrepareQuiet(&g, 1u);
    assert(g.panels_to_speedup == 9u);
    for (i = 0u; i < 9u; i++) BA_OnPanelPopped(&g);
    assert(g.speed_level == 2u);
    assert(g.panels_to_speedup == 12u);

    /* AI action events still occur only on video frames, but a 1/10-frame phase
     * preserves the configured average cadence instead of slowing the CPU. */
    BA_GameNew(&g, 1UL, 0u, 1u, 1u, 2u, 0u); assert(g.ai_move_speed == 126u); /* 210 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 2u, 2u, 0u); assert(g.ai_move_speed == 93u);  /* 155 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 3u, 2u, 0u); assert(g.ai_move_speed == 78u);  /* 130 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 4u, 2u, 0u); assert(g.ai_move_speed == 63u);  /* 105 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 5u, 2u, 0u); assert(g.ai_move_speed == 51u);  /* 85 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 6u, 2u, 0u); assert(g.ai_move_speed == 39u);  /* 65 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 7u, 2u, 0u); assert(g.ai_move_speed == 30u);  /* 50 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 8u, 2u, 0u); assert(g.ai_move_speed == 24u);  /* 40 ms */
    BA_GameNew(&g, 1UL, 0u, 1u, 9u, 2u, 0u); assert(g.ai_move_speed == 18u);  /* 30 ms */

    /* Classic stop is stored directly in frames and decays one per native frame. */
    PrepareQuiet(&g, 2u);
    g.stop = 120;
    BA_GameUpdateTo(&g, 1UL);
    assert(g.stop == 119);

    return 0;
}
