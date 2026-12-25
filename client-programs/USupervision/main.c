/*
 * USupervision — Watara Supervision (1992) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Zero Supervision-specific firmware hardcoding — built 100% on generic primitives:
 *   - CPU: Generic 6502 @ 4.0 MHz (COPROC_CPU_6502, 66,667 cycles/frame @ 60 Hz)
 *   - Hardware VM (sv_io_vm.c, vmcc, $2000-$203F I/O hook):
 *       * Exact 1:1 160x160 2bpp 4-shade LCD ($4000-$5FFF VRAM, 48 B/line, X/Y scroll)
 *       * 2x Variable-Duty Pulse ($2010-$2017) + 7/15-bit LFSR Noise ($2028-$202A)
 *       * Controller ($2020) + 2P Link Cable Port ($2021) + Timer/NMI ($2023-$2027)
 *   - Cartridges: 16K..128K .SV ROMs (<=32K direct arena SLOT_ROM, 64K/128K via
 *     COPROC_CMD_FLASH_SLOT + hardware COPROC_CMD_CPU_BANK_MAP on $2026 >> 5)
 *   - Video: 1:1 160x160 LCD framed by 1992 Watara Supervision Bezel + 4 Live LCD Palettes
 *   - Audio: 15,734 Hz FAST16 4-bit ADPCM -> UNOS double-buffered HSync PCM
 *   - Networking: 3-tab [SD]/[PUBLIC]/[NET2P] browser on uzenet-emunet ("supervision")
 *                 with Host->Client .SV transfer & 2P Link Cable lockstep netplay
 */
#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <spiram.h>
#include "uos_spi.h"
#include "uos_audio.h"
#include "kernel/petitfatfs/pff.h"
#include "coproc/un_pa7.h"
#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "videoMode2600/videoMode2600.h"
#include "sv_io_vm_gen.h"

#define COLECO_FB_HEIGHT  192u
#define COLECO_HUD_TOP    192u
#define COLECO_HUD_LINES  16u

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern void sv_video_set_lcd_palette(uint8_t pal_idx);

/* Fixed UI & Bezel palette indices (4..15; indices 0..3 are the 4 live LCD shades!) */
#define COL_BLACK    4u
#define COL_WHITE    5u
#define COL_GRAY     6u
#define COL_CHARCOAL 7u
#define COL_RED      8u
#define COL_YELLOW   9u
#define COL_GREEN    10u
#define COL_CYAN     11u
#define COL_BLUE     12u
#define COL_LTBLUE   13u
#define COL_MAGENTA  14u
#define COL_ORANGE   15u

/* Arena slots */
#define SLOT_VM_CODE  0u
#define SLOT_VM_DATA  1u  /* 8 KiB LCD VRAM ($4000-$5FFF) + VM state (~9.1 KiB) */
#define SLOT_RAM      2u  /* 8 KiB Work RAM ($0000-$1FFF) */
#define SLOT_ROM      3u  /* Up to 32 KiB Arena ROM ($8000-$FFFF, 0 flash writes!) */
#define SLOT_SNAP     4u  /* Wave 2 STATE_SNAP quick-save/load slot */

#define SV_FRAME_CYC   66667ul
#define SV_ROM_MAX     65536ul  /* Max 64 KiB in SPI-RAM Bank 1 (128K SD direct via flash) */
#define SV_SD_ROM_MAX  131072ul /* Max 128 KiB Supervision cartridge on SD */
#define USV_RX_CAP     640u
#define USV_MAX_ROMS   16u
#define USV_MAX_PUB    16u
#define USV_MAX_ROOMS  8u
#define USV_NET_CHUNK  192u

/* UzeNet Emulator Hub (uzenet-emunet) config */
#ifndef EMUNET_IP_0
#define EMUNET_IP_0   54u
#define EMUNET_IP_1   91u
#define EMUNET_IP_2   103u
#define EMUNET_IP_3   195u
#endif
#ifndef EMUNET_PORT
#define EMUNET_PORT   8448u
#endif
#define EMUNET_SID      0x55454D55ul /* "UEMU" */
#define UMX_SVC_EMUNET  0x09u
#define UMX_FLAG_UNREL  0x01u

/* EmuNet App Protocol Opcodes */
#define EN_C_HELLO       0x01u
#define EN_C_LIST_ROMS   0x10u
#define EN_C_GET_ROM     0x11u
#define EN_C_LIST_ROOMS  0x20u
#define EN_C_CREATE_ROOM 0x21u
#define EN_C_JOIN_ROOM   0x22u
#define EN_C_LEAVE_ROOM  0x23u
#define EN_C_ROM_STATUS  0x24u
#define EN_C_ROM_CHUNK   0x25u
#define EN_C_ROM_ACK       0x26u
#define EN_C_SPECTATE_ROOM 0x2Cu
#define EN_C_INPUT         0x30u

#define EN_S_HELLO_OK        0x81u
#define EN_S_ROM_LIST        0x90u
#define EN_S_ROM_DATA        0x91u
#define EN_S_ROOM_LIST       0xA0u
#define EN_S_ROOM_JOINED     0xA1u
#define EN_S_PEER_JOINED     0xA2u
#define EN_S_PEER_LEFT       0xA3u
#define EN_S_ROM_REQ         0xA4u
#define EN_S_ROM_CHUNK       0xA5u
#define EN_S_MATCH_START     0xA6u
#define EN_S_SPECTATE_JOINED 0xADu
#define EN_S_STEP_INPUTS     0xB0u

#define TAB_SD        0u
#define TAB_PUBLIC    1u
#define TAB_NETPLAY   2u
#define NET_OFF       0u
#define NET_PLAYING   1u
#define NET_SPECTATING 2u
#define NET_RING_SIZE 16u
#define NET_LEAD_STEPS 2u

typedef struct {
    uint8_t  idx;
    uint32_t size;
    uint32_t crc32;
    char     name[13];
} pub_rom_t;

typedef struct {
    uint8_t  id;
    uint8_t  players;
    uint8_t  started;
    uint32_t size;
    uint32_t crc32;
    char     name[13];
} net_room_t;

typedef struct {
    uint16_t step;
    uint16_t p1;
    uint16_t p2;
    uint8_t  valid;
} net_step_t;

static const uint8_t hud_font5x7[96][5] PROGMEM = {
#include "font5x7.inc"
};

static const char pal_tags[4][4] PROGMEM = { "OLV", "TVL", "SLV", "AMB" };

