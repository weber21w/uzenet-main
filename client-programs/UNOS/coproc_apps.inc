/*
 * UNOS — Core Local Applications, Real SD/FAT Subdir Browser + SPI-RAM Document Store
 *
 * All bulk buffers (3 x 512 B docs, 32 SD dir entries, 48 B Minesweeper,
 * 32 x 32 B Cmd scrollback, 16 KiB Radio PCM ring) live in SPI RAM Bank 1.
 */

#include <avr/eeprom.h>
#include "audio/radio_adpcm.h"

/* Persistent user preference fallback in upper ATmega644 EEPROM */
#define UZE_EE_MAGIC0_ADDR  ((uint8_t *)0x07F0u)
#define UZE_EE_MAGIC1_ADDR  ((uint8_t *)0x07F1u)
#define UZE_EE_SKIP_ADDR    ((uint8_t *)0x07F2u)

static uint8_t uze_skip_warn = 0u;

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

/* =========================================================================
 * 512-Byte Scrollable Text Editor (backed by SPI RAM Bank 1, 0 B AVR SRAM)
 * ========================================================================= */
#define EDIT_BUF_MAX 511u
static uint16_t edit_len = 0u;
static uint8_t  edit_doc_slot = 0u;
static uint8_t  edit_scroll = 0u;
static char     edit_title[22];

static uint16_t doc_slot_addr(uint8_t slot) {
    return (uint16_t)((uint16_t)slot * DOC_SLOT_SIZE);
}

static uint8_t edit_read_char(uint16_t idx) {
    uint8_t c = 0u;
    if (idx < edit_len) {
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(doc_slot_addr(edit_doc_slot) + idx), &c, 1u);
    }
    return c;
}

static uint8_t edit_count_lines(void) {
    uint16_t base = doc_slot_addr(edit_doc_slot);
    uint16_t pos = 0u;
    uint8_t lno = 0u;
    uint8_t chunk[32];
    while (pos < edit_len && lno < 40u) {
        uint8_t n = 0u;
        while (pos < edit_len && n < 24u) {
            uint8_t rd = (uint8_t)((edit_len - pos > 32u) ? 32u : (edit_len - pos));
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(base + pos), chunk, rd);
            uint8_t k = 0u;
            while (k < rd && n < 24u && chunk[k] != '\n') { k++; n++; }
            pos = (uint16_t)(pos + k);
            if (k < rd && chunk[k] == '\n') { pos++; break; }
            if (n >= 24u) break;
        }
        lno++;
    }
    return lno ? lno : 1u;
}

static void edit_auto_scroll(void) {
    uint8_t lines = edit_count_lines();
    if (edit_len > 0u && edit_read_char((uint16_t)(edit_len - 1u)) == '\n') lines++;
    if (lines > 6u) edit_scroll = (uint8_t)(lines - 6u);
    else edit_scroll = 0u;
}

static void edit_append_char(char c) {
    if (edit_len >= EDIT_BUF_MAX) return;
    uint16_t base = doc_slot_addr(edit_doc_slot);
    uint8_t pair[2] = { (uint8_t)c, 0u };
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(base + edit_len), pair, 2u);
    edit_len++;
    edit_auto_scroll();
}

static void edit_backspace(void) {
    if (edit_len == 0u) return;
    edit_len--;
    uint8_t z = 0u;
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(doc_slot_addr(edit_doc_slot) + edit_len), &z, 1u);
    edit_auto_scroll();
}

static void edit_copy_to_clip(void) {
    uint8_t n = (edit_len > CLIP_MAX_LEN) ? CLIP_MAX_LEN : (uint8_t)edit_len;
    uint8_t buf[64];
    uint16_t base = doc_slot_addr(edit_doc_slot);
    for (uint8_t off = 0u; off < n; off = (uint8_t)(off + 64u)) {
        uint8_t k = ((uint8_t)(n - off) > 64u) ? 64u : (uint8_t)(n - off);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(base + off), buf, k);
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(CLIP_SPI_ADDR + off), buf, k);
    }
    uint8_t z = 0u;
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(CLIP_SPI_ADDR + n), &z, 1u);
    clip_len = n;
}

