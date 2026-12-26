/*
 * prion_audio.h - Lightweight 15,734 Hz 8-bit PWM procedural Zarch/PRION SFX
 *                 synthesizer feeding video_ccc.S's g_audio_ring[1024].
 */
#ifndef UZEPRION_AUDIO_H
#define UZEPRION_AUDIO_H

#include <stdint.h>
#include "uzeprion_config.h"

/* Matches vm/prion_vm.c SFX_* bitmask */
#define PRION_SFX_THRUST  0x01u
#define PRION_SFX_LASER   0x02u
#define PRION_SFX_MISSILE 0x04u
#define PRION_SFX_EXPLODE 0x08u
#define PRION_SFX_HIT     0x10u
#define PRION_SFX_HURT    0x20u
#define PRION_SFX_WAVE    0x40u
#define PRION_SFX_BEAM    0x80u

extern uint8_t           g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;

void prion_audio_init(void);
void prion_audio_trigger_mask(uint8_t sfx_mask);
void prion_audio_pump(void);

#endif /* UZEPRION_AUDIO_H */
