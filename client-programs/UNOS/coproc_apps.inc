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
 * SPI-RAM Document Store (3 x 512 B slots, edited by EDIT.UAP via MBOX_DOC)
 * ========================================================================= */
#define EDIT_BUF_MAX 511u
static uint16_t edit_len = 0u;
static uint8_t  edit_doc_slot = 0u;
static char     edit_title[22];

static uint16_t doc_slot_addr(uint8_t slot) {
    return (uint16_t)((uint16_t)slot * DOC_SLOT_SIZE);
}

/* Command Prompt state (32-line scrollback + 16-entry history in SPI RAM Bank 1) */
#define CMD_IN_MAX 36u
static char    cmd_in[CMD_IN_MAX];
static uint8_t cmd_in_len = 0u;
static uint8_t cmd_line_cnt = 0u;
static uint8_t cmd_scroll = 0u;
static uint8_t cmd_hist_cnt = 0u;
static uint8_t cmd_hist_head = 0u;
static uint8_t cmd_hist_pos = 0xFFu;

/* =========================================================================
 * 3-Voice 15.734 kHz Background Chiptune Synthesizer + UzeNet Radio ADPCM
 * ========================================================================= */
#define MUSIC_NUM_TRACKS 3u
static uint8_t  music_playing = 0u;
static uint8_t  music_track   = 0u; /* 0..2 for Synth, 0..6 for UzeNet Radio */
static uint8_t  music_vol     = 2u; /* 1..3 */
static uint8_t  music_step    = 0u;
static uint8_t  music_tick    = 0u;
static uint8_t  music_vu[3];

static uint8_t  radio_mode      = 0u; /* 0=Local 3-voice Synth, 1=UzeNet Radio APU Stream */
static uint8_t  radio_half_rate = 1u; /* 1=7.87 kHz reduced rate, 0=15.73 kHz full rate */
static uint8_t  radio_connected = 0u;
static uint8_t  radio_stream_ok = 0u;
static uint8_t  radio_started   = 0u;
static uint8_t  apu_ready       = 0u;
static uint8_t  apu_dec_st      = 0u;
static uint8_t  apu_dec_acc     = 0x80u;
static uint16_t radio_pkts      = 0u;
static uint16_t radio_underruns = 0u;
static char     radio_label[22] = "UzeNet Radio Ready";
static uint8_t  radio_label_dirty = 0u;

static void radio_ring_reset(void) __attribute__((noinline));
static void radio_ring_reset(void) {
    radio_started = 0u;
    radio_underruns = 0u;
    apu_dec_st = 0u;
    apu_dec_acc = 0x80u;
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

/* Audio packets (UR_MSG_AUDIO) are decoded & buffered directly on the ESP8266
 * APU jitter ring via coproc_apu_umx_ingest(); only tiny control packets arrive here. */
static void radio_on_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void radio_on_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    if ((p[0] == UR_MSG_METADATA || p[0] == UR_MSG_STATION) && n > 1u) {
        radio_set_label(p + 1, (uint8_t)(n - 1u));
    } else if (p[0] == UR_MSG_STATUS && n > 2u) {
        radio_set_label(p + 2, (uint8_t)(n - 2u));
    } else if (p[0] == UR_MSG_SPECTRUM && n >= 4u) {
        music_vu[0] = (uint8_t)(p[1] > 23u ? 23u : p[1]);
        music_vu[1] = (uint8_t)(p[2] > 23u ? 23u : p[2]);
        music_vu[2] = (uint8_t)(p[3] > 23u ? 23u : p[3]);
    }
}

/* Precomputed Jayant ADPCM2_FAST16 delta LUT (16 states x 2 magnitudes = 32 B!) — 0 multiplies on AVR */
static const uint8_t apu_f2_delta_pgm[32] PROGMEM = {
     1,  2,  1,  3,  2,  5,  2,  6,
     3,  9,  5, 14,  7, 20,  9, 27,
    13, 38, 18, 53, 25, 74, 34,102,
    44,127, 53,127, 60,127, 64,127
};
/* Compact 1-voice UI SFX synthesizer (mixed directly into 262-sample audio bank, 0 UART!) */
enum { SFX_CLICK = 1u, SFX_OPEN = 2u, SFX_CLOSE = 3u, SFX_ERR = 4u, SFX_PING = 5u };
static uint8_t  sfx_en = 1u;
static uint8_t  sfx_frames = 0u, sfx_vol = 0u;
static uint16_t sfx_phase = 0u, sfx_step = 0u;
static int16_t  sfx_slide = 0;