static void edit_paste_from_clip(void) {
    if (!clip_len) return;
    uint8_t buf[32];
    for (uint8_t off = 0u; off < clip_len && edit_len < EDIT_BUF_MAX; off = (uint8_t)(off + 32u)) {
        uint8_t k = ((uint8_t)(clip_len - off) > 32u) ? 32u : (uint8_t)(clip_len - off);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(CLIP_SPI_ADDR + off), buf, k);
        for (uint8_t i = 0u; i < k && edit_len < EDIT_BUF_MAX; i++) {
            edit_append_char((char)buf[i]);
        }
    }
}

/* Command Prompt state (32-line scrollable history in SPI RAM Bank 1) */
#define CMD_IN_MAX 24u
static char    cmd_in[CMD_IN_MAX];
static uint8_t cmd_in_len = 0u;
static uint8_t cmd_line_cnt = 0u;
static uint8_t cmd_scroll = 0u;

/* =========================================================================
 * 3-Voice 15.734 kHz Background Chiptune Synthesizer + UzeNet Radio ADPCM
 * ========================================================================= */
#define MUSIC_NUM_TRACKS 3u
static uint8_t  music_playing = 0u;
static uint8_t  music_track   = 0u; /* 0..2 for Synth, 0..6 for UzeNet Radio */
static uint8_t  music_vol     = 2u; /* 1..3 */
static uint8_t  music_step    = 0u;
static uint8_t  music_tick    = 0u;
static uint16_t music_ph0, music_ph1, music_ph2;
static uint8_t  music_vu[3];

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

#define RADIO_PREBUF_HALF  1024u
#define RADIO_PREBUF_FULL  2048u

