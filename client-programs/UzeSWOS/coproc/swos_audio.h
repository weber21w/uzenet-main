#ifndef SWOS_AUDIO_H
#define SWOS_AUDIO_H

#include <stdint.h>

enum {
    SWOS_SFX_NONE    = 0u,
    SWOS_SFX_MENU    = 1u,
    SWOS_SFX_KICK    = 2u,
    SWOS_SFX_SHOT    = 3u,
    SWOS_SFX_TACKLE  = 4u,
    SWOS_SFX_WHISTLE = 5u,
    SWOS_SFX_GOAL    = 6u,
    SWOS_SFX_POST    = 7u
};

/* Shared ring buffer consumed by video_4bpp.S @ 15,734 Hz */
extern volatile uint8_t  g_audio_ring[512];
extern volatile uint16_t g_audio_rpos;

void    swos_audio_init(void);
void    swos_audio_set_mute(uint8_t muted);
uint8_t swos_audio_is_muted(void);
void    swos_audio_trigger(uint8_t sfx_id);
void    swos_audio_pump(void);
void    swos_audio_reset_observer(void);
void    swos_audio_observe_match(void);

#endif /* SWOS_AUDIO_H */
