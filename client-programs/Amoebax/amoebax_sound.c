#include "amoebax_sound.h"
#include "amoebax_adpcm.h"
#if AX_ADPCM
#include "data/amoebax_audio.h"

static u8 ax_danger_wells;
static u16 ax_danger_pair[2]={0xffffu,0xffffu};

static void AX_SoundDanger(const AX_Match *m) {
    u8 p;
    for (p=0u; p<2u; ++p) {
        const AX_Board *b=&m->board[p];
        u8 bit=(u8)(1u<<p), count=0u, near_spawn=0u, x,y;
        u8 was_danger=(u8)(ax_danger_wells & bit);
        /* A new falling pair certifies that gravity, chains, and every
         * incoming garbage wave have finished. Hold this well's last result
         * throughout resolution; never inspect transient staged garbage. */
        if (b->phase!=AX_PHASE_FALLING || b->pair_index==ax_danger_pair[p]) continue;
        ax_danger_pair[p]=b->pair_index;
        for (y=AX_HIDDEN_ROWS; y<AX_BOARD_H; ++y)
            for (x=0u; x<AX_BOARD_W; ++x)
                if (b->cells[y*AX_BOARD_W+x]!=AX_EMPTY) ++count;
        /* Column 3 is the original spawn/loss column. A tall isolated stack
         * at an outside edge is less urgent than obstruction here. Recovery
         * needs another free row and occupancy below two-thirds. */
        for (y=0u; y<AX_HIDDEN_ROWS+(was_danger?4u:3u); ++y)
            if (b->cells[y*AX_BOARD_W+3u]!=AX_EMPTY) near_spawn=1u;
        if (near_spawn || count>=(was_danger?49u:54u)) ax_danger_wells|=bit;
        else ax_danger_wells&=(u8)~bit;
    }
    AX_AdpcmWarning((u8)(ax_danger_wells!=0u));
}
#endif
void AX_SoundTitle(void) {
#if AX_ADPCM
    AX_AdpcmMusic(AX_AUDIO_TRACK_TITLE);
#endif
}
void AX_SoundRound(u8 round) {
#if AX_ADPCM
    AX_AdpcmMusic((u8)(AX_AUDIO_TRACK_BRAVE+round%3u));
#else
    (void)round;
#endif
}
#if AX_ADPCM
#include "data/amoebax_audio.h"

void AX_SoundInit(void) { AX_AdpcmInit(); }
void AX_SoundResetMatch(AX_Match *m) {
    u8 p;
    ax_danger_wells=0u;
    ax_danger_pair[0]=ax_danger_pair[1]=0xffffu;
    for (p=0; p<2; ++p) {
        m->board[p].sound_events=0;
        m->board[p].sound_chain_depth=0;
    }
    m->sound_result=AX_SOUND_RESULT_NONE;
}
void AX_SoundMenuMove(void) { AX_AdpcmFx(AX_AUDIO_SELECT,1,200); }
void AX_SoundPause(void) { AX_AdpcmFx(AX_AUDIO_SELECT,2,200); }
void AX_SoundProcessFrame(AX_Match *m) {
    u8 e=(u8)(m->board[0].sound_events | m->board[1].sound_events);
    u8 p, depth=1;
    for (p=0; p<2; ++p) {
        if ((m->board[p].sound_events & AX_SOUND_CLEAR) && m->board[p].sound_chain_depth>depth)
            depth=m->board[p].sound_chain_depth;
        m->board[p].sound_events=0;
        m->board[p].sound_chain_depth=0;
    }
    if (depth>32) depth=32;
    if (m->sound_result!=AX_SOUND_RESULT_NONE) {
        AX_AdpcmMusic(AX_AUDIO_TRACK_ROUND);
        m->sound_result=AX_SOUND_RESULT_NONE;
    } else if (e & AX_SOUND_CLEAR) AX_AdpcmFx((u8)(AX_AUDIO_SCORE_CHAIN+depth-1u),3,224);
    else if (e & AX_SOUND_GARBAGE_DROP) AX_AdpcmFx(AX_AUDIO_SMALL_STONE,2,224);
    else if (e & AX_SOUND_STICK) AX_AdpcmFx(AX_AUDIO_STICK,1,224);
    else if (e & AX_SOUND_LAND) AX_AdpcmFx(AX_AUDIO_MOVE,1,180);
    if (!m->finished) AX_SoundDanger(m);
}

