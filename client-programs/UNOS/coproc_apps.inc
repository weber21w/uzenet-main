/*
 * UNOS v2 Phase 4 — Local Applications, Real SD/FAT + SPI-RAM Document Store
 *
 * Included by coproc_desktop.c to keep window manager and applications modular.
 * Uses SPI RAM Bank 1 (0x0000..0x1FFF) for persistent documents & Paint strokes,
 * keeping ATmega644 SRAM overhead minimal.
 */

/* =========================================================================
 * SPI RAM Bank 1 Layout (0 B AVR SRAM for bulk doc/paint storage)
 * ========================================================================= */
#define DOC_SPI_BANK       1u
#define DOC_SLOT_SIZE    512u
#define DOC_MAX_SLOTS      3u   /* 0=WELCOME.TXT, 1=NOTES.TXT, 2=SD file */
#define PAINT_SPI_ADDR 0x1000u  /* up to 64 strokes x 6 bytes = 384 B */
#define PAINT_MAX_STROKES 64u
#define CMD_SPI_ADDR   0x1800u  /* 8 scrollback lines x 28 bytes = 224 B */
#define CMD_MAX_LINES      8u
#define CMD_LINE_STRIDE   28u
#define RADIO_SPI_ADDR 0x4000u  /* 16 KiB PCM ring buffer in SPI RAM Bank 1 */
#define RADIO_RING_SZ  16384u
#define RADIO_RING_MSK (RADIO_RING_SZ - 1u)

#include <avr/eeprom.h>
#include "remote/radio_client_protocol.h"

/* =========================================================================
 * Real SD / FAT Root Catalog + Built-in Workspace Files + Bootlib .UZE
 * ========================================================================= */
#define FS_MAX_FILES 8u
#define FS_TYPE_APP  1u
#define FS_TYPE_TXT  2u
#define FS_TYPE_UZE  3u

/* Persistent user preference in upper ATmega644 EEPROM (outside Uzebox blocks) */
#define UZE_EE_MAGIC0_ADDR  ((uint8_t *)0x07F0u)
#define UZE_EE_MAGIC1_ADDR  ((uint8_t *)0x07F1u)
#define UZE_EE_SKIP_ADDR    ((uint8_t *)0x07F2u)

typedef struct {
    char     name[13]; /* 8.3 name */
    uint16_t size;
    uint8_t  type;     /* FS_TYPE_APP, FS_TYPE_TXT, or FS_TYPE_UZE */
    uint8_t  target;   /* APP_* id or doc slot index */
    uint32_t cluster;  /* FAT starting cluster for FS_TYPE_UZE (0 if demo) */
} FsEntry;

static FsEntry fs_entries[FS_MAX_FILES];
static uint8_t fs_count;
static uint8_t fs_sd_mounted;
static uint8_t fs_first_uze = 0xFFu;
static uint8_t files_sel = 0;
static uint8_t uze_skip_warn = 0;

static void uze_prefs_load(void) {
    if (eeprom_read_byte(UZE_EE_MAGIC0_ADDR) == 'U' &&
        eeprom_read_byte(UZE_EE_MAGIC1_ADDR) == 'N') {
        uze_skip_warn = eeprom_read_byte(UZE_EE_SKIP_ADDR) ? 1u : 0u;
    } else {
        uze_skip_warn = 0u;
    }
}

static void uze_prefs_save(uint8_t skip) {
    uze_skip_warn = skip ? 1u : 0u;
    eeprom_update_byte(UZE_EE_MAGIC0_ADDR, 'U');
    eeprom_update_byte(UZE_EE_MAGIC1_ADDR, 'N');
    eeprom_update_byte(UZE_EE_SKIP_ADDR, uze_skip_warn);
}

/* Document Editor state (active text cached from SPI RAM Bank 1) */
#define EDIT_BUF_MAX 128u
static char    edit_buf[EDIT_BUF_MAX];
static uint8_t edit_len;
static uint8_t edit_doc_slot;
static char    edit_title[22];

/* Command Prompt state (scrollback lives in SPI RAM Bank 1 at CMD_SPI_ADDR) */
#define CMD_IN_MAX 24u
static char    cmd_in[CMD_IN_MAX];
static uint8_t cmd_in_len;
static uint8_t cmd_line_cnt;

/* =========================================================================
 * 3-Voice 15.734 kHz Background Chiptune Synthesizer (0 B SPI contention)
 * ========================================================================= */
#define MUSIC_NUM_TRACKS 3u
static uint8_t  music_playing = 0u;
static uint8_t  music_track   = 0u;
static uint8_t  music_vol     = 2u; /* 1..3 */
static uint8_t  music_step    = 0u;
static uint8_t  music_tick    = 0u;
static uint16_t music_ph0, music_ph1, music_ph2;
static uint8_t  music_vu[3];

/* UzeNet Radio adaptive ADPCM stream state (16 KiB ring in SPI RAM Bank 1) */
static uint8_t  radio_mode      = 0u; /* 0=Local 3-voice Synth, 1=UzeNet Radio UMX1 */
static uint8_t  radio_half_rate = 1u; /* 1=7.87 kHz reduced rate (~2 KB/s @ 2b), 0=15.73 kHz */
static uint8_t  radio_connected = 0u;
static uint8_t  radio_stream_ok = 0u;
static uint8_t  radio_bits      = 2u;
static uint8_t  radio_started   = 0u;
static uint16_t radio_rd        = 0u;
static uint16_t radio_wr        = 0u;
static uint16_t radio_fill      = 0u;
static uint16_t radio_pkts      = 0u;
static uint16_t radio_underruns = 0u;
static uint8_t  radio_prev_out  = 128u;
static uint8_t  radio_fb_tick   = 0u;
static char     radio_label[22] = "UzeNet Radio Ready";
static uint8_t  radio_label_dirty = 0u;

