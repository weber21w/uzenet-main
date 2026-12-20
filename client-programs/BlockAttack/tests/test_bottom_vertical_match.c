#include <assert.h>

/* Include the implementation so this regression test can exercise the
 * internal clear pass without widening the production API. */
#include "../ba_game.c"

int main(void)
{
    BA_Game g;

    BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);
    BA_ClearBoard(&g);
    g.board[0][0] = 2;
    g.board[0][1] = 2;
    g.board[0][2] = 2;

    /* Row 0 is the partially scrolling-in line for the entire rise.  It must
     * not complete a vertical match even after it becomes partially visible. */
    g.pixels = 0u;
    BA_ClearBlocks(&g);
    assert(g.combo == 0u);
    g.pixels = 25u;
    BA_ClearBlocks(&g);
    assert(g.combo == 0u);
    assert(!BA_IsWaiting(g.board[0][0]));
    assert(!BA_IsWaiting(g.board[0][1]));
    assert(!BA_IsWaiting(g.board[0][2]));

    /* As soon as the same panels occupy ordinary rows 1..3 they are matchable. */
    g.board[0][3] = 2;
    BA_ClearBlocks(&g);
    assert(g.combo == 3u);
    assert(!BA_IsWaiting(g.board[0][0]));
    assert(BA_IsWaiting(g.board[0][1]));
    assert(BA_IsWaiting(g.board[0][2]));
    assert(BA_IsWaiting(g.board[0][3]));

    /* Horizontal matching follows the same rule: row 0 never clears while it
     * is the incoming row, regardless of the fine-scroll phase. */
    BA_ClearBoard(&g);
    g.combo = 0u;
    g.waiting_count = 0u;
    g.board[0][0] = 4;
    g.board[1][0] = 4;
    g.board[2][0] = 4;
    g.pixels = 49u;
    BA_ClearBlocks(&g);
    assert(g.combo == 0u);
    assert(!BA_IsWaiting(g.board[0][0]));
    assert(!BA_IsWaiting(g.board[1][0]));
    assert(!BA_IsWaiting(g.board[2][0]));

    return 0;
}
