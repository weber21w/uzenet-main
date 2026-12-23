/*
 * pool_ccc_audio.h - 3-voice 15,734 Hz 8-bit PWM procedural billiard SFX engine
 *                    for video_ccc.S (zero SPI RAM contention, ~1 KiB Flash).
 */
#ifndef POOL_CCC_AUDIO_H
#define POOL_CCC_AUDIO_H

#include <stdint.h>
#include "pool_ccc_config.h"

extern uint8_t           g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;

enum {
    CCC_SFX_CLACK_SOFT = 0,
    CCC_SFX_CLACK_HARD = 1,
    CCC_SFX_CUE_STRIKE = 2,
    CCC_SFX_RAIL_THUMP = 3,
    CCC_SFX_POCKET     = 4,
    CCC_SFX_FOUL       = 5,
    CCC_SFX_WIN        = 6,
    CCC_SFX_UI_TICK    = 7
};

void pool_ccc_audio_init(void);
void pool_ccc_audio_play(uint8_t sfx_id, uint8_t volume);
void pool_ccc_audio_pump(void);

#endif /* POOL_CCC_AUDIO_H */
