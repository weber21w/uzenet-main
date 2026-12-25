/*
 * UChannelF — Fairchild Channel F (1976) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Zero Channel-F-specific firmware or WASM hardcoding — built 100% on generic primitives:
 *   - CPU & Hardware (channelf_vm.c, vmcc, COPROC_CMD_VM_STEP):
 *       * Complete Fairchild F8 (3850 + 3851/3853) CPU: all 256 opcodes, 64-byte
 *         scratchpad RAM, ISAR octal indexing, PC0/PC1/DC0/DC1, inverted Sign W, BCD
 *       * Clean-room 2 KiB F8 BIOS ($0000-$07FF) + up to 8 KiB .CHF Cartridge ($0800-$27FF)
 *         + 2 KiB Cart Static RAM ($2800-$2FFF)
 *       * 128x64 2bpp VRAM with per-row columns 125/126 8-color palette switching,
 *         cropped 120x64 -> 160x192 (4:3 horizontal, 3x vertical) via COPROC_FB_OP_SPRITE
 *       * 3-tone Channel F audio (1000 / 500 / 120 Hz) -> 15,734 Hz FAST16 4-bit ADPCM
 *       * 2-Player 8-way JetStik Hand Controllers (Port 1 & Port 4) + Console Buttons (Port 0)
 *   - Networking: 3-tab [SD]/[PUBLIC]/[NET2P] browser on uzenet-emunet ("channelf")
 *                 with Host->Client .CHF transfer & 2P JetStik lockstep netplay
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
#include "channelf_vm_gen.h"
#include "cf_bios_gen.h"

#define COLECO_FB_WIDTH   160u
#define COLECO_FB_HEIGHT  192u
#define COLECO_HUD_TOP    192u
#define COLECO_HUD_LINES  16u

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;

/* Fairchild Channel F 8-Color Hardware Palette (0..7) + 1976 Woodgrain UI (8..15) */
#define COL_BLACK    0u
#define COL_WHITE    1u
#define COL_RED      2u
#define COL_BLUE     3u
#define COL_GREEN    4u
#define COL_LTGRN    5u
#define COL_LTBLU    6u
#define COL_LTGRAY   7u
#define COL_WALNUT   8u
#define COL_BRASS    9u
#define COL_CHARCOAL 10u
#define COL_YELLOW   11u
#define COL_SIGRED   12u
#define COL_EMERALD  13u
#define COL_CYAN     14u
#define COL_ROYAL    15u

/* Arena slots */
#define SLOT_VM_CODE  0u
#define SLOT_VM_DATA  1u  /* Holds 12K F8 Mem (BIOS+Cart+RAM) + 1.9K 2bpp VRAM + VM state (~15.0 KiB) */
#define SLOT_SNAP     2u  /* Wave 2 STATE_SNAP quick-save/load slot */

#define CF_ROM_MIN     2048ul
#define CF_ROM_MAX     8192ul
#define UCF_RX_CAP     640u
#define UCF_MAX_ROMS   16u
#define UCF_MAX_PUB    16u
#define UCF_MAX_ROOMS  8u
#define UCF_NET_CHUNK  192u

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

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF        0u
#define NET_PLAYING    2u
#define NET_SPECTATING 3u
#define NET_LEAD_STEPS 2u
#define NET_RING_SIZE  16u

static const uint8_t hud_font5x7[96][5] PROGMEM = {
#include "font5x7.inc"
};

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

/* Coprocessor & Video Buffers */
static uint8_t      g_rx_buf[UCF_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t      g_seq = 1u;
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_io_buf[256];

/* Emulator State */
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_snap_saved = 0u;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_init_err = 0u;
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
static pub_rom_t  g_pub_roms[UCF_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UCF_MAX_ROOMS];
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
static char    g_sd_names[UCF_MAX_ROMS][13];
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
static uint8_t cp_uart_safe_for_strip(void) {
    if (g_video_off) return 1u;
    uint8_t ph = sync_phase;
    uint8_t sp = sync_pulse;
    return (uint8_t)(ph != 2u || sp <= 24u || sp >= 235u);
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

    cp_wait_uart_safe(0u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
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

/* =========================================================================
 * 15,734 Hz FAST16 4-bit ADPCM Audio Service
 * ========================================================================= */
static uint8_t adpcm4_step(uint8_t nib) {
    uint8_t st = g_adpcm_state;
    uint8_t step = pgm_read_byte(&k_adpcm4_steps[st]);
    uint8_t mag = (uint8_t)(nib & 7u);
    int16_t delta = (int16_t)((((uint16_t)mag * 2u + 1u) * step) >> 3);
    if (nib & 8u) delta = -delta;
    int16_t v = (int16_t)g_adpcm_accum + delta;
    if (v < 0) v = 0; else if (v > 255) v = 255;
    g_adpcm_accum = (uint8_t)v;
    int8_t ns = (int8_t)st + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (ns < 0) ns = 0; else if (ns > 15) ns = 15;
    g_adpcm_state = (uint8_t)ns;
    return g_adpcm_accum;
}
static void adpcm4_decode_buf(volatile uint8_t *dst, uint16_t samples,
                              const uint8_t *ad, uint16_t avail) {
    uint16_t out_i = 0u;
    for (uint16_t bi = 0u; bi < avail && out_i < samples; bi++) {
        uint8_t b = ad[bi];
        dst[out_i++] = adpcm4_step((uint8_t)(b & 0x0Fu));
        if (out_i < samples) dst[out_i++] = adpcm4_step((uint8_t)(b >> 4));
    }
    while (out_i < samples) dst[out_i++] = g_adpcm_accum;
}
void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_emu_running) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    coproc_cmd_apu_render_t req = { samples, 0u, 0u };
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &req, sizeof(req), COPROC_RSP_APU_PCM)) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    adpcm4_decode_buf(dst, samples, pl + sizeof(coproc_rsp_apu_pcm_t),
                      (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t)));
}