static void radio_ring_reset(void) {
    radio_rd = radio_wr = radio_fill = 0u;
    radio_started = 0u;
    radio_prev_out = 128u;
    radio_underruns = 0u;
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

static void radio_on_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void radio_on_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    if (p[0] == UR_MSG_AUDIO && n <= 255u) {
        uint8_t dec = 0u;
        uint8_t bits = (n >= UR_AUDIO_HEADER) ? p[2] : 0u;
        if ((bits == 1u || bits == 2u) && n >= UR_AUDIO_HEADER) {
            uint8_t count = p[1], slope = p[4];
            uint8_t enc = (uint8_t)((((uint16_t)count << (bits - 1u)) + 7u) >> 3);
            if (count > 0u && count <= 240u && (uint8_t)n == (uint8_t)(UR_AUDIO_HEADER + enc) &&
                slope >= 2u && slope <= 127u) {
                uint8_t *out = rx_buf + 64u;
                uint8_t accum = p[3], last_sign = 0u, sign_run = 0u, quiet = 0u;
                uint8_t in_idx = UR_AUDIO_HEADER, packed = 0u;
                uint8_t mask = (bits == 1u) ? 7u : 3u;
                uint8_t d_hi = (bits == 1u) ? (uint8_t)((slope + 1u) >> 1)
                                            : (uint8_t)(((uint16_t)slope + (uint16_t)(slope << 1) + 2u) >> 2);
                uint8_t d_lo = (uint8_t)((slope + 2u) >> 2);
                if (!d_lo) d_lo = 1u;
                for (uint8_t i = 0u; i < count; i++) {
                    if ((i & mask) == 0u) packed = p[in_idx++];
                    uint8_t delta, sign;
                    if (bits == 1u) {
                        sign = (uint8_t)(packed & 1u); packed >>= 1; delta = d_hi;
                    } else {
                        uint8_t code = (uint8_t)(packed & 3u); packed >>= 2;
                        delta = (code == 0u || code == 3u) ? d_hi : d_lo;
                        sign = (uint8_t)(code >> 1);
                    }
                    if (sign) { uint16_t v = (uint16_t)accum + delta; accum = (v > 255u) ? 255u : (uint8_t)v; }
                    else      { accum = (accum > delta) ? (uint8_t)(accum - delta) : 0u; }
                    out[i] = accum;
                    if (sign_run && sign == last_sign) sign_run++;
                    else { last_sign = sign; sign_run = 1u; }
                    uint8_t chg = 0u;
                    if (++quiet >= 4u) { quiet = 0u; sign_run = 0u; if (slope > 2u) { slope--; chg = 1u; } }
                    if (sign_run >= 2u) { sign_run = 0u; quiet = 0u; if (slope < 127u) { slope++; chg = 1u; } }
                    if (chg) {
                        d_hi = (bits == 1u) ? (uint8_t)((slope + 1u) >> 1)
                                            : (uint8_t)(((uint16_t)slope + (uint16_t)(slope << 1) + 2u) >> 2);
                        d_lo = (uint8_t)((slope + 2u) >> 2);
                        if (!d_lo) d_lo = 1u;
                    }
                }
                radio_ring_write(out, count);
                dec = count;
            }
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

static const uint16_t note_inc_pgm[18] PROGMEM = {
       0u,  545u,  612u,  687u,  728u,  817u,  917u, 1029u, 1090u,
    1224u, 1373u, 1455u, 1633u, 1833u, 2058u, 2180u, 2447u, 2746u
};
static const uint8_t music_lead_pgm[MUSIC_NUM_TRACKS][16] PROGMEM = {
    { 15, 0,12,10, 13, 0,12, 0, 11,12,13,15, 16, 0,12, 0 },
    { 13,15,17, 0, 16,15,13,12, 13, 0,10,12, 13,15,12, 0 },
    {  9,11,13,16, 15,13,11, 9, 10,12,14,17, 16,14,12, 0 }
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
                radio_started = 0u;
                radio_underruns++;
                radio_label_dirty = 1u;
            }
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
            for (uint8_t k = 0; k < chunk; k++) {
                uint8_t u = tmp[k];
                if (vol == 1u) u = (uint8_t)(64u + (u >> 1));
                else if (vol == 3u) {
                    int16_t s = (int16_t)u - 128;
                    s = (int16_t)(s + (s >> 1));
                    u = (uint8_t)(128 + (s > 120 ? 120 : (s < -120 ? -120 : s)));
                }
                if ((k & 3u) == 0u) {
                    uint8_t mag = (u >= 128u) ? (uint8_t)(u - 128u) : (uint8_t)(128u - u);
                    uint8_t dif = (u > prev) ? (uint8_t)(u - prev) : (uint8_t)(prev - u);
                    if (mag > pk0) pk0 = mag;
                    if (dif > pk1) pk1 = dif;
                }
                if (half) dst[out_i++] = (uint8_t)(((uint16_t)prev + (uint16_t)u) >> 1);
                dst[out_i++] = u;
                prev = u;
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
    uint8_t st_idx = (uint8_t)(music_track % MUSIC_NUM_TRACKS);
    uint8_t n0 = pgm_read_byte(&music_lead_pgm[st_idx][music_step]);
    uint8_t n1 = pgm_read_byte(&music_arp_pgm[st_idx][music_step]);
    uint8_t n2 = pgm_read_byte(&music_bass_pgm[st_idx][music_step]);
    uint16_t inc0 = pgm_read_word(&note_inc_pgm[n0]);
    uint16_t inc1 = pgm_read_word(&note_inc_pgm[n1]);
    uint16_t inc2 = pgm_read_word(&note_inc_pgm[n2]);

    uint8_t env0 = (n0 && music_tick < 7u) ? (uint8_t)((8u - music_tick) * music_vol) : 0u;
    uint8_t env1 = n1 ? (uint8_t)(4u * music_vol) : 0u;
    uint8_t env2 = (n2 && music_tick < 8u) ? (uint8_t)((7u - (music_tick >> 1)) * music_vol) : 0u;
    music_vu[0] = env0; music_vu[1] = env1; music_vu[2] = env2;

    uint16_t p0 = music_ph0, p1 = music_ph1, p2 = music_ph2;
    for (uint16_t i = 0; i < samples; i++) {
        int16_t mix = 128;
        if (env0) { p0 = (uint16_t)(p0 + inc0); mix += (p0 < 0x4000u) ? (int16_t)env0 : -(int16_t)(env0 >> 1); }
        if (env1) { p1 = (uint16_t)(p1 + inc1); mix += (p1 & 0x8000u) ? (int16_t)env1 : -(int16_t)env1; }
        if (env2) { p2 = (uint16_t)(p2 + inc2); mix += (p2 & 0x8000u) ? (int16_t)env2 : -(int16_t)env2; }
        if (mix < 8) mix = 8; else if (mix > 248) mix = 248;
        dst[i] = (uint8_t)mix;
    }
    music_ph0 = p0; music_ph1 = p1; music_ph2 = p2;
}

static void cmd_push_line(const char *s) {
    log_push_line(CMD_SPI_ADDR, CMD_MAX_LINES, 8u, &cmd_line_cnt, &cmd_scroll, s);
}
static void cmd_push_line_P(PGM_P s) {
    log_push_line_P(CMD_SPI_ADDR, CMD_MAX_LINES, 8u, &cmd_line_cnt, &cmd_scroll, s);
}

static void cmd_clear_log(void) {
    cmd_line_cnt = 0u;
    cmd_scroll = 0u;
    cmd_push_line_P(PSTR("UNOS Workstation (help)"));
}

/* =========================================================================
 * Minesweeper 8x6 (Grid stored in SPI RAM Bank 1 at MINE_SPI_ADDR)
 * ========================================================================= */
#define MINE_W 8u
#define MINE_H 6u
#define MINE_N 48u
#define MINE_TOTAL 7u
#define MC_MINE 0x80u
#define MC_OPEN 0x40u
#define MC_FLAG 0x20u
static uint8_t mine_state = 0u;
static uint8_t mine_flags = 0u;
static uint8_t mine_opened = 0u;

static uint8_t mine_rd(uint8_t i) {
    uint8_t v = 0u;
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(MINE_SPI_ADDR + i), &v, 1u);
    return v;
}
static void mine_wr(uint8_t i, uint8_t v) {
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(MINE_SPI_ADDR + i), &v, 1u);
}

/* Calculator state */
static int32_t calc_acc = 0;
static int32_t calc_cur = 0;
static char    calc_op  = 0;
static uint8_t calc_new = 1u;
static const char calc_kmap_pgm[16] PROGMEM = "789/456*123-C0=+";

/* Mini-keyboard rows for click-to-type in Text Editor */
static const char kb_row0_pgm[] PROGMEM = "ABCDEFGHIJKLM";
static const char kb_row1_pgm[] PROGMEM = "NOPQRSTUVWXYZ";
static const char kb_row2_pgm[] PROGMEM = "0123456789 .!";

/* =========================================================================
 * Built-in Documents & Real SD/FAT Subdirectory Loader
 * ========================================================================= */
static const char welcome_txt_pgm[] PROGMEM =
    "UNOS 2.0 (288x216 4+4)\n"
    "ESP8266 + UNOSFS (U:/)\n"
    "Z80/VM, Radio, Chat, Web\n"
    "pkg, vmasm, vcc, Paint!";

static const char notes_txt_pgm[] PROGMEM =
    "SymbOS on Uzebox!\n"
    "14 Apps + BL6 UNRETURN\n"
    "Ctrl+C/V + ESP Flash";

static void doc_write_slot_P(uint8_t slot, PGM_P text_p) {
    uint16_t len = strlen_P(text_p);
    if (len >= EDIT_BUF_MAX) len = EDIT_BUF_MAX - 1u;
    memcpy_P(rx_buf, text_p, len);
    rx_buf[len] = 0;
    UosSpiWrite(DOC_SPI_BANK, doc_slot_addr(slot), rx_buf, (uint16_t)(len + 1u));
}

static void doc_load_slot(uint8_t slot, const char *fname) {
    if (slot >= DOC_MAX_SLOTS) slot = 0u;
    edit_doc_slot = slot;
    /* Compute NUL-terminated length in SPI RAM */
    uint16_t base = doc_slot_addr(slot);
    uint16_t len = 0u;
    uint8_t buf[32];
    while (len < EDIT_BUF_MAX) {
        uint8_t k = (EDIT_BUF_MAX - len > 32u) ? 32u : (uint8_t)(EDIT_BUF_MAX - len);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(base + len), buf, k);
        uint8_t done = 0u;
        for (uint8_t i = 0u; i < k; i++) {
            if (buf[i] == 0u) { len = (uint16_t)(len + i); done = 1u; break; }
        }
        if (done) break;
        len = (uint16_t)(len + k);
    }
    edit_len = len;
    edit_scroll = 0u;
    strcpy_P(edit_title, PSTR("Edit - "));
    strncat(edit_title, fname, 12);
}

