#include <assert.h>
#include <string.h>
#include "../ba_game.h"

int main(void)
{
    BA_Game g;
    unsigned int i;

    memset(&g, 0, sizeof(g));
    BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);
    g.ticks = 240UL;
    g.tower_height = 13u;

    /* The high-tower exception must never remove the visible-field cap. */
    for (i = 0u; i < 512u; i++) {
        BA_GameMoveCursor(&g, 'N');
    }
    assert(g.cursor_y == (u8)(BA_VISIBLE_ROWS - 1u));

    /* The highest legal cursor row addresses board row BA_VISIBLE_ROWS. */
    BA_GameSwitchAtCursor(&g);
    assert(g.cursor_y == (u8)(BA_VISIBLE_ROWS - 1u));

    /* Down movement remains bounded at zero as well. */
    for (i = 0u; i < 512u; i++) {
        BA_GameMoveCursor(&g, 'S');
    }
    assert(g.cursor_y == 0u);
    BA_GameSwitchAtCursor(&g);

    return 0;
}