/* Core Runtime State */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[USV_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_snap_saved = 0u;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_init_err = 0u;
static uint8_t      g_lcd_pal = 0u;
static uint16_t     g_arena_rom_cap = 32768u;
static uint8_t      g_use_flash_rom = 0u;
static uint16_t     g_flash_page_base = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static uint8_t      g_force_redraw = 0u;
static char         g_rom_name[13];
static uint32_t     g_rom_size = 0ul;
static uint32_t     g_rom_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;

/* Browser & Netplay State */
static uint8_t    g_menu_tab = TAB_SD;
static uint8_t    g_net_conn = 0u;
static uint8_t    g_net_state = NET_OFF;
static uint8_t    g_net_seat = 0u;
static uint8_t    g_net_room = 0u;
static pub_rom_t  g_pub_roms[USV_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[USV_MAX_ROOMS];
static uint8_t    g_room_count = 0u;
static uint8_t    g_room_sel = 0u;
static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u;
static uint16_t   g_net_send_step = 0u;

/* FAST16 4-bit ADPCM Decoder State */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1, 2, 3, 4, 5, 7, 9, 12, 16, 21, 28, 37, 49, 64, 85, 112
};
static const int8_t k_adpcm4_adj[8] PROGMEM = { -1, -1, -1, -1, 1, 2, 3, 4 };

/* SD Card State */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[USV_MAX_ROMS][13];
static uint8_t g_sd_count = 0u;
static uint8_t g_sd_sel = 0u;

/* =========================================================================
 * UART & Coprocessor Transport
 * ========================================================================= */
static void cp_put(void *u, uint8_t b) {
    (void)u;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = b;
}
static uint8_t cp_next_seq(void) {
    uint8_t s = g_seq++;
    if (g_seq == 0u) g_seq = 1u;
    return s;
}
static uint8_t cp_uart_safe_now(uint8_t allow_active) {
    if (allow_active || g_video_off) return 1u;
    uint8_t ph = sync_phase;
    uint8_t sp = sync_pulse;
    return (uint8_t)(ph != 2u || sp <= 26u || sp >= 231u);
}
static void cp_wait_uart_safe(uint8_t allow_active) {
    if (allow_active) return;
    uint16_t guard = 0u;
    while (!cp_uart_safe_now(0u) && ++guard < 28000u) {}
}
static uint8_t cp_wait_rsp(uint8_t expect_rsp, uint8_t seq) {
    ucp_avr_rx_reset(&g_rx);
    for (uint32_t spins = 0ul; spins < 300000ul; spins++) {
        if (UCSR0A & _BV(RXC0)) {
            int8_t rc = ucp_avr_rx_feed(&g_rx, UDR0);
            if (rc > 0) {
                if (g_rx.hdr.seq == seq && g_rx.hdr.opcode == expect_rsp) return 1u;
                if (g_rx.hdr.opcode == COPROC_RSP_ERROR) return 0u;
                ucp_avr_rx_reset(&g_rx);
            } else if (rc < 0) {
                ucp_avr_rx_reset(&g_rx);
            }
        }
    }
    return 0u;
}
static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    uint8_t seq = cp_next_seq();
    cp_wait_uart_safe(0u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_tx_frame(op, seq, COPROC_FLAG_NO_CRC, pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}
static uint8_t cp_arena_upload_chunk(uint8_t slot_id, uint8_t buf_type,
                                     uint16_t off, uint16_t total_bytes,
                                     const uint8_t *data, uint16_t len,
                                     uint8_t wait_ack) {
    uint8_t seq = cp_next_seq();
    uint8_t flags = wait_ack ? COPROC_FLAG_NO_CRC
                             : (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK);
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + len);
    coproc_cmd_arena_load_t hdr;
    hdr.slot_id     = slot_id;
    hdr.buf_type    = buf_type;
    hdr.byte_offset = off;
    hdr.total_bytes = total_bytes;

    if (wait_ack) {
        cp_wait_uart_safe(0u);
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
    }
    cp_put(0, COPROC_SYNC_MAGIC);
    cp_put(0, COPROC_CMD_ARENA_LOAD);
    cp_put(0, seq);
    cp_put(0, flags);
    cp_put(0, (uint8_t)(plen & 0xFFu));
    cp_put(0, (uint8_t)(plen >> 8));
    const uint8_t *hp = (const uint8_t *)&hdr;
    for (uint8_t i = 0u; i < sizeof(hdr); i++) cp_put(0, hp[i]);
    for (uint16_t i = 0u; i < len; i++) cp_put(0, data[i]);
    if (!wait_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}
static uint8_t cp_flash_write_chunk(uint32_t flash_off, const uint8_t *data, uint16_t len) {
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_flash_write_t) + len);
    coproc_cmd_flash_write_t hdr;
    hdr.flash_offset = flash_off;
    hdr.byte_len     = len;
    hdr.reserved     = 0u;

    cp_wait_uart_safe(0u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    cp_put(0, COPROC_SYNC_MAGIC);
    cp_put(0, COPROC_CMD_FLASH_WRITE);
    cp_put(0, seq);
    cp_put(0, COPROC_FLAG_NO_CRC);
    cp_put(0, (uint8_t)(plen & 0xFFu));
    cp_put(0, (uint8_t)(plen >> 8));
    const uint8_t *hp = (const uint8_t *)&hdr;
    for (uint8_t i = 0u; i < sizeof(hdr); i++) cp_put(0, hp[i]);
    for (uint16_t i = 0u; i < len; i++) cp_put(0, data[i]);
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

/* =========================================================================
 * SPI-RAM 160x208 4bpp Framebuffer, 1992 Supervision LCD Bezel & HUD
 * ========================================================================= */
static void fb_write_row(uint16_t y, const uint8_t *row80) {
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row80, COLECO_FB_STRIDE);
}
static void fb_fill_rows(uint16_t y0, uint16_t count, uint8_t col) {
    uint8_t pair = (uint8_t)((col << 4) | (col & 0x0Fu));
    memset(g_row_buf, pair, COLECO_FB_STRIDE);
    for (uint16_t i = 0u; i < count; i++) {
        fb_write_row((uint16_t)(y0 + i), g_row_buf);
    }
}
static void row_set_px(uint8_t *row80, uint8_t x, uint8_t col) {
    if (x >= 160u) return;
    uint8_t bi = (uint8_t)(x >> 1);
    if (x & 1u) row80[bi] = (uint8_t)((row80[bi] & 0xF0u) | (col & 0x0Fu));
    else        row80[bi] = (uint8_t)((row80[bi] & 0x0Fu) | (uint8_t)(col << 4));
}
static void fb_draw_text_row(uint16_t y0, uint8_t x0, const char *str,
                             uint8_t fg, uint8_t bg, uint8_t is_pgm, uint8_t dbl_h) {
    uint8_t pair_bg = (uint8_t)((bg << 4) | (bg & 0x0Fu));
    uint8_t h = dbl_h ? 14u : 7u;
    for (uint8_t r = 0u; r < h; r++) {
        uint8_t gr = dbl_h ? (uint8_t)(r >> 1) : r;
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        uint8_t cx = x0;
        for (uint8_t ci = 0u; ; ci++) {
            uint8_t ch = is_pgm ? pgm_read_byte(str + ci) : (uint8_t)str[ci];
            if (!ch) break;
            if (ch < 32u || ch > 127u) ch = '?';
            const uint8_t *glyph = hud_font5x7[ch - 32u];
            for (uint8_t col = 0u; col < 5u; col++) {
                uint8_t bits = pgm_read_byte(glyph + col);
                if (bits & (uint8_t)(1u << gr)) row_set_px(g_row_buf, (uint8_t)(cx + col), fg);
            }
            cx = (uint8_t)(cx + 6u);
            if (cx >= 156u) break;
        }
        fb_write_row((uint16_t)(y0 + r), g_row_buf);
    }
}

static void fb_draw_lcd_bezel(void) {
    /* Top 16-row Supervision bezel (y=0..15): Charcoal + crimson power LED + WATARA SUPERVISION */
    fb_fill_rows(0u, 15u, COL_CHARCOAL);
    fb_draw_text_row(4u, 16u, PSTR("WATARA SUPERVISION"), COL_GRAY, COL_CHARCOAL, 1u, 0u);
    /* Glowing red Power LED at x=5..8, y=5..9 */
    for (uint8_t y = 5u; y <= 9u; y++) {
        UosSpiRead(0u, (uint16_t)(y * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
        for (uint8_t x = 5u; x <= 8u; x++) row_set_px(g_row_buf, x, COL_RED);
        fb_write_row(y, g_row_buf);
    }
    fb_fill_rows(15u, 1u, COL_BLACK);

    /* Bottom 16-row Supervision bezel (y=176..191): LCD frame + live palette badge */
    fb_fill_rows(176u, 1u, COL_BLACK);
    fb_fill_rows(177u, 15u, COL_CHARCOAL);
    char btm[27];
    strcpy_P(btm, PSTR("DOT MATRIX  SEL:OLV"));
    memcpy_P(btm + 16, pal_tags[g_lcd_pal & 3u], 3u);
    fb_draw_text_row(181u, 12u, btm, COL_GRAY, COL_CHARCOAL, 0u, 0u);
}

static void fb_draw_hud_bar(void) {
    uint8_t accent = (g_net_state == NET_PLAYING) ? COL_GREEN : COL_CYAN;
    fb_fill_rows(COLECO_HUD_TOP, 2u, accent);

    char bar[27];
    memset(bar, ' ', 26);
    bar[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        bar[0] = '2'; bar[1] = 'P'; bar[2] = g_net_seat ? '2' : '1';
    } else if (g_net_state == NET_SPECTATING) {
        bar[0] = 'S'; bar[1] = 'P'; bar[2] = 'C';
    } else {
        memcpy_P(bar, pal_tags[g_lcd_pal & 3u], 3u);
    }

    if (g_emu_running && g_rom_name[0]) {
        uint8_t n = 0u;
        while (g_rom_name[n] && n < 12u) { bar[4 + n] = g_rom_name[n]; n++; }
        if (g_hud_toast == 1u)      memcpy_P(bar + 18, PSTR("SAVED!"), 6);
        else if (g_hud_toast == 2u) memcpy_P(bar + 18, PSTR("LOADED"), 6);
        else                        memcpy_P(bar + 18, PSTR("X:MENU"), 6);
    } else {
        memcpy_P(bar + 4, PSTR("SUPERVISION "), 12);
        memcpy_P(bar + 18, PSTR("A:GO L/R"), 8);
    }

    uint8_t pair_bg = (uint8_t)((COL_CHARCOAL << 4) | COL_CHARCOAL);
    for (uint8_t r = 0u; r < 14u; r++) {
        uint8_t gr = (uint8_t)(r >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        uint8_t cx = 2u;
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)bar[ci];
            if (ch < 32u || ch > 127u) ch = ' ';
            uint8_t fg = (ci < 3u) ? COL_YELLOW : ((ci >= 18u) ? COL_CYAN : COL_WHITE);
            const uint8_t *glyph = hud_font5x7[ch - 32u];
            for (uint8_t col = 0u; col < 5u; col++) {
                uint8_t bits = pgm_read_byte(glyph + col);
                if (bits & (uint8_t)(1u << gr)) row_set_px(g_row_buf, (uint8_t)(cx + col), fg);
            }
            cx = (uint8_t)(cx + 6u);
        }
        fb_write_row((uint16_t)(COLECO_HUD_TOP + 2u + r), g_row_buf);
    }
}

/* =========================================================================
 * SD Card Access & Strict Watara Supervision .SV File Filter
 * ========================================================================= */
static void spi_restore_fast(void) {
    PORTD |= _BV(PD6);
    PORTA |= _BV(PA4);
    SPCR = _BV(SPE) | _BV(MSTR);
    SPSR = _BV(SPI2X);
}
static uint8_t sd_mount_safe(void) {
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}
static FRESULT sd_open_safe(const char *path) {
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    FRESULT fr = pf_open(path);
    spi_restore_fast();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    return fr;
}
static FRESULT sd_read_safe(void *buf, UINT btr, UINT *br) {
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    FRESULT fr = pf_read(buf, btr, br);
    spi_restore_fast();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    return fr;
}
static uint8_t str_ieq_P(const char *s, const char *p) {
    for (;;) {
        char a = *s++;
        char b = (char)pgm_read_byte(p++);
        if (a >= 'a' && a <= 'z') a = (char)(a - 32);
        if (b >= 'a' && b <= 'z') b = (char)(b - 32);
        if (a != b) return 0u;
        if (a == '\0') return 1u;
    }
}
static uint8_t is_sv_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return str_ieq_P(dot, PSTR(".SV"));
}
static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    DIR dir;
    FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (g_sd_count < USV_MAX_ROMS) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (!is_sv_ext(fno.fname)) continue;
            if (fno.fsize < 4096ul || fno.fsize > SV_SD_ROM_MAX) continue;
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
    spi_restore_fast();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
}