static uint8_t docs_save_flash(void) {
    uint32_t magic = FLASH_MAGIC_DOCS;
    if (!coproc_flash_write_ram(FLASH_OFF_DOCS, (const uint8_t *)&magic, 4u)) return 0u;
    return coproc_flash_write_spi(FLASH_OFF_DOCS + 4ul, 0u, (uint16_t)(DOC_MAX_SLOTS * DOC_SLOT_SIZE));
}

static uint8_t docs_load_flash(void) {
    uint32_t magic = 0ul;
    if (!coproc_flash_read_ram(FLASH_OFF_DOCS, (uint8_t *)&magic, 4u)) return 0u;
    if (magic != FLASH_MAGIC_DOCS) return 0u;
    return coproc_flash_read_spi(FLASH_OFF_DOCS + 4ul, 0u, (uint16_t)(DOC_MAX_SLOTS * DOC_SLOT_SIZE));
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

static uint8_t sd_mount_bl5(mb_sdc_t *sd) {
    uint8_t sreg = SREG;
    cli();
    memset(sd, 0, sizeof(*sd));
    sd->bufp = rx_buf;
    uint8_t rc = MBFS_Init(sd);
    if (rc == 0u) { SREG = sreg; return 0u; }
    if (rc != 4u) { MBSD_Release(); SREG = sreg; return rc; }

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

    uint8_t flags = 0x01u;
    if (MBSD_Command(58u, 0ul) == 0x00u) {
        SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {}
        uint8_t ocr0 = SPDR;
        for (uint8_t k = 0; k < 3u; k++) { SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {} }
        if (ocr0 & 0x40u) flags |= 0x02u;
    }
    MBSD_Release();
    sd->flags = flags;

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
        sd->flags |= 0x04u;
        sd->datap = part_lba + rsvd + (uint32_t)nfats * fat32;
        sd->rootp = rd_u32_le(&rx_buf[44]);
    }
    SREG = sreg;
    return 0u;
}

