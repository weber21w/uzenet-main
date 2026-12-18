#include <assert.h>
#include <string.h>
#include "ba_sound.h"
#include "ba_video.h"

int main(void)
{
	BA_Versus vs;
	unsigned before;

	memset(&vs, 0, sizeof(vs));
	stub_sound_fx_count = 0u;
	stub_sound_init_count = 0u;
	BA_SoundInit();
	assert(stub_sound_init_count == 1u);

	stub_sound_fx_count = 0u;
	BA_SoundResetMatch();
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_fx_count == 0u);

	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_3, 0u, 1u);
	assert(stub_sound_fx_count == 1u);
	assert(stub_sound_last_patch == 4u);
	before = stub_sound_fx_count;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_3, 0u, 1u);
	assert(stub_sound_fx_count == before);

	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_fx_count == before + 1u);

	/* Ordinary pops remain noise regardless of an already-active chain. */
	vs.p1.pop_count = 2u;
	vs.p1.chain = 1u;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_last_patch == 2u);
	vs.p1.pop_count = 0u;

	/* A newly recognized 2x chain uses the legacy chain slot (patch 3), once. */
	vs.p1.chain = 2u;
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_last_patch == 3u);
	before = stub_sound_fx_count;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_fx_count == before); /* stalled/repeated display frame */

	/* Let the edge reset, then 3x and deeper must select progressively higher patches. */
	vs.p1.combo_ticks--;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	vs.p1.chain = 3u;
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_last_patch == 9u);

	vs.p1.combo_ticks--;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	vs.p1.chain = 6u;
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_last_patch == 12u);

	vs.p1.combo_ticks--;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	vs.p1.chain = 12u; /* 7x+ clamps to the top chime. */
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_last_patch == 13u);

	/* Simultaneous player events choose the deeper audible chain. */
	vs.p1.combo_ticks--;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	vs.p1.chain = 2u;
	vs.p2.chain = 4u;
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	vs.p2.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 0u, 1u);
	assert(stub_sound_last_patch == 10u);

	vs.p1.combo_ticks = 0u;
	vs.p2.combo_ticks = 0u;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 1u, 1u);
	assert(stub_sound_last_patch == 8u);
	before = stub_sound_fx_count;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_2, 1u, 1u);
	assert(stub_sound_fx_count == before);

	vs.finished = 1u;
	vs.winner = 2u;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_last_patch == 7u);
	before = stub_sound_fx_count;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_fx_count == before);

	BA_SoundResetMatch();
	vs.finished = 1u;
	vs.winner = 1u;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_last_patch == 6u);

	BA_SoundSwap();
	assert(stub_sound_last_patch == 0u);
	BA_SoundRaise();
	assert(stub_sound_last_patch == 1u);

	BA_SoundGarbageIncoming();
	assert(stub_sound_last_patch == 14u);

	/* Landing shake gets a separate heavy impact on the exact first shake frame. */
	BA_SoundResetMatch();
	memset(&vs, 0, sizeof(vs));
	vs.p1.garbage_shake_frames = BA_GARBAGE_SHAKE_1_TO_4_FRAMES;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_last_patch == 23u);

	/* Local danger warning is cadence-locked to one pulse per second. */
	BA_SoundResetMatch();
	memset(&vs, 0, sizeof(vs));
	vs.p1.tower_height = (u8)(BA_VISIBLE_ROWS - 1u);
	vs.p1.ticks = BA_SIM_HZ;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_last_patch == 24u);

	BA_SoundMenuMove();
	assert(stub_sound_last_patch == 17u);
	BA_SoundMenuConfirm();
	assert(stub_sound_last_patch == 18u);
	BA_SoundMenuBack();
	assert(stub_sound_last_patch == 19u);

	/* A non-chain 4+ clear gets a separate attack/combo accent. */
	BA_SoundResetMatch();
	memset(&vs, 0, sizeof(vs));
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	vs.p1.combo = 5u;
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_last_patch == 16u);

	/* A new clear that has converted garbage to HANGING emits the crack effect. */
	vs.p1.combo_ticks--;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	vs.p1.combo = 3u;
	vs.p1.chain = 0u;
	vs.p1.board[0][1] = (BA_Cell)(BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT);
	vs.p1.combo_ticks = BA_COMBO_DISPLAY_TICKS;
	BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
	assert(stub_sound_last_patch == 15u);

	return 0;
}
