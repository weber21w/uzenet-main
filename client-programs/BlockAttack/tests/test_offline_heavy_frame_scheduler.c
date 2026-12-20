#include <assert.h>
#include "../ba_game.c"

static void prepare_quiet(BA_Game *g)
{
    BA_GameNew(g, 0x2222UL, 1u, 0u, 3u, 2u, 0u);
    BA_ClearBoard(g);
    g->game_started_at = 0UL;
    g->ticks = 0UL;
    g->stop = 30000;
    g->board[0][0] = BA_MakeBasic(0u, BA_CELL_STATE_STABLE, 0u, 0u);
    g->board[0][3] = BA_MakeBasic(5u, BA_CELL_STATE_FALLING, 0u, 0u);
    g->active_rows = (u16)(1u << 3u);
    BA_FindTowerHeight(g);
}

int main(void)
{
    BA_Game g;
    BA_Versus vs;
    u8 heavy;
    u8 work;
    u8 debt = 0u;

    /* Sparse active physics is deliberately not a heavy-board operation. A
     * falling panel progresses even on a frame owned by the match scanner. */
    prepare_quiet(&g);
    BA_SchedSetMatch(&g, 0u);
    heavy = 0u;
    work = BA_GameUpdateToScheduled(&g, 1UL, 0xffu, 0, 0, 1u, &heavy);
    assert((work & BA_GAME_WORK_MATCH) != 0u);
    assert((work & BA_GAME_WORK_GRAVITY) == 0u);
    assert(BA_GetCellColor(g.board[0][2]) == 5u);
    assert(heavy == 1u);

    /* Both wells can run their sparse active rows on the same display frame;
     * P1's heavy match scan no longer defers P2 basic-panel falling. */
    BA_NewVersus(&vs, 0x3333UL, 0u, 3u, 2u, 0u, 0u);
    prepare_quiet(&vs.p1);
    prepare_quiet(&vs.p2);
    BA_SchedSetMatch(&vs.p1, 0u);
    BA_SchedSetMatch(&vs.p2, BA_MATCH_SCAN_RELOAD);
    BA_VersusUpdateSmoothOffline(&vs, 1UL, 0u, &debt);
    assert(BA_GetCellColor(vs.p1.board[0][2]) == 5u);
    assert(BA_GetCellColor(vs.p2.board[0][2]) == 5u);

    return 0;
}