#define RADIO_PREBUF_HALF  1024u /* ~130 ms jitter buffer at 7.87 kHz */
#define RADIO_PREBUF_FULL  2048u /* ~130 ms jitter buffer at 15.73 kHz */

static void radio_ring_reset(void) {
    radio_rd = radio_wr = radio_fill = 0u;
    radio_started = 0u;
    radio_prev_out = 128u;
    radio_underruns = 0u;
}

typedef struct { uint8_t buf[32]; uint8_t len; } RadioSink;
static void radio_sink_flush(RadioSink *s) {
    if (!s->len) return;
    uint16_t free_sp = (uint16_t)(RADIO_RING_SZ - radio_fill);
    uint8_t n = (s->len > free_sp) ? (uint8_t)free_sp : s->len;
    if (n) {
        uint16_t tail = (uint16_t)(RADIO_RING_SZ - radio_wr);
        uint8_t first = (n > tail) ? (uint8_t)tail : n;
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(RADIO_SPI_ADDR + radio_wr), s->buf, first);
        if (first < n) {
            UosSpiWrite(DOC_SPI_BANK, RADIO_SPI_ADDR, s->buf + first, (uint8_t)(n - first));
        }
        radio_wr = (uint16_t)((radio_wr + n) & RADIO_RING_MSK);
        radio_fill = (uint16_t)(radio_fill + n);
    }
    s->len = 0u;
}
static void radio_sink_byte(void *opaque, uint8_t sample) {
    RadioSink *s = (RadioSink *)opaque;
    s->buf[s->len++] = sample;
    if (s->len == sizeof(s->buf)) radio_sink_flush(s);
}

static void radio_set_label(const uint8_t *src, uint8_t n) {
    char tmp[sizeof(radio_label)];
    if (n >= sizeof(tmp)) n = (uint8_t)(sizeof(tmp) - 1u);
    for (uint8_t i = 0; i < n; i++) {
        uint8_t c = src[i];
        tmp[i] = (c >= 32u && c <= 126u) ? (char)c : ' ';
    }
    tmp[n] = 0;
    if (strcmp(radio_label, tmp) != 0) {
        memcpy(radio_label, tmp, (size_t)(n + 1u));
        radio_label_dirty = 1u;
    }
}

static void radio_ring_write(const uint8_t *src, uint8_t n) {
    uint16_t free_sp = (uint16_t)(RADIO_RING_SZ - radio_fill);
    if (n > free_sp) n = (uint8_t)free_sp;
    if (!n) return;
    uint16_t tail = (uint16_t)(RADIO_RING_SZ - radio_wr);
    uint8_t first = (n > tail) ? (uint8_t)tail : n;
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(RADIO_SPI_ADDR + radio_wr), src, first);
    if (first < n) {
        UosSpiWrite(DOC_SPI_BANK, RADIO_SPI_ADDR, src + first, (uint8_t)(n - first));
    }
    radio_wr = (uint16_t)((radio_wr + n) & RADIO_RING_MSK);
    radio_fill = (uint16_t)(radio_fill + n);
}