/* =========================================================================
 * UNOS Double-Buffered Audio Pump (15,734 Hz FAST16 4-bit ADPCM)
 * ========================================================================= */
static inline uint8_t adpcm4_decode_nib(uint8_t code) {
    uint8_t mag = (uint8_t)(code & 7u);
    uint8_t step = pgm_read_byte(&k_adpcm4_steps[g_adpcm_state]);
    uint16_t delta = (uint16_t)((uint16_t)step * ((uint16_t)mag * 2u + 1u) + 4u) >> 3;
    int16_t acc = (int16_t)g_adpcm_accum;
    acc = (code & 8u) ? (int16_t)(acc - (int16_t)delta) : (int16_t)(acc + (int16_t)delta);
    if (acc < 0) acc = 0; else if (acc > 255) acc = 255;
    g_adpcm_accum = (uint8_t)acc;
    int8_t ns = (int8_t)g_adpcm_state + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (ns < 0) ns = 0; else if (ns > 15) ns = 15;
    g_adpcm_state = (uint8_t)ns;
    return g_adpcm_accum;
}
static void adpcm4_decode_buf(volatile uint8_t *buf, uint16_t len,
                              const uint8_t *src, uint16_t nbytes) {
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < nbytes && out < len; i++) {
        uint8_t b = src[i];
        buf[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < len) buf[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < len) buf[out++] = g_adpcm_accum;
}
void UosCoprocAudioRender(volatile uint8_t *buf, uint16_t len) {
    if (!g_cp_ready || !g_apu_ready || !g_emu_running) {
        for (uint16_t i = 0u; i < len; i++) buf[i] = 0x80u;
        return;
    }
    coproc_cmd_apu_render_t req = { len, COPROC_APU_OUT_MONO_ADPCM4_FAST16, 0u };
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &req, sizeof(req), COPROC_RSP_APU_PCM)) {
        for (uint16_t i = 0u; i < len; i++) buf[i] = 0x80u;
        return;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        for (uint16_t i = 0u; i < len; i++) buf[i] = 0x80u;
        return;
    }
    adpcm4_decode_buf(buf, len, pl + sizeof(coproc_rsp_apu_pcm_t),
                      (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t)));
}

/* =========================================================================
 * Coprocessor Init (One-Shot Open v2) & Watara Supervision Machine Wiring
 * ========================================================================= */
static uint8_t cp_upload_sv_vm(void) {
    /* 1. Upload Supervision Hardware VM bytecode into SLOT_VM_CODE */
    for (uint16_t off = 0u; off < SV_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (SV_IO_VM_CODE_BYTES - off > 256u) ? 256u
                   : (uint16_t)(SV_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, sv_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   SV_IO_VM_CODE_BYTES, g_io_buf, n, 1u)) return 0u;
    }
    /* 2. Zero SLOT_VM_DATA (8 KiB LCD VRAM + VM state) */
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < SV_IO_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (SV_IO_VM_DATA_BYTES - off > 256u) ? 256u
                   : (uint16_t)(SV_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off,
                                   SV_IO_VM_DATA_BYTES, g_io_buf, n, 1u)) return 0u;
    }
    /* 3. Allocate 8 KiB Work RAM (SLOT_RAM) */
    for (uint16_t off = 0u; off < 8192u; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, off, 8192u,
                                   g_io_buf, 256u, 1u)) return 0u;
    }
    /* 4. Pre-allocate arena ROM slot (32 KiB on 64K arena, 16 KiB on 48K arena) */
    memset(g_io_buf, 0xFF, 256u);
    if (!cp_arena_upload_chunk(SLOT_ROM, COPROC_BUF_RAW, 0u, g_arena_rom_cap,
                               g_io_buf, 256u, 1u)) return 0u;
    return 1u;
}

static uint8_t cp_reset_sv_cpu(uint32_t rom_bytes) {
    /* Zero 8 KiB Work RAM + 8 KiB LCD VRAM/state */
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < 8192u; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, off, 8192u,
                                   g_io_buf, 256u, 1u)) return 0u;
    }
    for (uint16_t off = 0u; off < SV_IO_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (SV_IO_VM_DATA_BYTES - off > 256u) ? 256u
                   : (uint16_t)(SV_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off,
                                   SV_IO_VM_DATA_BYTES, g_io_buf, n, 1u)) return 0u;
    }

    /* Map 6502 64 KiB address space (16 x 4 KiB pages):
     *   $0000-$1FFF: 8 KiB Work RAM (SLOT_RAM)
     *   $4000-$5FFF: 8 KiB LCD VRAM (SLOT_VM_DATA + SV_IO_VM_sv_vram)
     *   $8000-$BFFF: Switchable 16 KiB ROM Bank 0..N-1 (via CPU_BANK_MAP on $2026 >> 5)
     *   $C000-$FFFF: Fixed Last 16 KiB ROM Bank (vectors at $FFFA-$FFFF) */
    struct {
        coproc_cmd_cpu_mem_map_t h;
        coproc_mem_region_t      r[16];
    } mm;
    memset(&mm, 0, sizeof(mm));
    mm.h.enabled    = 1u;
    mm.h.first_page = 0u;
    mm.h.page_count = 16u;
    for (uint8_t p = 0u; p < 16u; p++) {
        mm.r[p].kind = COPROC_MAP_UNMAPPED;
        mm.r[p].fill_byte = 0xFFu;
    }
    mm.r[0].kind = COPROC_MAP_ARENA_RW; mm.r[0].slot_id = SLOT_RAM; mm.r[0].slot_off = 0u;
    mm.r[1].kind = COPROC_MAP_ARENA_RW; mm.r[1].slot_id = SLOT_RAM; mm.r[1].slot_off = 4096u;
    mm.r[4].kind = COPROC_MAP_ARENA_RW; mm.r[4].slot_id = SLOT_VM_DATA; mm.r[4].slot_off = SV_IO_VM_sv_vram;
    mm.r[5].kind = COPROC_MAP_ARENA_RW; mm.r[5].slot_id = SLOT_VM_DATA; mm.r[5].slot_off = (uint16_t)(SV_IO_VM_sv_vram + 4096u);

    uint8_t banks = (uint8_t)((rom_bytes + 16383ul) >> 14);
    if (banks == 0u) banks = 1u;
    if (banks > 8u)  banks = 8u;
    uint8_t last_bank = (uint8_t)(banks - 1u);

    if (g_use_flash_rom) {
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[8u + p].kind     = COPROC_MAP_FLASH_RO;
            mm.r[8u + p].slot_id  = 0u;
            mm.r[8u + p].slot_off = (uint16_t)(g_flash_page_base + p);
            mm.r[12u + p].kind    = COPROC_MAP_FLASH_RO;
            mm.r[12u + p].slot_id = 0u;
            mm.r[12u + p].slot_off = (uint16_t)(g_flash_page_base + (uint16_t)last_bank * 4u + p);
        }
    } else {
        uint16_t last_off = (rom_bytes > 16384ul) ? 16384u : 0u;
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[8u + p].kind     = COPROC_MAP_ARENA_RO;
            mm.r[8u + p].slot_id  = SLOT_ROM;
            mm.r[8u + p].slot_off = (uint16_t)p * 4096u;
            mm.r[12u + p].kind    = COPROC_MAP_ARENA_RO;
            mm.r[12u + p].slot_id = SLOT_ROM;
            mm.r[12u + p].slot_off = (uint16_t)(last_off + (uint16_t)p * 4096u);
        }
    }
    if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;

    /* Declarative hardware bank mapper for 64K/128K Supervision ROMs ($2026 bits 7..5) */
    {
        struct { coproc_cmd_cpu_bank_map_t h; coproc_bank_rule_t r; } bm;
        memset(&bm, 0, sizeof(bm));
        if (g_use_flash_rom && banks > 2u) {
            bm.h.rule_count = 1u;
            bm.r.wr_lo      = 0x2026u;
            bm.r.wr_hi      = 0x2026u;
            bm.r.win_lo     = 0x8000u;
            bm.r.win_pages  = 4u;
            bm.r.bank_mask  = (uint16_t)(banks - 1u);
            bm.r.bank_base  = g_flash_page_base;
            bm.r.val_shift  = 5u;
            bm.r.flags      = COPROC_BANK_FLAG_ENABLE;
            bm.r.cur_bank   = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else {
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm.h, sizeof(bm.h), COPROC_RSP_ACK)) return 0u;
        }
    }

    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_VM_DATA; /* CPU_STEP piggybacks host_status[0..15] from SLOT_VM_DATA */
        cc.init_pc  = 0xFFFFu;      /* Use 6502 hardware reset vector $FFFC/$FFFD! */
        cc.init_sp  = 0x01FFu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x2000u;
        ih.io_hi      = 0x203Fu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = SV_IO_VM_ENTRY_main;
        ih.stack_top  = SV_IO_VM_STACK_TOP;
        ih.mbox_off   = SV_IO_VM_io_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0, sizeof(g_dirty_strips));
    for (uint8_t s = 4u; s < 44u; s++) g_dirty_strips[s >> 3] |= (uint8_t)(1u << (s & 7u));
    g_scan_strip = 4u;
    g_force_redraw = 1u;
    g_async_inflight = 0u;
    g_snap_saved = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}

