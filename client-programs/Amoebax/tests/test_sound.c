#include <assert.h>
#include <string.h>
#include "amoebax_sound.h"

static void init_match(AX_Match *m)
{
	AX_MatchInit(m, 12345u, AX_MODE_VERSUS, 3u);
	StubSoundReset();
	AX_SoundInit();
	AX_SoundResetMatch(m);
}

static void test_init_and_no_repeat(void)
{
	AX_Match m;
	init_match(&m);
	assert(stub_sound_init_count == 1u);
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == 0u);
	assert(stub_sound_note_count == 0u);
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == 0u);
}

static void test_land_and_stick_edges(void)
{
	AX_Match m;
	unsigned fx_before, note_before;
	init_match(&m);
	fx_before = stub_sound_fx_count;
	m.board[0].sound_events |= AX_SOUND_LAND;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == fx_before + 1u);

	note_before = stub_sound_note_count;
	m.board[0].sound_events |= AX_SOUND_STICK;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_note_count == note_before + 1u);
	assert(stub_sound_last_channel == 4u);
	assert(stub_sound_last_note == 23u);
}

static void test_clear_chain_and_attack(void)
{
	AX_Match m;
	unsigned before;
	init_match(&m);
	m.board[0].sound_events |= AX_SOUND_CLEAR;
	m.board[0].sound_chain_depth = 3u;
	AX_SoundProcessFrame(&m);
	/* Clear noise stays on the noise channel; score sound is PCM channel 5. */
	assert(stub_sound_fx_count == 1u);
	assert(stub_sound_note_count == 1u);
	assert(stub_sound_last_channel == 4u);
	assert(stub_sound_last_note == 27u); /* chain 3: base 23 + 4 */
	assert(stub_sound_last_note_volume == 235u);
	before = stub_sound_fx_count;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == before);
	assert(stub_sound_note_count == 1u);
	m.board[0].sound_events |= (u8)(AX_SOUND_COUNTER | AX_SOUND_SEND);
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == before + 1u);
}

static void test_score_pcm_chain_pitch(void)
{
	AX_Match m;
	u8 depth;
	static const u8 notes[8] = {23u,25u,27u,29u,31u,33u,35u,37u};
	init_match(&m);
	for (depth = 1u; depth <= 8u; ++depth) {
		m.board[0].sound_events = AX_SOUND_CLEAR;
		m.board[0].sound_chain_depth = depth;
		AX_SoundProcessFrame(&m);
		assert(stub_sound_last_channel == 4u);
		assert(stub_sound_last_note == notes[depth - 1u]);
	}
	/* Higher chains continue two notes per chain. */
	m.board[0].sound_events = AX_SOUND_CLEAR;
	m.board[0].sound_chain_depth = 12u;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_last_note == 45u);
}

static void test_small_garbage_pcm(void)
{
	AX_Match m;
	unsigned before;
	init_match(&m);
	before = stub_sound_note_count;
	m.board[0].sound_events |= AX_SOUND_GARBAGE_DROP;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_note_count == before + 1u);
	assert(stub_sound_last_channel == 4u);
	assert(stub_sound_last_note == 23u);
	assert(stub_sound_last_note_volume == 235u);
}


static void test_pcm_priority_across_frames(void)
{
	AX_Match m;
	unsigned before;
	init_match(&m);

	/* Score owns PCM channel 5 over both lower-priority impact cues. */
	m.board[0].sound_events = AX_SOUND_CLEAR;
	m.board[0].sound_chain_depth = 1u;
	AX_SoundProcessFrame(&m);
	before = stub_sound_note_count;
	m.board[0].sound_events = AX_SOUND_GARBAGE_DROP;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_note_count == before);
	m.board[0].sound_events = AX_SOUND_STICK;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_note_count == before);

	/* Garbage may pre-empt stick, while a score may pre-empt garbage. */
	AX_SoundResetMatch(&m);
	m.board[0].sound_events = AX_SOUND_STICK;
	AX_SoundProcessFrame(&m);
	before = stub_sound_note_count;
	m.board[0].sound_events = AX_SOUND_GARBAGE_DROP;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_note_count == before + 1u);
	before = stub_sound_note_count;
	m.board[0].sound_events = AX_SOUND_CLEAR;
	m.board[0].sound_chain_depth = 2u;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_note_count == before + 1u);
	assert(stub_sound_last_note == 25u);
}

static void test_result_edge(void)
{
	AX_Match m;
	unsigned before;
	init_match(&m);
	m.sound_result = AX_SOUND_RESULT_LOSE;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == 1u);
	before = stub_sound_fx_count;
	AX_SoundProcessFrame(&m);
	assert(stub_sound_fx_count == before);
}

int main(void)
{
	test_init_and_no_repeat();
	test_land_and_stick_edges();
	test_clear_chain_and_attack();
	test_score_pcm_chain_pitch();
	test_small_garbage_pcm();
	test_pcm_priority_across_frames();
	test_result_edge();
	return 0;
}