static void radio_on_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    if (p[0] == UR_MSG_AUDIO && n <= 255u) {
        uint8_t dec = 0u;
        uint8_t bits = (n >= UR_AUDIO_HEADER) ? p[2] : 0u;
        /* Ultra-fast inline 1-bit & 2-bit ADPCM paths (0 icall, 1 SPI write
         * staged in upper rx_buf[64..303], 0 extra SRAM/stack). */
        if (bits == 1u && n >= UR_AUDIO_HEADER) {
            uint8_t count = p[1];
            uint8_t slope = p[4];
            uint8_t enc = (uint8_t)(((uint16_t)count + 7u) >> 3);
            if (count > 0u && count <= 240u && (uint8_t)n == (uint8_t)(UR_AUDIO_HEADER + enc) &&
                slope >= 2u && slope <= 127u) {
                uint8_t *out = rx_buf + 64u;
                uint8_t accum = p[3];
                uint8_t last_sign = 0u, sign_run = 0u, quiet = 0u;
                uint8_t in_idx = UR_AUDIO_HEADER;
                uint8_t packed = 0u;
                uint8_t delta = (uint8_t)((slope + 1u) >> 1);
                for (uint8_t i = 0u; i < count; i++) {
                    if ((i & 7u) == 0u) packed = p[in_idx++];
                    uint8_t sign = (uint8_t)(packed & 1u);
                    packed >>= 1;
                    if (sign) {
                        uint16_t v = (uint16_t)accum + delta;
                        accum = (v > 255u) ? 255u : (uint8_t)v;
                    } else {
                        accum = (accum > delta) ? (uint8_t)(accum - delta) : 0u;
                    }
                    out[i] = accum;
                    if (sign_run && sign == last_sign) sign_run++;
                    else { last_sign = sign; sign_run = 1u; }
                    if (++quiet >= 4u) {
                        quiet = 0u; sign_run = 0u;
                        if (slope > 2u) { slope--; delta = (uint8_t)((slope + 1u) >> 1); }
                    }
                    if (sign_run >= 2u) {
                        sign_run = 0u; quiet = 0u;
                        if (slope < 127u) { slope++; delta = (uint8_t)((slope + 1u) >> 1); }
                    }
                }
                radio_ring_write(out, count);
                dec = count;
            }
        } else if (bits == 2u && n >= UR_AUDIO_HEADER) {
            uint8_t count = p[1];
            uint8_t slope = p[4];
            uint8_t enc = (uint8_t)(((uint16_t)count * 2u + 7u) >> 3);
            if (count > 0u && count <= 240u && (uint8_t)n == (uint8_t)(UR_AUDIO_HEADER + enc) &&
                slope >= 2u && slope <= 127u) {
                uint8_t *out = rx_buf + 64u;
                uint8_t accum = p[3];
                uint8_t last_sign = 0u, sign_run = 0u, quiet = 0u;
                uint8_t in_idx = UR_AUDIO_HEADER;
                uint8_t packed = 0u;
                uint8_t d_hi = (uint8_t)(((uint16_t)slope + (uint16_t)(slope << 1) + 2u) >> 2);
                uint8_t d_lo = (uint8_t)((slope + 2u) >> 2);
                if (!d_lo) d_lo = 1u;
                for (uint8_t i = 0u; i < count; i++) {
                    if ((i & 3u) == 0u) packed = p[in_idx++];
                    uint8_t code = (uint8_t)(packed & 3u);
                    packed >>= 2;
                    uint8_t delta = (code == 0u || code == 3u) ? d_hi : d_lo;
                    uint8_t sign;
                    if (code & 2u) {
                        uint16_t v = (uint16_t)accum + delta;
                        accum = (v > 255u) ? 255u : (uint8_t)v;
                        sign = 1u;
                    } else {
                        accum = (accum > delta) ? (uint8_t)(accum - delta) : 0u;
                        sign = 0u;
                    }
                    out[i] = accum;
                    if (sign_run && sign == last_sign) sign_run++;
                    else { last_sign = sign; sign_run = 1u; }
                    if (++quiet >= 4u) {
                        quiet = 0u; sign_run = 0u;
                        if (slope > 2u) {
                            slope--;
                            d_hi = (uint8_t)(((uint16_t)slope + (uint16_t)(slope << 1) + 2u) >> 2);
                            d_lo = (uint8_t)((slope + 2u) >> 2);
                            if (!d_lo) d_lo = 1u;
                        }
                    }
                    if (sign_run >= 2u) {
                        sign_run = 0u; quiet = 0u;
                        if (slope < 127u) {
                            slope++;
                            d_hi = (uint8_t)(((uint16_t)slope + (uint16_t)(slope << 1) + 2u) >> 2);
                            d_lo = (uint8_t)((slope + 2u) >> 2);
                            if (!d_lo) d_lo = 1u;
                        }
                    }
                }
                radio_ring_write(out, count);
                dec = count;
            }
        } else {
            RadioSink sink;
            sink.len = 0u;
            dec = ur_decode_audio_packet(p, (uint8_t)n, radio_sink_byte, &sink, &bits);
            radio_sink_flush(&sink);
        }
        if (dec) {
            radio_bits = bits;
            radio_pkts++;
            uint16_t prebuf = radio_half_rate ? RADIO_PREBUF_HALF : RADIO_PREBUF_FULL;
            if (!radio_started && radio_fill >= prebuf) {
                radio_started = 1u;
                radio_label_dirty = 1u;
            }
        }
    } else if ((p[0] == UR_MSG_METADATA || p[0] == UR_MSG_STATION) && n > 1u) {
        radio_set_label(p + 1, (uint8_t)(n - 1u));
    } else if (p[0] == UR_MSG_STATUS && n > 2u) {
        radio_set_label(p + 2, (uint8_t)(n - 2u));
    } else if (p[0] == UR_MSG_SPECTRUM && n >= 4u) {
        music_vu[0] = (uint8_t)(p[1] > 23u ? 23u : p[1]);
        music_vu[1] = (uint8_t)(p[2] > 23u ? 23u : p[2]);
        music_vu[2] = (uint8_t)(p[3] > 23u ? 23u : p[3]);
    }
}

/* Phase increments at 15,734 Hz: inc = freq_hz * 65536 / 15734
 * Note table indices: 0=rest, 1=C3..17=E5 */
static const uint16_t note_inc_pgm[18] PROGMEM = {
       0u,  /* 0: rest */
     545u,  /* 1: C3  (130.8 Hz) */
     612u,  /* 2: D3  (146.8 Hz) */
     687u,  /* 3: E3  (164.8 Hz) */
     728u,  /* 4: F3  (174.6 Hz) */
     817u,  /* 5: G3  (196.0 Hz) */
     917u,  /* 6: A3  (220.0 Hz) */
    1029u,  /* 7: B3  (246.9 Hz) */
    1090u,  /* 8: C4  (261.6 Hz) */
    1224u,  /* 9: D4  (293.7 Hz) */
    1373u,  /* 10: E4 (329.6 Hz) */
    1455u,  /* 11: F4 (349.2 Hz) */
    1633u,  /* 12: G4 (392.0 Hz) */
    1833u,  /* 13: A4 (440.0 Hz) */
    2058u,  /* 14: B4 (493.9 Hz) */
    2180u,  /* 15: C5 (523.3 Hz) */
    2447u,  /* 16: D5 (587.3 Hz) */
    2746u   /* 17: E5 (659.3 Hz) */
};

/* 3 x 16-step 3-voice chiptune patterns (lead, arp, bass) */
static const uint8_t music_lead_pgm[MUSIC_NUM_TRACKS][16] PROGMEM = {
    { 15, 0,12,10, 13, 0,12, 0, 11,12,13,15, 16, 0,12, 0 }, /* SymbOS Breeze */
    { 13,15,17, 0, 16,15,13,12, 13, 0,10,12, 13,15,12, 0 }, /* UzeNet Groove */
    {  9,11,13,16, 15,13,11, 9, 10,12,14,17, 16,14,12, 0 }  /* Cyber Pulse   */
};
static const uint8_t music_arp_pgm[MUSIC_NUM_TRACKS][16] PROGMEM = {
    {  8,10,12,10,  6, 8,10, 8,  4, 6, 8, 6,  5, 7, 9, 7 },
    {  6, 8,10,13,  5, 7, 9,12,  4, 6, 8,11,  5, 7,10,12 },
    {  2, 4, 6, 9,  2, 4, 6, 9,  3, 5, 7,10,  5, 7, 9,12 }
};
static const uint8_t music_bass_pgm[MUSIC_NUM_TRACKS][16] PROGMEM = {
    {  1, 1, 8, 1,  6, 6, 6, 5,  4, 4, 4, 4,  5, 5, 2, 5 },
    {  6, 0, 6, 8,  5, 0, 5, 7,  4, 0, 4, 6,  3, 5, 6, 5 },
    {  2, 2, 9, 2,  4, 4, 4, 2,  3, 3,10, 3,  5, 5, 7, 5 }
};