/* =========================================================================
 * SPI-RAM Framebuffer Drawing Helpers (160x208, 4bpp packed)
 * ========================================================================= */
static void fb_write_row(uint16_t y, const uint8_t *row80) {
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row80, COLECO_FB_STRIDE);
}
static void fb_fill_rows(uint16_t y0, uint16_t count, uint8_t col) {
    uint8_t p = (uint8_t)((col << 4) | (col & 0x0Fu));
    memset(g_row_buf, p, COLECO_FB_STRIDE);
    for (uint16_t i = 0u; i < count; i++) fb_write_row((uint16_t)(y0 + i), g_row_buf);
}
static void row_set_px(uint8_t *row, uint8_t x, uint8_t col) {
    if (x >= COLECO_FB_WIDTH) return;
    uint8_t bi = (uint8_t)(x >> 1);
    if (x & 1u) row[bi] = (uint8_t)((row[bi] & 0xF0u) | (col & 0x0Fu));
    else        row[bi] = (uint8_t)((row[bi] & 0x0Fu) | (col << 4));
}
static void fb_draw_text_row(uint16_t y0, uint8_t x0, const char *str,
                             uint8_t fg, uint8_t bg, uint8_t is_pgm, uint8_t scale_y) {
    uint8_t bg2 = (uint8_t)((bg << 4) | (bg & 0x0Fu));
    for (uint8_t gr = 0u; gr < 7u; gr++) {
        memset(g_row_buf, bg2, COLECO_FB_STRIDE);
        uint8_t cx = x0;
        for (uint8_t idx = 0u; idx < 26u; idx++) {
            char ch = is_pgm ? (char)pgm_read_byte(str + idx) : str[idx];
            if (!ch) break;
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
            uint8_t gi = (ch >= 32) ? (uint8_t)(ch - 32) : 0u;
            const uint8_t *glyph = hud_font5x7[gi];
            for (uint8_t gx = 0u; gx < 5u; gx++) {
                uint8_t bits = pgm_read_byte(glyph + gx);
                if (bits & (uint8_t)(1u << gr)) row_set_px(g_row_buf, (uint8_t)(cx + gx), fg);
            }
            cx = (uint8_t)(cx + 6u);
            if (cx + 5u >= COLECO_FB_WIDTH) break;
        }
        if (scale_y) {
            fb_write_row((uint16_t)(y0 + gr * 2u), g_row_buf);
            fb_write_row((uint16_t)(y0 + gr * 2u + 1u), g_row_buf);
        } else {
            fb_write_row((uint16_t)(y0 + gr), g_row_buf);
        }
    }
}
static void draw_cf_header(void) {
    fb_fill_rows(0u, 22u, COL_WALNUT);
    fb_draw_text_row(4u, 22u, PSTR("FAIRCHILD CHANNEL F"), COL_WHITE, COL_WALNUT, 1u, 1u);
    fb_fill_rows(22u, 2u, COL_BRASS);
    fb_fill_rows(24u, 2u, COL_SIGRED);
    fb_fill_rows(26u, 2u, COL_CHARCOAL);
}
static void fb_draw_hud_bar(void) {
    uint8_t sep = (g_net_state == NET_PLAYING) ? COL_EMERALD
                : (g_net_state == NET_SPECTATING) ? COL_CYAN : COL_BRASS;
    fb_fill_rows(COLECO_HUD_TOP, 2u, sep);
    char line[27];
    memset(line, ' ', 26); line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        line[0] = '2'; line[1] = 'P'; line[2] = (char)('1' + g_net_seat);
    } else if (g_net_state == NET_SPECTATING) {
        line[0] = 'S'; line[1] = 'P'; line[2] = 'C';
    } else {
        line[0] = 'C'; line[1] = 'H'; line[2] = 'F';
    }
    const char *src = g_rom_name[0] ? g_rom_name : "CHANNEL F";
    for (uint8_t i = 0u; i < 13u && src[i]; i++) line[4u + i] = src[i];
    const char *hint = (g_hud_toast == 1u) ? "SAVED!"
                     : (g_hud_toast == 2u) ? "LOADED"
                     : (g_emu_running ? "X:MENU" : "A:GO L/R");
    uint8_t hlen = (uint8_t)strlen(hint);
    uint8_t hpos = (uint8_t)(26u - hlen);
    for (uint8_t i = 0u; i < hlen; i++) line[hpos + i] = hint[i];

    uint8_t bg2 = (uint8_t)((COL_WALNUT << 4) | COL_WALNUT);
    for (uint8_t gr = 0u; gr < 7u; gr++) {
        memset(g_row_buf, bg2, COLECO_FB_STRIDE);
        for (uint8_t idx = 0u; idx < 26u; idx++) {
            char ch = line[idx];
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
            uint8_t gi = (ch >= 32) ? (uint8_t)(ch - 32) : 0u;
            const uint8_t *glyph = hud_font5x7[gi];
            uint8_t fg = (idx < 3u) ? COL_YELLOW : (idx >= hpos ? COL_CYAN : COL_WHITE);
            uint8_t cx = (uint8_t)(2u + idx * 6u);
            for (uint8_t gx = 0u; gx < 5u; gx++) {
                uint8_t bits = pgm_read_byte(glyph + gx);
                if (bits & (uint8_t)(1u << gr)) row_set_px(g_row_buf, (uint8_t)(cx + gx), fg);
            }
        }
        fb_write_row((uint16_t)(COLECO_HUD_TOP + 2u + gr * 2u), g_row_buf);
        fb_write_row((uint16_t)(COLECO_HUD_TOP + 3u + gr * 2u), g_row_buf);
    }
}

