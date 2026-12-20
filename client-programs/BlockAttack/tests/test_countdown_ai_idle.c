#include <assert.h>
#include <string.h>
#include "../ba_game.h"

int main(void)
{
    BA_Game g;
    BA_Game snapshot;

    BA_GameNew(&g, 0x1234UL, 1u, 1u, 9u, 2u, 0u);
    BA_GamePrimeStartDelay(&g);
    snapshot = g;

    /* The complete simulation state must remain frozen through the countdown. */
    BA_GameUpdateTo(&g, 0UL);
    BA_GameUpdateTo(&g, 60UL);
    BA_GameUpdateTo(&g, 120UL);
    BA_GameUpdateTo(&g, BA_START_DELAY_FRAMES);
    assert(memcmp(&g, &snapshot, sizeof(g)) == 0);
    assert(g.ai_think_phase == 0u);
    assert(g.ai_status == 0u);
    assert(g.lines_cleared == 0u);
    return 0;
}