static const char track0_name[] PROGMEM = "1: SymbOS Breeze";
static const char track1_name[] PROGMEM = "2: UzeNet Groove";
static const char track2_name[] PROGMEM = "3: Cyber Pulse";
static const char *const music_names_pgm[MUSIC_NUM_TRACKS] PROGMEM = {
    track0_name, track1_name, track2_name
};

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!music_playing) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        music_vu[0] = music_vu[1] = music_vu[2] = 0;
        return;
    }
    if (radio_mode) {
        uint16_t need = radio_half_rate ? (uint16_t)(samples >> 1) : samples;
        if (!radio_started || radio_fill < need) {
            if (radio_started) {
                /* Cleanly re-buffer instead of stuttering frame-by-frame */
                radio_started = 0u;
                radio_underruns++;
                radio_label_dirty = 1u;
            }
            /* Gentle ramp to 128 to prevent hard click/pop on rebuffer */
            uint8_t cur = radio_prev_out;
            for (uint16_t i = 0; i < samples; i++) {
                if (cur > 128u) cur--;
                else if (cur < 128u) cur++;
                dst[i] = cur;
            }
            radio_prev_out = cur;
            music_vu[0] = music_vu[1] = music_vu[2] = 0;
            return;
        }
        uint8_t tmp[64];
        uint16_t rem = need, out_i = 0u;
        uint8_t pk0 = 0, pk1 = 0, prev = radio_prev_out;
        uint8_t vol = music_vol, half = radio_half_rate;
        while (rem > 0u) {
            uint8_t chunk = (rem > sizeof(tmp)) ? (uint8_t)sizeof(tmp) : (uint8_t)rem;
            uint16_t tail = (uint16_t)(RADIO_RING_SZ - radio_rd);
            if (chunk > tail) chunk = (uint8_t)tail;
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(RADIO_SPI_ADDR + radio_rd), tmp, chunk);
            radio_rd = (uint16_t)((radio_rd + chunk) & RADIO_RING_MSK);
            radio_fill = (uint16_t)(radio_fill - chunk);
            rem = (uint16_t)(rem - chunk);
            if (!half && vol == 2u) {
                /* Ultra-fast 15.73 kHz unity-gain copy (~2.5 scanlines for 262 samples) */
                for (uint8_t k = 0; k < chunk; k++) {
                    uint8_t u = tmp[k];
                    dst[out_i++] = u;
                    if ((k & 7u) == 0u) {
                        uint8_t mag = (u >= 128u) ? (uint8_t)(u - 128u) : (uint8_t)(128u - u);
                        uint8_t dif = (u > prev) ? (uint8_t)(u - prev) : (uint8_t)(prev - u);
                        if (mag > pk0) pk0 = mag;
                        if (dif > pk1) pk1 = dif;
                        prev = u;
                    }
                }
                prev = tmp[chunk - 1u];
            } else {
                for (uint8_t k = 0; k < chunk; k++) {
                    uint8_t u = tmp[k];
                    if (vol == 1u) {
                        u = (uint8_t)(64u + (u >> 1));
                    } else if (vol == 3u) {
                        int16_t s = (int16_t)u - 128;
                        s = (int16_t)(s + (s >> 1));
                        if (s > 120) s = 120;
                        else if (s < -120) s = -120;
                        u = (uint8_t)(128 + s);
                    }
                    if ((k & 3u) == 0u) {
                        uint8_t mag = (u >= 128u) ? (uint8_t)(u - 128u) : (uint8_t)(128u - u);
                        uint8_t dif = (u > prev) ? (uint8_t)(u - prev) : (uint8_t)(prev - u);
                        if (mag > pk0) pk0 = mag;
                        if (dif > pk1) pk1 = dif;
                    }
                    if (half) {
                        /* Linear 2x interpolation eliminates 7.87 kHz staircase buzz */
                        dst[out_i++] = (uint8_t)(((uint16_t)prev + (uint16_t)u) >> 1);
                        dst[out_i++] = u;
                    } else {
                        dst[out_i++] = u;
                    }
                    prev = u;
                }
            }
        }
        radio_prev_out = prev;
        while (out_i < samples) dst[out_i++] = prev;
        music_vu[0] = (uint8_t)(pk0 >> 2);
        music_vu[1] = (uint8_t)(pk1 >> 2);
        music_vu[2] = (uint8_t)((pk0 + pk1) >> 3);
        return;
    }
    if (++music_tick >= 9u) {
        music_tick = 0;
        music_step = (uint8_t)((music_step + 1u) & 15u);
    }
    uint8_t n0 = pgm_read_byte(&music_lead_pgm[music_track][music_step]);
    uint8_t n1 = pgm_read_byte(&music_arp_pgm[music_track][music_step]);
    uint8_t n2 = pgm_read_byte(&music_bass_pgm[music_track][music_step]);
    uint16_t inc0 = pgm_read_word(&note_inc_pgm[n0]);
    uint16_t inc1 = pgm_read_word(&note_inc_pgm[n1]);
    uint16_t inc2 = pgm_read_word(&note_inc_pgm[n2]);

    /* Soft envelope decay per step so notes articulate cleanly */
    uint8_t env0 = (n0 && music_tick < 7u) ? (uint8_t)((8u - music_tick) * music_vol) : 0u;
    uint8_t env1 = n1 ? (uint8_t)(4u * music_vol) : 0u;
    uint8_t env2 = (n2 && music_tick < 8u) ? (uint8_t)((7u - (music_tick >> 1)) * music_vol) : 0u;
    music_vu[0] = env0;
    music_vu[1] = env1;
    music_vu[2] = env2;

    uint16_t p0 = music_ph0, p1 = music_ph1, p2 = music_ph2;
    for (uint16_t i = 0; i < samples; i++) {
        int16_t mix = 128;
        if (env0) {
            p0 = (uint16_t)(p0 + inc0);
            mix += (p0 < 0x4000u) ? (int16_t)env0 : -(int16_t)(env0 >> 1);
        }
        if (env1) {
            p1 = (uint16_t)(p1 + inc1);
            mix += (p1 & 0x8000u) ? (int16_t)env1 : -(int16_t)env1;
        }
        if (env2) {
            p2 = (uint16_t)(p2 + inc2);
            mix += (p2 & 0x8000u) ? (int16_t)env2 : -(int16_t)env2;
        }
        if (mix < 8) mix = 8;
        else if (mix > 248) mix = 248;
        dst[i] = (uint8_t)mix;
    }
    music_ph0 = p0; music_ph1 = p1; music_ph2 = p2;
}