static uint8_t cp_try_open(uint16_t arena_bytes, uint8_t open_flags) {
    uint8_t op[8] = {
        0u, 0u, 0u, 0u,
        (uint8_t)(arena_bytes & 0xFFu), (uint8_t)(arena_bytes >> 8),
        open_flags, 0u
    };
    uint8_t sreg = SREG;
    cli();
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_rx_reset(&g_rx);
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_PING, seq, 0u, op, 8u, cp_put, 0);
    uint8_t ok = cp_wait_rsp(COPROC_RSP_PONG, seq);
    SREG = sreg;
    return ok;
}

static uint8_t usv_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, USV_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    ucp_boot_release_pins();
    ucp_boot_uart_break();
    ucp_boot_set_uart(185u, 0u); /* 9600 baud */

    g_arena_rom_cap = 32768u;
    if (!cp_try_open(0xFFFFu, 0u)) {
        g_arena_rom_cap = 16384u;
        if (!cp_try_open(49152u, 0u)) {
            if (!cp_try_open(49152u, COPROC_OPEN_FLAG_BORROW_NET)) {
                g_init_err = 1u;
                SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
                g_video_off = 0u;
                return 0u;
            }
        }
    }

    {
        uint8_t seq = cp_next_seq();
        ucp_avr_set_baud(seq, 1789772ul, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, cp_put, 0);
        ucp_boot_tx_flush();
        _delay_ms(4);
        ucp_boot_set_uart(1u, 1u); /* 1789772 baud (U2X=1, UBRR=1) */
        uint8_t pong_ok = 0u;
        for (uint8_t tries = 0u; tries < 4u && !pong_ok; tries++) {
            uint8_t pseq = cp_next_seq();
            ucp_avr_ping(pseq, COPROC_FLAG_NO_CRC, cp_put, 0);
            if (cp_wait_rsp(COPROC_RSP_PONG, pseq)) pong_ok = 1u;
        }
        if (!pong_ok) {
            g_init_err = 3u;
            SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
            g_video_off = 0u;
            return 0u;
        }
    }

    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) {
        g_init_err = 4u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }

    {
        coproc_cmd_fb_config_t fc;
        memset(&fc, 0, sizeof(fc));
        fc.width       = 160u;
        fc.height      = 192u;
        fc.out_fmt     = COPROC_FMT_4BPP;
        fc.clear_color = 0u;
        fc.flags       = COPROC_FB_FLAG_PACKED_4BPP;
        if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) {
            g_init_err = 5u;
            SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
            g_video_off = 0u;
            return 0u;
        }
    }

    {
        coproc_cmd_apu_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.num_voices = 3u;
        ac.out_rate   = 15734u;
        ac.synth_rate = 15734u;
        ac.tick_hz    = 60u;
        ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.master_vol = 230u;
        ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;
    }

    if (!cp_upload_sv_vm()) {
        g_init_err = 6u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    {
        /* Auto-probe Wave 2 FRAME_SYNC (0x1E) support; gracefully falls back on Wave 1 WASM */
        coproc_cmd_frame_sync_t probe;
        memset(&probe, 0, sizeof(probe));
        probe.strip_lines = 4u;
        probe.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        probe.max_bytes   = 64u;
        if (cp_send_cmd(COPROC_CMD_FRAME_SYNC, &probe, sizeof(probe), COPROC_RSP_FRAME_SYNC)) {
            g_has_wave2 = 1u;
        }
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    g_cp_ready = 1u;
    return 1u;
}

/* =========================================================================
 * IEEE CRC32 & Hybrid Arena / Flash-Slot Cartridge Loader
 * ========================================================================= */
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    for (uint16_t i = 0u; i < n; i++) {
        crc ^= p[i];
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
        }
    }
    return crc;
}

static uint8_t load_rom_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (fsize < 4096ul || fsize > SV_ROM_MAX) return 0u;

    /* Blank video during bulk UART upload so 16K-32K ROM + RAM load in ~0.2s at 1.79 Mbps! */
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uint8_t ok = 1u;

    if (fsize <= (uint32_t)g_arena_rom_cap) {
        g_use_flash_rom = 0u;
        for (uint32_t off = 0ul; off < fsize; off += 256ul) {
            uint16_t n = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
            UosSpiRead(1u, (uint16_t)off, g_io_buf, n);
            if (!cp_arena_upload_chunk(SLOT_ROM, COPROC_BUF_RAW, (uint16_t)off,
                                       g_arena_rom_cap, g_io_buf, n, 1u)) { ok = 0u; break; }
        }
    } else {
        coproc_cmd_flash_slot_t req;
        memset(&req, 0, sizeof(req));
        req.op       = COPROC_FSLOT_OP_OPEN;
        memcpy_P(req.tag, PSTR("USUPERV1"), 8u);
        req.byte_len = fsize;
        req.crc32    = fcrc;
        if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT)) { ok = 0u; }
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_flash_slot_t rsp;
        if (ok && g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) ok = 0u;
        if (ok) {
            memcpy(&rsp, pl, sizeof(rsp));
            if (rsp.status != COPROC_FSLOT_ST_HIT && rsp.status != COPROC_FSLOT_ST_MISS) ok = 0u;
        }
        uint32_t fbase = ok ? rsp.flash_offset : 0ul;
        if (ok && rsp.status == COPROC_FSLOT_ST_MISS) {
            for (uint32_t off = 0ul; off < fsize; off += 256ul) {
                uint16_t n = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
                UosSpiRead(1u, (uint16_t)off, g_io_buf, n);
                if (!cp_flash_write_chunk(fbase + off, g_io_buf, n)) { ok = 0u; break; }
            }
            if (ok) {
                req.op = COPROC_FSLOT_OP_COMMIT;
                if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT)) ok = 0u;
                pl = ucp_avr_rx_payload(&g_rx);
                if (ok && g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) ok = 0u;
                if (ok) {
                    memcpy(&rsp, pl, sizeof(rsp));
                    if (rsp.status != COPROC_FSLOT_ST_COMMITTED && rsp.status != COPROC_FSLOT_ST_HIT) ok = 0u;
                }
            }
        }
        if (ok) {
            g_use_flash_rom = 1u;
            g_flash_page_base = (uint16_t)(fbase >> 12);
        }
    }

    if (ok && !cp_reset_sv_cpu(fsize)) ok = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (!ok) return 0u;
    g_rom_size  = fsize;
    g_rom_crc32 = fcrc;
    strncpy(g_rom_name, fname, 12);
    g_rom_name[12] = '\0';
    return 1u;
}

static uint8_t load_rom_from_sd(const char *fname) {
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    if (pf_open(fname) != FR_OK) {
        spi_restore_fast();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    uint32_t fsize = g_fs.fsize;
    if (fsize < 4096ul || fsize > SV_SD_ROM_MAX) {
        spi_restore_fast();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }

    if (fsize <= SV_ROM_MAX) {
        /* Copy to SPI-RAM Bank 1 (also caches ROM for 2P Host->Client transfer!) */
        uint32_t off = 0ul, crc = 0xFFFFFFFFul;
        uint8_t ok = 1u;
        while (off < fsize) {
            uint16_t want = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
            UINT br = 0u;
            if (pf_read(g_io_buf, want, &br) != FR_OK || br == 0u) { ok = 0u; break; }
            spi_restore_fast();
            UosSpiWrite(1u, (uint16_t)off, g_io_buf, br);
            crc = crc32_update(crc, g_io_buf, br);
            off += br;
        }
        spi_restore_fast();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        if (!ok) return 0u;
        return load_rom_from_spiram(fsize, ~crc, fname);
    }

    /* 128 KiB SD cart: compute CRC32 then stream straight to COPROC_CMD_FLASH_SLOT */
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t ok = 1u;
    while (off < fsize) {
        UINT br = 0u;
        if (pf_read(g_io_buf, 256u, &br) != FR_OK || br == 0u) { ok = 0u; break; }
        crc = crc32_update(crc, g_io_buf, br);
        off += br;
    }
    spi_restore_fast();
    if (!ok) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    uint32_t fcrc = ~crc;

    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(req.tag, PSTR("USUPERV1"), 8u);
    req.byte_len = fsize;
    req.crc32    = fcrc;
    if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT)) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    coproc_rsp_flash_slot_t rsp;
    memcpy(&rsp, pl, sizeof(rsp));
    if (rsp.status != COPROC_FSLOT_ST_HIT && rsp.status != COPROC_FSLOT_ST_MISS) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    uint32_t fbase = rsp.flash_offset;
    if (rsp.status == COPROC_FSLOT_ST_MISS) {
        if (pf_open(fname) != FR_OK) { ok = 0u; }
        off = 0ul;
        while (ok && off < fsize) {
            UINT br = 0u;
            if (pf_read(g_io_buf, 256u, &br) != FR_OK || br == 0u) { ok = 0u; break; }
            spi_restore_fast();
            if (!cp_flash_write_chunk(fbase + off, g_io_buf, br)) { ok = 0u; break; }
            off += br;
        }
        spi_restore_fast();
        if (ok) {
            req.op = COPROC_FSLOT_OP_COMMIT;
            ok = cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT);
        }
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (!ok) return 0u;
    g_use_flash_rom = 1u;
    g_flash_page_base = (uint16_t)(fbase >> 12);
    if (!cp_reset_sv_cpu(fsize)) return 0u;
    g_rom_size = fsize; g_rom_crc32 = fcrc;
    strncpy(g_rom_name, fname, 12); g_rom_name[12] = '\0';
    return 1u;
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || g_sd_count == 0u) return 0u;
    for (uint8_t i = 0u; i < g_sd_count; i++) {
        if (sd_open_safe(g_sd_names[i]) != FR_OK) continue;
        if (g_fs.fsize != want_size) continue;
        uint32_t off = 0ul, crc = 0xFFFFFFFFul;
        uint8_t ok = 1u;
        while (off < want_size) {
            uint16_t want = (want_size - off > 256ul) ? 256u : (uint16_t)(want_size - off);
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, want, &br) != FR_OK || br == 0u) { ok = 0u; break; }
            crc = crc32_update(crc, g_io_buf, br);
            off += br;
        }
        if (ok && (~crc) == want_crc) {
            memcpy(out_name, g_sd_names[i], 13u);
            return 1u;
        }
    }
    return 0u;
}

