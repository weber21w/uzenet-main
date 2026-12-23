/*
 * pool_ccc_audio.c - Procedural 15,734 Hz 8-bit PWM billiard SFX engine.
 *
 * Synthesizes crisp phenolic resin ball clacks, chalked cue hits, muted felt
 * cushion thumps, hollow pocket rattles, foul buzzes, and win chimes directly
 * into video_ccc.S's g_audio_ring[1024] with zero Flash sample bloat.
 */
#include "pool_ccc_audio.h"

#ifdef __AVR__
#include <avr/interrupt.h>
#endif

uint8_t           g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;

static uint16_t g_audio_wpos = 0;
static uint16_t g_rng = 0xACE1u;

typedef struct {
    uint8_t  active;
    uint8_t  kind;      /* 0=clack, 1=cue, 2=rail, 3=pocket, 4=foul, 5=win, 6=tick */
    uint8_t  env;       /* 0..255 amplitude */
    uint8_t  decay;     /* samples per env step */
    uint8_t  sub;
    uint16_t phase;
    uint16_t freq;      /* phase inc per sample */
    int16_t  freq_step; /* pitch sweep per env step */
    uint16_t rem;       /* remaining samples */
} PoolVoice;

#define NUM_VOICES 3u
static PoolVoice g_v[NUM_VOICES];
static uint8_t   g_next_v = 0;

static inline int8_t tri_wave(uint16_t ph) {
    uint8_t p = (uint8_t)(ph >> 8);
    if (p & 0x80u) p = (uint8_t)(0xFFu - p);
    return (int8_t)((int16_t)p * 2 - 127);
}

static inline int8_t fast_noise(void) {
    uint16_t l = g_rng;
    l ^= l << 7;
    l ^= l >> 9;
    l ^= l << 8;
    g_rng = l ? l : 0x5A3Cu;
    return (int8_t)(l >> 8);
}

void pool_ccc_audio_init(void) {
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0;
    g_audio_wpos = 256u;
    for (uint8_t i = 0; i < NUM_VOICES; i++) g_v[i].active = 0u;
    g_next_v = 0u;
}

void pool_ccc_audio_play(uint8_t sfx_id, uint8_t volume) {
    if (volume == 0u) return;
    uint8_t slot = g_next_v;
    for (uint8_t i = 0; i < NUM_VOICES; i++) {
        if (!g_v[i].active) { slot = i; break; }
    }
    g_next_v = (uint8_t)((slot + 1u) % NUM_VOICES);
    PoolVoice *v = &g_v[slot];
    v->active    = 1u;
    v->env       = volume;
    v->sub       = 0u;
    v->phase     = 0u;
    v->freq_step = 0;

    switch (sfx_id) {
        case CCC_SFX_CLACK_SOFT:
            v->kind      = 0u;
            v->freq      = 10500u; /* ~2.5 kHz phenolic resin ping */
            v->freq_step = -140;
            v->decay     = 14u;
            v->rem       = 520u;   /* ~33 ms */
            break;
        case CCC_SFX_CLACK_HARD:
            v->kind      = 0u;
            v->freq      = 13200u; /* ~3.1 kHz sharp break clack */
            v->freq_step = -180;
            v->decay     = 18u;
            v->rem       = 780u;   /* ~50 ms */
            break;
        case CCC_SFX_CUE_STRIKE:
            v->kind      = 1u;
            v->freq      = 7600u;  /* ~1.8 kHz crisp leather tip thwack */
            v->freq_step = -160;
            v->decay     = 16u;
            v->rem       = 640u;   /* ~40 ms */
            break;
        case CCC_SFX_RAIL_THUMP:
            v->kind      = 2u;
            v->freq      = 1400u;  /* ~330 Hz muted cushion thump */
            v->freq_step = -45;
            v->decay     = 22u;
            v->rem       = 960u;   /* ~60 ms */
            break;
        case CCC_SFX_POCKET:
            v->kind      = 3u;
            v->freq      = 2600u;  /* hollow drop + rattle */
            v->freq_step = -65;
            v->decay     = 36u;
            v->rem       = 2600u;  /* ~165 ms */
            break;
        case CCC_SFX_FOUL:
            v->kind      = 4u;
            v->freq      = 1200u;  /* low buzzer */
            v->freq_step = -12;
            v->decay     = 48u;
            v->rem       = 3200u;  /* ~200 ms */
            break;
        case CCC_SFX_WIN:
            v->kind      = 5u;
            v->freq      = 2200u;  /* bright arpeggio chime */
            v->freq_step = 45;
            v->decay     = 64u;
            v->rem       = 5200u;  /* ~330 ms */
            break;
        default: /* CCC_SFX_UI_TICK */
            v->kind      = 6u;
            v->freq      = 6400u;
            v->freq_step = 120;
            v->decay     = 10u;
            v->rem       = 260u;   /* ~16 ms */
            break;
    }
}