static void cmd_push_line(const char *s) {
    char tmp[CMD_LINE_STRIDE];
    memset(tmp, 0, sizeof(tmp));
    strncpy(tmp, s, CMD_LINE_STRIDE - 1u);
    if (cmd_line_cnt < CMD_MAX_LINES) {
        UosSpiWrite(DOC_SPI_BANK,
                    (uint16_t)(CMD_SPI_ADDR + (uint16_t)cmd_line_cnt * CMD_LINE_STRIDE),
                    tmp, CMD_LINE_STRIDE);
        cmd_line_cnt++;
    } else {
        /* Scroll lines 1..7 up into 0..6 in SPI RAM Bank 1 */
        char sh[CMD_LINE_STRIDE];
        for (uint8_t i = 1u; i < CMD_MAX_LINES; i++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(CMD_SPI_ADDR + (uint16_t)i * CMD_LINE_STRIDE),
                       sh, CMD_LINE_STRIDE);
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(CMD_SPI_ADDR + (uint16_t)(i - 1u) * CMD_LINE_STRIDE),
                        sh, CMD_LINE_STRIDE);
        }
        UosSpiWrite(DOC_SPI_BANK,
                    (uint16_t)(CMD_SPI_ADDR + (uint16_t)(CMD_MAX_LINES - 1u) * CMD_LINE_STRIDE),
                    tmp, CMD_LINE_STRIDE);
    }
}

static void cmd_push_line_P(PGM_P s) {
    char tmp[CMD_LINE_STRIDE];
    memset(tmp, 0, sizeof(tmp));
    strncpy_P(tmp, s, CMD_LINE_STRIDE - 1u);
    cmd_push_line(tmp);
}

static void cmd_clear_log(void) {
    cmd_line_cnt = 0;
    cmd_push_line_P(PSTR("UNOS v2 Shell (type help)"));
}

/* Paint state (strokes stored in SPI RAM Bank 1; drawn via COPROC ops!) */
#define PAINT_TOOL_PEN   0u
#define PAINT_TOOL_BOX   1u
#define PAINT_TOOL_CIRC  2u

typedef struct {
    uint8_t tool;
    uint8_t color;
    uint8_t x0, y0;
    uint8_t x1, y1;
} PaintStroke;

static uint8_t paint_tool  = PAINT_TOOL_CIRC;
static uint8_t paint_color = 3u;
static uint8_t paint_count = 0;

/* Minesweeper 8x6 state */
#define MINE_W 8u
#define MINE_H 6u
#define MINE_N 48u
#define MINE_TOTAL 7u
#define MC_MINE 0x80u
#define MC_OPEN 0x40u
#define MC_FLAG 0x20u
static uint8_t mine_grid[MINE_N];
static uint8_t mine_state; /* 0=playing, 1=won, 2=lost */
static uint8_t mine_flags;
static uint8_t mine_opened;

/* Calculator state */
static int32_t calc_acc = 0;
static int32_t calc_cur = 0;
static char    calc_op  = 0;
static uint8_t calc_new = 1;
static const char calc_kmap_pgm[16] PROGMEM = "789/456*123-C0=+";

/* Mini-keyboard rows for click-to-type in Text Editor */
static const char kb_row0_pgm[] PROGMEM = "ABCDEFGHIJKLM";
static const char kb_row1_pgm[] PROGMEM = "NOPQRSTUVWXYZ";
static const char kb_row2_pgm[] PROGMEM = "0123456789 .!";

/* =========================================================================
 * Built-in Documents & Real SD FAT Directory Loader
 * ========================================================================= */
static const char welcome_txt_pgm[] PROGMEM =
    "UNOS v2 (288x216 4+4)\n"
    "ESP8266 Coproc 1.79M\n"
    "Click keys below to\n"
    "edit & save to RAM!";

static const char notes_txt_pgm[] PROGMEM =
    "SymbOS on Uzebox!\n"
    "- Overlapping windows\n"
    "- Live 4+4 themes\n"
    "- Paint & Minesweeper";

static void doc_write_slot_P(uint8_t slot, PGM_P text_p) {
    uint16_t len = strlen_P(text_p);
    if (len >= EDIT_BUF_MAX) len = EDIT_BUF_MAX - 1u;
    memcpy_P(rx_buf, text_p, len);
    rx_buf[len] = 0;
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(slot * DOC_SLOT_SIZE), rx_buf, (uint16_t)(len + 1u));
}

