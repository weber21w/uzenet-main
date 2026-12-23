/*
 * doom_audio.h - Lightweight 15,734 Hz 8-bit PWM procedural Doom SFX engine
 *                fed straight into video_ccc.S's built-in g_audio_ring[1024].
 */
#ifndef UZEDOOM_AUDIO_H
#define UZEDOOM_AUDIO_H

#include <stdint.h>
#include "uzedoom_config.h"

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
    SFX_SSG      = 14,
    SFX_KNIFE    = 15,
    SFX_DBCLS    = 16
};

/* Shared with video_ccc.S */
extern uint8_t           g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;

void doom_audio_init(void);
/* Cache the 16-entry sfx.bin directory from SPI RAM into SRAM once at boot (0 SPI reads on trigger!). */
void doom_audio_load_sfx_dir(void);
void doom_audio_trigger(uint8_t sfx_id);
/* Call once per VBLANK (or game loop iteration) to top up g_audio_ring (SRAM-only, safe anytime!) */
void doom_audio_pump(void);

/* Looping Freedoom 4-bit IMA ADPCM music played from SPI RAM (SPIRAM_MUSIC_BASE). */
void    doom_audio_music_start(uint32_t byte_len, uint8_t div);
void    doom_audio_music_stop(void);
uint8_t doom_audio_music_toggle(void);
uint8_t doom_audio_music_enabled(void);
/* Call from main loop (outside video SPI scanout / delta streaming) to refill SRAM cache from SPI RAM. */
void    doom_audio_music_refill(void);
/* Raw refill assuming caller is ALREADY inside a safe VBLANK SPI RAM window (no wait!). */
void    doom_audio_music_refill_raw(void);

#endif /* UZEDOOM_AUDIO_H */
