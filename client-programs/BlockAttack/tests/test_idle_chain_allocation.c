#include <assert.h>
#include <string.h>

/* Include the implementation so this regression test can exercise the
 * internal clear pass without widening the production API. */
#include "../ba_game.c"

static unsigned count_used_chains(const BA_Game *g)
{
    unsigned count = 0;
    unsigned i;
    for (i = 1; i < BA_NUMBER_OF_CHAINS; ++i) {
        if ((g->chain_used[i >> 3] >> (i & 7u)) & 1u) {
            ++count;
        }
    }
    return count;
}

int main(void)
{
    BA_Game g;
    unsigned i;

    BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);

    /* An idle board scan must not create a chain. */
    for (i = 0; i < 200; ++i) {
        BA_ClearBlocks(&g);
    }
    assert(count_used_chains(&g) == 0u);

    /* A real three-block clear must still allocate exactly one chain. */
    BA_ClearBoard(&g);
    g.pixels = 1u;
	/* Fully entered support row keeps the row-1 clear stable. */
	g.board[0][0] = 0u;
	g.board[1][0] = 1u;
	g.board[2][0] = 4u;
    g.board[0][1] = 2;
    g.board[1][1] = 2;
    g.board[2][1] = 2;
    BA_ClearBlocks(&g);
    assert(count_used_chains(&g) == 1u);
    assert(g.chain_size[1] == 1u);

    return 0;
}
