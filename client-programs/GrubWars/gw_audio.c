#include <stdint.h>
#include "gw_audio.h"
#include "uos_audio.h"

/* Lightweight 3-voice 15,734 Hz PCM sound synthesizer for GrubWars.
 * Runs inside UosAudioService() foreground bank fill (262 samples/frame). */

typedef struct {
    uint8_t  active;
    uint8_t  wave;       /* 0=square, 1=tri, 2=noise, 3=chime */
    uint16_t phase;
    uint16_t step;
    int16_t  slide;
    uint8_t  vol;
    uint8_t  decay;
    uint16_t frames_left;
} GwVoice;

static GwVoice g_v[3];
static uint16_t g_lfsr = 0xACE1u;
static uint8_t  g_muted = 0u;

void gw_audio_init(void) {
    for (uint8_t i = 0; i < 3; i++) g_v[i].active = 0u;
    g_muted = 0u;
    UosAudioInit();
}

void gw_audio_mute_toggle(void) {
    g_muted = (uint8_t)!g_muted;
    UosAudioSetEnabled((uint8_t)!g_muted);
}

uint8_t gw_audio_is_muted(void) { return g_muted; }

static void trig(uint8_t ch, uint8_t wave, uint16_t step, int16_t slide,
                 uint8_t vol, uint8_t decay, uint16_t frames) {
    if (g_muted || ch >= 3u) return;
    g_v[ch].active = 1u;
    g_v[ch].wave = wave;
    g_v[ch].phase = 0u;
    g_v[ch].step = step;
    g_v[ch].slide = slide;
    g_v[ch].vol = vol;
    g_v[ch].decay = decay;
    g_v[ch].frames_left = frames;
}

void gw_audio_play(uint8_t sfx_id) {
    if (g_muted) return;
    switch (sfx_id) {
        case GW_SFX_CLICK:
            trig(0, 0, 3200, -180, 44, 14, 3);
            break;
        case GW_SFX_JUMP:
            trig(0, 1, 900, 140, 56, 5, 10);
            break;
        case GW_SFX_FIRE_ROCKET:
            trig(0, 1, 2100, -75, 58, 4, 14);
            trig(2, 2, 1800, -50, 50, 4, 14);
            break;
        case GW_SFX_FIRE_GUN:
            trig(2, 2, 5200, -320, 72, 10, 7);
            trig(0, 0, 2600, -280, 48, 12, 5);
            break;
        case GW_SFX_BOUNCE:
            trig(0, 1, 2400, -220, 42, 10, 4);
            break;
        case GW_SFX_EXPLODE_SM:
            trig(2, 2, 2600, -90, 78, 3, 22);
            trig(1, 0, 720, -26, 62, 3, 18);
            break;
        case GW_SFX_EXPLODE_BIG:
            trig(2, 2, 2000, -45, 92, 2, 42);
            trig(1, 0, 520, -14, 78, 2, 36);
            trig(0, 1, 320, -6,  64, 2, 32);
            break;
        case GW_SFX_SPLASH:
            trig(2, 2, 4200, -120, 66, 3, 20);
            trig(0, 1, 1400, -65,  48, 4, 14);
            break;
        case GW_SFX_HURT:
            trig(0, 0, 2800, -140, 58, 5, 11);
            trig(1, 1, 1800,  80,  40, 6, 8);
            break;
        case GW_SFX_BEEP:
            trig(0, 0, 3800, 0, 46, 8, 5);
            break;
        case GW_SFX_BELL:
            trig(0, 3, 2200, 0, 64, 2, 34);
            trig(1, 3, 2770, 0, 56, 2, 34);
            trig(2, 3, 3300, 0, 48, 2, 34);
            break;
        case GW_SFX_JET:
            trig(2, 2, 3600, 20, 42, 8, 5);
            break;
        case GW_SFX_DRILL:
            trig(2, 2, 2800, 0, 52, 9, 5);
            trig(1, 0, 950, 0, 40, 9, 5);
            break;
        case GW_SFX_CRATE:
            trig(0, 1, 1800, 160, 54, 4, 12);
            trig(1, 1, 2700, 180, 44, 5, 10);
            break;
        case GW_SFX_WIN:
            trig(0, 0, 1600, 90, 58, 1, 40);
            trig(1, 1, 2400, 120, 50, 1, 40);
            break;
        default:
            break;
    }
}

/* Called by audio_buffered.c once per frame to fill 262 unsigned PCM samples */
void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (g_muted) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    uint8_t any = (uint8_t)(g_v[0].active | g_v[1].active | g_v[2].active);
    if (!any) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }

    uint16_t lfsr = g_lfsr;
    for (uint16_t i = 0; i < samples; i++) {
        int16_t acc = 0;
        for (uint8_t c = 0; c < 3u; c++) {
            GwVoice *v = &g_v[c];
            if (!v->active) continue;
            uint16_t p = (uint16_t)(v->phase + v->step);
            v->phase = p;
            int8_t s = 0;
            if (v->wave == 0u) {
                s = (p & 0x8000u) ? (int8_t)v->vol : (int8_t)-v->vol;
            } else if (v->wave == 1u) {
                uint8_t tri = (uint8_t)(p >> 8);
                if (tri & 0x80u) tri = (uint8_t)(255u - tri);
                s = (int8_t)((((int16_t)tri - 64) * (int16_t)v->vol) >> 6);
            } else if (v->wave == 2u) {
                if ((i & 3u) == 0u) {
                    uint16_t bit = (uint16_t)((lfsr ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1u);
                    lfsr = (uint16_t)((lfsr >> 1) | (bit << 15));
                }
                s = (lfsr & 1u) ? (int8_t)v->vol : (int8_t)-v->vol;
            } else {
                /* Harmonic bell chime (fundamental + octave) */
                int16_t b1 = (p & 0x8000u) ? (int16_t)v->vol : -(int16_t)v->vol;
                int16_t b2 = (p & 0x4000u) ? (int16_t)(v->vol >> 1) : -(int16_t)(v->vol >> 1);
                s = (int8_t)((b1 + b2) >> 1);
            }
            acc += s;
        }
        int16_t out = 128 + (acc >> 1);
        if (out < 4) out = 4;
        else if (out > 251) out = 251;
        dst[i] = (uint8_t)out;
    }
    g_lfsr = lfsr;

    /* Per-frame envelope & pitch slide */
    for (uint8_t c = 0; c < 3u; c++) {
        GwVoice *v = &g_v[c];
        if (!v->active) continue;
        int32_t ns = (int32_t)v->step + v->slide;
        if (ns < 120) ns = 120;
        if (ns > 12000) ns = 12000;
        v->step = (uint16_t)ns;
        if (v->vol > v->decay) v->vol = (uint8_t)(v->vol - v->decay);
        else v->vol = 0u;
        if (v->frames_left > 0u) v->frames_left--;
        if (v->frames_left == 0u || v->vol == 0u) v->active = 0u;
    }
}