static void sd_load_txt_file(uint32_t cluster, const char *name) {
    if (cluster == 0ul || !MBFS_HasLoader()) {
        doc_load_slot(2u, name);
        return;
    }
    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
    mb_sdc_t sd;
    if (sd_mount_bl5(&sd) == 0u) {
        MBFS_Select_Cluster(&sd, cluster);
        if (MBFS_Read_Sector(&sd) == 0u) {
            rx_buf[EDIT_BUF_MAX] = 0;
            MBSD_Release();
            UosSpiWrite(DOC_SPI_BANK, doc_slot_addr(2u), rx_buf, EDIT_BUF_MAX + 1u);
            doc_load_slot(2u, name);
            return;
        }
    }
    MBSD_Release();
    doc_load_slot(2u, name);
}

static void sd_load_dir(uint32_t dir_clus, const char *path_label) {
    fs_count = 0u;
    files_sel = 0u;
    files_scroll = 0u;
    fs_cur_dir_clus = dir_clus;
    if (dir_clus == 0ul) fs_first_uze = 0xFFu;
    strncpy(fs_cur_path, path_label, sizeof(fs_cur_path) - 1u);
    fs_cur_path[sizeof(fs_cur_path) - 1u] = 0;

    if (dir_clus != 0ul) {
        fs_add_P(PSTR(".."), 0u, FS_TYPE_DIR, 0u, 0ul);
    }

    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
    if (MBFS_HasLoader()) {
        mb_sdc_t sd;
        if (sd_mount_bl5(&sd) == 0u) {
            fs_sd_mounted = 1u;
            if (dir_clus == 0ul) MBFS_Select_Root(&sd);
            else MBFS_Select_Cluster(&sd, dir_clus);
            uint8_t max_sd = (dir_clus == 0ul) ? 20u : 28u;
            for (uint8_t sec = 0; sec < 16u && fs_count < max_sd; sec++) {
                if (sec > 0u && MBFS_Next_Sector(&sd) != 0u) break;
                if (MBFS_Read_Sector(&sd) != 0u) break;
                uint8_t hit_end = 0u;
                for (uint16_t off = 0; off < 512u && fs_count < max_sd; off += 32u) {
                    uint8_t first = rx_buf[off];
                    uint8_t attr = rx_buf[off + 11u];
                    if (first == 0x00u) { hit_end = 1u; break; }
                    if (first == 0xE5u || (attr & 0x08u) || attr == 0x0Fu) continue;
                    if (first == '.' && rx_buf[off + 1u] == ' ') continue;
                    if (first == '.' && rx_buf[off + 1u] == '.') continue;
                    uint8_t is_dir  = (uint8_t)((attr & 0x10u) != 0u);
                    uint8_t is_uze  = (uint8_t)(!is_dir && is_ext_match(&rx_buf[off], 'U', 'Z', 'E'));
                    uint8_t is_txt  = (uint8_t)(!is_dir && is_ext_match(&rx_buf[off], 'T', 'X', 'T'));
                    uint8_t is_uapp = (uint8_t)(!is_dir && is_ext_match(&rx_buf[off], 'U', 'A', 'P'));
                    uint8_t is_bmp  = (uint8_t)(!is_dir && is_ext_match(&rx_buf[off], 'B', 'M', 'P'));
                    if (!is_dir && !is_uze && !is_txt && !is_uapp && !is_bmp) continue;

                    FsEntry e;
                    memset(&e, 0, sizeof(e));
                    uint8_t p = 0u;
                    for (uint8_t i = 0; i < 8u && rx_buf[off + i] != ' '; i++) e.name[p++] = (char)rx_buf[off + i];
                    if (!is_dir && rx_buf[off + 8u] != ' ') {
                        e.name[p++] = '.';
                        for (uint8_t i = 8u; i < 11u && rx_buf[off + i] != ' '; i++) e.name[p++] = (char)rx_buf[off + i];
                    }
                    e.name[p] = 0;
                    uint32_t sz = rd_u32_le(&rx_buf[off + 28u]);
                    e.size = (sz > 65535ul) ? 65535u : (uint16_t)sz;
                    e.cluster = MBFS_Get_File_Cluster(&sd, &rx_buf[off]);
                    if (is_dir) { e.type = FS_TYPE_DIR; e.size = 0u; }
                    else if (is_uze) {
                        e.type = FS_TYPE_UZE;
                        uint8_t is_self = (uint8_t)(e.name[0] == 'U' && e.name[1] == 'N' && e.name[2] == 'O' && e.name[3] == 'S');
                        if (fs_first_uze == 0xFFu || !is_self) fs_first_uze = fs_count;
                    } else if (is_uapp) { e.type = FS_TYPE_UAPP; e.target = 0xFFu; }
                    else if (is_bmp)    { e.type = FS_TYPE_BMP; }
                    else                { e.type = FS_TYPE_TXT; e.target = 2u; }
                    MBSD_Release();
                    fs_write_entry(fs_count, &e);
                    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
                    fs_count++;
                }
                if (hit_end) break;
            }
        }
        MBSD_Release();
    } else {
        PORTD |= _BV(PD6); DDRD |= _BV(PD6);
    }

    if (dir_clus == 0ul) {
        fs_add_P(PSTR("WELCOME.TXT"), (uint16_t)strlen_P(welcome_txt_pgm), FS_TYPE_TXT, 0u, 0ul);
        fs_add_P(PSTR("NOTES.TXT"),   (uint16_t)strlen_P(notes_txt_pgm),   FS_TYPE_TXT, 1u, 0ul);
        if (fs_first_uze == 0xFFu) {
            fs_add_P(PSTR("GAME.UZE"), 32768u, FS_TYPE_UZE, 0u, 0ul);
        }
        fs_add_P(PSTR("Z80MON.UAP"),   1024u, FS_TYPE_UAPP, 0u, 0ul);
        fs_add_P(PSTR("BOUNCE.UAP"),   1024u, FS_TYPE_UAPP, 1u, 0ul);
        fs_add_P(PSTR("MANDEL.UAP"),   1024u, FS_TYPE_UAPP, 2u, 0ul);
        fs_add_P(PSTR("SNAKE.APP"),    2048u, FS_TYPE_APP,  9u /* APP_SNAKE */, 0ul);
        fs_add_P(PSTR("VIEWER.APP"),   2048u, FS_TYPE_APP, 10u /* APP_IMG   */, 0ul);
        fs_add_P(PSTR("CHAT.APP"),     2048u, FS_TYPE_APP, 12u /* APP_CHAT  */, 0ul);
        fs_add_P(PSTR("WEB.APP"),      2048u, FS_TYPE_APP, 13u /* APP_WEB   */, 0ul);
    }
}

