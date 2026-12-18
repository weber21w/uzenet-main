#include <assert.h>
#include <string.h>
#include "../ba_game.c"

int main(void)
{
    BA_Game g;
    u8 x;
    memset(&g, 0, sizeof(g));
    BA_GameNew(&g, 0x1234UL, 1u, 0u, 3u, 1u, 0u);
    BA_ClearBoard(&g);
    g.game_started_at = 0u;
    g.ticks = 100u;

    /* A width-5 garbage row has already landed on one supporting panel. The
     * support then pops. This used to leave the garbage permanently floating
     * because GARBAGE_FALLING had been cleared at the original landing. */
    for (x = 0u; x < 5u; x++) {
        g.board[x][5] = BA_MakeGarbage(BA_GARBAGE_NORMAL, 10u);
    }
    g.board[4][4] = BA_MakeBasic(2u, BA_CELL_STATE_WAITING, 1u, 0u);
    g.waiting_count = 1u;
    g.active_rows = (u16)(1u << 4u);
    g.event_flags &= (u8)~BA_GAME_INTERNAL_GARBAGE_FALLING;

    BA_ServiceActivePanels(&g);
    assert(g.board[4][4] == BA_CELL_EMPTY);
    assert((g.event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) != 0u);

    BA_FallDown(&g);
    for (x = 0u; x < 5u; x++) {
        assert(BA_CellGarbageFast(g.board[x][4]) == BA_GARBAGE_NORMAL);
        assert(g.board[x][5] == BA_CELL_EMPTY);
    }
    return 0;
}
