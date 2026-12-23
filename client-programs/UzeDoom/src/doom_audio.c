/*
 * doom_audio.c - 2-voice 15,734 Hz 8-bit PWM Freedoom 4-bit IMA ADPCM SFX engine.
 *
 * Source SFX: Freedoom (BSD 3-Clause), packed into PROGMEM (doom_sfx_data.h).
 * Decodes 4-bit IMA ADPCM on the fly with linear interpolation to 15,734 Hz
 * directly into video_ccc.S's g_audio_ring[1024] — zero UART/SPI overhead!
 */
#include "doom_audio.h"
#include "doom_sfx_data.h"

#ifdef __AVR__
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif

uint8_t           g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;

static uint16_t g_audio_wpos = 0;

static const int8_t IMA_IDX_DELTA[8] PROGMEM = {
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const uint16_t IMA_STEPS[89] PROGMEM = {
       7u,    8u,    9u,   10u,   11u,   12u,   13u,   14u,   16u,   17u,
      19u,   21u,   23u,   25u,   28u,   31u,   34u,   37u,   41u,   45u,
      50u,   55u,   60u,   66u,   73u,   80u,   88u,   97u,  107u,  118u,
     130u,  143u,  157u,  173u,  190u,  209u,  230u,  253u,  279u,  307u,
     337u,  371u,  408u,  449u,  494u,  544u,  598u,  658u,  724u,  796u,
     876u,  963u, 1060u, 1166u, 1282u, 1411u, 1552u, 1707u, 1878u, 2066u,
    2272u, 2499u, 2749u, 3024u, 3327u, 3660u, 4026u, 4428u, 4871u, 5358u,
    5894u, 6484u, 7132u, 7845u, 8630u, 9493u,10442u,11487u,12635u,13899u,
   15289u,16818u,18500u,20350u,22385u,24623u,27086u,29794u,32767u
};

#define SFX_VOICES 2u

typedef struct {
    uint16_t byte_ofs;
    uint16_t rem_samples;
    int16_t  pred;
    int8_t   prev_s8;
    int8_t   cur_s8;
    int8_t   index;
    uint8_t  div;
    uint8_t  sub;
    uint8_t  nibble_lo;
} SfxVoice;

static SfxVoice g_voices[SFX_VOICES];
static uint8_t  g_next_voice = 0;

void doom_audio_init(void) {
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0;
    g_audio_wpos = 512u;
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        g_voices[v].rem_samples = 0u;
        g_voices[v].cur_s8 = 0;
        g_voices[v].prev_s8 = 0;
    }
    g_next_voice = 0;
}

static uint8_t sfx_to_pack_index(uint8_t sfx_id) {
    switch (sfx_id) {
        case SFX_PISTOL:   return 0u;
        case SFX_SHOTGUN:  return 1u;
        case SFX_CHAINGUN: return 0u; /* Authentic Doom: chaingun uses dspistol */
        case SFX_ROCKET:   return 2u;
        case SFX_PLASMA:   return 3u;
        case SFX_EXPLODE:  return 4u;
        case SFX_PICKUP:   return 5u;
        case SFX_DOOR:     return 6u;
        case SFX_LIFT:     return 7u;
        case SFX_HURT:     return 8u;
        case SFX_KILL:     return 9u;
        case SFX_RAIL:     return 10u;
        case SFX_GIB:      return 11u;
        default:           return 0xFFu;
    }
}

void doom_audio_trigger(uint8_t sfx_id) {
    uint8_t idx = sfx_to_pack_index(sfx_id);
    if (idx >= UZ_SFX_PACK_COUNT) return;

    /* Pick a free voice if available, else round-robin steal */
    uint8_t slot = g_next_voice;
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        if (g_voices[v].rem_samples == 0u) {
            slot = v;
            break;
        }
    }
    g_next_voice = (uint8_t)((slot + 1u) % SFX_VOICES);

    SfxVoice *vc = &g_voices[slot];
    vc->byte_ofs    = pgm_read_word(&uz_sfx_table[idx].offset);
    vc->rem_samples = pgm_read_word(&uz_sfx_table[idx].num_samples);
    vc->div         = pgm_read_byte(&uz_sfx_table[idx].div);
    vc->pred        = 0;
    /* Keep cur_s8 so first decode smoothly interpolates from previous value (no steal pop) */
    vc->prev_s8     = vc->cur_s8;
    vc->index       = 0;
    vc->sub         = vc->div; /* decode first sample immediately */
    vc->nibble_lo   = 0u;
}

