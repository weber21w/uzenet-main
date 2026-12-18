#include <assert.h>
#include "../ba_game.h"

#ifndef BA_SIM_ROUNDS
#define BA_SIM_ROUNDS 10u
#endif
#ifndef BA_SIM_FRAMES
#define BA_SIM_FRAMES 3600UL
#endif

int main(void)
{
	BA_Versus vs;
	u32 tick;
	u8 round;
	u8 finished_rounds = 0u;

	for (round = 0u; round < BA_SIM_ROUNDS; round++) {
		BA_NewVersus(&vs, 1234UL + round, 1u, 4u, 2u, 0u, 0u);
		for (tick = 0UL; tick < BA_SIM_FRAMES; tick++) {
			if ((tick % 22UL) == 0UL) {
				BA_GameMoveCursor(&vs.p1, 'E');
				BA_GameSwitchAtCursor(&vs.p1);
			}
			if ((tick % 32UL) == 0UL) {
				BA_GameMoveCursor(&vs.p1, 'W');
				BA_GamePushLine(&vs.p1);
			}

			BA_VersusUpdate(&vs, tick);
			assert(vs.p1.send_count <= BA_GARBAGE_QUEUE_MAX);
			assert(vs.p2.send_count <= BA_GARBAGE_QUEUE_MAX);
			assert(vs.p1.cursor_x < (BA_PLAY_COLS - 1u));
			assert(vs.p2.cursor_x < (BA_PLAY_COLS - 1u));

			if (vs.finished) {
				finished_rounds++;
				break;
			}
		}
	}

	/* At least one seeded match should reach a terminal state during the soak. */
	assert(finished_rounds > 0u);
	return 0;
}
