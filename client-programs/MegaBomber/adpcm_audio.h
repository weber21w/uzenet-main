#ifndef MEGABOMBER_ADPCM_AUDIO_H
#define MEGABOMBER_ADPCM_AUDIO_H
#include <uzebox.h>
#ifdef MEGABOMBER_COPROC
#include "data/coproc_audio.inc"
#include "coproc/coproc_link.h"
#include "coproc/coproc_voice.h"
u8 MbCoprocFlashAudioValid(void);
#else
#include "data/adpcm4_music.inc"
#endif

#include "adpcm_sfx_ids.h"
#include "adpcm_voice_ids.h"

#include "adpcm_song_ids.h"
#include "adpcm_cache_ids.h"

/*
 * Shared gameplay code still names several effects by the legacy MIDI patch
 * constants that historically came from data/patches.inc.  The EX build must
 * not include that MIDI patch table, so expose only the numeric event IDs
 * here.  TriggerFx() in adpcm4_audio.c translates these IDs to ADPCM clips.
 */
#define VICTORY_FX    6
#define HURRY_FX      7
#define PLANT_BOMB_FX 8
#define HIT_FLOOR_FX  9
#define HIT_FLOOR_FX2 10
#define PLAYER_DIE_FX 11
#define BLOCK_DROP_FX 9

struct PatchStruct;
void MbAdpcmInit(u8 cache_mask,u8 resume_to_game);
u8 MbAdpcmCacheMask(void);
u8 MbAdpcmReady(void);
u8 MbAdpcmSfxBusy(void);
void MbAdpcmService(void);
#ifdef MEGABOMBER_COPROC
void MbCoprocFadeOut(u8 speed, bool blocking);
void MbCoprocFadeIn(u8 speed, bool blocking);
void MbCoprocSetTempoBoost(u8 boost);
void MbCoprocPlayTrackId(u8 tid);
#endif
void MbAdpcmVsyncService(void);
void MbAdpcmWaitVsync(int count);
void MbAdpcmPrepareMenu(void);
#ifdef MEGABOMBER_ADPCM4
void MbAdpcmSelectMatch(void);
#endif
void MbAdpcmPrepareMatch(u8 theme);
void MbAdpcmEnterCritical(void);
u8 MbAdpcmTheme(void);
void MbAdpcmTriggerSfx(u8 id,u8 volume,bool retrig);
void MbAdpcmTriggerVoice(u8 id,u8 volume,bool retrig);
void MbAdpcmSuspendForSpi(void);
void MbAdpcmResumeAfterSpi(void);

/* Keep once-per-frame housekeeping (one-shot completion, priority windows and
 * legacy playSong/masterVolume semantics) attached to normal game waits.  The
 * actual samples are decoded directly by the scanline mixer. */
#define WaitVsync(n) MbAdpcmWaitVsync(n)
#ifdef MEGABOMBER_COPROC
/* Blocking kernel FadeOut/FadeIn spin without calling MbAdpcmService(), which
 * drained the audio ring between menus. Wrap them so music never drops! */
#define FadeOut(s, b) MbCoprocFadeOut((s), (b))
#define FadeIn(s, b)  MbCoprocFadeIn((s), (b))
#endif
#endif