static void doc_load_slot(uint8_t slot, const char *fname) {
    if (slot >= DOC_MAX_SLOTS) slot = 0;
    edit_doc_slot = slot;
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(slot * DOC_SLOT_SIZE), edit_buf, EDIT_BUF_MAX);
    edit_buf[EDIT_BUF_MAX - 1u] = 0;
    edit_len = (uint8_t)strlen(edit_buf);
    strcpy_P(edit_title, PSTR("Edit - "));
    strncat(edit_title, fname, 12);
}

static void doc_save_current(void) {
    edit_buf[edit_len] = 0;
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(edit_doc_slot * DOC_SLOT_SIZE),
                edit_buf, (uint16_t)(edit_len + 1u));
}

static void fs_add_P(PGM_P name_p, uint16_t size, uint8_t type, uint8_t target, uint32_t cluster) {
    if (fs_count >= FS_MAX_FILES) return;
    strncpy_P(fs_entries[fs_count].name, name_p, 12);
    fs_entries[fs_count].name[12] = 0;
    fs_entries[fs_count].size = size;
    fs_entries[fs_count].type = type;
    fs_entries[fs_count].target = target;
    fs_entries[fs_count].cluster = cluster;
    if (type == FS_TYPE_UZE && fs_first_uze == 0xFFu) fs_first_uze = fs_count;
    fs_count++;
}

static uint8_t is_ext_match(const uint8_t *ent, char a, char b, char c) {
    char e0 = (char)ent[8], e1 = (char)ent[9], e2 = (char)ent[10];
    if (e0 >= 'a' && e0 <= 'z') e0 = (char)(e0 - 32);
    if (e1 >= 'a' && e1 <= 'z') e1 = (char)(e1 - 32);
    if (e2 >= 'a' && e2 <= 'z') e2 = (char)(e2 - 32);
    return (uint8_t)(e0 == a && e1 == b && e2 == c);
}

static uint16_t rd_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Mount FAT16/FAT32 via Bootloader 5 with ACMD41-timeout recovery (rc==4)
 * for 500ms/1000ms SD cards (including cuzebox-ex NORMAL/SLOW presets). */
static uint8_t sd_mount_bl5(mb_sdc_t *sd) {
    uint8_t sreg = SREG;
    cli();
    memset(sd, 0, sizeof(*sd));
    sd->bufp = rx_buf;
    uint8_t rc = MBFS_Init(sd);
    if (rc == 0u) { SREG = sreg; return 0u; }
    if (rc != 4u) { MBSD_Release(); SREG = sreg; return rc; }

    /* Card is in STAT_IINIT: keep polling ACMD41 at 1/128 SPI without CMD0 */
    SPCR = _BV(MSTR) | _BV(SPE) | _BV(SPR1) | _BV(SPR0);
    SPSR = 0;
    uint8_t r = 0xFFu;
    for (uint16_t tries = 0; tries < 2000u; tries++) {
        (void)MBSD_Command(55u, 0ul);
        MBSD_Release();
        r = MBSD_Command(41u, 0x40000000ul);
        MBSD_Release();
        if (r == 0x00u) break;
        if (r != 0x01u) { SREG = sreg; return 3u; }
    }
    if (r != 0x00u) { SREG = sreg; return 4u; }

    /* Read OCR via CMD58 to detect SDHC (CCS bit 30) */
    uint8_t flags = 0x01u; /* SDC_FLAGS_INIT */
    if (MBSD_Command(58u, 0ul) == 0x00u) {
        SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {}
        uint8_t ocr0 = SPDR;
        for (uint8_t k = 0; k < 3u; k++) { SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {} }
        if (ocr0 & 0x40u) flags |= 0x02u; /* SDC_FLAGS_SDHC */
    }
    MBSD_Release();
    sd->flags = flags;

    /* Parse MBR / FAT16 / FAT32 VBR into Bootloader 5 mb_sdc_t layout */
    uint32_t part_lba = 0ul;
    if (MBSD_ReadSector(sd, 0ul) != 0u) { SREG = sreg; return 6u; }
    if (rx_buf[510] != 0x55u || rx_buf[511] != 0xAAu) { SREG = sreg; return 7u; }
    if (rx_buf[0] != 0xEBu && rx_buf[0] != 0xE9u) {
        part_lba = rd_u32_le(&rx_buf[454]);
        if (part_lba == 0ul || MBSD_ReadSector(sd, part_lba) != 0u) { SREG = sreg; return 7u; }
    }
    uint8_t csize = rx_buf[13];
    uint16_t rsvd = rd_u16_le(&rx_buf[14]);
    uint8_t nfats = rx_buf[16];
    uint16_t root_ents = rd_u16_le(&rx_buf[17]);
    uint16_t fat16 = rd_u16_le(&rx_buf[22]);
    if (csize == 0u || nfats == 0u) { SREG = sreg; return 7u; }

    sd->csize = csize;
    sd->fatp  = (uint16_t)(part_lba + rsvd);
    if (fat16 != 0u) {
        sd->rootp = part_lba + rsvd + (uint32_t)nfats * fat16;
        sd->datap = sd->rootp + ((uint32_t)root_ents * 32ul + 511ul) / 512ul;
    } else {
        uint32_t fat32 = rd_u32_le(&rx_buf[36]);
        sd->flags |= 0x04u; /* SDC_FLAGS_FAT32 */
        sd->datap = part_lba + rsvd + (uint32_t)nfats * fat32;
        sd->rootp = rd_u32_le(&rx_buf[44]);
    }
    SREG = sreg;
    return 0u;
}

