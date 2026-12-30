/*
 * doom_audio.c - 2-voice 15,734 Hz 8-bit PWM Freedoom 4-bit IMA ADPCM SFX engine.
 *
 * Source SFX: Freedoom (BSD 3-Clause), packed into PROGMEM (doom_sfx_data.h).
 * Decodes 4-bit IMA ADPCM on the fly with linear interpolation to 15,734 Hz
 * directly into video_ccc.S's g_audio_ring[1024] — zero UART/SPI overhead!
 */
#include "duke_audio.h"
#include "duke_sfx_data.h"
#include "duke_map_types.h"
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

/* ==================== Looping SPI RAM IMA ADPCM Music Voice ====================
 * Music bytes live in SPI RAM at SPIRAM_MUSIC_BASE (up to 80 KiB).
 * doom_audio_music_refill() safely refills a 128-byte SRAM ring buffer once per
 * main loop tick; doom_audio_pump() ONLY reads SRAM (zero SPI bus contention!). */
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
    uint32_t spi_pos;      /* next SPI RAM byte offset to prefetch */
    uint32_t dec_rem;      /* remaining bytes before seamless loop wrap */
    uint8_t  rpos;
    uint8_t  wpos;
    uint8_t  avail;
    uint8_t  cache[MUS_CACHE_SIZE];
} MusicVoice;

static MusicVoice g_mus;

void duke_audio_init(void) {
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
    g_audio_rpos = 0;
    g_audio_wpos = 512u;
    for (uint8_t v = 0; v < SFX_VOICES; v++) {
        g_voices[v].rem_samples = 0u;
        g_voices[v].cur_s8 = 0;
        g_voices[v].prev_s8 = 0;
    }
    g_next_voice = 0;
    g_mus.active      = 0u;
    g_mus.enabled     = 1u;
    g_mus.div         = 2u;
    g_mus.total_bytes = 0UL;
    g_mus.cur_s8      = 0;
    g_mus.prev_s8     = 0;
    g_mus.avail       = 0u;
    g_mus.rpos        = 0u;
    g_mus.wpos        = 0u;
}

void duke_audio_music_refill_raw(void) {
    if (!g_mus.active || !g_mus.enabled || g_mus.total_bytes == 0UL) return;
    if (g_mus.avail > (MUS_CACHE_SIZE - 16u)) return;
    uint8_t budget = 48u;
    /* Direct SPI RAM read (caller MUST already be inside a safe VBLANK window!).
     * Reads up to 64 B total across circular/track wrap (< 0.7 scanlines). */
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

void duke_audio_music_refill(void) {
    if (!g_mus.active || !g_mus.enabled || g_mus.total_bytes == 0UL) return;
    while (g_mus.avail <= (MUS_CACHE_SIZE - 32u)) {
        spiram_wait_main_safe();
        duke_audio_music_refill_raw();
    }
}

void duke_audio_music_start(uint32_t byte_len, uint8_t div) {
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
    g_mus.nibble_lo   = 0u;
    g_mus.cur_byte    = 0u;
    g_mus.active      = 1u;
    duke_audio_music_refill();
}

void duke_audio_music_stop(void) {
    g_mus.active = 0u;
    g_mus.avail  = 0u;
    g_mus.cur_s8 = 0;
    g_mus.prev_s8 = 0;
    /* Silence PWM ring before SD card reads so the ~50 ms I/O pause is 100% quiet */
    for (uint16_t i = 0; i < AUDIO_RING_SIZE; i++) g_audio_ring[i] = 128u;
}

uint8_t duke_audio_music_toggle(void) {
    g_mus.enabled = g_mus.enabled ? 0u : 1u;
    if (g_mus.enabled && g_mus.active) {
        duke_audio_music_refill();
    }
    return g_mus.enabled;
}

uint8_t duke_audio_music_enabled(void) {
    return g_mus.enabled;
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
        case SFX_JETPACK:  return 12u;
        case SFX_CAMERA:   return 13u;
        default:           return 0xFFu;
    }
}

static int8_t voice_sample(SfxVoice *vc);

void duke_audio_trigger(uint8_t sfx_id) {
    uint8_t idx = sfx_to_pack_index(sfx_id);
    if (idx >= DUKE_SFX_PACK_COUNT) return;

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
    vc->byte_ofs    = pgm_read_word(&duke_sfx_table[idx].offset);
    vc->rem_samples = pgm_read_word(&duke_sfx_table[idx].num_samples);
    vc->div         = pgm_read_byte(&duke_sfx_table[idx].div);
    vc->pred        = 0;
    /* Keep cur_s8 so first decode smoothly interpolates from previous value (no steal pop) */
    vc->prev_s8     = vc->cur_s8;
    vc->index       = 0;
    vc->sub         = vc->div; /* decode first sample immediately */
    vc->nibble_lo   = 0u;

    /* Retro-mix the new SFX directly into g_audio_ring starting just 64 samples (~4.0 ms!)
     * ahead of g_audio_rpos up to g_audio_wpos -> instant SFX response with zero pause,
     * while preserving the full 768-sample (48.8 ms) music cushion! */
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
    if (filled > 64u && filled <= 896u) {
        uint16_t pos = (uint16_t)((rp + 64u) & AUDIO_RING_MASK);
        uint16_t rem = (uint16_t)(filled - 64u);
        while (rem--) {
            int16_t mix = (int16_t)g_audio_ring[pos] + (int16_t)voice_sample(vc);
            if (mix < 4) mix = 4;
            else if (mix > 251) mix = 251;
            g_audio_ring[pos] = (uint8_t)mix;
            pos = (uint16_t)((pos + 1u) & AUDIO_RING_MASK);
        }
    }
}

static int8_t ima_decode_nibble(uint8_t code, int16_t *pred_io, int8_t *idx_io) {
    uint8_t idx = (uint8_t)(*idx_io);
    uint16_t step = pgm_read_word(&IMA_STEPS[idx]);
    uint16_t vpdiff = (uint16_t)(step >> 3);
    if (code & 4u) vpdiff += step;
    if (code & 2u) vpdiff += (uint16_t)(step >> 1);
    if (code & 1u) vpdiff += (uint16_t)(step >> 2);

    /* Fast 16-bit saturating add/sub (avoids 32-bit math on 8-bit AVR!) */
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
    uint8_t packed = pgm_read_byte(&duke_sfx_adpcm[vc->byte_ofs]);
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
    return interp_sample(vc->prev_s8, vc->cur_s8, vc->div, vc->sub++);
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
                /* Exact zero-crossing seamless loop wrap! */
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

void duke_audio_pump(void) {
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
    uint16_t target = 768u; /* ~48.8 ms cushion (~3.0 full NTSC frames!) */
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
        /* Fast music-only path (skip both idle SFX voices — big FPS win!) */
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
        /* Mix Freedoom music at -6 dB (>> 1) so shotguns, rockets & railgun punch clearly */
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
