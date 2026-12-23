/*
 * doom_audio.c - 2-voice SFX + looping music 15,734 Hz 8-bit PWM Freedoom IMA ADPCM engine.
 *
 * ALL 15 Freedoom SFX (sfx.bin -> SPIRAM_SFX_BASE) and looping Freedoom music
 * (SPIRAM_MUSIC_BASE) live in 128 KiB SPI RAM — ZERO ATmega644 Flash used for audio data!
 * Each active voice decodes from a small SRAM cache topped up safely during VBLANK
 * (doom_audio_music_refill_raw()), so doom_audio_pump() NEVER touches SPI RAM!
 */
#include "doom_audio.h"
#include "doom_map_types.h"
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

/* Binary sfx.bin entry in SPI RAM (matches tools/gen_uzedoom_sfx_bin.py) */
typedef struct __attribute__((packed)) {
    uint16_t offset;
    uint16_t num_samples;
    uint8_t  div;
    uint8_t  pad;
} UzSfxEntry;

#define SFX_VOICES      2u
#define SFX_CACHE_SIZE  48u
#define SFX_DIR_MAX     16u

typedef struct {
    uint16_t spi_ofs;      /* next byte offset inside sfx.bin */
    uint16_t rem_samples;
    int16_t  pred;
    int8_t   prev_s8;
    int8_t   cur_s8;
    int8_t   index;
    uint8_t  div;
    uint8_t  sub;
    uint8_t  nibble_lo;
    uint8_t  cur_byte;
    uint8_t  c_pos;
    uint8_t  c_len;
    uint8_t  retro_pend;   /* 1 = pending zero-SPI retro-mix once cache fills */
    uint8_t  cache[SFX_CACHE_SIZE];
} SfxVoice;

static SfxVoice   g_voices[SFX_VOICES];
static uint8_t    g_next_voice = 0;
static uint8_t    g_sfx_cnt = 0u;
static UzSfxEntry g_sfx_dir[SFX_DIR_MAX];

/* ==================== Looping SPI RAM IMA ADPCM Music Voice ==================== */
#define MUS_CACHE_SIZE 64u
#define MUS_CACHE_MASK (MUS_CACHE_SIZE - 1u)

typedef struct {
    uint8_t  active;
    uint8_t  enabled;
    uint8_t  div;
    uint8_t  sub;
    uint8_t  nibble_lo;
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

static MusicVoice g_mus;

static void sfx_refill_raw(SfxVoice *vc) {
    if (vc->rem_samples == 0u || (uint8_t)(vc->c_len - vc->c_pos) >= 16u) return;
    /* Compact remaining cached bytes to front and top up from SPIRAM_SFX_BASE */
    uint8_t left = (uint8_t)(vc->c_len - vc->c_pos);
    for (uint8_t i = 0; i < left; i++) vc->cache[i] = vc->cache[vc->c_pos + i];
    vc->c_pos = 0u;
    vc->c_len = left;

    uint16_t need_bytes = (uint16_t)((vc->rem_samples + 1u) >> 1);
    uint8_t want = (uint8_t)(SFX_CACHE_SIZE - left);
    if ((uint16_t)want > need_bytes) want = (uint8_t)need_bytes;
    if (want == 0u) return;

    spiram_seq_read_begin(SPIRAM_SFX_BASE + (uint32_t)vc->spi_ofs);
    uint8_t *dst = &vc->cache[left];
    for (uint8_t i = 0; i < want; i++) dst[i] = spiram_read_byte_fast();
    spiram_seq_end();
    vc->spi_ofs += want;
    vc->c_len = (uint8_t)(left + want);
}

void doom_audio_init(void) {
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0;
    g_audio_wpos = 384u;
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        g_voices[v].rem_samples = 0u;
        g_voices[v].cur_s8 = 0;
        g_voices[v].prev_s8 = 0;
        g_voices[v].c_pos = 0u;
        g_voices[v].c_len = 0u;
        g_voices[v].retro_pend = 0u;
    }
    g_next_voice = 0;
    g_sfx_cnt = 0u;
    g_mus.active      = 0u;
    g_mus.enabled     = 1u;
    g_mus.div         = 3u;
    g_mus.total_bytes = 0UL;
    g_mus.cur_s8      = 0;
    g_mus.prev_s8     = 0;
    g_mus.avail       = 0u;
    g_mus.rpos        = 0u;
    g_mus.wpos        = 0u;
}