static int8_t voice_decode_next(SfxVoice *vc) {
    uint8_t packed = pgm_read_byte(&uz_sfx_adpcm[vc->byte_ofs]);
    uint8_t code;
    if (!vc->nibble_lo) {
        code = (uint8_t)(packed >> 4);
        vc->nibble_lo = 1u;
    } else {
        code = (uint8_t)(packed & 0x0Fu);
        vc->nibble_lo = 0u;
        vc->byte_ofs++;
    }
    vc->rem_samples--;

    uint16_t step = pgm_read_word(&IMA_STEPS[(uint8_t)vc->index]);
    uint16_t vpdiff = (uint16_t)(step >> 3);
    if (code & 4u) vpdiff += step;
    if (code & 2u) vpdiff += (uint16_t)(step >> 1);
    if (code & 1u) vpdiff += (uint16_t)(step >> 2);

    int32_t pred = (int32_t)vc->pred;
    if (code & 8u) pred -= (int32_t)vpdiff;
    else           pred += (int32_t)vpdiff;
    if (pred > 32767L)       pred = 32767L;
    else if (pred < -32768L) pred = -32768L;
    vc->pred = (int16_t)pred;

    int8_t ni = (int8_t)(vc->index + (int8_t)pgm_read_byte(&IMA_IDX_DELTA[code & 7u]));
    if (ni < 0) ni = 0;
    else if (ni > 88) ni = 88;
    vc->index = ni;

    return (int8_t)(vc->pred >> 8);
}

static int8_t voice_sample(SfxVoice *vc) {
    if (vc->rem_samples == 0u) {
        /* Smoothly ramp tail to 0 so voice finish never pops */
        if (vc->cur_s8 > 2)       { vc->cur_s8 = (int8_t)(vc->cur_s8 - 2); return vc->cur_s8; }
        else if (vc->cur_s8 < -2) { vc->cur_s8 = (int8_t)(vc->cur_s8 + 2); return vc->cur_s8; }
        vc->cur_s8 = 0;
        return 0;
    }
    if (vc->sub >= vc->div) {
        vc->sub = 0u;
        vc->prev_s8 = vc->cur_s8;
        vc->cur_s8  = voice_decode_next(vc);
    }
    uint8_t s = vc->sub++;
    if (s == 0u || vc->div <= 1u) return vc->prev_s8;
    /* Overflow-safe integer linear interpolation between prev_s8 and cur_s8 */
    int16_t diff = (int16_t)vc->cur_s8 - (int16_t)vc->prev_s8;
    if (vc->div == 2u) return (int8_t)(vc->prev_s8 + (diff >> 1));
    if (vc->div == 4u) return (int8_t)(vc->prev_s8 + ((diff * (int16_t)s) >> 2));
    /* div == 3: |diff| <= 255 -> |diff * 85| <= 21675 (never overflows int16_t!) */
    int16_t step1 = (diff * 85) >> 8;
    return (int8_t)(vc->prev_s8 + ((s == 1u) ? step1 : (step1 << 1)));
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
    /* Underrun guard: if reader ever overtook writer (filled wrapped > 896), resync immediately */
    if (filled > 896u) {
        g_audio_wpos = (uint16_t)((rp + 32u) & AUDIO_RING_MASK);
        filled = 32u;
    }
    uint16_t target = 700u; /* ~44.5 ms cushion (2.67 NTSC frames) */
    uint8_t any_active = (g_voices[0].rem_samples | g_voices[1].rem_samples |
                          (uint8_t)g_voices[0].cur_s8 | (uint8_t)g_voices[1].cur_s8) ? 1u : 0u;
    if (!any_active) {
        while (filled < target) {
            g_audio_ring[g_audio_wpos] = 128u;
            g_audio_wpos = (uint16_t)((g_audio_wpos + 1u) & AUDIO_RING_MASK);
            filled++;
        }
        return;
    }
    while (filled < target) {
        int16_t mix = 128 + (int16_t)voice_sample(&g_voices[0]) + (int16_t)voice_sample(&g_voices[1]);
        if (mix < 4) mix = 4;
        else if (mix > 251) mix = 251;
        g_audio_ring[g_audio_wpos] = (uint8_t)mix;
        g_audio_wpos = (uint16_t)((g_audio_wpos + 1u) & AUDIO_RING_MASK);
        filled++;
    }
}
