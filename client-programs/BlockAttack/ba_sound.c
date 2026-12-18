#include "ba_sound.h"
#include "ba_video.h"

#if BA_ENABLE_SOUND
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#ifndef pgm_read_byte
#define pgm_read_byte(addr) (*(const u8 *)(addr))
#endif
#endif

/*
 * Compact sound patch bank.  The build supplies a single 256-byte
 * waveform as wave #0; noise effects use the dedicated noise channel.
 * Keeping this table local avoids forcing the full stock Uzebox wave bank into flash.
 */
enum {
	BA_PATCH_SWAP = 0,
	BA_PATCH_RAISE,
	BA_PATCH_POP,
	BA_PATCH_CHAIN,
	BA_PATCH_COUNT,
	BA_PATCH_GO,
	BA_PATCH_WIN,
	BA_PATCH_LOSE,
	BA_PATCH_PAUSE,
	BA_PATCH_CHAIN3,
	BA_PATCH_CHAIN4,
	BA_PATCH_CHAIN5,
	BA_PATCH_CHAIN6,
	BA_PATCH_CHAIN7,
	BA_PATCH_GARBAGE_IN,
	BA_PATCH_GARBAGE_BREAK,
	BA_PATCH_COMBO,
	BA_PATCH_MENU_MOVE,
	BA_PATCH_MENU_CONFIRM,
	BA_PATCH_MENU_BACK,
	BA_PATCH_MUSIC_LEAD,
	BA_PATCH_MUSIC_BASS,
	BA_PATCH_MUSIC_STOP,
	BA_PATCH_GARBAGE_LAND,
	BA_PATCH_DANGER,
	BA_PATCH_COUNT_TOTAL
};

/* Temporary Amoebax SFX palette.  The PCM score/stone/stick recordings are
 * kept under Assets/amoebax_sfx for a later streamed-channel pass; Block
 * Attack's release mixer currently reserves only the four synth/noise voices. */