static void sd_probe_and_release(void) {
    fs_sd_mounted = 0u;
    uze_prefs_load();
    sd_load_dir(0ul, "SD:/");
}

static void apps_init_spiram(void) {
    doc_write_slot_P(0u, welcome_txt_pgm);
    doc_write_slot_P(1u, notes_txt_pgm);
    doc_write_slot_P(2u, PSTR("SD File Preview\n(Mounted via BL5)"));
    doc_load_slot(0u, "WELCOME.TXT");
    paint_seed_default();
    img_generate_preset(0u);
    snake_reset(1u);
    net_init_defaults();
}

/* =========================================================================
 * Minesweeper Logic (grid in SPI RAM Bank 1)
 * ========================================================================= */
static void mines_reset(uint8_t seed) {
    uint8_t z[MINE_N];
    memset(z, 0, sizeof(z));
    uint8_t placed = 0u;
    uint16_t s = (uint16_t)(seed * 37u + 17u);
    while (placed < MINE_TOTAL) {
        s = (uint16_t)(s * 251u + 13u);
        uint8_t idx = (uint8_t)((s >> 4) % MINE_N);
        if (!(z[idx] & MC_MINE)) { z[idx] |= MC_MINE; placed++; }
    }
    for (uint8_t r = 0; r < MINE_H; r++) {
        for (uint8_t c = 0; c < MINE_W; c++) {
            uint8_t idx = (uint8_t)(r * MINE_W + c);
            if (z[idx] & MC_MINE) continue;
            uint8_t n = 0u;
            for (int8_t dr = -1; dr <= 1; dr++) {
                for (int8_t dc = -1; dc <= 1; dc++) {
                    int8_t nr = (int8_t)r + dr, nc = (int8_t)c + dc;
                    if (nr >= 0 && nr < (int8_t)MINE_H && nc >= 0 && nc < (int8_t)MINE_W) {
                        if (z[(uint8_t)(nr * (int8_t)MINE_W + nc)] & MC_MINE) n++;
                    }
                }
            }
            z[idx] |= n;
        }
    }
    UosSpiWrite(DOC_SPI_BANK, MINE_SPI_ADDR, z, MINE_N);
    mine_state = 0u; mine_flags = 0u; mine_opened = 0u;
}

