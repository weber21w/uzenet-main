#ifndef MEGABOMBER_ADPCM_SONG_IDS_H
#define MEGABOMBER_ADPCM_SONG_IDS_H

/* ADPCM/EX uses compact logical song IDs rather than MIDI stream byte offsets.
 * Shared gameplay intentionally keeps the historical *_SONG_OFFSET names so
 * the common game code does not need separate MIDI and ADPCM call sites. */
#define TITLE_SONG_OFFSET   0U
#define SETUP_SONG_OFFSET   6U
#define PREGAME_SONG_OFFSET 1U
#define TROPHY_SONG_OFFSET  2U
#define DRAW_SONG_OFFSET    3U
#define PAUSE_SONG_OFFSET   4U
#define STAGE_SONG_OFFSET   5U
#define MATCHWIN_SONG_OFFSET 7U
#define MB_ADPCM_NO_SONG    0xffU

#endif
