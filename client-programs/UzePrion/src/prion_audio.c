/*
 * prion_audio.c - 3-voice 15,734 Hz 8-bit PWM procedural SFX synth for UzePrion:
 *   Voice 0: Continuous hovercraft engine thrust / tractor beam rumble
 *   Voice 1: Tone sweep (laser pew, missile lock, hit ping, wave fanfare)
 *   Voice 2: Filtered noise burst (explosions, ground impact, player hurt)
 */
#include "prion_audio.h"

#ifdef __AVR__
#include <avr/interrupt.h>
#endif

uint8_t           g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;

static uint16_t g_wpos = 0;
static uint16_t g_lfsr = 0xACE1u;

/* Voice 0: thrust / beam */
static uint16_t v0_rem = 0;
static uint16_t v0_phase = 0;
static uint16_t v0_inc = 0;
static uint8_t  v0_beam = 0;

/* Voice 1: laser / missile / hit / wave */
static uint16_t v1_rem = 0;
static uint16_t v1_phase = 0;
static uint16_t v1_inc = 0;
static int16_t  v1_sweep = 0;
static uint8_t  v1_vol = 0;

/* Voice 2: explosion / hurt noise */
static uint16_t v2_rem = 0;
static uint8_t  v2_div = 0;
static uint8_t  v2_cnt = 0;
static int8_t   v2_hold = 0;
static uint8_t  v2_vol = 0;

void prion_audio_init(void) {
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0;
    g_wpos = 512u;
    v0_rem = v1_rem = v2_rem = 0;
}

void prion_audio_trigger_mask(uint8_t m) {
    if (m & PRION_SFX_THRUST) {
        v0_rem = 420u;
        v0_inc = 380u;
        v0_beam = 0u;
    }
    if (m & PRION_SFX_BEAM) {
        v0_rem = 520u;
        v0_inc = 1650u;
        v0_beam = 1u;
    }
    if (m & PRION_SFX_WAVE) {
        v1_rem = 4800u; v1_inc = 1400u; v1_sweep = 2; v1_vol = 44u;
    } else if (m & PRION_SFX_MISSILE) {
        v1_rem = 2400u; v1_inc = 900u; v1_sweep = 3; v1_vol = 42u;
    } else if (m & PRION_SFX_LASER) {
        v1_rem = 1100u; v1_inc = 4800u; v1_sweep = -5; v1_vol = 36u;
    } else if (m & PRION_SFX_HIT) {
        v1_rem = 900u; v1_inc = 2600u; v1_sweep = 4; v1_vol = 38u;
    }
    if (m & PRION_SFX_EXPLODE) {
        v2_rem = 3600u; v2_div = 14u; v2_vol = 54u;
    } else if (m & PRION_SFX_HURT) {
        v2_rem = 2200u; v2_div = 7u; v2_vol = 48u;
    }
}

static inline uint8_t lfsr_next(void) {
    uint16_t b = (uint16_t)((g_lfsr ^ (g_lfsr >> 2) ^ (g_lfsr >> 3) ^ (g_lfsr >> 5)) & 1u);
    g_lfsr = (uint16_t)((g_lfsr >> 1) | (b << 15));
    return (uint8_t)g_lfsr;
}

void prion_audio_pump(void) {
    uint16_t rp;
#ifdef __AVR__
    uint8_t sreg = SREG;
    cli();
    rp = g_audio_rpos;
    SREG = sreg;
#else
    rp = g_audio_rpos;
#endif
    uint16_t used = (uint16_t)((g_wpos - rp) & AUDIO_RING_MASK);
    if (used >= 720u) return;
    uint16_t todo = (uint16_t)(720u - used);
    if (todo > 280u) todo = 280u;

    while (todo--) {
        int16_t acc = 0;

        if (v0_rem) {
            v0_rem--;
            v0_phase = (uint16_t)(v0_phase + v0_inc);
            if (v0_beam) {
                acc += (v0_phase & 0x8000u) ? 20 : -20;
                if ((v0_rem & 31u) == 0u) v0_inc ^= 512u;
            } else {
                uint8_t n = lfsr_next();
                acc += (int8_t)((n & 31u) - 16);
            }
        }
        if (v1_rem) {
            v1_rem--;
            v1_phase = (uint16_t)(v1_phase + v1_inc);
            if ((v1_rem & 7u) == 0u) {
                int32_t ni = (int32_t)v1_inc + v1_sweep;
                if (ni < 250) ni = 250;
                if (ni > 9000) ni = 9000;
                v1_inc = (uint16_t)ni;
            }
            int8_t s = (v1_phase & 0x8000u) ? (int8_t)v1_vol : (int8_t)-v1_vol;
            acc += s;
        }
        if (v2_rem) {
            v2_rem--;
            if (++v2_cnt >= v2_div) {
                v2_cnt = 0u;
                v2_hold = (lfsr_next() & 1u) ? (int8_t)v2_vol : (int8_t)-v2_vol;
                if (v2_vol > 4u && (v2_rem & 63u) == 0u) v2_vol--;
            }
            acc += v2_hold;
        }

        int16_t out = 128 + acc;
        if (out < 0) out = 0; else if (out > 255) out = 255;
        g_audio_ring[g_wpos] = (uint8_t)out;
        g_wpos = (uint16_t)((g_wpos + 1u) & AUDIO_RING_MASK);
    }
}