static const char ba_patch_swap[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 70,
	0, PC_ENV_VOL, (char)180,
	0, PC_ENV_SPEED, (char)-46,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_raise[] PROGMEM = {
	0, PC_NOISE_PARAMS, 11,
	0, PC_ENV_VOL, (char)170,
	0, PC_ENV_SPEED, (char)-48,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_pop[] PROGMEM = {
	0, PC_NOISE_PARAMS, 3,
	0, PC_ENV_VOL, (char)225,
	0, PC_ENV_SPEED, (char)-48,
	4, PC_NOTE_CUT, 0,
	0, PATCH_END
};

/*
 * Chain chimes deliberately climb with cascade depth.  TriggerFx cannot
 * transpose a patch at runtime, so keep a tiny family of otherwise-identical
 * command streams.  7x and deeper clamp to the highest pitch rather than
 * spending more flash on rarely reached chain depths.
 */
#define BA_CHAIN_PATCH(name, pitch) \
static const char name[] PROGMEM = { \
	0, PC_WAVE, 0, \
	0, PC_PITCH, pitch, \
	0, PC_ENV_VOL, (char)210, \
	0, PC_ENV_SPEED, (char)-28, \
	1, PC_NOTE_DOWN, 4, \
	1, PC_NOTE_DOWN, 4, \
	3, PC_NOTE_CUT, 0, \
	0, PATCH_END \
}

BA_CHAIN_PATCH(ba_patch_chain2, 78);
BA_CHAIN_PATCH(ba_patch_chain3, 82);
BA_CHAIN_PATCH(ba_patch_chain4, 86);
BA_CHAIN_PATCH(ba_patch_chain5, 90);
BA_CHAIN_PATCH(ba_patch_chain6, 94);
BA_CHAIN_PATCH(ba_patch_chain7, 98);
#undef BA_CHAIN_PATCH

static const char ba_patch_count[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 70,
	0, PC_ENV_VOL, (char)180,
	0, PC_ENV_SPEED, (char)-46,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_go[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 64,
	0, PC_ENV_VOL, (char)210,
	0, PC_ENV_SPEED, (char)-25,
	1, PC_NOTE_UP, 5,
	1, PC_NOTE_UP, 5,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_win[] PROGMEM = {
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

static const char ba_patch_lose[] PROGMEM = {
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

static const char ba_patch_pause[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 55,
	0, PC_ENV_VOL, (char)165,
	0, PC_ENV_SPEED, (char)-42,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_garbage_in[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 64,
	0, PC_ENV_VOL, (char)210,
	0, PC_ENV_SPEED, (char)-25,
	1, PC_NOTE_UP, 5,
	1, PC_NOTE_UP, 5,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_garbage_break[] PROGMEM = {
	0, PC_NOISE_PARAMS, 3,
	0, PC_ENV_VOL, (char)225,
	0, PC_ENV_SPEED, (char)-48,
	4, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_combo[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 78,
	0, PC_ENV_VOL, (char)210,
	0, PC_ENV_SPEED, (char)-28,
	1, PC_NOTE_DOWN, 4,
	1, PC_NOTE_DOWN, 4,
	3, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_menu_move[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 70,
	0, PC_ENV_VOL, (char)180,
	0, PC_ENV_SPEED, (char)-46,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_menu_confirm[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 74,
	0, PC_ENV_VOL, (char)180,
	0, PC_ENV_SPEED, (char)-46,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_menu_back[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 66,
	0, PC_ENV_VOL, (char)180,
	0, PC_ENV_SPEED, (char)-46,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};


static const char ba_patch_garbage_land[] PROGMEM = {
	0, PC_NOISE_PARAMS, 12,
	0, PC_ENV_VOL, (char)245,
	0, PC_ENV_SPEED, (char)-22,
	6, PC_NOTE_CUT, 0,
	0, PATCH_END
};

static const char ba_patch_danger[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_PITCH, 88,
	0, PC_ENV_VOL, (char)195,
	0, PC_ENV_SPEED, (char)-36,
	2, PC_NOTE_CUT, 0,
	0, PATCH_END
};

#if BA_ENABLE_MUSIC
static const char ba_patch_music_lead[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_ENV_VOL, (char)176,
	0, PC_ENV_SPEED, (char)-10,
	0, PATCH_END
};
static const char ba_patch_music_bass[] PROGMEM = {
	0, PC_WAVE, 0,
	0, PC_ENV_VOL, (char)118,
	0, PC_ENV_SPEED, (char)-7,
	0, PATCH_END
};
static const char ba_patch_music_stop[] PROGMEM = {
	0, PC_ENV_VOL, 0,
	0, PC_ENV_SPEED, 0,
	0, PC_NOTE_CUT, 0,
	0, PATCH_END
};

#define BA_MUSIC_REST 0xffu
#define BA_MUSIC_STEP_FRAMES 8u
static const u8 ba_music_melody[] PROGMEM = {
	0,3,7,10, 7,3,5,7, 0,3,7,12, 10,7,5,3,
	5,8,12,15, 12,8,7,5, 7,10,14,17, 14,10,8,7,
	0,3,7,10, 12,10,7,3, 5,7,10,12, 10,7,5,BA_MUSIC_REST,
	3,7,10,15, 14,10,7,5, 3,5,7,10, 7,5,3,BA_MUSIC_REST
};
static const s8 ba_music_theme_transpose[4] PROGMEM = {0, -2, -5, 3};
static const u8 ba_music_bass_chord[4] PROGMEM = {0, 5, 7, 3};
static u8 ba_music_pos;
static u8 ba_music_frames;
static u8 ba_music_theme;
static u8 ba_music_running;

static void BA_SoundMusicSilence(void)
{
	if (ba_music_running) {
		TriggerNote(0u, BA_PATCH_MUSIC_STOP, 0u, 1u);
		TriggerNote(1u, BA_PATCH_MUSIC_STOP, 0u, 1u);
		ba_music_running = 0u;
	}
}

static void BA_SoundMusicFrame(u8 enabled)
{
	s8 transpose;
	u8 note;
	if (!enabled) {
		BA_SoundMusicSilence();
		ba_music_frames = 0u;
		return;
	}
	if (ba_music_frames != 0u) {
		ba_music_frames--;
		return;
	}
	transpose = (s8)pgm_read_byte(&ba_music_theme_transpose[ba_music_theme & 3u]);
	note = pgm_read_byte(&ba_music_melody[ba_music_pos]);
	if (note != BA_MUSIC_REST) {
		TriggerNote(0u, BA_PATCH_MUSIC_LEAD, (u8)(60 + transpose + (s8)note), 150u);
		ba_music_running = 1u;
	}
	else {
		TriggerNote(0u, BA_PATCH_MUSIC_STOP, 0u, 1u);
	}
	if ((ba_music_pos & 3u) == 0u) {
		u8 chord = pgm_read_byte(&ba_music_bass_chord[(ba_music_pos >> 4u) & 3u]);
		TriggerNote(1u, BA_PATCH_MUSIC_BASS, (u8)(36 + transpose + (s8)chord), 92u);
	}
	ba_music_pos = (u8)((ba_music_pos + 1u) & 63u);
	ba_music_frames = (u8)(BA_MUSIC_STEP_FRAMES - 1u);
}
#endif

static const struct PatchStruct ba_patches[BA_PATCH_COUNT_TOTAL] PROGMEM = {
	{0, 0, ba_patch_swap, 0, 0},
	{1, 0, ba_patch_raise, 0, 0},
	{1, 0, ba_patch_pop, 0, 0},
	{0, 0, ba_patch_chain2, 0, 0},
	{0, 0, ba_patch_count, 0, 0},
	{0, 0, ba_patch_go, 0, 0},
	{0, 0, ba_patch_win, 0, 0},
	{0, 0, ba_patch_lose, 0, 0},
	{0, 0, ba_patch_pause, 0, 0},
	{0, 0, ba_patch_chain3, 0, 0},
	{0, 0, ba_patch_chain4, 0, 0},
	{0, 0, ba_patch_chain5, 0, 0},
	{0, 0, ba_patch_chain6, 0, 0},
	{0, 0, ba_patch_chain7, 0, 0},
	{1, 0, ba_patch_garbage_in, 0, 0},
	{1, 0, ba_patch_garbage_break, 0, 0},
	{0, 0, ba_patch_combo, 0, 0},
	{0, 0, ba_patch_menu_move, 0, 0},
	{0, 0, ba_patch_menu_confirm, 0, 0},
	{0, 0, ba_patch_menu_back, 0, 0},
#if BA_ENABLE_MUSIC
	{0, 0, ba_patch_music_lead, 0, 0},
	{0, 0, ba_patch_music_bass, 0, 0},
	{0, 0, ba_patch_music_stop, 0, 0},
#else
	{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0},
#endif
	{1, 0, ba_patch_garbage_land, 0, 0},
	{0, 0, ba_patch_danger, 0, 0}
};

static u8 ba_sound_last_overlay;
static u8 ba_sound_last_finished;
static u8 ba_sound_last_paused;
static u8 ba_sound_last_p1_combo_ticks;
static u8 ba_sound_last_p2_combo_ticks;

static void BA_SoundFx(u8 patch, u8 volume, u8 retrig)
{
	TriggerFx(patch, volume, retrig != 0u);
}

void BA_SoundInit(void)
{
	InitMusicPlayer(ba_patches);
	SetMasterVolume(0xffu);
	EnableSoundEngine();
	BA_SoundResetMatch();
}

void BA_SoundResetMatch(void)
{
#if BA_ENABLE_MUSIC
	BA_SoundMusicSilence();
#endif
	ba_sound_last_overlay = 0xffu;
	ba_sound_last_finished = 0u;
	ba_sound_last_paused = 0u;
	ba_sound_last_p1_combo_ticks = 0u;
	ba_sound_last_p2_combo_ticks = 0u;
#if BA_ENABLE_MUSIC
	ba_music_pos = 0u;
	ba_music_frames = 0u;
	ba_music_running = 0u;
#endif
}

void BA_SoundSetMusicTheme(u8 theme)
{
#if BA_ENABLE_MUSIC
	ba_music_theme = (u8)(theme & 3u);
#else
	(void)theme;
#endif
}

void BA_SoundSwap(void)
{
	BA_SoundFx(BA_PATCH_SWAP, 180u, 1u);
}

void BA_SoundRaise(void)
{
	BA_SoundFx(BA_PATCH_RAISE, 170u, 1u);
}

void BA_SoundGarbageIncoming(void)
{
	BA_SoundFx(BA_PATCH_GARBAGE_IN, 215u, 1u);
}

void BA_SoundMenuMove(void)
{
	BA_SoundFx(BA_PATCH_MENU_MOVE, 135u, 1u);
}

void BA_SoundMenuConfirm(void)
{
	BA_SoundFx(BA_PATCH_MENU_CONFIRM, 175u, 1u);
}

void BA_SoundMenuBack(void)
{
	BA_SoundFx(BA_PATCH_MENU_BACK, 165u, 1u);
}

static u8 BA_SoundChainPatch(u8 depth)
{
	if (depth <= 2u) return BA_PATCH_CHAIN;
	if (depth == 3u) return BA_PATCH_CHAIN3;
	if (depth == 4u) return BA_PATCH_CHAIN4;
	if (depth == 5u) return BA_PATCH_CHAIN5;
	if (depth == 6u) return BA_PATCH_CHAIN6;
	return BA_PATCH_CHAIN7;
}

static u8 BA_SoundNewChainDepth(const BA_Game *g, u8 previous_combo_ticks)
{
	/* combo_ticks is reloaded only by a newly recognized clear.  Comparing its
	 * edge also prevents a stalled network/display frame from replaying the
	 * same chime when simulation did not advance. */
	if (g->combo_ticks == BA_COMBO_DISPLAY_TICKS &&
		previous_combo_ticks != BA_COMBO_DISPLAY_TICKS &&
		g->chain > 1u) {
		return g->chain;
	}
	return 0u;
}

static u8 BA_SoundNewClear(const BA_Game *g, u8 previous_combo_ticks)
{
	return (u8)(g->combo_ticks == BA_COMBO_DISPLAY_TICKS &&
		previous_combo_ticks != BA_COMBO_DISPLAY_TICKS);
}

static u8 BA_SoundHasVisibleHanging(const BA_Game *g)
{
	u8 x;
	u8 y;
	for (y = 1u; y <= BA_VISIBLE_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			BA_Cell cell = g->board[x][y];
			if ((cell & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR &&
				((cell & BA_CELL_STATE_MASK) >> BA_CELL_STATE_SHIFT) == BA_CELL_STATE_HANGING) {
				return 1u;
			}
		}
	}
	return 0u;
}

static u8 BA_SoundGarbageLandingStarted(const BA_Game *g)
{
	u8 frames = g->garbage_shake_frames;
	return (u8)(frames == BA_GARBAGE_SHAKE_1_TO_4_FRAMES ||
		frames == BA_GARBAGE_SHAKE_5_FRAMES ||
		frames == BA_GARBAGE_SHAKE_6_TO_11_FRAMES ||
		frames == BA_GARBAGE_SHAKE_12_TO_23_FRAMES ||
		frames == BA_GARBAGE_SHAKE_24_PLUS_FRAMES);
}

static u8 BA_SoundGameDangerPulse(const BA_Game *g)
{
	return (u8)(!g->game_over && g->tower_height >= (BA_VISIBLE_ROWS - 1u) &&
		(g->ticks % BA_SIM_HZ) == 0u);
}

static u8 BA_SoundLocalDanger(const BA_Versus *vs, u8 local_player, u8 *protected_by_stop)
{
	const BA_Game *g;
	if (local_player == 2u) g = &vs->p2;
	else if (local_player == 1u) g = &vs->p1;
	else {
		/* Both wells are local in couch VS. Prefer the unprotected danger pulse
		 * if both happen to land on the same cadence frame. */
		if (BA_SoundGameDangerPulse(&vs->p1) && vs->p1.stop == 0) g = &vs->p1;
		else if (BA_SoundGameDangerPulse(&vs->p2) && vs->p2.stop == 0) g = &vs->p2;
		else if (BA_SoundGameDangerPulse(&vs->p1)) g = &vs->p1;
		else if (BA_SoundGameDangerPulse(&vs->p2)) g = &vs->p2;
		else return 0u;
	}
	*protected_by_stop = (u8)(g->stop > 0);
	return BA_SoundGameDangerPulse(g);
}

void BA_SoundProcessFrame(const BA_Versus *vs, u8 start_overlay, u8 paused, u8 local_player)
{
#if BA_ENABLE_MUSIC
	BA_SoundMusicFrame((u8)(!paused && !vs->finished && start_overlay == BA_START_OVERLAY_NONE));
#endif
	u8 pop_count = (u8)(vs->p1.pop_count + vs->p2.pop_count);
	u8 p1_new_chain = BA_SoundNewChainDepth(&vs->p1, ba_sound_last_p1_combo_ticks);
	u8 p2_new_chain = BA_SoundNewChainDepth(&vs->p2, ba_sound_last_p2_combo_ticks);
	u8 p1_new_clear = BA_SoundNewClear(&vs->p1, ba_sound_last_p1_combo_ticks);
	u8 p2_new_clear = BA_SoundNewClear(&vs->p2, ba_sound_last_p2_combo_ticks);
	u8 new_chain = (p1_new_chain > p2_new_chain) ? p1_new_chain : p2_new_chain;
	u8 combo_size = 0u;
	u8 garbage_break = 0u;
	if (p1_new_clear) {
		if (vs->p1.combo > combo_size) combo_size = vs->p1.combo;
		if (BA_SoundHasVisibleHanging(&vs->p1)) garbage_break = 1u;
	}
	if (p2_new_clear) {
		if (vs->p2.combo > combo_size) combo_size = vs->p2.combo;
		if (BA_SoundHasVisibleHanging(&vs->p2)) garbage_break = 1u;
	}

	if (start_overlay != ba_sound_last_overlay) {
		if (start_overlay == BA_START_OVERLAY_3 ||
				start_overlay == BA_START_OVERLAY_2 ||
				start_overlay == BA_START_OVERLAY_1) {
			BA_SoundFx(BA_PATCH_COUNT, 205u, 1u);
		}
		else if (start_overlay == BA_START_OVERLAY_GO) {
			BA_SoundFx(BA_PATCH_GO, 225u, 1u);
		}
		ba_sound_last_overlay = start_overlay;
	}

	/* Panel pops stay on the noise channel.  Chain feedback is a separate tonal
	 * event at clear recognition, so 2x/3x/4x... are distinct by ear instead of
	 * replaying one fixed-pitch patch for every staggered panel pop. */
	if (!vs->finished && pop_count != 0u) {
		u16 volume = (u16)190u + ((u16)pop_count * 8u);
		if (volume > 255u) volume = 255u;
		BA_SoundFx(BA_PATCH_POP, (u8)volume, 1u);
	}
	if (!vs->finished && garbage_break) {
		BA_SoundFx(BA_PATCH_GARBAGE_BREAK, 235u, 1u);
	}
	if (!vs->finished && (BA_SoundGarbageLandingStarted(&vs->p1) ||
			BA_SoundGarbageLandingStarted(&vs->p2))) {
		BA_SoundFx(BA_PATCH_GARBAGE_LAND, 245u, 1u);
	}
	if (!vs->finished && new_chain > 1u) {
		BA_SoundFx(BA_SoundChainPatch(new_chain), 235u, 1u);
	}
	else if (!vs->finished && combo_size > 3u) {
		u16 volume = (u16)195u + ((u16)(combo_size - 4u) * 8u);
		if (volume > 240u) volume = 240u;
		BA_SoundFx(BA_PATCH_COMBO, (u8)volume, 1u);
	}

	if (!vs->finished && !paused) {
		u8 protected_by_stop = 0u;
		if (BA_SoundLocalDanger(vs, local_player, &protected_by_stop)) {
			BA_SoundFx(BA_PATCH_DANGER, protected_by_stop ? 145u : 205u, 1u);
		}
	}

	ba_sound_last_p1_combo_ticks = vs->p1.combo_ticks;
	ba_sound_last_p2_combo_ticks = vs->p2.combo_ticks;

	if (paused && !ba_sound_last_paused) {
		BA_SoundFx(BA_PATCH_PAUSE, 170u, 1u);
	}
	ba_sound_last_paused = paused;

	if (vs->finished && !ba_sound_last_finished) {
		if (vs->winner == 0u || local_player == 0u || vs->winner == local_player) {
			BA_SoundFx(BA_PATCH_WIN, 240u, 0u);
		}
		else {
			BA_SoundFx(BA_PATCH_LOSE, 235u, 0u);
		}
	}
	ba_sound_last_finished = vs->finished;
}

#else

void BA_SoundInit(void) { }
void BA_SoundResetMatch(void) { }
void BA_SoundSetMusicTheme(u8 theme) { (void)theme; }
void BA_SoundSwap(void) { }
void BA_SoundRaise(void) { }
void BA_SoundGarbageIncoming(void) { }
void BA_SoundMenuMove(void) { }
void BA_SoundMenuConfirm(void) { }
void BA_SoundMenuBack(void) { }
void BA_SoundProcessFrame(const BA_Versus *vs, u8 start_overlay, u8 paused, u8 local_player)
{
#if BA_ENABLE_MUSIC
	BA_SoundMusicFrame((u8)(!paused && !vs->finished && start_overlay == BA_START_OVERLAY_NONE));
#endif
	(void)vs;
	(void)start_overlay;
	(void)paused;
	(void)local_player;
}

#endif