static void sfx_play(uint8_t id) __attribute__((noinline));
static void sfx_play(uint8_t id) {
    if (!sfx_en || !id || id > 5u) return;
    /* { frames, step_div16, slide_div4, vol } @ 15,734 Hz */
    static const int8_t tbl[5][4] PROGMEM = {
        { 2,  25,  14, 18 }, /* CLICK: crisp high pop */
        { 4,  14,  18, 20 }, /* OPEN:  rising chime */
        { 4,  20, -16, 18 }, /* CLOSE: falling chime */
        { 6,   7,  -4, 24 }, /* ERR:   low alert tone */
        { 5,  30,  20, 20 }  /* PING:  bright notify */
    };
    const int8_t *r = tbl[id - 1u];
    sfx_frames = (uint8_t)pgm_read_byte(r + 0);
    sfx_step   = (uint16_t)((uint8_t)pgm_read_byte(r + 1)) << 4;
    sfx_slide  = (int16_t)((int8_t)pgm_read_byte(r + 2)) * 4;
    sfx_vol    = (uint8_t)pgm_read_byte(r + 3);
    sfx_phase  = 0u;
}

static uint8_t coproc_apu_fetch_radio(volatile uint8_t *dst, uint16_t samples);

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!music_playing || !coproc_apu_fetch_radio(dst, samples)) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        music_vu[0] = music_vu[1] = music_vu[2] = 0;
    }
    if (sfx_frames) {
        uint16_t ph = sfx_phase, st = sfx_step;
        uint8_t v = sfx_vol, hi = (uint8_t)(255u - v);
        for (uint16_t i = 0; i < samples; i++) {
            uint8_t s = dst[i];
            if (ph & 0x8000u) dst[i] = (s > hi) ? 255u : (uint8_t)(s + v);
            else              dst[i] = (s > v)  ? (uint8_t)(s - v) : 0u;
            ph = (uint16_t)(ph + st);
        }
        sfx_phase = ph;
        sfx_step = (uint16_t)(st + (uint16_t)sfx_slide);
        sfx_vol = (uint8_t)(v - (v >> 2));
        sfx_frames--;
    }
}

static void term80_push_line(const char *s);
static void term80_clear(void);
static uint8_t term80_active;

static void cmd_push_line(const char *s) __attribute__((noinline));
static void cmd_push_line(const char *s) {
    log_push_line(CMD_SPI_ADDR, CMD_MAX_LINES, 8u, &cmd_line_cnt, &cmd_scroll, s);
    if (term80_active == 1u) term80_push_line(s);
}
static void cmd_push_line_P(PGM_P s) __attribute__((noinline));
static void cmd_push_line_P(PGM_P s) {
    char tmp[32];
    strncpy_P(tmp, s, 31u); tmp[31] = 0;
    cmd_push_line(tmp);
}

static void cmd_clear_log(void) {
    cmd_line_cnt = 0u;
    cmd_scroll = 0u;
    if (term80_active == 1u) term80_clear();
    cmd_push_line_P(PSTR("UNOS Workstation (help)"));
}

/* =========================================================================
 * Built-in Documents & Real SD/FAT Subdirectory Loader
 * ========================================================================= */
static const char welcome_txt_pgm[] PROGMEM =
    "UNOS 2.1 (288x216)\nU:/ S:/ H:/ + Sokoban!";

static const char notes_txt_pgm[] PROGMEM =
    "SymbOS on Uzebox\n14 Apps + BL6";

static void doc_write_slot_P(uint8_t slot, PGM_P text_p) __attribute__((noinline));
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
    strncpy(edit_title, fname, sizeof(edit_title) - 1u);
    edit_title[sizeof(edit_title) - 1u] = 0;
}

#define docs_save_flash() spi_store_io(1u, 1u, 0u, (uint16_t)(DOC_MAX_SLOTS * DOC_SLOT_SIZE))
#define docs_load_flash() spi_store_io(0u, 1u, 0u, (uint16_t)(DOC_MAX_SLOTS * DOC_SLOT_SIZE))


