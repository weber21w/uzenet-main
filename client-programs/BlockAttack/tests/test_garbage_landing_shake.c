#include <assert.h>
#include "../ba_game.c"

static u16 CountGarbage(const BA_Game *g)
{
	u8 x, y;
	u16 count = 0u;
	for (x = 0u; x < BA_PLAY_COLS; x++)
		for (y = 0u; y < BA_ROWS; y++)
			if (BA_GetCellGarbage(g->board[x][y]) != 0u) count++;
	return count;
}

int main(void)
{
	assert(BA_GarbageShakeFramesForCells(1u) == 18u);
	assert(BA_GarbageShakeFramesForCells(4u) == 18u);
	assert(BA_GarbageShakeFramesForCells(5u) == 24u);
	assert(BA_GarbageShakeFramesForCells(6u) == 42u);
	assert(BA_GarbageShakeFramesForCells(11u) == 42u);
	assert(BA_GarbageShakeFramesForCells(12u) == 66u);
	assert(BA_GarbageShakeFramesForCells(23u) == 66u);
	assert(BA_GarbageShakeFramesForCells(24u) == 76u);
	BA_Versus vs;
	u8 guard = 0u;
	BA_NewVersus(&vs, 9UL, 0u, 3u, 1u, 0u, 0u);
	BA_ClearBoard(&vs.p1);
	BA_ClearBoard(&vs.p2);
	vs.p1.send_count = 0u;
	BA_QueueGarbage(&vs.p1, 3u, 1u, 0u);
	BA_QueueGarbage(&vs.p1, 4u, 1u, 0u);
	BA_GarbageSetDelay(&vs.p1.send_queue[0], 0u);
	BA_GarbageSetDelay(&vs.p1.send_queue[1], 0u);

	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 1u); /* one falling object at a time */
	assert(CountGarbage(&vs.p2) == 3u);
	assert(vs.p2.event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING);

	while ((vs.p2.event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) && guard++ < 40u)
		BA_FallDown(&vs.p2);
	assert((vs.p2.event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) == 0u);
	assert(vs.p2.garbage_shake_frames == BA_GARBAGE_SHAKE_SMALL_FRAMES);
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 1u); /* shake/rise lock keeps next attack queued */

	vs.p2.garbage_shake_frames = 0u;
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 0u);
	assert(CountGarbage(&vs.p2) == 7u);
	return 0;
}
