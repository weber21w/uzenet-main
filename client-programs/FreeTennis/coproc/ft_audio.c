/*
 * ft_audio.c - 15,734 Hz 8-bit PWM IMA ADPCM Music + 2-Voice Tennis SFX engine.
 * Music streams from 128 KiB SPI RAM (SPIRAM_MUSIC_BASE) via a 64-byte SRAM cache
 * so ft_audio_pump() never touches SPI! SFX decode directly from PROGMEM.
 */
#include "ft_audio.h"
#include "spiram.h"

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
static uint16_t   g_audio_wpos = 0;
static uint8_t    g_master_enabled = 1u;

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

#define SFX_VOICES     2u
#define MUS_CACHE_SIZE 64u
#define MUS_CACHE_MASK (MUS_CACHE_SIZE - 1u)

typedef struct {
    uint16_t byte_ofs;
    uint16_t rem_samples;
    int16_t  pred;
    int8_t   prev_s8;
    int8_t   cur_s8;
    int8_t   index;
    uint8_t  div;
    uint8_t  sub;
    uint8_t  nibble_hi;
} SfxVoice;

typedef struct {
    uint8_t  active;
    uint8_t  enabled;
    uint8_t  div;
    uint8_t  sub;
    uint8_t  nibble_hi;
    uint8_t  cur_byte;
    int8_t   index;
    int8_t   prev_s8;
    int8_t   cur_s8;
    int16_t  pred;
    uint32_t total_bytes;
    uint32_t spi_pos;
    uint32_t dec_rem;
    uint8_t  rpos;
    uint8_t  wpos;
    uint8_t  avail;
    uint8_t  cache[MUS_CACHE_SIZE];
} MusicVoice;

static SfxVoice   g_voices[SFX_VOICES];
static uint8_t    g_next_voice = 0u;
static MusicVoice g_mus;