static uint16_t rd_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t spi_xfer(uint8_t b) __attribute__((noinline));
static uint8_t spi_xfer(uint8_t b) {
    SPDR = b;
    while (!(SPSR & _BV(SPIF))) {}
    return SPDR;
}

static void spi_restore_fast(void) __attribute__((noinline));
static void spi_restore_fast(void) {
    DDRB &= (uint8_t)~_BV(PB6);
    PORTD |= _BV(PD6); DDRD |= _BV(PD6);
    PORTA |= _BV(PA4); DDRA |= _BV(PA4);
    SPCR = _BV(MSTR) | _BV(SPE);
    SPSR = _BV(SPI2X);
}

static mb_sdc_t unos_sd;

static uint8_t sd_mount_bl5(mb_sdc_t *sd) __attribute__((noinline));
static uint8_t sd_mount_bl5(mb_sdc_t *sd) {
    if (unos_sd.csize) { *sd = unos_sd; return 0u; }
    uint8_t sreg = SREG;
    uint8_t ret = 0u;
    cli();
    memset(sd, 0, sizeof(*sd));
    sd->bufp = rx_buf;
    uint8_t rc = MBFS_Init(sd);
    if (rc == 0u) goto done;
    if (rc != 4u) { MBSD_Release(); ret = rc; goto done; }

    SPCR = _BV(MSTR) | _BV(SPE) | _BV(SPR1) | _BV(SPR0);
    SPSR = 0;
    uint8_t r = 0xFFu;
    for (uint16_t tries = 0; tries < 2000u; tries++) {
        (void)MBSD_Command(55u, 0ul);
        MBSD_Release();
        r = MBSD_Command(41u, 0x40000000ul);
        MBSD_Release();
        if (r == 0x00u) break;
        if (r != 0x01u) { ret = 3u; goto done; }
    }
    if (r != 0x00u) { ret = 4u; goto done; }

    uint8_t flags = 0x01u;
    if (MBSD_Command(58u, 0ul) == 0x00u) {
        if (spi_xfer(0xFFu) & 0x40u) flags |= 0x02u;
        for (uint8_t k = 0; k < 3u; k++) (void)spi_xfer(0xFFu);
    }
    MBSD_Release();
    sd->flags = flags;

    uint32_t part_lba = 0ul;
    if (MBSD_ReadSector(sd, 0ul) != 0u) { ret = 6u; goto done; }
    if (rx_buf[510] != 0x55u || rx_buf[511] != 0xAAu) { ret = 7u; goto done; }
    if (rx_buf[0] != 0xEBu && rx_buf[0] != 0xE9u) {
        part_lba = rd_u32_le(&rx_buf[454]);
        if (part_lba == 0ul || MBSD_ReadSector(sd, part_lba) != 0u) { ret = 7u; goto done; }
    }
    uint8_t csize = rx_buf[13];
    uint16_t rsvd = rd_u16_le(&rx_buf[14]);
    uint8_t nfats = rx_buf[16];
    uint16_t root_ents = rd_u16_le(&rx_buf[17]);
    uint16_t fat16 = rd_u16_le(&rx_buf[22]);
    if (csize == 0u || nfats == 0u) { ret = 7u; goto done; }

    sd->csize = csize;
    sd->fatp  = (uint16_t)(part_lba + rsvd);
    if (fat16 != 0u) {
        sd->rootp = part_lba + rsvd + (uint32_t)nfats * fat16;
        sd->datap = sd->rootp + (uint16_t)((root_ents + 15u) >> 4);
    } else {
        uint32_t fat32 = rd_u32_le(&rx_buf[36]);
        sd->flags |= 0x04u;
        sd->datap = part_lba + rsvd + (uint32_t)nfats * fat32;
        sd->rootp = rd_u32_le(&rx_buf[44]);
    }
done:
    if (ret == 0u) unos_sd = *sd;
    spi_restore_fast();
    SREG = sreg;
    return ret;
}

static uint32_t unos_rom_clus = 0ul;
static uint32_t untool_rom_clus = 0ul;

