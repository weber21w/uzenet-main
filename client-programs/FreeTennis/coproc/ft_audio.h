#ifndef FT_AUDIO_H
#define FT_AUDIO_H

#include <stdint.h>
#include "ft_config.h"
#include "ft_sfx_data.h"

extern uint8_t           g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;

void    ft_audio_init(void);
void    ft_audio_set_enabled(uint8_t enabled);
uint8_t ft_audio_enabled(void);
void    ft_audio_set_music_enabled(uint8_t enabled);
uint8_t ft_audio_music_toggle(void);
uint8_t ft_audio_music_enabled(void);
void    ft_audio_music_start(uint32_t byte_len, uint8_t div);
void    ft_audio_music_stop(void);
void    ft_audio_music_refill(void);
void    ft_audio_trigger(uint8_t sfx_id);
void    ft_audio_pump(void);

#endif /* FT_AUDIO_H */