/* =========================================================================
 * UzeNet Emulator Hub (uzenet-emunet) UMX1 Client ("supervision" Platform)
 * ========================================================================= */
static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t emunet_umx_io(uint8_t op, uint8_t ch, uint8_t param,
                             const void *payload, uint16_t len,
                             coproc_rsp_umx_io_t *out_rsp,
                             const uint8_t **out_data, uint16_t *out_len) {
    uint8_t seq = cp_next_seq();
    coproc_cmd_umx_io_t h = { op, ch, param, 0u };
    uint16_t plen = (uint16_t)(sizeof(h) + len);
    cp_wait_uart_safe(0u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    cp_put(0, COPROC_SYNC_MAGIC);
    cp_put(0, COPROC_CMD_UMX_IO);
    cp_put(0, seq);
    cp_put(0, COPROC_FLAG_NO_CRC);
    cp_put(0, (uint8_t)(plen & 0xFFu));
    cp_put(0, (uint8_t)(plen >> 8));
    const uint8_t *hp = (const uint8_t *)&h;
    for (uint8_t i = 0u; i < sizeof(h); i++) cp_put(0, hp[i]);
    const uint8_t *dp = (const uint8_t *)payload;
    for (uint16_t i = 0u; i < len; i++) cp_put(0, dp[i]);
    if (!cp_wait_rsp(COPROC_RSP_UMX_IO, seq)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t rlen = g_rx.hdr.length;
    if (rlen < sizeof(coproc_rsp_umx_io_t)) return 0u;
    if (out_rsp) memcpy(out_rsp, pl, sizeof(coproc_rsp_umx_io_t));
    if (out_data) *out_data = pl + sizeof(coproc_rsp_umx_io_t);
    if (out_len)  *out_len  = (uint16_t)(rlen - sizeof(coproc_rsp_umx_io_t));
    return 1u;
}
static uint8_t emunet_send(const void *data, uint16_t len) {
    coproc_rsp_umx_io_t rsp;
    return emunet_umx_io(COPROC_UMX_OP_SEND, 0u, UMX_FLAG_UNREL, data, len, &rsp, 0, 0);
}
static uint8_t emunet_poll(coproc_rsp_umx_io_t *rsp, const uint8_t **data, uint16_t *len) {
    if (!emunet_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, 0, 0u, rsp, data, len)) return 0u;
    return (uint8_t)(rsp->status == 0u);
}
static void emunet_leave_room(void) {
    if (g_net_conn && (g_net_room || g_net_state == NET_PLAYING)) {
        uint8_t pkt = EN_C_LEAVE_ROOM;
        (void)emunet_send(&pkt, 1u);
    }
    g_net_state = NET_OFF; g_net_room = 0u; g_net_seat = 0u;
}
static uint8_t emunet_connect(void) {
    if (g_net_conn) return 1u;
    coproc_umx_start_t st;
    st.session_id = EMUNET_SID;
    st.port       = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1;
    st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);

    coproc_rsp_umx_io_t rsp;
    if (!emunet_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, 0, 0)) return 0u;
    uint8_t connected = rsp.connected;
    for (uint8_t f = 0u; f < 180u && !connected; f++) {
        WaitVsync(1u); UosAudioService();
        if (emunet_poll(&rsp, 0, 0) && rsp.connected) connected = 1u;
    }
    if (!connected) return 0u;

    if (!emunet_umx_io(COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0, 0u, &rsp, 0, 0)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t f = 0u; f < 120u && !opened; f++) {
        WaitVsync(1u); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x82u) opened = 1u;
    }
    if (!opened) return 0u;

    /* Send HELLO "supervision" */
    uint8_t hello[13] = { EN_C_HELLO, 11u, 's','u','p','e','r','v','i','s','i','o','n' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 3u && d[0] == EN_S_HELLO_OK) {
            g_net_conn = 1u;
            return 1u;
        }
    }
    return 0u;
}
static uint8_t emunet_fetch_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u;
    uint8_t start = 0u;
    while (g_pub_count < USV_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1]; uint8_t cnt = d[3]; uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < USV_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx = d[pos]; e->size = rd_le32(d + pos + 1u); e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u); e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    start = (uint8_t)(start + cnt); got = 1u; break;
                }
            }
        }
        if (!got || start >= total) break;
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u;
    return 1u;
}
static uint8_t emunet_fetch_rooms(void) {
    if (!emunet_connect()) return 0u;
    g_room_count = 0u;
    uint8_t req[2] = { EN_C_LIST_ROOMS, 1u };
    (void)emunet_send(req, sizeof(req));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 2u && d[0] == EN_S_ROOM_LIST) {
                uint8_t cnt = d[1]; uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < USV_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    uint8_t pbyte = d[pos + 1u];
                    r->id = d[pos];
                    r->started = (uint8_t)((pbyte & 0x80u) ? 1u : 0u);
                    r->players = (uint8_t)(pbyte & 0x7Fu);
                    r->size = rd_le32(d + pos + 2u); r->crc32 = rd_le32(d + pos + 6u);
                    memcpy(r->name, d + pos + 10u, 12u); r->name[12] = '\0';
                    pos = (uint16_t)(pos + 22u);
                }
                if (g_room_sel >= g_room_count) g_room_sel = 0u;
                return 1u;
            }
        }
    }
    return 1u;
}

