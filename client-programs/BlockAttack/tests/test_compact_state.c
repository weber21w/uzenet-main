#include <assert.h>
#include <stddef.h>

/* Include the implementation to validate the compact internal bitsets. */
#include "../ba_game.c"

int main(void)
{
	BA_Game g;
	u8 i;

	/* Two complete player states now leave substantial room below 4 KB SRAM. */
	assert(sizeof(BA_Cell) == 2u);
	assert(sizeof(g.board) == (size_t)(BA_COLS * BA_ROWS * 2u));
	assert(sizeof(BA_Game) <= 600u);
	assert(sizeof(BA_Versus) <= 1200u);
	assert(BA_COLS == 6u);
	assert(BA_NUMBER_OF_CHAINS == 32u);
	assert(BA_MARK_BYTES == BA_ROWS);

	BA_GameNew(&g, 1UL, 0u, 0u, 3u, 0u, 0u);
	for (i = 1u; i < BA_NUMBER_OF_CHAINS; i++) {
		assert(BA_FirstUnusedChain(&g) == i);
		BA_ChainSetUsed(&g, i);
	}
	assert(BA_FirstUnusedChain(&g) == 0u);

	BA_MarksReset();
	BA_MarkSet(ba_to_be_cleared, 0u, 0u);
	BA_MarkSet(ba_to_be_cleared, (u8)(BA_COLS - 1u), (u8)(BA_ROWS - 1u));
	assert(BA_MarkGet(ba_to_be_cleared, 0u, 0u));
	assert(BA_MarkGet(ba_to_be_cleared, (u8)(BA_COLS - 1u), (u8)(BA_ROWS - 1u)));
	assert(!BA_MarkGet(ba_to_be_cleared, 1u, 0u));
	BA_MarkClear(ba_to_be_cleared, 0u, 0u);
	assert(!BA_MarkGet(ba_to_be_cleared, 0u, 0u));

	return 0;
}