static void sd_probe_and_release(void) {
    fs_count = 0;
    fs_sd_mounted = 0;
    fs_first_uze = 0xFFu;
    uze_prefs_load();

    /* Ensure SPI RAM CS (PA4) is high before accessing the shared SPI bus for SD */
    DDRA |= _BV(PA4);
    PORTA |= _BV(PA4);

    if (MBFS_HasLoader()) {
        mb_sdc_t sd;
        if (sd_mount_bl5(&sd) == 0u) {
            fs_sd_mounted = 1;
            MBFS_Select_Root(&sd);
            /* Scan up to 16 root directory sectors (256 entries) for real .UZE ROMs & .TXT */
            uint8_t uze_found = 0, txt_found = 0;
            for (uint8_t sec = 0; sec < 16u && fs_count < 5u; sec++) {
                if (sec > 0u && MBFS_Next_Sector(&sd) != 0u) break;
                if (MBFS_Read_Sector(&sd) != 0u) break;
                uint8_t hit_end = 0;
                for (uint16_t off = 0; off < 512u && fs_count < 5u; off += 32u) {
                    uint8_t first = rx_buf[off];
                    uint8_t attr = rx_buf[off + 11u];
                    if (first == 0x00u) { hit_end = 1; break; }
                    if (first == 0xE5u || (attr & 0x18u)) continue; /* deleted/vol/dir/LFN */
                    uint8_t is_uze = is_ext_match(&rx_buf[off], 'U', 'Z', 'E');
                    uint8_t is_txt = is_ext_match(&rx_buf[off], 'T', 'X', 'T');
                    if (!is_uze && !is_txt) continue;
                    if (is_uze && uze_found >= 4u) continue;
                    if (is_txt && txt_found >= 1u) continue;
                    char nm[13];
                    uint8_t p = 0;
                    for (uint8_t i = 0; i < 8u && rx_buf[off + i] != ' '; i++) nm[p++] = (char)rx_buf[off + i];
                    if (rx_buf[off + 8u] != ' ') {
                        nm[p++] = '.';
                        for (uint8_t i = 8u; i < 11u && rx_buf[off + i] != ' '; i++) nm[p++] = (char)rx_buf[off + i];
                    }
                    nm[p] = 0;
                    uint32_t sz = (uint32_t)rx_buf[off + 28u] | ((uint32_t)rx_buf[off + 29u] << 8) |
                                  ((uint32_t)rx_buf[off + 30u] << 16) | ((uint32_t)rx_buf[off + 31u] << 24);
                    uint16_t sz16 = (sz > 65535ul) ? 65535u : (uint16_t)sz;
                    FsEntry *e = &fs_entries[fs_count];
                    memcpy(e->name, nm, 13);
                    e->size = sz16;
                    if (is_uze) {
                        e->type = FS_TYPE_UZE;
                        e->target = 0u;
                        e->cluster = MBFS_Get_File_Cluster(&sd, &rx_buf[off]);
                        /* Prefer a non-UNOS .UZE game for the desktop .UZE shortcut */
                        uint8_t is_self = (uint8_t)(nm[0] == 'U' && nm[1] == 'N' && nm[2] == 'O' && nm[3] == 'S');
                        if (fs_first_uze == 0xFFu || (!is_self && fs_entries[fs_first_uze].name[0] == 'U' &&
                                                      fs_entries[fs_first_uze].name[1] == 'N')) {
                            fs_first_uze = fs_count;
                        }
                        uze_found++;
                    } else {
                        e->type = FS_TYPE_TXT;
                        e->target = 2u;
                        e->cluster = 0ul;
                        txt_found++;
                    }
                    fs_count++;
                }
                if (hit_end) break;
            }
        }
        MBSD_Release();
    } else {
        PORTD |= _BV(PD6);
        DDRD |= _BV(PD6);
    }

    /* Always expose built-in SPI-RAM documents + local apps (+ sample .UZE if no SD ROM) */
    fs_add_P(PSTR("WELCOME.TXT"), (uint16_t)strlen_P(welcome_txt_pgm), FS_TYPE_TXT, 0u, 0ul);
    fs_add_P(PSTR("NOTES.TXT"),   (uint16_t)strlen_P(notes_txt_pgm),   FS_TYPE_TXT, 1u, 0ul);
    if (fs_first_uze == 0xFFu) {
        fs_add_P(PSTR("GAME.UZE"), 32768u, FS_TYPE_UZE, 0u, 0ul);
    }
    fs_add_P(PSTR("PAINT.APP"),   4096u, FS_TYPE_APP, 2u /* APP_PAINT */, 0ul);
    fs_add_P(PSTR("MINES.APP"),   3072u, FS_TYPE_APP, 3u /* APP_MINES */, 0ul);
    fs_add_P(PSTR("CALC.APP"),    2048u, FS_TYPE_APP, 4u /* APP_CALC  */, 0ul);
    fs_add_P(PSTR("CONTROL.APP"), 2048u, FS_TYPE_APP, 5u /* APP_CTRL  */, 0ul);
}

static void apps_init_spiram(void) {
    doc_write_slot_P(0u, welcome_txt_pgm);
    doc_write_slot_P(1u, notes_txt_pgm);
    doc_write_slot_P(2u, PSTR("SD File Preview\n(Mounted via BL5)"));
    doc_load_slot(0u, "WELCOME.TXT");

    /* Seed Paint canvas with a neat geometric welcome emblem */
    paint_count = 0;
    {
        static const PaintStroke seed[3] PROGMEM = {
            { PAINT_TOOL_BOX,  2u,  14,  8,  46, 36 },
            { PAINT_TOOL_CIRC, 3u,  74, 24,  18,  0 },
            { PAINT_TOOL_PEN,  0u,  18, 46, 108, 46 }
        };
        for (uint8_t i = 0; i < 3u; i++) {
            PaintStroke st;
            memcpy_P(&st, &seed[i], sizeof(st));
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)paint_count * sizeof(st)),
                        &st, sizeof(st));
            paint_count++;
        }
    }
}