void doom_audio_load_sfx_dir(void) {
    uint8_t cnt = 0u;
    spiram_read_block(SPIRAM_SFX_BASE, &cnt, 1u);
    if (cnt > SFX_DIR_MAX) cnt = SFX_DIR_MAX;
    g_sfx_cnt = cnt;
    if (cnt > 0u) {
        spiram_read_block(SPIRAM_SFX_BASE + 4UL, (uint8_t *)g_sfx_dir,
                          (uint16_t)cnt * (uint16_t)sizeof(UzSfxEntry));
    }
}

void doom_audio_music_refill_raw(void) {
    /* Also keep any active SPI-RAM SFX voice caches topped up right inside VBLANK! */
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        if (g_voices[v].rem_samples > 0u) sfx_refill_raw(&g_voices[v]);
    }
    if (!g_mus.active || !g_mus.enabled || g_mus.total_bytes == 0UL) return;
    if (g_mus.avail > (MUS_CACHE_SIZE - 16u)) return;
    uint8_t budget = 48u;
    while (budget > 0u && g_mus.avail <= (MUS_CACHE_SIZE - 16u)) {
        uint8_t space = (uint8_t)(MUS_CACHE_SIZE - g_mus.avail);
        uint8_t contig = (uint8_t)(MUS_CACHE_SIZE - g_mus.wpos);
        uint8_t want = (space < contig) ? space : contig;
        if (want > budget) want = budget;
        uint32_t rem_spi = g_mus.total_bytes - g_mus.spi_pos;
        if (rem_spi == 0UL) {
            g_mus.spi_pos = 0UL;
            rem_spi = g_mus.total_bytes;
        }
        if ((uint32_t)want > rem_spi) want = (uint8_t)rem_spi;
        spiram_seq_read_begin(SPIRAM_MUSIC_BASE + g_mus.spi_pos);
        uint8_t *dst = &g_mus.cache[g_mus.wpos];
        for (uint8_t i = 0; i < want; i++) dst[i] = spiram_read_byte_fast();
        spiram_seq_end();
        g_mus.spi_pos += want;
        if (g_mus.spi_pos >= g_mus.total_bytes) g_mus.spi_pos = 0UL;
        g_mus.wpos = (uint8_t)((g_mus.wpos + want) & MUS_CACHE_MASK);
        g_mus.avail = (uint8_t)(g_mus.avail + want);
        budget = (uint8_t)(budget - want);
    }
}

void doom_audio_music_refill(void) {
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        if (g_voices[v].rem_samples > 0u && (uint8_t)(g_voices[v].c_len - g_voices[v].c_pos) < 16u) {
            spiram_wait_main_safe();
            sfx_refill_raw(&g_voices[v]);
        }
    }
    if (!g_mus.active || !g_mus.enabled || g_mus.total_bytes == 0UL) return;
    while (g_mus.avail <= (MUS_CACHE_SIZE - 32u)) {
        spiram_wait_main_safe();
        doom_audio_music_refill_raw();
    }
}

void doom_audio_music_start(uint32_t byte_len, uint8_t div) {
    if (byte_len == 0UL) {
        g_mus.active = 0u;
        return;
    }
    g_mus.total_bytes = byte_len;
    g_mus.div         = (div >= 2u && div <= 4u) ? div : 3u;
    g_mus.spi_pos     = 0UL;
    g_mus.dec_rem     = byte_len;
    g_mus.rpos        = 0u;
    g_mus.wpos        = 0u;
    g_mus.avail       = 0u;
    g_mus.pred        = 0;
    g_mus.index       = 0;
    g_mus.prev_s8     = g_mus.cur_s8;
    g_mus.sub         = g_mus.div;
    g_mus.nibble_lo   = 0u;
    g_mus.cur_byte    = 0u;
    g_mus.active      = 1u;
    doom_audio_music_refill();
}