/* =========================================================================
 * SD Card Helpers & Strict .CHF / Validated 0x55-Magic .BIN Filter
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
static uint8_t cf_ext_kind(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    if (str_ieq_P(dot, PSTR(".CHF"))) return 2u; /* Dedicated Fairchild Channel F extension */
    if (str_ieq_P(dot, PSTR(".BIN"))) return 1u; /* Generic .BIN: require 0x55 cartridge header */
    return 0u;
}
static uint8_t cf_bin_looks_valid(const char *name) {
    if (pf_open(name) != FR_OK) return 0u;
    if (g_fs.fsize < CF_ROM_MIN || g_fs.fsize > CF_ROM_MAX) return 0u;
    UINT br = 0u;
    if (pf_read(g_io_buf, 16u, &br) != FR_OK || br < 2u) return 0u;
    /* All Fairchild Channel F cartridges start with 0x55 at $0800 */
    return (g_io_buf[0] == 0x55u) ? 1u : 0u;
}
static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uint8_t cand_kind[UCF_MAX_ROMS];
    uint8_t cand_cnt = 0u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (cand_cnt < UCF_MAX_ROMS) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (fno.fsize < CF_ROM_MIN || fno.fsize > CF_ROM_MAX) continue;
            uint8_t kind = cf_ext_kind(fno.fname);
            if (kind == 0u) continue;
            strncpy(g_sd_names[cand_cnt], fno.fname, 12);
            g_sd_names[cand_cnt][12] = '\0';
            cand_kind[cand_cnt] = kind;
            cand_cnt++;
        }
    }
    /* Second pass: validate generic .BIN candidates AFTER pf_readdir() completes */
    for (uint8_t i = 0u; i < cand_cnt; i++) {
        if (cand_kind[i] == 1u && !cf_bin_looks_valid(g_sd_names[i])) continue;
        if (g_sd_count != i) memcpy(g_sd_names[g_sd_count], g_sd_names[i], 13u);
        g_sd_count++;
    }
    spi_restore_fast();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
}

/* =========================================================================
 * Coprocessor Init, F8 VM Upload & Phased COPROC_CMD_VM_STEP Execution
 * ========================================================================= */