static void mines_reveal(uint8_t idx) {
    if (mine_state != 0u || idx >= MINE_N) return;
    uint8_t cell = mine_rd(idx);
    if (cell & (MC_OPEN | MC_FLAG)) return;
    if (cell & MC_MINE) {
        mine_state = 2u;
        for (uint8_t i = 0; i < MINE_N; i++) {
            uint8_t v = mine_rd(i);
            if (v & MC_MINE) mine_wr(i, (uint8_t)(v | MC_OPEN));
        }
        return;
    }
    uint8_t q[MINE_N];
    uint8_t qh = 0, qt = 0;
    q[qt++] = idx;
    mine_wr(idx, (uint8_t)(cell | MC_OPEN));
    mine_opened++;
    while (qh < qt) {
        uint8_t cur = q[qh++];
        if ((mine_rd(cur) & 0x0Fu) != 0u) continue;
        uint8_t r = (uint8_t)(cur / MINE_W), c = (uint8_t)(cur % MINE_W);
        for (int8_t dr = -1; dr <= 1; dr++) {
            for (int8_t dc = -1; dc <= 1; dc++) {
                int8_t nr = (int8_t)r + dr, nc = (int8_t)c + dc;
                if (nr >= 0 && nr < (int8_t)MINE_H && nc >= 0 && nc < (int8_t)MINE_W) {
                    uint8_t ni = (uint8_t)(nr * (int8_t)MINE_W + nc);
                    uint8_t nv = mine_rd(ni);
                    if (!(nv & (MC_OPEN | MC_FLAG | MC_MINE))) {
                        mine_wr(ni, (uint8_t)(nv | MC_OPEN));
                        mine_opened++;
                        q[qt++] = ni;
                    }
                }
            }
        }
    }
    if (mine_opened >= (uint8_t)(MINE_N - MINE_TOTAL)) mine_state = 1u;
}