void doom_audio_music_stop(void) {
    g_mus.active = 0u;
    g_mus.avail  = 0u;
    g_mus.cur_s8 = 0;
    g_mus.prev_s8 = 0;
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        g_voices[v].rem_samples = 0u;
        g_voices[v].cur_s8 = 0;
        g_voices[v].prev_s8 = 0;
        g_voices[v].retro_pend = 0u;
    }
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
}

uint8_t doom_audio_music_toggle(void) {
    g_mus.enabled = g_mus.enabled ? 0u : 1u;
    if (g_mus.enabled && g_mus.active) {
        doom_audio_music_refill();
    }
    return g_mus.enabled;
}

uint8_t doom_audio_music_enabled(void) {
    return g_mus.enabled;
}

static uint8_t sfx_to_pack_index(uint8_t sfx_id) {
    switch (sfx_id) {
        case SFX_PISTOL:   return 0u;
        case SFX_SHOTGUN:  return 1u;
        case SFX_CHAINGUN: return 0u;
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
        case SFX_SSG:      return 12u;
        case SFX_KNIFE:    return 13u;
        case SFX_DBCLS:    return 14u;
        default:           return 0xFFu;
    }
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

static int8_t interp_sample(int8_t prev_s8, int8_t cur_s8, uint8_t div, uint8_t s) {
    if (s == 0u || div <= 1u) return prev_s8;
    int16_t diff = (int16_t)cur_s8 - (int16_t)prev_s8;
    if (div == 2u) return (int8_t)(prev_s8 + (diff >> 1));
    if (div == 4u) return (int8_t)(prev_s8 + ((diff * (int16_t)s) >> 2));
    int16_t step1 = (diff * 85) >> 8;
    return (int8_t)(prev_s8 + ((s == 1u) ? step1 : (step1 << 1)));
}

static int8_t voice_sample(SfxVoice *vc) {
    if (vc->rem_samples == 0u || (!vc->nibble_lo && vc->c_pos >= vc->c_len)) {
        if (vc->cur_s8 > 2)       { vc->cur_s8 = (int8_t)(vc->cur_s8 - 2); return vc->cur_s8; }
        else if (vc->cur_s8 < -2) { vc->cur_s8 = (int8_t)(vc->cur_s8 + 2); return vc->cur_s8; }
        vc->cur_s8 = 0;
        return 0;
    }
    if (vc->sub >= vc->div) {
        vc->sub = 0u;
        vc->prev_s8 = vc->cur_s8;
        uint8_t code;
        if (!vc->nibble_lo) {
            vc->cur_byte = vc->cache[vc->c_pos++];
            code = (uint8_t)(vc->cur_byte >> 4);
            vc->nibble_lo = 1u;
        } else {
            code = (uint8_t)(vc->cur_byte & 0x0Fu);
            vc->nibble_lo = 0u;
        }
        vc->rem_samples--;
        vc->cur_s8 = ima_decode_nibble(code, &vc->pred, &vc->index);
    }
    return interp_sample(vc->prev_s8, vc->cur_s8, vc->div, vc->sub++);
}

/* Zero-stall trigger: looks up cached SRAM directory only (0 SPI RAM calls, 0 waits!).
 * Next blanking window refills 48 B into vc->cache (~0.5 scanlines), and doom_audio_pump()
 * retro-mixes during active display with ~3 ms latency and ZERO frame stalls! */
void doom_audio_trigger(uint8_t sfx_id) {
    uint8_t idx = sfx_to_pack_index(sfx_id);
    if (idx == 0xFFu || idx >= g_sfx_cnt) return;

    const UzSfxEntry *ent = &g_sfx_dir[idx];
    if (ent->num_samples == 0u) return;

    uint8_t slot = g_next_voice;
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        if (g_voices[v].rem_samples == 0u) {
            slot = v;
            break;
        }
    }
    g_next_voice = (uint8_t)((slot + 1u) % SFX_VOICES);

    SfxVoice *vc = &g_voices[slot];
    vc->spi_ofs     = ent->offset;
    vc->rem_samples = ent->num_samples;
    vc->div         = (ent->div >= 2u && ent->div <= 4u) ? ent->div : 3u;
    vc->pred        = 0;
    vc->prev_s8     = vc->cur_s8;
    vc->index       = 0;
    vc->sub         = vc->div;
    vc->nibble_lo   = 0u;
    vc->c_pos       = 0u;
    vc->c_len       = 0u;
    vc->retro_pend  = 1u;
}

