#include <assert.h>
#include "../ba_game.c"

static void prepare_ai(BA_Game *g)
{
    BA_GameNew(g, 0x1234UL, 1u, 1u, 9u, 2u, 0u);
    BA_ClearBoard(g);
    g->tower_height = 8u;
    g->game_started_at = 0UL;
    g->ticks = 0UL;
    g->stop = 30000;
    g->ai_status = 0u;
    BA_AI_ResetThink(g);
    BA_SchedSetAI(g, 0u);
    BA_SchedSetMatch(g, BA_MATCH_SCAN_RELOAD);
}

int main(void)
{
    BA_Game g;
    BA_Versus vs;
    u8 debt;
    u8 remaining;

    /* One native simulation frame performs one GameUpdateOne only.  Hard AI
     * work inside it is explicitly capped at four planner micro-slices. */
    prepare_ai(&g);
    BA_GameUpdateTo(&g, 1UL);
    assert(g.ticks == 1UL);
    assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 4u));

    /* A human-heavy frame reserves CPU headroom and caps P2 at three slices;
     * the remaining slice is remembered, not converted into a second logic tick. */
    prepare_ai(&g);
    debt = 0u;
    (void)BA_GameUpdateToScheduled(&g, 1UL, 3u, &debt, &remaining, 1u, 0);
    assert(g.ticks == 1UL);
    assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 3u));
    assert(remaining == 0u);
    assert(debt == 1u);

    /* Public SINGLE-player scheduling uses the same two-slice heavy budget. */
    BA_NewVersus(&vs, 0x4321UL, 1u, 9u, 2u, 0u, 0u);
    vs.p1.game_started_at = 0xffffffffUL;
    vs.p1.ticks = 0UL;
    BA_SchedSetMatch(&vs.p1, 0u);
    prepare_ai(&vs.p2);
    debt = 0u;
    BA_VersusUpdateSmoothOffline(&vs, 1UL, 0u, &debt);
    assert(vs.p2.ticks == 1UL);
    assert(vs.p2.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 3u));
    assert(debt == 1u);
    return 0;
}
