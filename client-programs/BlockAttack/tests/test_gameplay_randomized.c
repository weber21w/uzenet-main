#include <assert.h>
#include "../ba_game.h"

static u32 NextRandom(u32 *state)
{
	*state = (*state * 1664525UL) + 1013904223UL;
	return *state;
}

static void ValidateResult(const BA_Versus *vs)
{
	assert(vs->p1.cursor_x < (BA_PLAY_COLS - 1u));
	assert(vs->p2.cursor_x < (BA_PLAY_COLS - 1u));
	assert(vs->p1.cursor_y < BA_VISIBLE_ROWS);
	assert(vs->p2.cursor_y < BA_VISIBLE_ROWS);
	assert(vs->p1.send_count <= BA_GARBAGE_QUEUE_MAX);
	assert(vs->p2.send_count <= BA_GARBAGE_QUEUE_MAX);
	if (vs->finished) {
		assert(vs->winner <= 2u);
		if (vs->winner == 1u) {
			assert(vs->p1.won);
			assert(!vs->p2.won);
		}
		else if (vs->winner == 2u) {
			assert(vs->p2.won);
			assert(!vs->p1.won);
		}
		else {
			assert(vs->p1.draw);
			assert(vs->p2.draw);
		}
	}
}

int main(void)
{
	u8 round;
	u8 completed = 0u;
	for (round = 0u; round < 32u; round++) {
		BA_Versus vs;
		u32 random = 0x9e3779b9UL + round;
		u32 tick;
		u32 previous_score = 0u;
		u16 previous_lines = 0u;
		BA_NewVersus(&vs, 1000UL + round, 1u, (u8)(2u + (round % 4u)),
			(u8)(1u + (round % 3u)), 0u, 0u);

		for (tick = 0UL; tick <= 7200UL && !vs.finished; tick++) {
			u32 action = NextRandom(&random);
			if ((action & 31u) == 0u) {
				static const char directions[4] = {'N', 'S', 'E', 'W'};
				BA_GameMoveCursor(&vs.p1, directions[(action >> 5) & 3u]);
			}
			if ((action & 127u) == 1u) {
				BA_GameSwitchAtCursor(&vs.p1);
			}
			if ((action & 511u) == 2u) {
				BA_GamePushLine(&vs.p1);
			}
			BA_VersusUpdate(&vs, tick);
			assert(vs.p1.score >= previous_score);
			assert(vs.p1.lines_cleared >= previous_lines);
			previous_score = vs.p1.score;
			previous_lines = vs.p1.lines_cleared;
			ValidateResult(&vs);
		}
		if (vs.finished) {
			completed++;
		}
	}
	assert(completed > 0u);
	return 0;
}