static void cf_merge_vm_status(const uint8_t *pl, uint16_t plen) {
    if (plen >= sizeof(coproc_rsp_vm_result_t) + 16u) {
        const uint8_t *st = pl + sizeof(coproc_rsp_vm_result_t);
        for (uint8_t i = 0u; i < 6u; i++) {
            g_dirty_strips[i] |= st[4u + i];
        }
    }
}
static void cf_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    if (cp_send_cmd(COPROC_CMD_ASYNC_POLL, 0, 0u, COPROC_RSP_VM_RESULT)) {
        cf_merge_vm_status(ucp_avr_rx_payload(&g_rx), g_rx.hdr.length);
    }
}
static uint8_t cf_vm_step_flags(uint8_t p1, uint8_t p2, uint8_t ctl,
                                uint8_t capture_status, uint8_t defer) {
    struct {
        coproc_cmd_vm_step_t st;
        uint8_t              hin[8];
    } pkt;
    pkt.st.fuel_limit = 65535u;
    pkt.st.in_offset  = CF_VM_host_in;
    pkt.st.in_bytes   = 8u;
    pkt.st.out_offset = CF_VM_host_status;
    pkt.st.out_bytes  = capture_status ? 16u : 0u;
    pkt.st.reset_pc   = 1u;
    pkt.st.reserved   = 0u;
    pkt.hin[0] = p1;
    pkt.hin[1] = p2;
    pkt.hin[2] = ctl;
    pkt.hin[3] = 0u;
    pkt.hin[4] = 0u; pkt.hin[5] = 0u; pkt.hin[6] = 0u; pkt.hin[7] = 0u;

    if (defer) {
        uint8_t seq = cp_next_seq();
        ucp_avr_tx_frame(COPROC_CMD_VM_STEP, seq,
                         (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP),
                         &pkt, sizeof(pkt), cp_put, 0);
        g_async_inflight = 1u;
        return 1u;
    }
    if (!cp_send_cmd(COPROC_CMD_VM_STEP, &pkt, sizeof(pkt), COPROC_RSP_VM_RESULT)) return 0u;
    if (capture_status) cf_merge_vm_status(ucp_avr_rx_payload(&g_rx), g_rx.hdr.length);
    return 1u;
}
static uint8_t cf_vm_step_phase(uint8_t p1, uint8_t p2, uint8_t ctl,
                                uint8_t ph, uint8_t capture_status) {
    (void)ph;
    cf_drain_async();
    return cf_vm_step_flags(p1, p2, ctl, capture_status, 0u);
}

