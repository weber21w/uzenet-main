/*
 * duke_audio.h - 2-voice 15,734 Hz 8-bit PWM 4-bit IMA ADPCM SFX + SPI RAM
 *                looping IMA ADPCM music engine for UzeDuke.
 */
#ifndef UZEDUKE_AUDIO_H
#define UZEDUKE_AUDIO_H

#include <stdint.h>
#include "uzeduke_config.h"

enum {
    SFX_NONE     = 0,
    SFX_PISTOL   = 1,
    SFX_SHOTGUN  = 2,
    SFX_CHAINGUN = 3,
    SFX_ROCKET   = 4,
    SFX_PLASMA   = 5,
    SFX_EXPLODE  = 6,
    SFX_PICKUP   = 7,
    SFX_DOOR     = 8,
    SFX_LIFT     = 9,
    SFX_HURT     = 10,
    SFX_KILL     = 11,
    SFX_RAIL     = 12,
    SFX_GIB      = 13,
    SFX_JETPACK  = 14,
    SFX_CAMERA   = 15
};

extern uint8_t           g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;

void    duke_audio_init(void);
void    duke_audio_trigger(uint8_t sfx_id);
void    duke_audio_pump(void);

void    duke_audio_music_start(uint32_t byte_len, uint8_t div);
void    duke_audio_music_stop(void);
uint8_t duke_audio_music_toggle(void);
uint8_t duke_audio_music_enabled(void);
void    duke_audio_music_refill(void);
void    duke_audio_music_refill_raw(void);

#endif /* UZEDUKE_AUDIO_H */