/* =========================================================================
 * Paint Helpers
 * ========================================================================= */
static void paint_add_stroke(uint8_t tool, uint8_t color, uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    if (paint_count >= PAINT_MAX_STROKES) return;
    PaintStroke st = { tool, color, x0, y0, x1, y1 };
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)paint_count * sizeof(st)),
                &st, sizeof(st));
    paint_count++;
}

static void paint_clear(void) {
    paint_count = 0;
}

/* =========================================================================
 * Minesweeper Logic (8x6 grid, 7 mines, BFS zero-flood reveal)
 * ========================================================================= */
static void mines_reset(uint8_t seed) {
    uint8_t i, placed = 0;
    uint16_t rng = (uint16_t)(0xACE1u ^ ((uint16_t)seed * 37u));
    memset(mine_grid, 0, sizeof(mine_grid));
    mine_state = 0;
    mine_flags = 0;
    mine_opened = 0;
    while (placed < MINE_TOTAL) {
        rng = (uint16_t)(rng * 25173u + 13849u);
        uint8_t idx = (uint8_t)((rng >> 8) % MINE_N);
        /* Keep top-left corner (0,0) safe for deterministic testing/first click */
        if (idx == 0u || idx == 1u || idx == MINE_W || (mine_grid[idx] & MC_MINE)) continue;
        mine_grid[idx] = MC_MINE;
        placed++;
    }
    for (i = 0; i < MINE_N; i++) {
        if (mine_grid[i] & MC_MINE) continue;
        int8_t cx = (int8_t)(i % MINE_W), cy = (int8_t)(i / MINE_W);
        uint8_t cnt = 0;
        for (int8_t dy = -1; dy <= 1; dy++) {
            for (int8_t dx = -1; dx <= 1; dx++) {
                int8_t nx = (int8_t)(cx + dx), ny = (int8_t)(cy + dy);
                if (nx >= 0 && nx < (int8_t)MINE_W && ny >= 0 && ny < (int8_t)MINE_H) {
                    if (mine_grid[(uint8_t)(ny * (int8_t)MINE_W + nx)] & MC_MINE) cnt++;
                }
            }
        }
        mine_grid[i] = cnt;
    }
}

static void mines_reveal(uint8_t idx) {
    if (mine_state != 0u || idx >= MINE_N) return;
    if (mine_grid[idx] & (MC_OPEN | MC_FLAG)) return;
    if (mine_grid[idx] & MC_MINE) {
        mine_grid[idx] |= MC_OPEN;
        mine_state = 2u; /* boom */
        return;
    }
    uint8_t q[MINE_N];
    uint8_t qh = 0, qt = 0;
    mine_grid[idx] |= MC_OPEN;
    mine_opened++;
    q[qt++] = idx;
    while (qh < qt) {
        uint8_t cur = q[qh++];
        if ((mine_grid[cur] & 0x0Fu) != 0u) continue;
        int8_t cx = (int8_t)(cur % MINE_W), cy = (int8_t)(cur / MINE_W);
        for (int8_t dy = -1; dy <= 1; dy++) {
            for (int8_t dx = -1; dx <= 1; dx++) {
                int8_t nx = (int8_t)(cx + dx), ny = (int8_t)(cy + dy);
                if (nx >= 0 && nx < (int8_t)MINE_W && ny >= 0 && ny < (int8_t)MINE_H) {
                    uint8_t ni = (uint8_t)(ny * (int8_t)MINE_W + nx);
                    if (!(mine_grid[ni] & (MC_OPEN | MC_MINE | MC_FLAG))) {
                        mine_grid[ni] |= MC_OPEN;
                        mine_opened++;
                        if (qt < MINE_N) q[qt++] = ni;
                    }
                }
            }
        }
    }
    if (mine_opened >= (uint8_t)(MINE_N - MINE_TOTAL)) mine_state = 1u; /* win! */
}

static void mines_toggle_flag(uint8_t idx) {
    if (mine_state != 0u || idx >= MINE_N) return;
    if (mine_grid[idx] & MC_OPEN) return;
    if (mine_grid[idx] & MC_FLAG) {
        mine_grid[idx] &= (uint8_t)~MC_FLAG;
        if (mine_flags) mine_flags--;
    } else if (mine_flags < MINE_TOTAL) {
        mine_grid[idx] |= MC_FLAG;
        mine_flags++;
    }
}

/* =========================================================================
 * Calculator Logic
 * ========================================================================= */
static void calc_apply_op(void) {
    if (calc_op == '+') calc_cur = calc_acc + calc_cur;
    else if (calc_op == '-') calc_cur = calc_acc - calc_cur;
    else if (calc_op == '*') calc_cur = calc_acc * calc_cur;
    else if (calc_op == '/' && calc_cur != 0) calc_cur = calc_acc / calc_cur;
    calc_acc = calc_cur;
    calc_op = 0;
}

static void calc_press(char k) {
    if (k >= '0' && k <= '9') {
        if (calc_new) { calc_cur = k - '0'; calc_new = 0; }
        else if (calc_cur < 999999l && calc_cur > -999999l) calc_cur = calc_cur * 10 + (k - '0');
    } else if (k == 'C') {
        calc_acc = 0; calc_cur = 0; calc_op = 0; calc_new = 1;
    } else if (k == '=') {
        calc_apply_op();
        calc_new = 1;
    } else {
        if (calc_op && !calc_new) calc_apply_op();
        else calc_acc = calc_cur;
        calc_op = k;
        calc_new = 1;
    }
}