static void draw_progress_bar(uint8_t y0, uint32_t cur, uint32_t total) {
    uint8_t fill = (total > 0ul) ? (uint8_t)((cur * 140ul) / total) : 0u;
    if (fill > 140u) fill = 140u;
    for (uint8_t ry = 0u; ry < 10u; ry++) {
        memset(g_row_buf, (uint8_t)((COL_BLACK << 4) | COL_BLACK), COLECO_FB_STRIDE);
        for (uint8_t x = 10u; x < 150u; x++) {
            uint8_t col = (ry == 0u || ry == 9u || x == 10u || x == 149u)
                        ? COL_WHITE : ((uint8_t)(x - 10u) < fill ? COL_GREEN : COL_CHARCOAL);
            row_set_px(g_row_buf, x, col);
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static uint8_t emunet_download_public_rom(uint8_t sel) {
    if (sel >= g_pub_count) return 0u;
    const pub_rom_t *rom = &g_pub_roms[sel];
    if (rom->size < 4096ul || rom->size > SV_ROM_MAX) return 0u;

    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("DOWNLOADING .SV:"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(76u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u, bar_div = 0u;
    draw_progress_bar(98u, 0ul, rom->size);
    while (off < rom->size) {
        if (++bar_div >= 4u) { bar_div = 0u; draw_progress_bar(98u, off, rom->size); }
        uint16_t want = (rom->size - off > USV_NET_CHUNK) ? USV_NET_CHUNK : (uint16_t)(rom->size - off);
        uint8_t req[8];
        req[0] = EN_C_GET_ROM; req[1] = rom->idx;
        wr_le32(req + 2u, off); wr_le16(req + 6u, want);
        (void)emunet_send(req, sizeof(req));

        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl > 6u && d[0] == EN_S_ROM_DATA &&
                    d[1] == rom->idx && rd_le32(d + 2u) == off) {
                    uint16_t n = (uint16_t)(dl - 6u);
                    if (off + n > rom->size) n = (uint16_t)(rom->size - off);
                    UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                    crc = crc32_update(crc, d + 6u, n);
                    off += n; got = 1u; retries = 0u; break;
                }
            }
            if (!got) {
                WaitVsync(1u); UosAudioService(); ReadControllers();
                if (ReadJoypad(0) & BTN_B) return 0u;
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    draw_progress_bar(98u, rom->size, rom->size);
    if ((~crc) != rom->crc32) return 0u;
    return load_rom_from_spiram(rom->size, rom->crc32, rom->name);
}

static void enter_game_display(void) {
    fb_draw_lcd_bezel();
    fb_fill_rows(16u, 160u, 0u);
    fb_draw_hud_bar();
    memset(g_dirty_strips, 0, sizeof(g_dirty_strips));
    for (uint8_t s = 4u; s < 44u; s++) g_dirty_strips[s >> 3] |= (uint8_t)(1u << (s & 7u));
    g_scan_strip = 4u;
    g_force_redraw = 1u;
    g_prev_joy0 = ReadJoypad(0);
}

static void net_begin_match(uint8_t seat) {
    g_net_seat = seat;
    g_net_state = (seat == 0xFFu) ? NET_SPECTATING : NET_PLAYING;
    g_net_exec_step = 0u; g_net_send_step = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    (void)load_rom_from_spiram(g_rom_size, g_rom_crc32, g_rom_name);
    if (g_net_state == NET_PLAYING) {
        for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
            uint8_t pkt[5];
            pkt[0] = EN_C_INPUT;
            wr_le16(pkt + 1u, g_net_send_step++);
            wr_le16(pkt + 3u, 0u);
            (void)emunet_send(pkt, sizeof(pkt));
        }
    }
    g_emu_running = 1u;
    enter_game_display();
}

static uint8_t emunet_host_room(void) {
    if (!g_rom_size || g_rom_size > SV_ROM_MAX || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING LINK ROOM.."), COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[21];
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_rom_size);
    wr_le32(req + 5u, g_rom_crc32);
    memset(req + 9u, 0, 12u);
    uint8_t nlen = (uint8_t)strlen(g_rom_name);
    if (nlen > 12u) nlen = 12u;
    memcpy(req + 9u, g_rom_name, nlen);
    (void)emunet_send(req, sizeof(req));

    uint8_t created = 0u;
    for (uint8_t f = 0u; f < 90u && !created; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROOM_JOINED && d[1] == 0u) {
                g_net_room = d[2]; g_net_seat = d[3]; created = 1u; break;
            }
        }
    }
    if (!created) return 0u;

    char msg[22];
    strcpy_P(msg, PSTR("SV LINK ROOM #00"));
    msg[14] = (char)('0' + ((g_net_room / 10u) % 10u));
    msg[15] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(54u, 8u, msg, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_rom_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(90u, 8u, PSTR("WAITING FOR P2..."), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(126u, 8u, PSTR("B:CANCEL"), COL_CYAN, COL_BLACK, 1u, 1u);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_JOINED) {
                fb_draw_text_row(90u, 8u, PSTR("P2 LINKED! SYNC.."), COL_CYAN, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t roff = rd_le32(d + 1u);
                uint16_t rlen = USV_NET_CHUNK;
                if (roff < g_rom_size) {
                    if (roff + rlen > g_rom_size) rlen = (uint16_t)(g_rom_size - roff);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, roff);
                    UosSpiRead(1u, (uint16_t)roff, g_io_buf + 5u, rlen);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + rlen));
                    draw_progress_bar(108u, roff + rlen, g_rom_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                net_begin_match(d[1]);
                return 1u;
            } else if (d[0] == EN_S_PEER_LEFT) {
                fb_draw_text_row(90u, 8u, PSTR("WAITING FOR P2..."), COL_YELLOW, COL_BLACK, 1u, 1u);
            }
        }
    }
}

static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count || !emunet_connect()) return 0u;
    uint8_t rid = g_rooms[list_pos].id;
    uint8_t want_spec = g_rooms[list_pos].started;
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, want_spec ? PSTR("SPECTATING MATCH..") : PSTR("JOINING LINK ROOM.."),
                     COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[2] = { want_spec ? EN_C_SPECTATE_ROOM : EN_C_JOIN_ROOM, rid };
    (void)emunet_send(req, 2u);

    uint8_t joined = 0u;
    uint32_t rsize = 0ul, rcrc = 0ul;
    char rname[13];
    for (uint8_t f = 0u; f < 90u && !joined; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 24u &&
                (d[0] == EN_S_ROOM_JOINED || d[0] == EN_S_SPECTATE_JOINED)) {
                if (d[1] != 0u) return 0u;
                g_net_room = d[2]; g_net_seat = (d[0] == EN_S_SPECTATE_JOINED) ? 0xFFu : d[3];
                rsize = rd_le32(d + 4u); rcrc = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u); rname[12] = '\0';
                joined = 1u; break;
            }
        }
    }
    if (!joined || rsize < 4096ul || rsize > SV_ROM_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_rom_size == rsize && g_rom_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) {
            fb_draw_text_row(78u, 8u, PSTR("MATCH ON SD! LOAD.."), COL_GREEN, COL_BLACK, 1u, 1u);
            have_rom = load_rom_from_sd(match_name);
        }
    }
    if (!have_rom && g_net_seat == 0xFFu) {
        (void)emunet_fetch_roms();
        for (uint8_t i = 0u; i < g_pub_count; i++) {
            if (g_pub_roms[i].size == rsize && g_pub_roms[i].crc32 == rcrc) {
                if (emunet_download_public_rom(i)) { have_rom = 1u; break; }
            }
        }
    }
    if (g_net_seat == 0xFFu) {
        if (!have_rom) { emunet_leave_room(); return 0u; }
        net_begin_match(0xFFu);
        return 1u;
    }

    if (!have_rom) {
        fb_draw_text_row(58u, 8u, PSTR("RX .SV FROM HOST:"), COL_YELLOW, COL_BLACK, 1u, 1u);
        fb_draw_text_row(76u, 8u, rname, COL_WHITE, COL_BLACK, 0u, 1u);
        uint8_t need[2] = { EN_C_ROM_STATUS, 0u };
        (void)emunet_send(need, 2u);

        uint32_t off = 0ul, crc = 0xFFFFFFFFul;
        uint8_t idle_frames = 0u, retries = 0u;
        while (off < rsize) {
            WaitVsync(1u); UosAudioService(); ReadControllers();
            if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            uint8_t got_any = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type != 0x03u || dl < 1u) continue;
                if (d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); return 0u; }
                if (d[0] == EN_S_ROM_CHUNK && dl > 5u && rd_le32(d + 1u) == off) {
                    uint16_t n = (uint16_t)(dl - 5u);
                    if (off + n > rsize) n = (uint16_t)(rsize - off);
                    UosSpiWrite(1u, (uint16_t)off, d + 5u, n);
                    crc = crc32_update(crc, d + 5u, n);
                    off += n;
                    draw_progress_bar(98u, off, rsize);
                    if (off < rsize) {
                        uint8_t ack[5];
                        ack[0] = EN_C_ROM_ACK; wr_le32(ack + 1u, off);
                        (void)emunet_send(ack, sizeof(ack));
                    }
                    got_any = 1u; idle_frames = 0u; retries = 0u;
                }
            }
            if (!got_any && ++idle_frames >= 45u) {
                idle_frames = 0u;
                if (++retries >= 6u) { emunet_leave_room(); return 0u; }
                uint8_t ack[5];
                ack[0] = EN_C_ROM_ACK; wr_le32(ack + 1u, off);
                (void)emunet_send(ack, sizeof(ack));
            }
        }
        if ((~crc) != rcrc) { emunet_leave_room(); return 0u; }
        g_rom_size = rsize; g_rom_crc32 = rcrc;
        strncpy(g_rom_name, rname, 12); g_rom_name[12] = '\0';
    }

    uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u };
    (void)emunet_send(rdy, 2u);
    fb_draw_text_row(116u, 8u, PSTR("LINKED! STARTING.."), COL_GREEN, COL_BLACK, 1u, 1u);
    for (uint8_t f = 0u; f < 180u; f++) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_MATCH_START) {
                net_begin_match(d[1]);
                return 1u;
            }
            if (rsp.ev_type == 0x03u && dl >= 1u && d[0] == EN_S_PEER_LEFT) {
                emunet_leave_room(); return 0u;
            }
        }
    }
    emunet_leave_room();
    return 0u;
}

/* =========================================================================
 * 3-Tab Iconic 1992 Watara Supervision Browser (Slate / Olive / Crimson LED)
 * ========================================================================= */
static void draw_sv_header(void) {
    fb_fill_rows(0u, 22u, COL_CHARCOAL);
    fb_draw_text_row(4u, 6u, PSTR("WATARA SUPERVISION"), COL_WHITE, COL_CHARCOAL, 1u, 1u);
    fb_fill_rows(22u, 2u, 0u);     /* Live LCD lightest shade accent! */
    fb_fill_rows(24u, 2u, 1u);     /* Live LCD light shade accent! */
    fb_fill_rows(26u, 2u, COL_RED);/* Watara crimson stripe */
}

