/*
 * doom_audio.c - Zero-flash-overhead procedural 15.7 kHz Doom SFX synth.
 */
#include "doom_audio.h"

#ifdef __AVR__
#include <avr/interrupt.h>
#endif

uint8_t           g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;

static uint16_t g_audio_wpos = 0;
static uint8_t  g_sfx_active = SFX_NONE;
static uint16_t g_sfx_tick   = 0;
static uint16_t g_sfx_len    = 0;
static uint16_t g_phase      = 0;
static uint16_t g_lfsr       = 0xACE1u;

void doom_audio_init(void) {
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0;
    g_audio_wpos = 512u;
    g_sfx_active = SFX_NONE;
    g_sfx_tick = 0;
    g_sfx_len = 0;
}

void doom_audio_trigger(uint8_t sfx_id) {
    if (sfx_id == SFX_NONE) return;
    g_sfx_active = sfx_id;
    g_sfx_tick = 0;
    g_phase = 0;
    switch (sfx_id) {
        case SFX_PISTOL:   g_sfx_len = 1400u; break;
        case SFX_SHOTGUN:  g_sfx_len = 3400u; break;
        case SFX_CHAINGUN: g_sfx_len = 900u;  break;
        case SFX_ROCKET:   g_sfx_len = 2800u; break;
        case SFX_PLASMA:   g_sfx_len = 1600u; break;
        case SFX_EXPLODE:  g_sfx_len = 4200u; break;
        case SFX_PICKUP:   g_sfx_len = 1800u; break;
        case SFX_DOOR:     g_sfx_len = 3000u; break;
        case SFX_HURT:     g_sfx_len = 2200u; break;
        case SFX_KILL:     g_sfx_len = 2800u; break;
        default:           g_sfx_len = 1000u; break;
    }
}

static inline uint8_t next_noise(void) {
    uint16_t bit = ((g_lfsr >> 0) ^ (g_lfsr >> 2) ^ (g_lfsr >> 3) ^ (g_lfsr >> 5)) & 1u;
    g_lfsr = (uint16_t)((g_lfsr >> 1) | (bit << 15));
    return (uint8_t)(g_lfsr & 0xFFu);
}

static uint8_t synth_sample(void) {
    if (g_sfx_active == SFX_NONE || g_sfx_tick >= g_sfx_len) {
        g_sfx_active = SFX_NONE;
        return 128u;
    }
    uint16_t t = g_sfx_tick++;
    uint16_t rem = g_sfx_len - t;
    uint8_t env = (uint8_t)((uint32_t)rem * 120u / g_sfx_len);
    int8_t s = 0;

    switch (g_sfx_active) {
        case SFX_PISTOL:
        case SFX_CHAINGUN: {
            uint8_t n = next_noise();
            g_phase += (uint16_t)(900u - (t >> 2));
            int8_t tone = (g_phase & 0x8000u) ? 40 : -40;
            s = (int8_t)(((int16_t)((int8_t)(n ^ 0x80u)) + tone) >> 1);
            break;
        }
        case SFX_SHOTGUN: {
            uint8_t n = next_noise();
            g_phase += (uint16_t)(520u - (t >> 4));
            int8_t boom = (g_phase & 0x8000u) ? 56 : -56;
            s = (int8_t)(((int16_t)((int8_t)(n ^ 0x80u)) + boom) >> 1);
            break;
        }
        case SFX_ROCKET: {
            uint8_t n = next_noise();
            g_phase += (uint16_t)(300u + (t >> 3));
            s = (int8_t)((((int8_t)(n ^ 0x80u)) >> 1) + ((g_phase & 0x8000u) ? 24 : -24));
            break;
        }
        case SFX_PLASMA: {
            g_phase += (uint16_t)(3200u - (t << 0));
            s = (g_phase & 0x8000u) ? 72 : -72;
            break;
        }
        case SFX_EXPLODE: {
            uint8_t n = next_noise();
            if ((t & 3u) == 0u) g_phase = (uint16_t)(n << 8);
            s = (int8_t)((int8_t)(g_phase >> 8) ^ 0x80u);
            break;
        }
        case SFX_PICKUP: {
            uint16_t inc = (t < 600u) ? 1800u : (t < 1200u) ? 2400u : 3200u;
            g_phase += inc;
            s = (g_phase & 0x8000u) ? 64 : -64;
            break;
        }
        case SFX_DOOR: {
            uint8_t n = next_noise();
            g_phase += 190u;
            s = (int8_t)(((g_phase & 0x8000u) ? 44 : -44) + (((int8_t)(n ^ 0x80u)) >> 3));
            break;
        }
        case SFX_HURT:
        case SFX_KILL: {
            uint8_t n = next_noise();
            g_phase += (uint16_t)(650u - (t >> 3));
            s = (int8_t)(((g_phase & 0x8000u) ? 48 : -48) + (((int8_t)(n ^ 0x80u)) >> 2));
            break;
        }
        default:
            return 128u;
    }

    int16_t out = 128 + (((int16_t)s * (int16_t)env) >> 7);
    if (out < 4) out = 4;
    if (out > 251) out = 251;
    return (uint8_t)out;
}

void doom_audio_pump(void) {
    uint16_t rp;
#ifdef __AVR__
    uint8_t sreg = SREG;
    cli();
    rp = g_audio_rpos;
    SREG = sreg;
#else
    rp = g_audio_rpos;
#endif
    uint16_t filled = (uint16_t)((g_audio_wpos - rp) & AUDIO_RING_MASK);
    uint16_t target = 640u;
    while (filled < target) {
        g_audio_ring[g_audio_wpos] = synth_sample();
        g_audio_wpos = (uint16_t)((g_audio_wpos + 1u) & AUDIO_RING_MASK);
        filled++;
    }
}