void pool_ccc_audio_pump(void) {
    uint16_t rpos;
#ifdef __AVR__
    uint8_t sreg = SREG;
    cli();
    rpos = g_audio_rpos;
    SREG = sreg;
#else
    rpos = g_audio_rpos;
#endif
    uint16_t buffered = (uint16_t)((g_audio_wpos - rpos) & AUDIO_RING_MASK);
    uint16_t target   = 320u;
    if (buffered >= target) return;
    uint16_t todo = (uint16_t)(target - buffered);
    if (todo > 200u) todo = 200u;

    uint16_t wp = g_audio_wpos;
    while (todo--) {
        int16_t mix = 0;
        for (uint8_t i = 0; i < NUM_VOICES; i++) {
            PoolVoice *v = &g_v[i];
            if (!v->active) continue;
            v->phase += v->freq;
            int16_t s = 0;
            switch (v->kind) {
                case 0u: { /* Ball clack: crisp initial transient + resonant body */
                    int16_t t = tri_wave(v->phase);
                    if (v->rem > 420u) s = (int16_t)((t + fast_noise()) >> 1);
                    else s = t;
                    break;
                }
                case 1u: /* Cue strike: short woody click + noise burst */
                    s = (int16_t)((tri_wave(v->phase) * 2 + fast_noise()) / 3);
                    break;
                case 2u: /* Rail cushion thump */
                    s = tri_wave(v->phase);
                    break;
                case 3u: { /* Pocket rattle: double bounce envelope */
                    int16_t t = tri_wave(v->phase);
                    if ((v->rem & 0x0180u) == 0u) t = (int16_t)(t >> 1);
                    s = (int16_t)((t * 3 + fast_noise()) >> 2);
                    break;
                }
                case 4u: /* Foul square-ish buzz */
                    s = (v->phase & 0x8000u) ? 90 : -90;
                    break;
                case 5u: { /* Win chime: major triad steps */
                    uint16_t f = v->freq;
                    if (v->rem < 3500u && v->rem >= 1800u) f = (uint16_t)(v->freq + (v->freq >> 2));
                    else if (v->rem < 1800u) f = (uint16_t)(v->freq + (v->freq >> 1));
                    v->phase += (uint16_t)(f - v->freq);
                    s = tri_wave(v->phase);
                    break;
                }
                default:
                    s = tri_wave(v->phase);
                    break;
            }
            mix += (int16_t)((s * (int16_t)v->env) >> 9);
            if (++v->sub >= v->decay) {
                v->sub = 0u;
                v->env = (uint8_t)(v->env - ((v->env >> 3) + 1u));
                int32_t nf = (int32_t)v->freq + v->freq_step;
                if (nf < 300) nf = 300;
                if (nf > 22000) nf = 22000;
                v->freq = (uint16_t)nf;
            }
            if (--v->rem == 0u || v->env == 0u) v->active = 0u;
        }
        int16_t out = (int16_t)(128 + mix);
        if (out < 16) out = 16;
        else if (out > 240) out = 240;
        g_audio_ring[wp] = (uint8_t)out;
        wp = (uint16_t)((wp + 1u) & AUDIO_RING_MASK);
    }
    g_audio_wpos = wp;
}
