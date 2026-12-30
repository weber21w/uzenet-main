/*
 * swos_audio.c - Lightweight 15,734 Hz 8-bit PWM match audio synthesizer
 *                for UzeSWOS Coprocessor Edition (zero SPI/SD/UART traffic).
 */
#include "swos_audio.h"
#include "swos_config.h"
#include "../swos.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#endif

volatile uint8_t  g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0u;

static uint16_t g_wpos = 0u;
static uint8_t  g_muted = 0u;

/* Active SFX synth state */
static uint8_t  g_sfx_id = SWOS_SFX_NONE;
static uint16_t g_sfx_rem = 0u;
static uint16_t g_sfx_pos = 0u;
static uint16_t g_phase = 0u;
static uint16_t g_lfsr = 0xACE1u;

/* Crowd roar overlay channel */
static uint16_t g_crowd_rem = 0u;
static int16_t  g_crowd_lp = 0;

/* Match transition observer state */
static uint8_t  g_prev_score[2];
static uint8_t  g_prev_restart;
static uint8_t  g_prev_phase;
static uint8_t  g_prev_owner;
static uint8_t  g_prev_ref;
static int8_t   g_prev_bvx, g_prev_bvy, g_prev_bvz;

void swos_audio_init(void) {
    for (uint16_t i = 0u; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0u;
    g_wpos = 256u;
    g_sfx_id = SWOS_SFX_NONE;
    g_sfx_rem = 0u;
    g_crowd_rem = 0u;
    g_crowd_lp = 0;
    g_muted = 0u;

#ifdef __AVR__
    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128u;
#endif
}

void swos_audio_set_mute(uint8_t muted) {
    g_muted = muted ? 1u : 0u;
    if (g_muted) {
        g_sfx_id = SWOS_SFX_NONE;
        g_sfx_rem = 0u;
        g_crowd_rem = 0u;
    }
}

uint8_t swos_audio_is_muted(void) { return g_muted; }

static uint8_t sfx_priority(uint8_t id) {
    switch (id) {
        case SWOS_SFX_GOAL:    return 5u;
        case SWOS_SFX_WHISTLE: return 4u;
        case SWOS_SFX_POST:    return 3u;
        case SWOS_SFX_SHOT:    return 2u;
        case SWOS_SFX_KICK:    return 2u;
        case SWOS_SFX_TACKLE:  return 1u;
        case SWOS_SFX_MENU:    return 1u;
        default:               return 0u;
    }
}

void swos_audio_trigger(uint8_t sfx_id) {
    if (g_muted || sfx_id == SWOS_SFX_NONE) return;
    if (g_sfx_rem > 0u && sfx_priority(sfx_id) < sfx_priority(g_sfx_id)) return;

    g_sfx_id = sfx_id;
    g_sfx_pos = 0u;
    g_phase = 0u;
    switch (sfx_id) {
        case SWOS_SFX_MENU:    g_sfx_rem = 450u;   break; /* ~28 ms */
        case SWOS_SFX_KICK:    g_sfx_rem = 1100u;  break; /* ~70 ms */
        case SWOS_SFX_SHOT:    g_sfx_rem = 1700u;  break; /* ~108 ms */
        case SWOS_SFX_TACKLE:  g_sfx_rem = 1900u;  break; /* ~120 ms */
        case SWOS_SFX_POST:    g_sfx_rem = 2800u;  break; /* ~178 ms */
        case SWOS_SFX_WHISTLE: g_sfx_rem = 5200u;  break; /* ~330 ms */
        case SWOS_SFX_GOAL:
            g_sfx_rem = 12000u;  /* ~760 ms fanfare */
            g_crowd_rem = 36000u; /* ~2.3 s crowd roar */
            break;
        default:
            g_sfx_rem = 0u;
            break;
    }
}

static inline int8_t next_noise(void) {
    uint16_t bit = (uint16_t)((g_lfsr ^ (g_lfsr >> 2) ^ (g_lfsr >> 3) ^ (g_lfsr >> 5)) & 1u);
    g_lfsr = (uint16_t)((g_lfsr >> 1) | (bit << 15));
    return (int8_t)((g_lfsr & 0x7Fu) - 64);
}

static uint8_t synth_sample(void) {
    int16_t mix = 0;

    if (g_sfx_rem > 0u) {
        uint16_t p = g_sfx_pos++;
        g_sfx_rem--;
        switch (g_sfx_id) {
            case SWOS_SFX_MENU: {
                g_phase += 3600u;
                int8_t env = (int8_t)(g_sfx_rem >> 4);
                if (env > 24) env = 24;
                mix += (g_phase & 0x8000u) ? env : -env;
                break;
            }
            case SWOS_SFX_KICK:
            case SWOS_SFX_SHOT: {
                uint16_t step = (g_sfx_id == SWOS_SFX_SHOT) ? 1400u : 1800u;
                uint16_t drop = (p >> 2);
                step = (step > drop + 260u) ? (uint16_t)(step - drop) : 260u;
                g_phase += step;
                int8_t env = (int8_t)(g_sfx_rem >> 5);
                if (env > 52) env = 52;
                int16_t body = (g_phase & 0x8000u) ? env : -env;
                if (p < 220u) body += (next_noise() >> 1);
                mix += body;
                break;
            }
            case SWOS_SFX_TACKLE: {
                int8_t n = next_noise();
                int8_t env = (int8_t)(g_sfx_rem >> 6);
                if (env > 32) env = 32;
                mix += (int16_t)((n * env) >> 6);
                break;
            }
            case SWOS_SFX_POST: {
                g_phase += 4300u;
                int8_t env = (int8_t)(g_sfx_rem >> 6);
                if (env > 44) env = 44;
                mix += (g_phase & 0x8000u) ? env : -env;
                break;
            }
            case SWOS_SFX_WHISTLE: {
                /* Classic referee pea-whistle: ~2.7 kHz carrier modulated at ~38 Hz */
                uint16_t mod = ((p >> 8) & 1u) ? 11600u : 10400u;
                g_phase += mod;
                int8_t env = 34;
                if (g_sfx_rem < 700u) env = (int8_t)(g_sfx_rem >> 5);
                mix += (g_phase & 0x8000u) ? env : -env;
                break;
            }
            case SWOS_SFX_GOAL: {
                /* Celebratory F5 - A5 - C6 brassy triad fanfare */
                uint16_t step;
                if (p < 3200u)      step = 2905u; /* F5 */
                else if (p < 6400u) step = 3660u; /* A5 */
                else                step = 4353u; /* C6 */
                g_phase += step;
                int8_t env = 36;
                if (g_sfx_rem < 2000u) env = (int8_t)(g_sfx_rem / 56u);
                mix += (g_phase & 0x8000u) ? env : -env;
                break;
            }
            default:
                break;
        }
        if (g_sfx_rem == 0u) g_sfx_id = SWOS_SFX_NONE;
    }

    if (g_crowd_rem > 0u) {
        g_crowd_rem--;
        int16_t n = next_noise();
        g_crowd_lp = (int16_t)((g_crowd_lp * 3 + n) >> 2);
        int16_t gain = 24;
        if (g_crowd_rem < 8000u) gain = (int16_t)(g_crowd_rem / 333u);
        mix += (int16_t)((g_crowd_lp * gain) >> 5);
    }

    int16_t out = 128 + mix;
    if (out < 4) out = 4;
    if (out > 251) out = 251;
    return (uint8_t)out;
}

void swos_audio_pump(void) {
    uint16_t rpos;
#ifdef __AVR__
    uint8_t sreg = SREG;
    cli();
    rpos = g_audio_rpos;
    SREG = sreg;
#else
    rpos = g_audio_rpos;
#endif
    uint16_t filled = (uint16_t)((g_wpos - rpos) & AUDIO_RING_MASK);
    uint16_t todo = (filled < 420u) ? (uint16_t)(420u - filled) : 0u;
    if (todo > 128u) todo = 128u;
    while (todo--) {
        g_audio_ring[g_wpos] = g_muted ? 128u : synth_sample();
        g_wpos = (uint16_t)((g_wpos + 1u) & AUDIO_RING_MASK);
    }
}

void swos_audio_reset_observer(void) {
    g_prev_score[0] = swosMatch.score[0];
    g_prev_score[1] = swosMatch.score[1];
    g_prev_restart  = swosMatch.restartType;
    g_prev_phase    = swosMatch.matchPhase;
    g_prev_owner    = swosMatch.ball.owner;
    g_prev_ref      = swosMatch.refereeState;
    g_prev_bvx      = swosMatch.ball.vx;
    g_prev_bvy      = swosMatch.ball.vy;
    g_prev_bvz      = swosMatch.ball.vz;
}

void swos_audio_observe_match(void) {
    if (swosMatch.score[0] != g_prev_score[0] || swosMatch.score[1] != g_prev_score[1]) {
        swos_audio_trigger(SWOS_SFX_GOAL);
    } else if (swosMatch.matchPhase != g_prev_phase ||
               (swosMatch.refereeState != SWOS_REF_OFF && g_prev_ref == SWOS_REF_OFF) ||
               (swosMatch.restartType != SWOS_RESTART_NONE && g_prev_restart == SWOS_RESTART_NONE)) {
        swos_audio_trigger(SWOS_SFX_WHISTLE);
    } else {
        int16_t dvx = (int16_t)swosMatch.ball.vx - (int16_t)g_prev_bvx;
        int16_t dvy = (int16_t)swosMatch.ball.vy - (int16_t)g_prev_bvy;
        int16_t dvz = (int16_t)swosMatch.ball.vz - (int16_t)g_prev_bvz;
        if (dvx < 0) dvx = -dvx;
        if (dvy < 0) dvy = -dvy;
        if (dvz < 0) dvz = -dvz;
        int16_t imp = dvx + dvy + dvz;
        if (imp >= 9) {
            swos_audio_trigger(SWOS_SFX_SHOT);
        } else if (imp >= 4 || (g_prev_owner != SWOS_NO_OWNER && swosMatch.ball.owner == SWOS_NO_OWNER)) {
            swos_audio_trigger(SWOS_SFX_KICK);
        }
    }

    g_prev_score[0] = swosMatch.score[0];
    g_prev_score[1] = swosMatch.score[1];
    g_prev_restart  = swosMatch.restartType;
    g_prev_phase    = swosMatch.matchPhase;
    g_prev_owner    = swosMatch.ball.owner;
    g_prev_ref      = swosMatch.refereeState;
    g_prev_bvx      = swosMatch.ball.vx;
    g_prev_bvy      = swosMatch.ball.vy;
    g_prev_bvz      = swosMatch.ball.vz;
}