static void mines_toggle_flag(uint8_t idx) {
    if (mine_state != 0u || idx >= MINE_N) return;
    uint8_t v = mine_rd(idx);
    if (v & MC_OPEN) return;
    if (v & MC_FLAG) { mine_wr(idx, (uint8_t)(v & (uint8_t)~MC_FLAG)); if (mine_flags) mine_flags--; }
    else if (mine_flags < MINE_TOTAL) { mine_wr(idx, (uint8_t)(v | MC_FLAG)); mine_flags++; }
}

/* =========================================================================
 * Calculator Logic
 * ========================================================================= */
static void calc_press(char k) {
    if (k == 'C') { calc_acc = 0; calc_cur = 0; calc_op = 0; calc_new = 1u; return; }
    if (k >= '0' && k <= '9') {
        if (calc_new) { calc_cur = (int32_t)(k - '0'); calc_new = 0u; }
        else if (calc_cur < 9999999L && calc_cur > -9999999L) {
            calc_cur = calc_cur * 10L + (int32_t)(k - '0');
        }
        return;
    }
    if (calc_op != 0 && !calc_new) {
        if (calc_op == '+') calc_cur = calc_acc + calc_cur;
        else if (calc_op == '-') calc_cur = calc_acc - calc_cur;
        else if (calc_op == '*') calc_cur = calc_acc * calc_cur;
        else if (calc_op == '/' && calc_cur != 0) calc_cur = calc_acc / calc_cur;
    }
    if (k == '=') { calc_acc = calc_cur; calc_op = 0; calc_new = 1u; }
    else { calc_acc = calc_cur; calc_op = k; calc_new = 1u; }
}
