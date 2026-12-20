#include <assert.h>
#include <string.h>
#include "../ba_game.h"

static void prepare_started_game(BA_Game *g)
{
    memset(g, 0, sizeof(*g));
    BA_GameNew(g, 0x12345678UL, 0u, 0u, 2u, 0u, 0u);
    {
        u8 x, y;
        for (x = 0u; x < BA_COLS; x++) {
            for (y = 0u; y < BA_ROWS; y++) {
                g->board[x][y] = BA_CELL_EMPTY;
            }
        }
    }
    g->game_started_at = 180UL;
    g->ticks = 240UL;
    g->cursor_x = 1u;
    g->cursor_y = 0u;
    g->tower_height = 4u;
}

int main(void)
{
    BA_Game g;
    BA_Cell left;
    BA_Cell right;

    prepare_started_game(&g);
    left = (BA_Cell)1u;
    right = (BA_Cell)2u;
    g.board[1][0] = (BA_Cell)3u;
    g.board[2][0] = (BA_Cell)4u;
    g.board[1][1] = left;
    g.board[2][1] = right;
    assert(BA_GameTrySwitchAtCursor(&g) == 1u);
    assert(BA_GetCellColor(g.board[1][1]) == 2u);
    assert(BA_GetCellColor(g.board[2][1]) == 1u);

    /* A transient selected panel must reject cheaply instead of consuming an action. */
    prepare_started_game(&g);
    g.board[1][0] = (BA_Cell)3u;
    g.board[2][0] = (BA_Cell)4u;
    g.board[1][1] = (BA_Cell)(1u | (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT) | (1u << BA_CELL_TIMER_SHIFT));
    g.board[2][1] = right;
    assert(BA_GameTrySwitchAtCursor(&g) == 0u);
    assert(BA_IsWaiting(g.board[1][1]));
    assert(BA_GetCellColor(g.board[2][1]) == 2u);

    /* Manual push reports whether it really happened, so the frontend can retry. */
    prepare_started_game(&g);
    g.chain = 1u;
    assert(BA_GameTryPushLine(&g) == 0u);
    g.chain = 0u;
    assert(BA_GameTryPushLine(&g) == 1u);

    return 0;
}