static uint8_t cp_upload_cf_vm(void) {
    /* 1. Upload Fairchild F8 + Channel F VM bytecode into SLOT_VM_CODE */
    for (uint16_t off = 0u; off < CF_VM_CODE_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (CF_VM_CODE_BYTES - off > 256u) ? 256u : (uint16_t)(CF_VM_CODE_BYTES - off);
        for (uint16_t i = 0u; i < chunk; i++) {
            g_io_buf[i] = pgm_read_byte(&cf_vm_code[off + i]);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   CF_VM_CODE_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    /* 2. Zero-initialize SLOT_VM_DATA (21,652 B) */
    memset(g_io_buf, 0, sizeof(g_io_buf));
    for (uint16_t off = 0u; off < CF_VM_DATA_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (CF_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(CF_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off,
                                   CF_VM_DATA_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    /* 3. Upload clean-room Fairchild F8 BIOS ($0000-$07FF) into CF_VM_cf_mem */
    for (uint16_t off = 0u; off < CF_BIOS_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (CF_BIOS_BYTES - off > 256u) ? 256u : (uint16_t)(CF_BIOS_BYTES - off);
        for (uint16_t i = 0u; i < chunk; i++) {
            g_io_buf[i] = pgm_read_byte(&cf_bios_rom[off + i]);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                   (uint16_t)(CF_VM_cf_mem + off),
                                   CF_VM_DATA_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    /* 4. Bind generic RISC VM to SLOT_VM_CODE / SLOT_VM_DATA */
    {
        coproc_cmd_vm_config_t vc;
        vc.code_slot = SLOT_VM_CODE;
        vc.data_slot = SLOT_VM_DATA;
        vc.entry_pc  = CF_VM_ENTRY_main;
        vc.stack_top = CF_VM_STACK_TOP;
        vc.reserved  = 0u;
        if (!cp_send_cmd(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc), COPROC_RSP_ACK)) return 0u;
    }
    return 1u;
}

static uint8_t cp_reset_cf_vm(void) {
    /* 1-shot VM reset phase (ctl bit 6 = 0x40 resets F8 CPU, VRAM, row hashes & APU) */
    if (!cf_vm_step_phase(0u, 0u, 0x40u, 0u, 0u)) return 0u;

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_force_redraw = 0u;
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

static uint8_t ucf_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UCF_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    ucp_boot_release_pins();
    ucp_boot_uart_break();
    ucp_boot_set_uart(185u, 0u); /* 9600 baud */

    /* Only 28.8 KiB arena needed — fits in 32K/48K/64K with Wi-Fi active! */
    if (!cp_try_open(49152u, 0u)) {
        if (!cp_try_open(32768u, 0u)) {
            if (!cp_try_open(32768u, COPROC_OPEN_FLAG_BORROW_NET)) {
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
        ac.num_voices = 1u;
        ac.out_rate   = 15734u;
        ac.synth_rate = 15734u;
        ac.tick_hz    = 60u;
        ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.master_vol = 230u;
        ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;
    }

    if (!cp_upload_cf_vm()) {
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
 * IEEE CRC32 & Arena Cartridge Loader ($0800-$27FF ROM + $2800-$2FFF RAM)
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
    if (fsize < CF_ROM_MIN || fsize > CF_ROM_MAX) return 0u;
    uint16_t rsz = (uint16_t)fsize;

    /* Upload cartridge into $0800-$27FF (zero-padding unused ROM + 2 KiB cart RAM) */
    for (uint16_t off = 0u; off < 10240u; off = (uint16_t)(off + 256u)) {
        if (off < rsz) {
            uint16_t c = (rsz - off >= 256u) ? 256u : (uint16_t)(rsz - off);
            UosSpiRead(1u, off, g_io_buf, c);
            if (c < 256u) memset(g_io_buf + c, 0x00, (uint16_t)(256u - c));
        } else {
            memset(g_io_buf, 0x00, 256u);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                   (uint16_t)(CF_VM_cf_mem + 0x0800u + off),
                                   CF_VM_DATA_BYTES, g_io_buf, 256u, 1u)) {
            return 0u;
        }
    }
    if (!cp_reset_cf_vm()) return 0u;

    g_rom_size = fsize;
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
    if (fsize < CF_ROM_MIN || fsize > CF_ROM_MAX) {
        spi_restore_fast();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t ok = 1u;
    while (off < fsize) {
        UINT br = 0u;
        if (pf_read(g_io_buf, 256u, &br) != FR_OK || br == 0u) { ok = 0u; break; }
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
 * UzeNet Emulator Hub (uzenet-emunet) UMX1 Client ("channelf" Platform)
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
    return (uint8_t)(emunet_umx_io(COPROC_UMX_OP_SEND, 0u, UMX_FLAG_UNREL, data, len, &rsp, 0, 0) &&
                     rsp.status == 0u);
}
static uint8_t emunet_poll(coproc_rsp_umx_io_t *rsp, const uint8_t **data, uint16_t *len) {
    return emunet_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, 0, 0u, rsp, data, len);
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

    /* Identify platform: "channelf" (8 chars) */
    uint8_t hello[10] = { EN_C_HELLO, 8u, 'c', 'h', 'a', 'n', 'n', 'e', 'l', 'f' };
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
static void emunet_leave_room(void) {
    if (g_net_conn && g_net_state != NET_OFF) {
        uint8_t req = EN_C_LEAVE_ROOM;
        (void)emunet_send(&req, 1u);
    }
    g_net_state = NET_OFF;
    g_net_room = 0u;
}
static uint8_t emunet_fetch_public_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u;
    uint8_t start = 0u;
    while (g_pub_count < UCF_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1]; uint8_t cnt = d[3]; uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UCF_MAX_PUB && pos + 21u <= dl; i++) {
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
                for (uint8_t i = 0u; i < cnt && g_room_count < UCF_MAX_ROOMS && pos + 22u <= dl; i++) {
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
                        ? COL_WHITE : ((uint8_t)(x - 10u) < fill ? COL_EMERALD : COL_CHARCOAL);
            row_set_px(g_row_buf, x, col);
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static uint8_t emunet_download_public_rom(uint8_t sel) {
    if (sel >= g_pub_count) return 0u;
    const pub_rom_t *rom = &g_pub_roms[sel];
    if (rom->size < CF_ROM_MIN || rom->size > CF_ROM_MAX) return 0u;

    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("DOWNLOADING .CHF:"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(76u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u, bar_div = 0u;
    draw_progress_bar(98u, 0ul, rom->size);
    while (off < rom->size) {
        if (++bar_div >= 4u) { bar_div = 0u; draw_progress_bar(98u, off, rom->size); }
        uint16_t want = (rom->size - off > UCF_NET_CHUNK) ? UCF_NET_CHUNK : (uint16_t)(rom->size - off);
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
    fb_fill_rows(0u, COLECO_FB_HEIGHT, COL_BLACK);
    fb_draw_hud_bar();
    memset(g_dirty_strips, 0, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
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
    if (!g_rom_size || g_rom_size > CF_ROM_MAX || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING 2P ROOM.."), COL_YELLOW, COL_BLACK, 1u, 1u);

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
    strcpy_P(msg, PSTR("CHANNEL F ROOM #00"));
    msg[16] = (char)('0' + ((g_net_room / 10u) % 10u));
    msg[17] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(54u, 8u, msg, COL_EMERALD, COL_BLACK, 0u, 1u);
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
                fb_draw_text_row(90u, 8u, PSTR("P2 JOINED! SYNC.."), COL_CYAN, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t roff = rd_le32(d + 1u);
                uint16_t rlen = UCF_NET_CHUNK;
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
    fb_draw_text_row(58u, 8u, want_spec ? PSTR("SPECTATING MATCH..") : PSTR("JOINING 2P ROOM.."),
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
    if (!joined || rsize < CF_ROM_MIN || rsize > CF_ROM_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_rom_size == rsize && g_rom_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_fn[13];
        if (sd_find_matching_rom(rsize, rcrc, match_fn)) {
            if (load_rom_from_sd(match_fn)) have_rom = 1u;
        }
    }
    if (!have_rom && g_net_seat == 0xFFu) {
        (void)emunet_fetch_public_roms();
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

    uint8_t st_pkt[2] = { EN_C_ROM_STATUS, have_rom };
    (void)emunet_send(st_pkt, 2u);

    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(56u, 8u, rname, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(74u, 8u, have_rom ? PSTR("ROM OK! SYNCING..") : PSTR("RECV ROM FROM P1.."),
                     COL_CYAN, COL_BLACK, 1u, 1u);

    uint32_t recv_off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t ack_timer = 0u;
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); return 0u; }
            if (d[0] == EN_S_ROM_CHUNK && !have_rom && dl > 5u) {
                uint32_t coff = rd_le32(d + 1u);
                if (coff == recv_off) {
                    uint16_t n = (uint16_t)(dl - 5u);
                    if (recv_off + n > rsize) n = (uint16_t)(rsize - recv_off);
                    UosSpiWrite(1u, (uint16_t)recv_off, d + 5u, n);
                    crc = crc32_update(crc, d + 5u, n);
                    recv_off += n; ack_timer = 0u;
                    draw_progress_bar(98u, recv_off, rsize);
                    uint8_t ack[5];
                    ack[0] = EN_C_ROM_ACK; wr_le32(ack + 1u, recv_off);
                    (void)emunet_send(ack, sizeof(ack));
                    if (recv_off >= rsize) {
                        if ((~crc) == rcrc) {
                            g_rom_size = rsize; g_rom_crc32 = rcrc;
                            memcpy(g_rom_name, rname, 13u);
                            have_rom = 1u;
                            uint8_t okp[2] = { EN_C_ROM_STATUS, 1u };
                            (void)emunet_send(okp, 2u);
                        } else {
                            emunet_leave_room(); return 0u;
                        }
                    }
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                net_begin_match(d[1]);
                return 1u;
            }
        }
        if (!have_rom && ++ack_timer >= 30u) {
            ack_timer = 0u;
            uint8_t ack[5];
            ack[0] = EN_C_ROM_ACK; wr_le32(ack + 1u, recv_off);
            (void)emunet_send(ack, sizeof(ack));
        }
    }
}

/* =========================================================================
 * 3-Tab Fairchild Channel F Browser ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    draw_cf_header();

    fb_fill_rows(28u, 16u, COL_CHARCOAL);
    fb_draw_text_row(29u, 2u,
                     g_menu_tab == TAB_SD ? PSTR("[SD]     PUBLIC   NET2P") :
                     g_menu_tab == TAB_PUBLIC ? PSTR(" SD     [PUBLIC]  NET2P") :
                                                PSTR(" SD      PUBLIC  [NET2P]"),
                     COL_YELLOW, COL_CHARCOAL, 1u, 1u);
    fb_fill_rows(44u, 2u, COL_BRASS);
    fb_fill_rows(46u, 114u, COL_BLACK);

    if (g_menu_tab == TAB_SD) {
        if (!g_sd_ok || g_sd_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO .CHF ROMS ON SD"), COL_SIGRED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(90u, 8u, PSTR("PRESS R FOR PUBLIC"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_sd_sel >= 6u) ? (uint8_t)(g_sd_sel - 5u) : 0u;
            for (uint8_t row = 0u; row < 6u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_sd_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_sd_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_ROYAL : COL_BLACK;
                char line[22];
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_sd_names[idx], 12); line[14] = '\0';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_SIGRED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC .CHF ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 6u) ? (uint8_t)(g_pub_sel - 5u) : 0u;
            for (uint8_t row = 0u; row < 6u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_pub_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_ROYAL : COL_BLACK;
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
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_SIGRED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST 2P ROOM"), COL_EMERALD, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (row == g_room_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_ROYAL : COL_BLACK;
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

    fb_fill_rows(160u, 2u, COL_BRASS);
    fb_fill_rows(162u, 30u, COL_WALNUT);
    fb_draw_text_row(163u, 4u,
                     g_menu_tab == TAB_NETPLAY ? PSTR("A:JOIN X:HOST Y:REFR")
                                               : PSTR("A:PLAY X:HOST L/R:TB"),
                     COL_EMERALD, COL_WALNUT, 1u, 1u);
    fb_draw_text_row(177u, 4u, PSTR("F8 3850 1.79MHZ 8COL"), COL_LTGRAY, COL_WALNUT, 1u, 1u);
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC) {
        draw_browser_ui();
        fb_fill_rows(46u, 114u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("FETCHING CATALOG.."), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_public_roms();
    } else if (tab == TAB_NETPLAY) {
        draw_browser_ui();
        fb_fill_rows(46u, 114u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("SCANNING ROOMS..."), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void run_sd_browser(void) {
    cf_drain_async();
    emunet_leave_room();
    g_emu_running = 0u;
    g_hud_toast = 0u;
    g_hud_toast_tmr = 0u;
    if (g_sd_ok) sd_scan_roms();
    if (g_sd_count == 0u && g_menu_tab == TAB_SD) {
        browser_enter_tab(TAB_PUBLIC);
    } else {
        draw_browser_ui();
    }
    uint16_t prev = ReadJoypad(0);
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        uint16_t j = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(j & (uint16_t)~prev);
        prev = j;

        if (pressed & BTN_SL) {
            browser_enter_tab((g_menu_tab == 0u) ? TAB_NETPLAY : (uint8_t)(g_menu_tab - 1u));
            continue;
        }
        if (pressed & BTN_SR) {
            browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u));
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
                fb_draw_text_row(70u, 8u, PSTR("LOADING .CHF ROM.."), COL_YELLOW, COL_BLACK, 1u, 1u);
                fb_draw_text_row(88u, 8u, g_sd_names[g_sd_sel], COL_WHITE, COL_BLACK, 0u, 1u);
                if (load_rom_from_sd(g_sd_names[g_sd_sel])) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                    } else {
                        g_emu_running = 1u; enter_game_display(); return;
                    }
                } else {
                    fb_draw_text_row(108u, 8u, PSTR("LOAD FAILED!"), COL_SIGRED, COL_BLACK, 1u, 1u);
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
                    fb_draw_text_row(120u, 8u, PSTR("DOWNLOAD FAILED!"), COL_SIGRED, COL_BLACK, 1u, 1u);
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
 * Channel F JetStik Encoding, 6-Phase VM Step & 160x192 Strip Streaming
 * ========================================================================= */
/* Active-high JetStik byte for channelf_vm.c:
 *   b0=R, b1=L, b2=D, b3=U, b4=CCW(L), b5=CW(R), b6=Pull(B), b7=Push(A/Y) */
static uint8_t encode_cf_stick(uint16_t j) {
    uint8_t p = 0u;
    if (j & BTN_RIGHT)       p |= 0x01u;
    if (j & BTN_LEFT)        p |= 0x02u;
    if (j & BTN_DOWN)        p |= 0x04u;
    if (j & BTN_UP)          p |= 0x08u;
    if (j & BTN_SL)          p |= 0x10u;
    if (j & BTN_SR)          p |= 0x20u;
    if (j & BTN_B)           p |= 0x40u;
    if (j & (BTN_A | BTN_Y)) p |= 0x80u;
    return p;
}
/* Active-high console buttons (Port 0): b1=MODE(SEL), b3=START */
static uint8_t encode_cf_console(uint16_t j) {
    uint8_t c = 0u;
    if (j & BTN_SELECT) c |= 0x02u;
    if (j & BTN_START)  c |= 0x08u;
    return c;
}

static void cf_decode_batch_strips(const uint8_t *pl, uint16_t plen,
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
            if (y0 + i < COLECO_FB_HEIGHT) fb_write_row((uint16_t)(y0 + i), g_row_buf);
        }
        pos = next_pos;
    }
}

static void cf_fire_next_frame(uint8_t p1, uint8_t p2, uint8_t ctl) {
    uint8_t ctl0 = (uint8_t)(ctl & 0x3Fu);
    if (g_force_redraw) {
        ctl0 |= 0x80u;
        g_force_redraw = 0u;
    }
    (void)cf_vm_step_flags(p1, p2, ctl0, 1u, 1u);
}

static void cf_vblank_exchange(uint8_t p1, uint8_t p2, uint8_t ctl) {
    if (g_has_wave2) {
        volatile uint8_t *abank = UosAudioBeginExternalFill();
        coproc_cmd_frame_sync_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.audio_samples = UOS_AUDIO_BANK_SAMPLES;
        fs.audio_fmt     = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        fs.strip_lines   = 4u;
        fs.pack_mode     = COPROC_FB_PACK_DIRTY_RLE;
        fs.start_strip   = g_scan_strip;
        fs.max_bytes     = 240u;
        fs.flags         = COPROC_FSYNC_AUTO_DIRTY;
        if (g_async_inflight) fs.flags |= COPROC_FSYNC_INCLUDE_ASYNC;
        if (abank && g_apu_ready) fs.flags |= COPROC_FSYNC_INCLUDE_AUDIO;
        memcpy(fs.dirty_mask, g_dirty_strips, 6u);

        uint8_t got_sync = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC);
        uint16_t plen = got_sync ? g_rx.hdr.length : 0u;

        if (got_sync) g_async_inflight = 0u;
        cf_fire_next_frame(p1, p2, ctl);

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)sizeof(rsp);
            if (rsp.async_ready && off + rsp.async_bytes <= plen &&
                rsp.async_op == COPROC_RSP_VM_RESULT) {
                cf_merge_vm_status(pl + off, rsp.async_bytes);
            }
            off = (uint16_t)(off + rsp.async_bytes);
            if (abank && rsp.audio_bytes > 0u && off + rsp.audio_bytes <= plen) {
                adpcm4_decode_buf(abank, UOS_AUDIO_BANK_SAMPLES, pl + off, rsp.audio_bytes);
                UosAudioCommitExternalFill();
            }
            off = (uint16_t)(off + rsp.audio_bytes);
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
            g_scan_strip = rsp.next_strip;
            if (rsp.strips_sent > 0u && off < plen) {
                cf_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                       rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback: ASYNC_POLL + APU_RENDER + FB_READ_DIRTY_BATCH + DEFER_RSP */
    cf_drain_async();
    UosAudioService();
    uint8_t got_b = 0u;
    if (cp_uart_safe_for_strip()) {
        coproc_cmd_fb_read_dirty_batch_t br;
        memset(&br, 0, sizeof(br));
        br.strip_lines = 4u;
        br.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        br.max_bytes   = 240u;
        br.start_strip = g_scan_strip;
        br.flags       = COPROC_FB_BATCH_AUTO_DIRTY;
        memcpy(br.dirty_mask, g_dirty_strips, 6u);
        got_b = cp_send_cmd(COPROC_CMD_FB_READ_DIRTY_BATCH, &br, sizeof(br), COPROC_RSP_FB_BATCH);
    }
    uint16_t bplen = got_b ? g_rx.hdr.length : 0u;
    cf_fire_next_frame(p1, p2, ctl);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        g_scan_strip = rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            cf_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                   rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void cf_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    cf_drain_async();
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_SLOT : COPROC_SNAP_OP_SAVE_SLOT;
    sn.dst_slot  = SLOT_SNAP;
    sn.slot_mask = (uint16_t)(1u << SLOT_VM_DATA);
    sn.max_bytes = 6144u;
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

    fb_fill_rows(0u, 208u, COL_WALNUT);
    draw_cf_header();
    fb_draw_text_row(40u, 8u, PSTR("F8 3850 1.79MHZ 8COL"), COL_BRASS, COL_WALNUT, 1u, 1u);
    fb_draw_text_row(70u, 8u, PSTR("MOUNTING SD CARD..."), COL_YELLOW, COL_WALNUT, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_EMERALD : COL_YELLOW, COL_WALNUT, 1u, 1u);

    if (!ucf_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(92u, 8u, err, COL_SIGRED, COL_WALNUT, 0u, 1u);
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
        if ((pressed0 & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR))) {
            cf_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        }
        if (g_hud_toast_tmr > 0u && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            fb_draw_hud_bar();
        }

        uint16_t j0_eff = ((j0 & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR)))
                        ? (uint16_t)(j0 & (uint16_t)~(BTN_SELECT | BTN_SL | BTN_SR)) : j0;
        uint8_t my_stick = encode_cf_stick(j0_eff);
        uint8_t my_ctl   = encode_cf_console(j0_eff);
        uint16_t my_word = (uint16_t)my_stick | ((uint16_t)my_ctl << 8);
        uint8_t p1_pad   = my_stick;
        uint8_t p2_pad   = encode_cf_stick(ReadJoypad(1));
        uint8_t ctl_pad  = (uint8_t)(my_ctl | encode_cf_console(ReadJoypad(1)));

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
                    rp[0] = EN_C_INPUT; wr_le16(rp + 1u, g_net_exec_step); wr_le16(rp + 3u, my_word);
                    (void)emunet_send(rp, sizeof(rp));
                }
                if (++wait_frames >= 600u) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
            }
            p1_pad  = (uint8_t)(g_net_ring[slot].p1 & 0xFFu);
            p2_pad  = (uint8_t)(g_net_ring[slot].p2 & 0xFFu);
            ctl_pad = (uint8_t)(((g_net_ring[slot].p1 >> 8) | (g_net_ring[slot].p2 >> 8)) & 0x3Fu);
            g_net_ring[slot].valid = 0u;
            g_net_exec_step++;

            if (g_net_state == NET_PLAYING) {
                uint8_t pkt[5];
                pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, my_word);
                (void)emunet_send(pkt, sizeof(pkt));
            }
        }

        /* Single-VBLANK pipelined exchange: FRAME_SYNC RX -> immediate DEFER_RSP TX -> SPI-RAM decode */
        cf_vblank_exchange(p1_pad, p2_pad, ctl_pad);

    next_frame:;
    }
}