static void draw_browser_ui(void) {
    draw_sv_header();
    fb_fill_rows(28u, 17u, COL_BLUE);

    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[SD]   ") : PSTR(" SD    "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P] ") : PSTR(" NET2P  "), 8);
    fb_draw_text_row(30u, 2u, tabs, COL_YELLOW, COL_BLUE, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_WHITE);

    fb_fill_rows(46u, 114u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        if (g_sd_count == 0u) {
            fb_draw_text_row(66u, 8u, PSTR("NO .SV ROMS ON SD"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(86u, 8u, PSTR("PRESS R FOR PUBLIC"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_sd_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_sd_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_BLUE : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                uint8_t n = 0u;
                while (g_sd_names[idx][n] && n < 12u) { line[2 + n] = g_sd_names[idx][n]; n++; }
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC .SV ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 7u) ? (uint8_t)(g_pub_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_pub_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_BLUE : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                uint8_t n = 0u;
                while (g_pub_roms[idx].name[n] && n < 12u) { line[2 + n] = g_pub_roms[idx].name[n]; n++; }
                uint8_t kb = (uint8_t)((g_pub_roms[idx].size + 1023ul) >> 10);
                line[16] = (kb >= 10u) ? (char)('0' + (kb / 10u)) : ' ';
                line[17] = (char)('0' + (kb % 10u));
                line[18] = 'K';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    } else {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN LINK ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST 2P ROOM"), COL_GREEN, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (row == g_room_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_BLUE : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                line[1] = '#';
                line[2] = (char)('0' + ((g_rooms[row].id / 10u) % 10u));
                line[3] = (char)('0' + (g_rooms[row].id % 10u));
                uint8_t n = 0u;
                while (g_rooms[row].name[n] && n < 12u) { line[5 + n] = g_rooms[row].name[n]; n++; }
                if (g_rooms[row].started) {
                    line[18] = 'L'; line[19] = 'I'; line[20] = 'V'; line[21] = 'E';
                    if (!sel) fg = COL_CYAN;
                } else {
                    line[18] = (char)('0' + g_rooms[row].players);
                    line[19] = '/';
                    line[20] = '2';
                }
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    }

    fb_fill_rows(160u, 1u, COL_RED);
    fb_fill_rows(161u, 31u, COL_CHARCOAL);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(161u, 4u, PSTR("A:JOIN X:HOST Y:REFR"), COL_GREEN, COL_CHARCOAL, 1u, 1u);
    } else {
        fb_draw_text_row(161u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_CHARCOAL, 1u, 1u);
    }
    fb_draw_text_row(177u, 4u, PSTR("6502 4MHZ 160X160LCD"), COL_WHITE, COL_CHARCOAL, 1u, 1u);
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC || tab == TAB_NETPLAY) {
        fb_fill_rows(46u, 114u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("CONNECTING UZENET.."), COL_CYAN, COL_BLACK, 1u, 1u);
        if (tab == TAB_PUBLIC) (void)emunet_fetch_roms();
        else                   (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void sv_drain_async(void);

static void run_sd_browser(void) {
    sv_drain_async();
    emunet_leave_room();
    g_emu_running = 0u;
    g_hud_toast = 0u;
    g_hud_toast_tmr = 0u;
    sd_scan_roms();
    if (g_sd_count == 0u && g_menu_tab == TAB_SD) {
        draw_browser_ui();
        browser_enter_tab(TAB_PUBLIC);
    } else {
        draw_browser_ui();
    }
    g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        uint16_t j = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(j & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j;
        if (!pressed) continue;

        if (pressed & BTN_SELECT) {
            g_lcd_pal = (uint8_t)((g_lcd_pal + 1u) & 3u);
            sv_video_set_lcd_palette(g_lcd_pal);
            draw_browser_ui();
            continue;
        }
        if (pressed & BTN_SL) {
            browser_enter_tab((g_menu_tab == 0u) ? TAB_NETPLAY : (uint8_t)(g_menu_tab - 1u));
            continue;
        }
        if (pressed & BTN_SR) {
            browser_enter_tab((g_menu_tab >= TAB_NETPLAY) ? TAB_SD : (uint8_t)(g_menu_tab + 1u));
            continue;
        }

        if (g_menu_tab == TAB_SD) {
            if ((pressed & BTN_UP) && g_sd_count > 1u) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_sd_count > 1u) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_sd_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(46u, 114u, COL_BLACK);
                fb_draw_text_row(70u, 8u, PSTR("LOADING .SV ROM..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                fb_draw_text_row(88u, 8u, g_sd_names[g_sd_sel], COL_WHITE, COL_BLACK, 0u, 1u);
                if (load_rom_from_sd(g_sd_names[g_sd_sel])) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                    } else {
                        g_emu_running = 1u; enter_game_display(); return;
                    }
                } else {
                    fb_draw_text_row(108u, 8u, PSTR("LOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                    WaitVsync(45u); draw_browser_ui();
                }
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if (pressed & BTN_Y) {
                g_net_conn = 0u; browser_enter_tab(TAB_PUBLIC);
            } else if ((pressed & BTN_UP) && g_pub_count > 1u) {
                g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_pub_count > 1u) {
                g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_pub_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                if (emunet_download_public_rom(g_pub_sel)) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                    } else {
                        g_emu_running = 1u; enter_game_display(); return;
                    }
                } else {
                    fb_draw_text_row(120u, 8u, PSTR("DOWNLOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                    WaitVsync(45u); draw_browser_ui();
                }
            }
        } else {
            if (pressed & BTN_Y) {
                browser_enter_tab(TAB_NETPLAY);
            } else if ((pressed & BTN_UP) && g_room_count > 1u) {
                g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_room_count > 1u) {
                g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count);
                draw_browser_ui();
            } else if (pressed & BTN_X) {
                if (g_rom_size > 0ul && emunet_host_room()) return;
                if (g_rom_size == 0ul) browser_enter_tab(g_sd_count ? TAB_SD : TAB_PUBLIC);
                else draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & BTN_B) && g_rom_size > 0ul) {
            g_emu_running = 1u; enter_game_display(); return;
        }
    }
}

/* =========================================================================
 * Supervision Pad Encoding, Frame Step & 1:1 160x160 DIRTY_RLE Streaming
 * ========================================================================= */
/* Active-high Watara Supervision controller byte:
 *   b0=R, b1=L, b2=D, b3=U, b4=B, b5=A, b6=SEL, b7=START */
static uint8_t encode_sv_pad(uint16_t j) {
    uint8_t p = 0u;
    if (j & BTN_RIGHT)       p |= 0x01u;
    if (j & BTN_LEFT)        p |= 0x02u;
    if (j & BTN_DOWN)        p |= 0x04u;
    if (j & BTN_UP)          p |= 0x08u;
    if (j & BTN_B)           p |= 0x10u;
    if (j & (BTN_A | BTN_Y)) p |= 0x20u;
    if (j & BTN_START)       p |= 0x80u;
    return p;
}

static uint8_t cp_uart_safe_for_strip(void) {
    if (g_video_off) return 1u;
    uint8_t ph = sync_phase;
    uint8_t sp = sync_pulse;
    return (uint8_t)(ph != 2u || sp <= 24u || sp >= 235u);
}

static void sv_merge_cpu_status(const uint8_t *pl, uint16_t plen) {
    if (plen >= sizeof(coproc_rsp_cpu_result_t) + 16u) {
        const uint8_t *st = pl + sizeof(coproc_rsp_cpu_result_t);
        for (uint8_t i = 0u; i < 6u; i++) {
            g_dirty_strips[i] |= st[4u + i];
        }
        /* Clamp strictly to LCD strips 4..43 so Watara bezel stays intact */
        g_dirty_strips[0] &= 0xF0u;
        g_dirty_strips[5] &= 0x0Fu;
    }
}

static void sv_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    if (cp_send_cmd(COPROC_CMD_ASYNC_POLL, 0, 0u, COPROC_RSP_CPU_RESULT)) {
        sv_merge_cpu_status(ucp_avr_rx_payload(&g_rx), g_rx.hdr.length);
    }
}

static void sv_decode_batch_strips(const uint8_t *pl, uint16_t plen,
                                   uint8_t strips_sent, uint8_t strip_lines) {
    uint16_t pos = 0u;
    uint16_t mbytes = (uint16_t)((strip_lines + 7u) >> 3);
    for (uint8_t si = 0u; si < strips_sent && pos + 4u <= plen; si++) {
        uint8_t sidx = pl[pos];
        uint8_t lc   = pl[pos + 1u];
        uint16_t slen = (uint16_t)pl[pos + 2u] | ((uint16_t)pl[pos + 3u] << 8);
        pos = (uint16_t)(pos + 4u);
        uint16_t next_pos = (uint16_t)(pos + slen);
        if (next_pos > plen) break;
        if (lc > strip_lines) lc = strip_lines;
        if (pos + mbytes > next_pos) { pos = next_pos; continue; }
        const uint8_t *dmask = pl + pos;
        uint16_t sp = (uint16_t)(pos + mbytes);
        uint16_t y0 = (uint16_t)sidx * (uint16_t)strip_lines;
        for (uint8_t i = 0u; i < lc; i++) {
            if (!(dmask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
            uint8_t out_x = 0u;
            while (sp < next_pos) {
                uint8_t ctrl = pl[sp++];
                if (ctrl == COPROC_RLE_EOL) break;
                if (ctrl & 0x80u) {
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                    if (sp >= next_pos) break;
                    uint8_t v = pl[sp++];
                    while (run-- && out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && sp < next_pos) {
                        uint8_t v = pl[sp++];
                        if (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                    }
                }
            }
            while (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = 0u;
            if (y0 + i >= 16u && y0 + i < 176u) fb_write_row((uint16_t)(y0 + i), g_row_buf);
        }
        pos = next_pos;
    }
}

static void sv_fire_next_frame(uint8_t p1, uint8_t p2) {
    uint8_t hin[8];
    hin[0] = (uint8_t)(~p1);
    hin[1] = (uint8_t)(~p2);
    hin[2] = (uint8_t)((g_force_redraw ? 1u : 0u) | (g_net_state != NET_OFF ? 2u : 0u));
    hin[3] = 0u; hin[4] = 0u; hin[5] = 0u; hin[6] = 0u; hin[7] = 0u;
    g_force_redraw = 0u;

    /* TX-only: upload 8-byte pad state (NO_ACK) + launch 6502 CPU_STEP under DEFER_RSP! */
    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, SV_IO_VM_host_in,
                                SV_IO_VM_DATA_BYTES, hin, 8u, 0u);

    coproc_cmd_cpu_step_t cs = { SV_FRAME_CYC, SV_IO_VM_host_status, 16u };
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, seq,
                     (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP),
                     &cs, sizeof(cs), cp_put, 0);
    g_async_inflight = 1u;
}

static void sv_vblank_exchange(uint8_t p1, uint8_t p2) {
    /* Always clamp dirty mask to LCD area (strips 4..43) so bezel stays untouched */
    g_dirty_strips[0] &= 0xF0u;
    g_dirty_strips[5] &= 0x0Fu;

    if (g_has_wave2) {
        volatile uint8_t *abank = UosAudioBeginExternalFill();
        coproc_cmd_frame_sync_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.audio_samples = UOS_AUDIO_BANK_SAMPLES;
        fs.audio_fmt     = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        fs.strip_lines   = 4u;
        fs.pack_mode     = COPROC_FB_PACK_DIRTY_RLE;
        fs.start_strip   = g_scan_strip;
        fs.max_bytes     = 264u;
        fs.flags         = 0u; /* Use explicit LCD-clamped dirty_mask */
        if (g_async_inflight) fs.flags |= COPROC_FSYNC_INCLUDE_ASYNC;
        if (abank && g_apu_ready) fs.flags |= COPROC_FSYNC_INCLUDE_AUDIO;
        memcpy(fs.dirty_mask, g_dirty_strips, 6u);

        uint8_t got_sync = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC);
        uint16_t plen = got_sync ? g_rx.hdr.length : 0u;

        if (got_sync) g_async_inflight = 0u;
        sv_fire_next_frame(p1, p2);

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)sizeof(rsp);
            if (rsp.async_ready && off + rsp.async_bytes <= plen &&
                rsp.async_op == COPROC_RSP_CPU_RESULT) {
                sv_merge_cpu_status(pl + off, rsp.async_bytes);
            }
            off = (uint16_t)(off + rsp.async_bytes);
            if (abank && rsp.audio_bytes > 0u && off + rsp.audio_bytes <= plen) {
                adpcm4_decode_buf(abank, UOS_AUDIO_BANK_SAMPLES, pl + off, rsp.audio_bytes);
                UosAudioCommitExternalFill();
            }
            off = (uint16_t)(off + rsp.audio_bytes);
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
            g_scan_strip = (rsp.next_strip < 4u || rsp.next_strip >= 44u) ? 4u : rsp.next_strip;
            if (rsp.strips_sent > 0u && off < plen) {
                sv_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                       rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback: ASYNC_POLL + APU_RENDER + FB_READ_DIRTY_BATCH + DEFER_RSP */
    sv_drain_async();
    UosAudioService();
    uint8_t got_b = 0u;
    if (cp_uart_safe_for_strip()) {
        coproc_cmd_fb_read_dirty_batch_t br;
        memset(&br, 0, sizeof(br));
        br.strip_lines = 4u;
        br.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        br.max_bytes   = 240u;
        br.start_strip = g_scan_strip;
        br.flags       = 0u;
        memcpy(br.dirty_mask, g_dirty_strips, 6u);
        got_b = cp_send_cmd(COPROC_CMD_FB_READ_DIRTY_BATCH, &br, sizeof(br), COPROC_RSP_FB_BATCH);
    }
    uint16_t bplen = got_b ? g_rx.hdr.length : 0u;
    sv_fire_next_frame(p1, p2);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        g_scan_strip = (rsp.next_strip < 4u || rsp.next_strip >= 44u) ? 4u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            sv_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                   rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void sv_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    sv_drain_async();
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_SLOT : COPROC_SNAP_OP_SAVE_SLOT;
    sn.dst_slot  = SLOT_SNAP;
    sn.slot_mask = (uint16_t)((1u << SLOT_VM_DATA) | (1u << SLOT_RAM));
    sn.max_bytes = 8192u;
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) g_snap_saved = 1u;
                else g_force_redraw = 1u;
                g_hud_toast = is_load ? 2u : 1u;
                g_hud_toast_tmr = 90u;
                fb_draw_hud_bar();
            }
        }
    }
}

/* =========================================================================
 * Entry Point
 * ========================================================================= */
int main(void) {
    DDRC = 0xFFu; PORTC = 0x00u;

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    spi_restore_fast();
    SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);

    UosSpiInit();
    InitializeVideoMode();
    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);

    fb_fill_rows(0u, 208u, COL_CHARCOAL);
    draw_sv_header();
    fb_draw_text_row(40u, 8u, PSTR("6502 4MHZ 160X160"), COL_CYAN, COL_CHARCOAL, 1u, 1u);
    fb_draw_text_row(70u, 8u, PSTR("MOUNTING SD CARD..."), COL_YELLOW, COL_CHARCOAL, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_CHARCOAL, 1u, 1u);

    if (!usv_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(92u, 8u, err, COL_RED, COL_CHARCOAL, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    for (;;) {
        WaitVsync(1u);
        ReadControllers();
        uint16_t j0 = ReadJoypad(0);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (pressed0 & BTN_X) {
            run_sd_browser();
            continue;
        }
        if (pressed0 & BTN_SELECT) {
            if (j0 & BTN_SL) {
                sv_quick_snap(0u); /* L + SELECT = Quick-Save State */
            } else if (j0 & BTN_SR) {
                sv_quick_snap(1u); /* R + SELECT = Quick-Load State */
            } else {
                g_lcd_pal = (uint8_t)((g_lcd_pal + 1u) & 3u);
                sv_video_set_lcd_palette(g_lcd_pal);
                fb_draw_lcd_bezel();
                fb_draw_hud_bar();
            }
        }
        if (g_hud_toast_tmr > 0u && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            fb_draw_hud_bar();
        }

        uint8_t my_pad = encode_sv_pad(j0);
        uint8_t p1_pad = my_pad;
        uint8_t p2_pad = encode_sv_pad(ReadJoypad(1));

        if (g_net_state == NET_PLAYING || g_net_state == NET_SPECTATING) {
            uint8_t slot = (uint8_t)(g_net_exec_step & (NET_RING_SIZE - 1u));
            uint16_t wait_frames = 0u;
            uint8_t resend_cnt = 0u;
            for (;;) {
                coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
                while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                    if (rsp.ev_type != 0x03u || dl < 1u) continue;
                    if (d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
                    if (d[0] == EN_S_STEP_INPUTS && dl >= 7u) {
                        uint16_t st = rd_le16(d + 1u);
                        if ((uint16_t)(st - g_net_exec_step) < NET_RING_SIZE) {
                            uint8_t si = (uint8_t)(st & (NET_RING_SIZE - 1u));
                            g_net_ring[si].step = st; g_net_ring[si].p1 = rd_le16(d + 3u);
                            g_net_ring[si].p2 = rd_le16(d + 5u); g_net_ring[si].valid = 1u;
                        }
                    }
                }
                if (g_net_ring[slot].valid && g_net_ring[slot].step == g_net_exec_step) break;
                WaitVsync(1u); UosAudioService(); ReadControllers();
                uint16_t cj = ReadJoypad(0);
                if ((cj & BTN_X) && !(g_prev_joy0 & BTN_X)) {
                    g_prev_joy0 = cj; run_sd_browser(); goto next_frame;
                }
                g_prev_joy0 = cj;
                if (g_net_state == NET_PLAYING && ++resend_cnt >= 15u) {
                    resend_cnt = 0u;
                    uint8_t rp[5];
                    rp[0] = EN_C_INPUT; wr_le16(rp + 1u, g_net_exec_step); wr_le16(rp + 3u, (uint16_t)my_pad);
                    (void)emunet_send(rp, sizeof(rp));
                }
                if (++wait_frames >= 600u) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
            }
            p1_pad = (uint8_t)(g_net_ring[slot].p1 & 0xFFu);
            p2_pad = (uint8_t)(g_net_ring[slot].p2 & 0xFFu);
            g_net_ring[slot].valid = 0u;
            g_net_exec_step++;

            if (g_net_state == NET_PLAYING) {
                uint8_t pkt[5];
                pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, (uint16_t)my_pad);
                (void)emunet_send(pkt, sizeof(pkt));
            }
        }

        /* Single-VBLANK pipelined exchange: FRAME_SYNC RX -> immediate DEFER_RSP 6502 TX -> SPI-RAM decode */
        sv_vblank_exchange(p1_pad, p2_pad);

    next_frame:;
    }
}
