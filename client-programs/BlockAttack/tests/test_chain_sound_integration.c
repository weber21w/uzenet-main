#include <assert.h>
#include <string.h>
#include "ba_game.h"
#include "ba_sound.h"
#include "ba_video.h"

static void clear_board(BA_Game *g)
{
	u8 x, y;
	for (x = 0u; x < BA_COLS; x++) {
		for (y = 0u; y < BA_ROWS; y++) {
			g->board[x][y] = BA_CELL_EMPTY;
		}
	}
}

int main(void)
{
	BA_Versus vs;
	u32 frame;
	unsigned chain2_chimes = 0u;

	memset(&vs, 0, sizeof(vs));
	BA_GameNew(&vs.p1, 1UL, 0u, 0u, 3u, 2u, 0u);
	BA_GameNew(&vs.p2, 2UL, 0u, 0u, 3u, 2u, 0u);
	clear_board(&vs.p1);
	clear_board(&vs.p2);
	vs.p1.game_started_at = 0UL;
	vs.p1.ticks = 0UL;
	vs.p1.pixels = 1u;

	/* Same forced 2x cascade as the engine regression, above the incoming row. */
	vs.p1.board[0][0] = 0u; vs.p1.board[1][0] = 1u; vs.p1.board[2][0] = 4u;
	vs.p1.board[3][0] = 0u; vs.p1.board[4][0] = 1u; vs.p1.board[5][0] = 4u;
	vs.p1.board[0][1] = 2u;
	vs.p1.board[1][1] = 2u;
	vs.p1.board[2][1] = 2u;
	vs.p1.board[1][2] = 2u;
	vs.p1.board[1][3] = 2u;
	vs.p1.board[0][2] = 3u;
	vs.p1.board[1][4] = 3u;
	vs.p1.board[2][2] = 3u;

	BA_SoundInit();
	stub_sound_fx_count = 0u;
	BA_SoundResetMatch();

	for (frame = 1UL; frame <= 170UL; frame++) {
		unsigned before = stub_sound_fx_count;
		BA_GameUpdateTo(&vs.p1, frame);
		BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
		if (stub_sound_fx_count != before && stub_sound_last_patch == 3u) {
			chain2_chimes++;
		}
		/* Mirror the frontend's consumption of transient pop events. */
		vs.p1.pop_count = 0u;
		vs.p1.event_flags &= (u8)~BA_GAME_EVENT_POP;
	}

	assert(vs.p1.chain_size[1] == 2u);
	assert(chain2_chimes == 1u);
	return 0;
}
