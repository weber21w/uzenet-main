#include <assert.h>
#include "../ba_game.c"

static void prepare(BA_Game *g, u8 level)
{
    BA_GameNew(g, 1UL, 0u, 1u, level, 2u, 0u);
    BA_ClearBoard(g);
    g->tower_height = 8u;
    g->game_started_at = 0UL;
    g->last_ai_move = 0UL;
    g->ai_status = 0u;
    BA_AI_ResetThink(g);
}

static void service(BA_Game *g, u32 frame, u8 allow)
{
    g->ticks = frame;
    BA_AI_Service(g, allow);
}

int main(void)
{
    BA_Game g;

    /* Easy 30 ms planning quantizes to two 60 Hz frames (33.3 ms). */
    prepare(&g, 1u);
    service(&g, 1UL, 1u); assert(g.ai_think_phase == BA_AI_THINK_NONE);
    service(&g, 2UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 1u));
    service(&g, 3UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 1u));
    service(&g, 4UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 2u));

    /* Normal 20 ms planning maps to one frame: one bounded slice per frame. */
    prepare(&g, 3u);
    service(&g, 1UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 1u));
    service(&g, 2UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 2u));

    /* Hardest may use four bounded planner slices in one native frame. */
    prepare(&g, 9u);
    service(&g, 1UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 4u));
    service(&g, 2UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 8u));

    /* A heavy scan suppresses AI work; it retries on the next video frame. */
    prepare(&g, 9u);
    service(&g, 1UL, 0u); assert(g.ai_think_phase == BA_AI_THINK_NONE);
    service(&g, 2UL, 1u); assert(g.ai_scan_line == (s8)(BA_AI_MAX_SWAP_ROW - 4u));
    return 0;
}