static void sd_vblank_pause(uint8_t force) __attribute__((noinline));
static void sd_vblank_pause(uint8_t force) {
    extern volatile uint8_t sync_phase;
    if (force || uos_coproc_ready) {
        SetRenderingParameters(FIRST_RENDER_LINE, 0);
        while (sync_phase == 3u) {}
        uos_spi_video_request = 0u;
        uos_spi_video_active = 0u;
    }
    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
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

    spi_restore_fast();
    if (MBFS_HasLoader()) {
        sd_vblank_pause(0u);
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
                    uint8_t is_dir = (uint8_t)((attr & 0x10u) != 0u);
                    uint8_t ftype = FS_TYPE_DIR;
                    if (!is_dir) {
                        if (dir_clus == 0ul && memcmp_P(&rx_buf[off], PSTR("UNOSFS  IMG"), 11u) == 0) {
                            uint32_t usz = rd_u32_le(&rx_buf[off + 28u]);
                            if (usz >= 32768ul) {
                                unfs_sd_clus = MBFS_Get_File_Cluster(&sd, &rx_buf[off]);
                                unfs_sd_max_blks = (usz >> 12 > 960ul) ? 960u : (uint16_t)(usz >> 12);
                            }
                            continue;
                        }
                        static const char exts_pgm[3][4] PROGMEM = { "TXT", "UZE", "UAP" };
                        static const uint8_t etype_pgm[3] PROGMEM = { FS_TYPE_TXT, FS_TYPE_UZE, FS_TYPE_UAPP };
                        uint8_t hit = 0u;
                        for (uint8_t ei = 0u; ei < 3u; ei++) {
                            if (ci_pfx_P((const char *)&rx_buf[off + 8u], exts_pgm[ei])) {
                                ftype = pgm_read_byte(&etype_pgm[ei]); hit = 1u; break;
                            }
                        }
                        if (!hit) continue;
                    }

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
                    e.type = ftype;
                    if (is_dir) e.size = 0u;
                    else if (ftype == FS_TYPE_UZE) {
                        uint8_t is_self = (uint8_t)(memcmp_P(e.name, PSTR("UNOS"), 4u) == 0);
                        if (dir_clus == 0ul) {
                            if (is_self) unos_rom_clus = e.cluster;
                            if (memcmp_P(e.name, PSTR("UN_TOOL"), 7u) == 0) untool_rom_clus = e.cluster;
                        }
                        if (fs_first_uze == 0xFFu || !is_self) fs_first_uze = fs_count;
                    } else if (ftype == FS_TYPE_UAPP) e.target = 0xFFu;
                    else if (ftype == FS_TYPE_TXT)    e.target = 2u;
                    MBSD_Release();
                    fs_write_entry(fs_count, &e);
                    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
                    fs_count++;
                }
                if (hit_end) break;
            }
        }
        if (uos_coproc_ready) sd_end_io(); else MBSD_Release();
    }
    spi_restore_fast();

    if (dir_clus == 0ul) {
        static const char bfs_pgm[] PROGMEM =
            "WELCOME.TXT\0NOTES.TXT\0"
            "BSHIP.UAP\0SOKOBAN.UAP\0SNAKE.UAP\0MINES.UAP\0"
            "CALC.UAP\0PAINT.UAP\0IMG.UAP\0CHAT.UAP\0WEB.UAP\0";
        if (fs_first_uze == 0xFFu) fs_add_P(PSTR("GAME.UZE"), 32768u, FS_TYPE_UZE, 0u, 0ul);
        uint8_t idx = 0u;
        for (PGM_P p = bfs_pgm; pgm_read_byte(p); p += strlen_P(p) + 1u, idx++) {
            uint8_t is_txt = (uint8_t)(idx < 2u);
            fs_add_P(p, is_txt ? 80u : 2048u, is_txt ? FS_TYPE_TXT : FS_TYPE_UAPP, is_txt ? idx : 0u, 0ul);
        }
    }
}

static void sd_load_root(void) __attribute__((noinline));
static void sd_load_root(void) {
    fs_drive_unfs = 0u;
    sd_load_dir(0ul, "SD:/");
}

static void sd_probe_and_release(void) {
    fs_sd_mounted = 0u;
    uze_prefs_load();
    sd_load_root();
}

static void apps_init_spiram(void) {
    doc_write_slot_P(0u, welcome_txt_pgm);
    doc_write_slot_P(1u, notes_txt_pgm);
    doc_write_slot_P(2u, PSTR("SD File Preview\n(Mounted via BL5)"));
    doc_load_slot(0u, "WELCOME.TXT");
}