static int8_t music_sample(void) {
    if (!g_mus.active || !g_mus.enabled || (g_mus.avail == 0u && !g_mus.nibble_lo)) {
        if (g_mus.cur_s8 > 2)       { g_mus.cur_s8 = (int8_t)(g_mus.cur_s8 - 2); return g_mus.cur_s8; }
        else if (g_mus.cur_s8 < -2) { g_mus.cur_s8 = (int8_t)(g_mus.cur_s8 + 2); return g_mus.cur_s8; }
        g_mus.cur_s8 = 0;
        return 0;
    }
    if (g_mus.sub >= g_mus.div) {
        g_mus.sub = 0u;
        g_mus.prev_s8 = g_mus.cur_s8;
        uint8_t code;
        if (!g_mus.nibble_lo) {
            if (g_mus.dec_rem == 0UL) {
                g_mus.dec_rem = g_mus.total_bytes;
                g_mus.pred    = 0;
                g_mus.index   = 0;
            }
            g_mus.cur_byte = g_mus.cache[g_mus.rpos];
            g_mus.rpos = (uint8_t)((g_mus.rpos + 1u) & MUS_CACHE_MASK);
            g_mus.avail--;
            g_mus.dec_rem--;
            code = (uint8_t)(g_mus.cur_byte >> 4);
            g_mus.nibble_lo = 1u;
        } else {
            code = (uint8_t)(g_mus.cur_byte & 0x0Fu);
            g_mus.nibble_lo = 0u;
        }
        g_mus.cur_s8 = ima_decode_nibble(code, &g_mus.pred, &g_mus.index);
    }
    return interp_sample(g_mus.prev_s8, g_mus.cur_s8, g_mus.div, g_mus.sub++);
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
    if (filled > 896u) {
        g_audio_wpos = (uint16_t)((rp + 32u) & AUDIO_RING_MASK);
        filled = 32u;
    }
    /* Zero-SPI retro-mix for newly triggered SFX whose 48 B cache was just filled in blanking! */
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        SfxVoice *vc = &g_voices[v];
        if (vc->retro_pend && vc->c_len > 0u) {
            vc->retro_pend = 0u;
            if (filled > 48u) {
                uint16_t pos = (uint16_t)((rp + 48u) & AUDIO_RING_MASK);
                uint16_t rem = (uint16_t)(filled - 48u);
                while (rem-- && (vc->nibble_lo || vc->c_pos < vc->c_len)) {
                    int16_t mix = (int16_t)g_audio_ring[pos] + (int16_t)voice_sample(vc);
                    if (mix < 4) mix = 4;
                    else if (mix > 251) mix = 251;
                    g_audio_ring[pos] = (uint8_t)mix;
                    pos = (uint16_t)((pos + 1u) & AUDIO_RING_MASK);
                }
            }
        }
    }
    uint16_t target = 384u; /* ~24.4 ms cushion (~1.5 NTSC frames — zero underruns, instant SFX!) */
    uint8_t sfx_on = (g_voices[0].rem_samples | g_voices[1].rem_samples |
                      (uint8_t)g_voices[0].cur_s8 | (uint8_t)g_voices[1].cur_s8) ? 1u : 0u;
    uint8_t mus_on = ((g_mus.active && g_mus.enabled && (g_mus.avail > 0u || g_mus.nibble_lo)) ||
                      g_mus.cur_s8 != 0) ? 1u : 0u;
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
