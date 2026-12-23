#ifndef AG_AUDIO_H
#define AG_AUDIO_H

#include <stdint.h>
#include "ag_config.h"

enum {
    AG_AUDIO_SFX_SHOT = 0,
    AG_AUDIO_SFX_IMPACT = 1,
    AG_AUDIO_SFX_OOB = 2,
    AG_AUDIO_SFX_HOLE = 3,
    AG_AUDIO_SFX_MENU_MOVE = 4,
    AG_AUDIO_SFX_MENU_OK = 5,
};

enum {
    AG_TRACK_TITLE   = 0,
    AG_TRACK_CLASSIC = 1,
    AG_TRACK_SERENE  = 2,
};

extern uint8_t           g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;

void    ag_audio_init(void);
void    ag_audio_trigger(uint8_t sfx_id);
void    ag_audio_pump(void);
void    ag_audio_music_start(uint32_t byte_len, uint8_t div);
void    ag_audio_music_stop(void);
void    ag_audio_music_refill(void);
void    ag_audio_set_enabled(uint8_t enabled);
uint8_t ag_audio_enabled(void);
uint8_t ag_audio_music_toggle(void);
uint8_t ag_audio_music_enabled(void);

#endif
