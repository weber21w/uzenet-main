#include <assert.h>
#include "../ba_game.c"

static void Prepare(BA_Versus *vs)
{
	BA_NewVersus(vs, 9UL, 0u, 3u, 1u, 0u, 0u);
	BA_ClearBoard(&vs->p1);
	BA_ClearBoard(&vs->p2);
	vs->p1.next_garbage_number = 10u;
	vs->p2.next_garbage_number = 10u;
}

int main(void)
{
	BA_Versus vs;
	BA_Game g;
	u16 guard;

	/* Chain garbage is enqueued before combo garbage when the same sequence ends. */
	BA_GameNew(&g, 1UL, 1u, 0u, 3u, 1u, 0u);
	BA_ClearBoard(&g);
	g.chain_size[1] = 3u;
	BA_ChainSetUsed(&g, 1u);
	g.pending_combo_count = 1u;
	g.pending_combo_values[0] = 5u;
	BA_ClearBlocks(&g);
	assert(g.send_count == 2u);
	assert(g.send_queue[0].width == 6u && g.send_queue[0].height == 2u);
	assert(g.send_queue[1].width == 4u && g.send_queue[1].height == 1u);

	/* Later attacks continue traversing the sender-side pipeline while an earlier
	 * piece is falling/shaking on the receiver. */
	Prepare(&vs);
	BA_QueueGarbage(&vs.p1, 3u, 1u, 0u);
	BA_QueueGarbage(&vs.p1, 4u, 1u, 0u);
	for (guard = 0u; guard < BA_GARBAGE_PIPELINE_FRAMES; guard++)
		BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 1u);
	assert(BA_GarbageGetDelay(&vs.p1.send_queue[0]) == 0u);
	assert(vs.p2.event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING);

	/* A decided round freezes both attack queues and cannot deliver a death-frame
	 * garbage object after winner/draw resolution. */
	Prepare(&vs);
	BA_QueueGarbage(&vs.p1, 6u, 1u, 0u);
	BA_GarbageSetDelay(&vs.p1.send_queue[0], 0u);
	vs.finished = 1u;
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 1u);
	assert(vs.p2.next_garbage_number == 10u);
	return 0;
}