void ft_audio_init(void) {
    for (uint16_t i = 0u; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0u;
    g_audio_wpos = 400u;
    for (uint8_t v = 0u; v < SFX_VOICES; v++) {
        g_voices[v].rem_samples = 0u;
        g_voices[v].cur_s8 = 0;
        g_voices[v].prev_s8 = 0;
    }
    g_next_voice = 0u;
    g_master_enabled = 1u;
    g_mus.active = 0u;
    g_mus.enabled = 1u;
    g_mus.div = 2u;
    g_mus.total_bytes = 0UL;
    g_mus.cur_s8 = 0;
    g_mus.prev_s8 = 0;
    g_mus.avail = 0u;
    g_mus.rpos = 0u;
    g_mus.wpos = 0u;
}

void ft_audio_set_enabled(uint8_t enabled) {
    g_master_enabled = enabled ? 1u : 0u;
    if (!g_master_enabled) {
        for (uint8_t v = 0u; v < SFX_VOICES; v++) g_voices[v].rem_samples = 0u;
    } else if (g_mus.active && g_mus.enabled) {
        ft_audio_music_refill();
    }
}

uint8_t ft_audio_enabled(void) { return g_master_enabled; }

void ft_audio_set_music_enabled(uint8_t enabled) {
    g_mus.enabled = enabled ? 1u : 0u;
    if (g_mus.enabled && g_mus.active && g_master_enabled) {
        ft_audio_music_refill();
    }
}

uint8_t ft_audio_music_toggle(void) {
    ft_audio_set_music_enabled(!g_mus.enabled);
    return g_mus.enabled;
}

uint8_t ft_audio_music_enabled(void) { return g_mus.enabled; }

void ft_audio_music_refill(void) {
    if (!g_master_enabled || !g_mus.active || !g_mus.enabled || g_mus.total_bytes == 0UL) return;
    while (g_mus.avail <= (MUS_CACHE_SIZE - 32u)) {
        uint8_t space = (uint8_t)(MUS_CACHE_SIZE - g_mus.avail);
        uint8_t contig = (uint8_t)(MUS_CACHE_SIZE - g_mus.wpos);
        uint8_t want = (space < contig) ? space : contig;
        if (want > 64u) want = 64u;
        uint32_t rem_spi = g_mus.total_bytes - g_mus.spi_pos;
        if (rem_spi == 0UL) {
            g_mus.spi_pos = 0UL;
            rem_spi = g_mus.total_bytes;
        }
        if ((uint32_t)want > rem_spi) want = (uint8_t)rem_spi;
        spiram_read_block(SPIRAM_MUSIC_BASE + g_mus.spi_pos, &g_mus.cache[g_mus.wpos], want);
        g_mus.spi_pos += want;
        if (g_mus.spi_pos >= g_mus.total_bytes) g_mus.spi_pos = 0UL;
        g_mus.wpos = (uint8_t)((g_mus.wpos + want) & MUS_CACHE_MASK);
        g_mus.avail = (uint8_t)(g_mus.avail + want);
    }
}

void ft_audio_music_start(uint32_t byte_len, uint8_t div) {
    if (byte_len == 0UL) {
        g_mus.active = 0u;
        return;
    }
    g_mus.total_bytes = byte_len;
    g_mus.div         = (div >= 2u && div <= 4u) ? div : 2u;
    g_mus.spi_pos     = 0UL;
    g_mus.dec_rem     = byte_len;
    g_mus.rpos        = 0u;
    g_mus.wpos        = 0u;
    g_mus.avail       = 0u;
    g_mus.pred        = 0;
    g_mus.index       = 0;
    g_mus.prev_s8     = g_mus.cur_s8;
    g_mus.sub         = g_mus.div;
    g_mus.nibble_hi   = 0u;
    g_mus.cur_byte    = 0u;
    g_mus.active      = 1u;
    ft_audio_music_refill();
}

void ft_audio_music_stop(void) {
    g_mus.active = 0u;
    g_mus.avail  = 0u;
    g_mus.cur_s8 = 0;
    g_mus.prev_s8 = 0;
    for (uint16_t i = 0u; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
}

void ft_audio_trigger(uint8_t sfx_id) {
    if (!g_master_enabled || sfx_id >= FT_SFX_COUNT) return;
    uint8_t slot = g_next_voice;
    for (uint8_t v = 0u; v < SFX_VOICES; v++) {
        if (g_voices[v].rem_samples == 0u) { slot = v; break; }
    }
    g_next_voice = (uint8_t)((slot + 1u) % SFX_VOICES);
    SfxVoice *vc = &g_voices[slot];
    vc->byte_ofs    = pgm_read_word(&FT_SFX_META[sfx_id].byte_ofs);
    vc->rem_samples = pgm_read_word(&FT_SFX_META[sfx_id].num_samples);
    vc->div         = pgm_read_byte(&FT_SFX_META[sfx_id].div);
    vc->pred        = 0;
    vc->prev_s8     = vc->cur_s8;
    vc->index       = 0;
    vc->sub         = vc->div;
    vc->nibble_hi   = 0u;
}

static int8_t ima_decode_nibble(uint8_t code, int16_t *pred_io, int8_t *idx_io) {
    uint8_t idx = (uint8_t)(*idx_io);
    uint16_t step = pgm_read_word(&IMA_STEPS[idx]);
    uint16_t vpdiff = (uint16_t)(step >> 3);
    if (code & 4u) vpdiff += step;
    if (code & 2u) vpdiff += (uint16_t)(step >> 1);
    if (code & 1u) vpdiff += (uint16_t)(step >> 2);

    int16_t p = *pred_io;
    if (code & 8u) {
        int16_t res = (int16_t)((uint16_t)p - vpdiff);
        if (vpdiff > 32767u || (p < 0 && res > p)) p = -32768;
        else if (p >= 0 && vpdiff > (uint16_t)(p + 32768u)) p = -32768;
        else p = res;
    } else {
        int16_t res = (int16_t)((uint16_t)p + vpdiff);
        if (vpdiff > 32767u || (p >= 0 && res < p)) p = 32767;
        else if (p < 0 && vpdiff > (uint16_t)(32767 - p)) p = 32767;
        else p = res;
    }
    *pred_io = p;

    int8_t ni = (int8_t)(idx + (int8_t)pgm_read_byte(&IMA_IDX_DELTA[code & 7u]));
    if (ni < 0) ni = 0;
    else if (ni > 88) ni = 88;
    *idx_io = ni;
    return (int8_t)(p >> 8);
}

static int8_t voice_decode_next(SfxVoice *vc) {
    uint8_t packed = pgm_read_byte(&FT_SFX_BLOB[vc->byte_ofs]);
    uint8_t code;
    if (!vc->nibble_hi) {
        code = (uint8_t)(packed & 0x0Fu);
        vc->nibble_hi = 1u;
    } else {
        code = (uint8_t)(packed >> 4);
        vc->nibble_hi = 0u;
        vc->byte_ofs++;
    }
    vc->rem_samples--;
    return ima_decode_nibble(code, &vc->pred, &vc->index);
}

static int8_t interp_sample(int8_t prev_s8, int8_t cur_s8, uint8_t div, uint8_t s) {
    if (s == 0u || div <= 1u) return prev_s8;
    int16_t diff = (int16_t)cur_s8 - (int16_t)prev_s8;
    if (div == 2u) return (int8_t)(prev_s8 + (diff >> 1));
    if (div == 4u) return (int8_t)(prev_s8 + ((diff * (int16_t)s) >> 2));
    int16_t step1 = (diff * 85) >> 8;
    return (int8_t)(prev_s8 + ((s == 1u) ? step1 : (step1 << 1)));
}

static int8_t voice_sample(SfxVoice *vc) {
    if (vc->rem_samples == 0u) {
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
    return interp_sample(vc->prev_s8, vc->cur_s8, vc->div, vc->sub++);
}

static int8_t music_sample(void) {
    if (!g_master_enabled || !g_mus.active || !g_mus.enabled || (g_mus.avail == 0u && !g_mus.nibble_hi)) {
        if (g_mus.cur_s8 > 2)       { g_mus.cur_s8 = (int8_t)(g_mus.cur_s8 - 2); return g_mus.cur_s8; }
        else if (g_mus.cur_s8 < -2) { g_mus.cur_s8 = (int8_t)(g_mus.cur_s8 + 2); return g_mus.cur_s8; }
        g_mus.cur_s8 = 0;
        return 0;
    }
    if (g_mus.sub >= g_mus.div) {
        g_mus.sub = 0u;
        g_mus.prev_s8 = g_mus.cur_s8;
        uint8_t code;
        if (!g_mus.nibble_hi) {
            if (g_mus.dec_rem == 0UL) {
                g_mus.dec_rem = g_mus.total_bytes;
                g_mus.pred    = 0;
                g_mus.index   = 0;
            }
            g_mus.cur_byte = g_mus.cache[g_mus.rpos];
            g_mus.rpos = (uint8_t)((g_mus.rpos + 1u) & MUS_CACHE_MASK);
            g_mus.avail--;
            g_mus.dec_rem--;
            code = (uint8_t)(g_mus.cur_byte & 0x0Fu);
            g_mus.nibble_hi = 1u;
        } else {
            code = (uint8_t)(g_mus.cur_byte >> 4);
            g_mus.nibble_hi = 0u;
        }
        g_mus.cur_s8 = ima_decode_nibble(code, &g_mus.pred, &g_mus.index);
    }
    return interp_sample(g_mus.prev_s8, g_mus.cur_s8, g_mus.div, g_mus.sub++);
}

void ft_audio_pump(void) {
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
    if (filled > 480u) {
        g_audio_wpos = (uint16_t)((rp + 32u) & AUDIO_RING_MASK);
        filled = 32u;
    }
    uint16_t target = 440u;
    uint8_t sfx_on = (g_voices[0].rem_samples | g_voices[1].rem_samples |
                      (uint8_t)g_voices[0].cur_s8 | (uint8_t)g_voices[1].cur_s8) ? 1u : 0u;
    uint8_t mus_on = ((g_master_enabled && g_mus.active && g_mus.enabled &&
                       (g_mus.avail > 0u || g_mus.nibble_hi)) || g_mus.cur_s8 != 0) ? 1u : 0u;
    if (!sfx_on && !mus_on) {
        while (filled < target) {
            g_audio_ring[g_audio_wpos] = 128u;
            g_audio_wpos = (uint16_t)((g_audio_wpos + 1u) & AUDIO_RING_MASK);
            filled++;
        }
        return;
    }
    if (!sfx_on) {
        while (filled < target) {
            int8_t mus = music_sample();
            g_audio_ring[g_audio_wpos] = (uint8_t)(128 + (mus >> 1));
            g_audio_wpos = (uint16_t)((g_audio_wpos + 1u) & AUDIO_RING_MASK);
            filled++;
        }
        return;
    }
    while (filled < target) {
        int16_t mus = mus_on ? ((int16_t)music_sample() >> 1) : 0;
        int16_t mix = 128 + (int16_t)voice_sample(&g_voices[0])
                          + (int16_t)voice_sample(&g_voices[1])
                          + mus;
        if (mix < 4) mix = 4;
        else if (mix > 251) mix = 251;
        g_audio_ring[g_audio_wpos] = (uint8_t)mix;
        g_audio_wpos = (uint16_t)((g_audio_wpos + 1u) & AUDIO_RING_MASK);
        filled++;
    }
}