#else
#include "data/score1_pcm.h"
#include "data/small_stone_pcm.h"
#include "data/stick_pcm.h"

#if AX_ENABLE_SOUND
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif

/*
 * Compact effects-only bank. Wave #0 is the project's 256-byte square wave;
 * noise effects use the mixer's noise patch type. Music can later be added
 * without changing gameplay event plumbing.
 */
enum {
	AX_PATCH_MENU = 0,
	AX_PATCH_LAND,
	AX_PATCH_CLEAR,
	AX_PATCH_SCORE_PCM,
	AX_PATCH_SMALL_STONE_PCM,
	AX_PATCH_STICK_PCM,
	AX_PATCH_SEND,
	AX_PATCH_COUNTER,
	AX_PATCH_PAUSE,
	AX_PATCH_WIN,
	AX_PATCH_LOSE,
	AX_PATCH_COUNT
};

static const char ax_patch_menu[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 70,
	0, PC_ENV_VOL, (char)180,
	0, PC_ENV_SPEED, (char)-46,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ax_patch_land[] PROGMEM = {
	0, PC_NOISE_PARAMS, 11,
	0, PC_ENV_VOL, (char)170,
	0, PC_ENV_SPEED, (char)-48,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ax_patch_clear[] PROGMEM = {
	0, PC_NOISE_PARAMS, 3,
	0, PC_ENV_VOL, (char)225,
	0, PC_ENV_SPEED, (char)-48,
	4, PC_NOTE_CUT, 0,
	0, PATCH_END
};


static const char ax_patch_send[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 64,
	0, PC_ENV_VOL, (char)210,
	0, PC_ENV_SPEED, (char)-25,
	1, PC_NOTE_UP, 5,
	1, PC_NOTE_UP, 5,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ax_patch_counter[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 78,
	0, PC_ENV_VOL, (char)210,
	0, PC_ENV_SPEED, (char)-28,
	1, PC_NOTE_DOWN, 4,
	1, PC_NOTE_DOWN, 4,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ax_patch_pause[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 55,
	0, PC_ENV_VOL, (char)165,
	0, PC_ENV_SPEED, (char)-42,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ax_patch_win[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 67,
	0, PC_ENV_VOL, (char)245,
	0, PC_ENV_SPEED, (char)-10,
	2, PC_NOTE_UP, 4,
	2, PC_NOTE_UP, 3,
	2, PC_NOTE_UP, 5,
	6, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ax_patch_lose[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 64,
	0, PC_ENV_VOL, (char)235,
	0, PC_ENV_SPEED, (char)-11,
	2, PC_NOTE_DOWN, 3,
	2, PC_NOTE_DOWN, 4,
	2, PC_NOTE_DOWN, 5,
	6, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const struct PatchStruct ax_patches[AX_PATCH_COUNT] PROGMEM = {
	{0, 0, ax_patch_menu, 0, 0},
	{1, 0, ax_patch_land, 0, 0},
	{1, 0, ax_patch_clear, 0, 0},
	/* Type 2 selects inline-mixer PCM channel 5. All one-shot source RAW files
	 * end in two unsigned-silence bytes (0x80,0x80), which convert to signed
	 * zero. The safe terminal loop is the final one-byte silent interval. */
	{2, ax_score1_pcm, 0, sizeof(ax_score1_pcm) - 2u, sizeof(ax_score1_pcm) - 1u},
	{2, ax_small_stone_pcm, 0, sizeof(ax_small_stone_pcm) - 2u, sizeof(ax_small_stone_pcm) - 1u},
	{2, ax_stick_pcm, 0, sizeof(ax_stick_pcm) - 2u, sizeof(ax_stick_pcm) - 1u},
	{0, 0, ax_patch_send, 0, 0},
	{0, 0, ax_patch_counter, 0, 0},
	{0, 0, ax_patch_pause, 0, 0},
	{0, 0, ax_patch_win, 0, 0},
	{0, 0, ax_patch_lose, 0, 0}
};

/* Gameplay records sound edges directly in AX_Board::sound_events, so the
 * sound layer needs no shadow copy of pair/phase/attack state. */

/* PCM channel 5 is monophonic. Keep one packed byte of priority/hold state so
 * a low-value impact cannot retrigger the channel over a score sample on the
 * following frame. Priority order requested for gameplay is:
 *   score > garbage impact > pair stick/bloop.
 * Equal priority may retrigger (important for successive chain-score cues).
 * Hold values are conservative 60 Hz durations for the nominal 8 kHz assets;
 * higher-pitched score playback can finish earlier, but retaining priority for
 * a few extra frames is preferable to clipping the score tail. */
#define AX_PCM_REMAIN_MASK 0x3fu
#define AX_PCM_PRIORITY_SHIFT 6u
#define AX_PCM_PRIORITY_STICK 1u
#define AX_PCM_PRIORITY_GARBAGE 2u
#define AX_PCM_PRIORITY_SCORE 3u
#define AX_PCM_HOLD_STICK 11u
#define AX_PCM_HOLD_GARBAGE 16u
#define AX_PCM_HOLD_SCORE 46u
static u8 ax_pcm_state;

static void AX_PcmTick(void)
{
	u8 remain = (u8)(ax_pcm_state & AX_PCM_REMAIN_MASK);
	if (remain != 0u) {
		remain--;
		if (remain == 0u) ax_pcm_state = 0u;
		else ax_pcm_state = (u8)((ax_pcm_state & (u8)~AX_PCM_REMAIN_MASK) | remain);
	}
}

static u8 AX_PcmClaim(u8 priority, u8 hold_frames)
{
	u8 remain = (u8)(ax_pcm_state & AX_PCM_REMAIN_MASK);
	u8 active_priority = (u8)(ax_pcm_state >> AX_PCM_PRIORITY_SHIFT);
	if (remain != 0u && priority < active_priority) return 0u;
	ax_pcm_state = (u8)((priority << AX_PCM_PRIORITY_SHIFT) | hold_frames);
	return 1u;
}

static void AX_SoundFx(u8 patch, u8 volume, u8 retrig)
{
	TriggerFx(patch, volume, retrig != 0u);
}

/* score1-8khz.raw is nominally 8 kHz. Uzebox's 15734 Hz mixer uses an
 * 8:8 phase step; MIDI note 23 is step 0x0081 = 0.502 samples/tick, or
 * about 7.90 kHz, making it the closest natural-rate playback note.
 * Pitch follows CURRENT CHAIN DEPTH only: an ordinary clear is always note 23,
 * and every additional cascade rises by two notes (chain 8 = base +14). */
static u8 AX_ScoreNoteForChain(u8 depth)
{
	if (depth < 1u) depth = 1u;
	if (depth > 32u) depth = 32u; /* keep pathological/test values in table range */
	return (u8)(23u + ((depth - 1u) << 1u));
}

static void AX_SoundScore(u8 depth)
{
	if (AX_PcmClaim(AX_PCM_PRIORITY_SCORE, AX_PCM_HOLD_SCORE))
		TriggerNote(4u, AX_PATCH_SCORE_PCM, AX_ScoreNoteForChain(depth), 235u);
}

static void AX_SoundSmallStone(void)
{
	/* Same nominal 8 kHz source rate as score1, so note 23 is the natural-rate
	 * channel-5 playback pitch used by the existing PCM path. */
	if (AX_PcmClaim(AX_PCM_PRIORITY_GARBAGE, AX_PCM_HOLD_GARBAGE))
		TriggerNote(4u, AX_PATCH_SMALL_STONE_PCM, 23u, 235u);
}


static void AX_SoundStick(void)
{
	if (AX_PcmClaim(AX_PCM_PRIORITY_STICK, AX_PCM_HOLD_STICK))
		TriggerNote(4u, AX_PATCH_STICK_PCM, 23u, 235u);
}

void AX_SoundInit(void)
{
	InitMusicPlayer(ax_patches);
	SetMasterVolume(0xffu);
	EnableSoundEngine();
}

void AX_SoundResetMatch(AX_Match *m)
{
	u8 p;
	ax_pcm_state = 0u;
	for (p = 0u; p < 2u; ++p) {
		m->board[p].sound_events = 0u;
		m->board[p].sound_chain_depth = 0u;
	}
	m->sound_result = AX_SOUND_RESULT_NONE;
}

void AX_SoundMenuMove(void)
{
	AX_SoundFx(AX_PATCH_MENU, 175u, 1u);
}

void AX_SoundPause(void)
{
	AX_SoundFx(AX_PATCH_PAUSE, 165u, 1u);
}

void AX_SoundProcessFrame(AX_Match *m)
{
	u8 p;
	u8 events = 0u;
	u8 best_chain = 0u;

	/* Priority persists across frames while the shared PCM sample is playing. */
	AX_PcmTick();

	/* Most video frames have no audio edge at all. Avoid the two-board consume
	 * loop and all priority checks on that common path. */
	if (m->sound_result == AX_SOUND_RESULT_NONE &&
	    m->board[0].sound_events == 0u && m->board[1].sound_events == 0u) return;

	/* Result cue is produced by the gameplay edge that finishes the match. */
	if (m->sound_result != AX_SOUND_RESULT_NONE) {
		AX_SoundFx((m->sound_result == AX_SOUND_RESULT_LOSE) ? AX_PATCH_LOSE : AX_PATCH_WIN,
		           (m->sound_result == AX_SOUND_RESULT_LOSE) ? 235u : 240u, 0u);
		m->sound_result = AX_SOUND_RESULT_NONE;
	}

	for (p = 0u; p < 2u; ++p) {
		AX_Board *b = &m->board[p];
		u8 e = b->sound_events;
		events |= e;
		if ((e & AX_SOUND_CLEAR) && b->sound_chain_depth > best_chain)
			best_chain = b->sound_chain_depth;
		b->sound_events = 0u;
		b->sound_chain_depth = 0u;
	}

	/* Clear keeps its short noise transient, while the score sample uses the
	 * dedicated PCM channel. TriggerNote() lets the same flash-resident PCM
	 * wave be replayed faster/higher for progressively deeper chains. */
	if (events & AX_SOUND_CLEAR) {
		AX_SoundFx(AX_PATCH_CLEAR, 220u, 1u);
		AX_SoundScore(best_chain);
	}
	else {
		/* PCM channel 5 can only play one sample at a time. Impact and settling
		 * cues share PCM channel 5. The move PCM is intentionally disabled for now. */
		if (events & AX_SOUND_GARBAGE_DROP) AX_SoundSmallStone();
		else if (events & AX_SOUND_STICK) AX_SoundStick();
		if (events & AX_SOUND_LAND) AX_SoundFx(AX_PATCH_LAND, 165u, 1u);
	}

	/* Attack cues remain on tonal/noise channels and can coexist with PCM. */
	if (events & AX_SOUND_COUNTER) AX_SoundFx(AX_PATCH_COUNTER, 205u, 1u);
	else if (events & AX_SOUND_SEND) AX_SoundFx(AX_PATCH_SEND, 205u, 1u);
}

#else

void AX_SoundInit(void) { }
void AX_SoundResetMatch(AX_Match *m) { (void)m; }
void AX_SoundProcessFrame(AX_Match *m) { (void)m; }
void AX_SoundMenuMove(void) { }
void AX_SoundPause(void) { }

#endif

#endif /* AX_ADPCM */

