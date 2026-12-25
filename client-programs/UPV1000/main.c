/*
 * UPV1000 — Casio PV-1000 (1983) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Zero PV-1000-specific firmware hardcoding — built 100% on generic primitives:
 *   - CPU: Zilog Z80A @ 3.579545 MHz (COPROC_CPU_Z80, 59,659 cyc/frame @ 60 Hz)
 *   - Hardware VM (pv_io_vm.c, vmcc, Z80 I/O ports $F8-$FF):
 *       * NEC D65010G031 RGB111 8-color 28x24 tile VDP ($B800 tilemap, $BC00 PCG RAM,
 *         $FF ROM tile bank, 32-byte 3-bitplane tiles scaled 224->160 x 192 1:1)
 *       * 3-channel square-wave PSG ($F8-$FA) -> 15,734 Hz FAST16 4-bit ADPCM
 *       * 2-Player Joystick Matrix ($FD) & IM1 VBLANK IRQ ($FC / $0038)
 *   - Cartridges: 8 KiB & 16 KiB .PV1 (and validated PV-1000 .BIN) directly in arena (~25 KiB!)
 *   - Networking: 3-tab [SD]/[PUBLIC]/[NET2P] browser on uzenet-emunet ("pv1000")
 *                 with Host->Client .PV1 transfer & 2P matrix lockstep netplay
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
#include "pv_io_vm_gen.h"

#define COLECO_FB_WIDTH   160u
#define COLECO_FB_HEIGHT  192u
#define COLECO_HUD_TOP    192u
#define COLECO_HUD_LINES  16u

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;

/* Casio PV-1000 RGB111 (0..7) + UI Accent Palette (8..15) */
#define COL_BLACK    0u
#define COL_RED      1u
#define COL_GREEN    2u
#define COL_YELLOW   3u
#define COL_BLUE     4u
#define COL_MAGENTA  5u
#define COL_CYAN     6u
#define COL_WHITE    7u
#define COL_CHARCOAL 8u
#define COL_SILVER   9u
#define COL_NAVY     10u
#define COL_ROYAL    11u

/* Arena slots */
#define SLOT_VM_CODE  0u
#define SLOT_VM_DATA  1u  /* Holds 16K ROM + 4K RAM/VRAM/PCG + VM state (~21.8 KiB) */
#define SLOT_SNAP     2u  /* Wave 2 STATE_SNAP quick-save slot */

#define PV_FRAME_CYC   59659ul
#define PV_ROM_MAX     16384ul /* All Casio PV-1000 cartridges are 8 KiB or 16 KiB */
#define UPV_RX_CAP     560u
#define UPV_MAX_ROMS   12u
#define UPV_MAX_PUB    12u
#define UPV_MAX_ROOMS  6u
#define UPV_NET_CHUNK  192u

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
#define EN_C_ROM_ACK     0x26u
#define EN_C_SPECTATE    0x2Cu
#define EN_C_INPUT       0x30u

#define EN_S_HELLO_OK    0x81u
#define EN_S_ROM_LIST    0x90u
#define EN_S_ROM_DATA    0x91u
#define EN_S_ROOM_LIST   0xA0u
#define EN_S_ROOM_JOINED 0xA1u
#define EN_S_PEER_JOINED 0xA2u
#define EN_S_PEER_LEFT   0xA3u
#define EN_S_ROM_REQ     0xA4u
#define EN_S_ROM_CHUNK   0xA5u
#define EN_S_MATCH_START 0xA6u
#define EN_S_SPEC_START  0xADu
#define EN_S_STEP_INPUTS 0xB0u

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
static uint8_t      g_rx_buf[UPV_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t      g_seq = 1u;
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_io_buf[256];

/* Emulator State */
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_big_strip = 0u;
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
static pub_rom_t  g_pub_roms[UPV_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UPV_MAX_ROOMS];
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
static char    g_sd_names[UPV_MAX_ROMS][13];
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
    if (allow_active || g_video_off) return;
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
    if (expect_rsp) cp_wait_uart_safe(0u);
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

    if (wait_ack) cp_wait_uart_safe(0u);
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
static void draw_pv_header(void) {
    fb_fill_rows(0u, 22u, COL_NAVY);
    fb_draw_text_row(4u, 6u, PSTR("CASIO PV-1000"), COL_WHITE, COL_NAVY, 1u, 1u);
    fb_fill_rows(22u, 2u, COL_SILVER);
    fb_fill_rows(24u, 2u, COL_RED);
    fb_fill_rows(26u, 2u, COL_ROYAL);
}
static void fb_draw_hud_bar(void) {
    uint8_t sep = (g_net_state == NET_PLAYING) ? COL_GREEN
                : (g_net_state == NET_SPECTATING ? COL_YELLOW : COL_CYAN);
    fb_fill_rows(COLECO_HUD_TOP, 2u, sep);
    char line[27];
    memset(line, ' ', 26); line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        line[0] = '2'; line[1] = 'P'; line[2] = (char)('1' + g_net_seat);
    } else if (g_net_state == NET_SPECTATING) {
        line[0] = 'S'; line[1] = 'P'; line[2] = 'C';
    } else {
        line[0] = 'P'; line[1] = 'V'; line[2] = '1';
    }
    const char *src = g_rom_name[0] ? g_rom_name : "CASIO PV-1000";
    for (uint8_t i = 0u; i < 13u && src[i]; i++) line[4u + i] = src[i];
    const char *hint = (g_hud_toast == 1u) ? "SAVED!"
                     : (g_hud_toast == 2u) ? "LOADED!"
                     : (g_emu_running ? "X:MENU" : "A:GO L/R");
    uint8_t hlen = (uint8_t)strlen(hint);
    uint8_t hpos = (uint8_t)(26u - hlen);
    for (uint8_t i = 0u; i < hlen; i++) line[hpos + i] = hint[i];

    uint8_t bg2 = (uint8_t)((COL_NAVY << 4) | COL_NAVY);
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
 * SD Card Helpers & Strict .PV1 / Validated PV-1000 .BIN Filter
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
static uint8_t pv_ext_kind(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    if (str_ieq_P(dot, PSTR(".PV1"))) return 2u; /* Dedicated Casio PV-1000 extension */
    if (str_ieq_P(dot, PSTR(".BIN"))) return 1u; /* Generic .BIN: require Z80 + PV-1000 port OUT */
    return 0u;
}
static uint8_t pv_bin_looks_valid(const char *name) {
    if (pf_open(name) != FR_OK) return 0u;
    if (g_fs.fsize != 8192ul && g_fs.fsize != 16384ul) return 0u;
    UINT br = 0u;
    if (pf_read(g_io_buf, 256u, &br) != FR_OK || br < 64u) return 0u;
    uint8_t op0 = g_io_buf[0];
    if (op0 != 0xF3u && op0 != 0xC3u && op0 != 0x31u && op0 != 0x21u) return 0u;
    /* Scan first 256 bytes for Z80 OUT ($F8..$FF), A (0xD3 0xF8..0xFF) */
    for (uint16_t i = 0u; i + 1u < br; i++) {
        if (g_io_buf[i] == 0xD3u && g_io_buf[i + 1u] >= 0xF8u) return 1u;
    }
    return 0u;
}
static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uint8_t cand_kind[UPV_MAX_ROMS];
    uint8_t cand_cnt = 0u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (cand_cnt < UPV_MAX_ROMS) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (fno.fsize < 4096ul || fno.fsize > PV_ROM_MAX) continue;
            uint8_t kind = pv_ext_kind(fno.fname);
            if (kind == 0u) continue;
            strncpy(g_sd_names[cand_cnt], fno.fname, 12);
            g_sd_names[cand_cnt][12] = '\0';
            cand_kind[cand_cnt] = kind;
            cand_cnt++;
        }
    }
    /* Second pass: validate generic .BIN candidates AFTER pf_readdir() completes */
    for (uint8_t i = 0u; i < cand_cnt; i++) {
        if (cand_kind[i] == 1u && !pv_bin_looks_valid(g_sd_names[i])) continue;
        if (g_sd_count != i) memcpy(g_sd_names[g_sd_count], g_sd_names[i], 13u);
        g_sd_count++;
    }
    spi_restore_fast();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
}

/* =========================================================================
 * Coprocessor Init & Casio PV-1000 VM Upload / CPU Reset
 * ========================================================================= */
static uint8_t cp_upload_pv_vm(void) {
    /* 1. Upload VM bytecode into SLOT_VM_CODE */
    for (uint16_t off = 0u; off < PV_IO_VM_CODE_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (PV_IO_VM_CODE_BYTES - off > 256u) ? 256u : (uint16_t)(PV_IO_VM_CODE_BYTES - off);
        for (uint16_t i = 0u; i < chunk; i++) {
            g_io_buf[i] = pgm_read_byte(&pv_io_vm_code[off + i]);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   PV_IO_VM_CODE_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    /* 2. Zero-initialize SLOT_VM_DATA (21,788 B) */
    memset(g_io_buf, 0, sizeof(g_io_buf));
    for (uint16_t off = 0u; off < PV_IO_VM_DATA_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (PV_IO_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(PV_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off,
                                   PV_IO_VM_DATA_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    return 1u;
}

static uint8_t cp_reset_pv_cpu(void) {
    /* Zero pv_ram (4 KiB) before reset, keeping pv_rom intact */
    memset(g_io_buf, 0, sizeof(g_io_buf));
    for (uint16_t off = 0u; off < 4096u; off = (uint16_t)(off + 256u)) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                   (uint16_t)(PV_IO_VM_pv_ram + off),
                                   PV_IO_VM_DATA_BYTES, g_io_buf, 256u, 1u)) return 0u;
    }

    /* Z80 16x4KiB Memory Map:
     *   $0000-$3FFF: 16 KiB Cartridge ROM (SLOT_VM_DATA + PV_IO_VM_pv_rom)
     *   $4000-$7FFF: 16 KiB Cartridge ROM mirror
     *   $8000-$BFFF: Internal 2 KiB RAM mirrored via 4 KiB pv_ram ($B800-$BFFF = +0x800..+0xFFF)
     *   $C000-$FFFF: Unmapped open bus (0xFF) */
    struct {
        coproc_cmd_cpu_mem_map_t h;
        coproc_mem_region_t      r[16];
    } mm;
    memset(&mm, 0, sizeof(mm));
    mm.h.enabled    = 1u;
    mm.h.first_page = 0u;
    mm.h.page_count = 16u;
    for (uint8_t p = 0u; p < 16u; p++) {
        mm.r[p].kind      = COPROC_MAP_UNMAPPED;
        mm.r[p].fill_byte = 0xFFu;
        if (p < 8u) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RO;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(PV_IO_VM_pv_rom + (uint16_t)(p & 3u) * 4096u);
        } else if (p < 12u) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)PV_IO_VM_pv_ram;
        }
    }
    if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;

    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_Z80;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = 0x0000u;
        cc.init_sp  = 0xBBFFu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_Z80_IO | COPROC_IO_HOOK_FLAG_VM_RESET |
                        COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x00F8u;
        ih.io_hi      = 0x00FFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = PV_IO_VM_ENTRY_main;
        ih.stack_top  = PV_IO_VM_STACK_TOP;
        ih.mbox_off   = PV_IO_VM_io_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_force_redraw = 1u;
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

static uint8_t upv_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UPV_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    ucp_boot_release_pins();
    ucp_boot_uart_break();
    ucp_boot_set_uart(185u, 0u); /* 9600 baud */

    /* Only ~25.2 KiB arena needed — fits in 32K/48K/64K with Wi-Fi active! */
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
        ac.num_voices = 3u;
        ac.out_rate   = 15734u;
        ac.synth_rate = 15734u;
        ac.tick_hz    = 60u;
        ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.master_vol = 230u;
        ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;
    }

    if (!cp_upload_pv_vm()) {
        g_init_err = 6u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }

    /* Probe Wave 2 firmware (FRAME_SYNC + STATE_SNAP); falls back cleanly to Wave 1 */
    {
        coproc_cmd_frame_sync_t probe;
        memset(&probe, 0, sizeof(probe));
        probe.strip_lines = 4u;
        probe.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        probe.max_bytes   = 64u;
        g_has_wave2 = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &probe, sizeof(probe), COPROC_RSP_FRAME_SYNC) ? 1u : 0u;
    }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    g_cp_ready = 1u;
    return 1u;
}

/* =========================================================================
 * IEEE CRC32 & Arena Cartridge Loader (8 KiB mirrored to 16 KiB)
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
    if (fsize < 4096ul || fsize > PV_ROM_MAX) return 0u;
    g_async_inflight = 0u;
    g_snap_saved = 0u;
    g_big_strip = 0u;
    uint16_t rsz = (uint16_t)fsize;

    for (uint16_t off = 0u; off < 16384u; off = (uint16_t)(off + 256u)) {
        uint16_t src = (uint16_t)(off % rsz);
        uint16_t c = (rsz - src >= 256u) ? 256u : (uint16_t)(rsz - src);
        UosSpiRead(1u, src, g_io_buf, c);
        if (c < 256u) memset(g_io_buf + c, 0xFF, (uint16_t)(256u - c));
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                   (uint16_t)(PV_IO_VM_pv_rom + off),
                                   PV_IO_VM_DATA_BYTES, g_io_buf, 256u, 1u)) {
            return 0u;
        }
    }
    if (!cp_reset_pv_cpu()) return 0u;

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
    if (fsize < 4096ul || fsize > PV_ROM_MAX) {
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
 * UzeNet Emulator Hub (uzenet-emunet) UMX1 Client ("pv1000" Platform)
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

    /* Identify platform: "pv1000" (6 chars) */
    uint8_t hello[8] = { EN_C_HELLO, 6u, 'p', 'v', '1', '0', '0', '0' };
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
    while (g_pub_count < UPV_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1]; uint8_t cnt = d[3]; uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UPV_MAX_PUB && pos + 21u <= dl; i++) {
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
    uint8_t req = EN_C_LIST_ROOMS;
    (void)emunet_send(&req, 1u);
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 2u && d[0] == EN_S_ROOM_LIST) {
                uint8_t cnt = d[1]; uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < UPV_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    r->id = d[pos];
                    r->started = (d[pos + 1u] & 0x80u) ? 1u : 0u;
                    r->players = (uint8_t)(d[pos + 1u] & 0x7Fu);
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
    if (rom->size < 4096ul || rom->size > PV_ROM_MAX) return 0u;

    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("DOWNLOADING .PV1:"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(76u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u, bar_div = 0u;
    draw_progress_bar(98u, 0ul, rom->size);
    while (off < rom->size) {
        if (++bar_div >= 4u) { bar_div = 0u; draw_progress_bar(98u, off, rom->size); }
        uint16_t want = (rom->size - off > UPV_NET_CHUNK) ? UPV_NET_CHUNK : (uint16_t)(rom->size - off);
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
    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_force_redraw = 1u;
    g_prev_joy0 = ReadJoypad(0);
}

static void net_begin_match(uint8_t seat) {
    g_net_seat = seat;
    g_net_state = NET_PLAYING;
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

static void net_begin_spectate(void) {
    g_net_seat = 0xFEu;
    g_net_state = NET_SPECTATING;
    g_net_exec_step = 0u; g_net_send_step = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    (void)load_rom_from_spiram(g_rom_size, g_rom_crc32, g_rom_name);
    g_emu_running = 1u;
    enter_game_display();
}

static uint8_t emunet_host_room(void) {
    if (!g_rom_size || g_rom_size > PV_ROM_MAX || !emunet_connect()) return 0u;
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
    strcpy_P(msg, PSTR("PV-1000 ROOM #00"));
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
                fb_draw_text_row(90u, 8u, PSTR("P2 JOINED! SYNC.."), COL_CYAN, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t roff = rd_le32(d + 1u);
                uint16_t rlen = UPV_NET_CHUNK;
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
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("JOINING 2P ROOM.."), COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t is_spec = g_rooms[list_pos].started;
    uint8_t req[2] = { is_spec ? EN_C_SPECTATE : EN_C_JOIN_ROOM, rid };
    (void)emunet_send(req, 2u);

    uint8_t joined = 0u;
    uint32_t rsize = 0ul, rcrc = 0ul;
    char rname[13];
    for (uint8_t f = 0u; f < 90u && !joined; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 24u && d[0] == EN_S_ROOM_JOINED) {
                if (d[1] != 0u) return 0u;
                g_net_room = d[2]; g_net_seat = d[3];
                if (d[3] == 0xFEu) is_spec = 1u;
                rsize = rd_le32(d + 4u); rcrc = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u); rname[12] = '\0';
                joined = 1u; break;
            }
        }
    }
    if (!joined || rsize < 4096ul || rsize > PV_ROM_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_rom_size == rsize && g_rom_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_fn[13];
        if (sd_find_matching_rom(rsize, rcrc, match_fn)) {
            if (load_rom_from_sd(match_fn)) have_rom = 1u;
        }
    }
    if (is_spec && !have_rom) {
        if (emunet_fetch_public_roms()) {
            for (uint8_t i = 0u; i < g_pub_count; i++) {
                if (g_pub_roms[i].size == rsize && g_pub_roms[i].crc32 == rcrc) {
                    if (emunet_download_public_rom(i)) { have_rom = 1u; break; }
                }
            }
        }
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
            } else if (d[0] == EN_S_SPEC_START && dl >= 6u) {
                net_begin_spectate();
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
 * 3-Tab Casio PV-1000 Browser ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    draw_pv_header();

    fb_fill_rows(28u, 16u, COL_ROYAL);
    fb_draw_text_row(29u, 2u,
                     g_menu_tab == TAB_SD ? PSTR("[SD]     PUBLIC   NET2P") :
                     g_menu_tab == TAB_PUBLIC ? PSTR(" SD     [PUBLIC]  NET2P") :
                                                PSTR(" SD      PUBLIC  [NET2P]"),
                     COL_YELLOW, COL_ROYAL, 1u, 1u);
    fb_fill_rows(44u, 2u, COL_WHITE);
    fb_fill_rows(46u, 114u, COL_BLACK);

    if (g_menu_tab == TAB_SD) {
        if (!g_sd_ok || g_sd_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO .PV1 ROMS ON SD"), COL_RED, COL_BLACK, 1u, 1u);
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
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC .PV1 ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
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
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_WHITE, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST 2P ROOM"), COL_GREEN, COL_BLACK, 1u, 1u);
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

    fb_fill_rows(160u, 2u, COL_RED);
    fb_fill_rows(162u, 30u, COL_NAVY);
    fb_draw_text_row(163u, 4u,
                     g_menu_tab == TAB_NETPLAY ? PSTR("A:JOIN X:HOST Y:REFR")
                                               : PSTR("A:PLAY X:HOST L/R:TB"),
                     COL_GREEN, COL_NAVY, 1u, 1u);
    fb_draw_text_row(177u, 4u, PSTR("Z80 3.58MHZ RGB111"), COL_WHITE, COL_NAVY, 1u, 1u);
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
    emunet_leave_room();
    g_emu_running = 0u;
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
                fb_draw_text_row(70u, 8u, PSTR("LOADING .PV1 ROM.."), COL_YELLOW, COL_BLACK, 1u, 1u);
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
 * PV-1000 Pad Encoding, Frame Step & 160x192 DIRTY_RLE Strip Streaming
 * ========================================================================= */
/* Active-high PV-1000 controller byte for pv_io_vm.c:
 *   b0=SEL, b1=START, b2=DOWN, b3=RIGHT, b4=LEFT, b5=UP, b6=A, b7=B */
static uint8_t encode_pv_pad(uint16_t j) {
    uint8_t p = 0u;
    if (j & BTN_SELECT)      p |= 0x01u;
    if (j & BTN_START)       p |= 0x02u;
    if (j & BTN_DOWN)        p |= 0x04u;
    if (j & BTN_RIGHT)       p |= 0x08u;
    if (j & BTN_LEFT)        p |= 0x10u;
    if (j & BTN_UP)          p |= 0x20u;
    if (j & (BTN_A | BTN_Y)) p |= 0x40u;
    if (j & BTN_B)           p |= 0x80u;
    return p;
}

static void pv_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    coproc_cmd_cpu_step_t cs = { 0ul, 0u, 0u };
    (void)cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT);
}

static void pv_decode_batch_strips(const uint8_t *pl, uint16_t len,
                                   uint8_t strips_sent, uint8_t strip_lines) {
    uint16_t pos = 0u;
    if (strip_lines == 0u || strip_lines > 4u) strip_lines = 4u;
    uint8_t mbytes = (uint8_t)((strip_lines + 7u) >> 3);
    for (uint8_t s = 0u; s < strips_sent && pos + 4u <= len; s++) {
        uint8_t sidx = pl[pos];
        uint8_t lc   = pl[pos + 1u];
        uint16_t slen = (uint16_t)pl[pos + 2u] | ((uint16_t)pl[pos + 3u] << 8);
        pos = (uint16_t)(pos + 4u);
        uint16_t next_pos = (uint16_t)(pos + slen);
        if (next_pos > len) break;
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
            if (y0 + i < 192u) fb_write_row((uint16_t)(y0 + i), g_row_buf);
        }
        pos = next_pos;
    }
}

static void pv_fire_next_frame(uint8_t p1, uint8_t p2) {
    uint8_t hin[8];
    hin[0] = p1;
    hin[1] = p2;
    hin[2] = g_force_redraw ? 1u : 0u;
    hin[3] = 0u; hin[4] = 0u; hin[5] = 0u; hin[6] = 0u; hin[7] = 0u;
    g_force_redraw = 0u;
    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, PV_IO_VM_host_in,
                                PV_IO_VM_DATA_BYTES, hin, 8u, 0u);
    coproc_cmd_cpu_step_t cs = { PV_FRAME_CYC, 0u, 0u };
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, seq,
                     (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP),
                     &cs, sizeof(cs), cp_put, 0);
    g_async_inflight = 1u;
}

static void pv_vblank_exchange(uint8_t p1, uint8_t p2) {
    uint8_t has_force = (uint8_t)(g_dirty_strips[0] | g_dirty_strips[1] | g_dirty_strips[2] |
                                  g_dirty_strips[3] | g_dirty_strips[4] | g_dirty_strips[5]);
    if (g_has_wave2) {
        volatile uint8_t *abank = UosAudioBeginExternalFill();
        coproc_cmd_frame_sync_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.audio_samples = UOS_AUDIO_BANK_SAMPLES;
        fs.audio_fmt     = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        fs.strip_lines   = 4u;
        fs.pack_mode     = COPROC_FB_PACK_DIRTY_RLE;
        fs.start_strip   = g_scan_strip;
        fs.max_bytes     = g_big_strip ? 528u : 256u;
        fs.flags         = has_force ? 0u : COPROC_FSYNC_AUTO_DIRTY;
        if (g_async_inflight) fs.flags |= COPROC_FSYNC_INCLUDE_ASYNC;
        if (abank && g_apu_ready) fs.flags |= COPROC_FSYNC_INCLUDE_AUDIO;
        if (has_force) memcpy(fs.dirty_mask, g_dirty_strips, 6u);

        uint8_t got_sync = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC);
        uint16_t plen = got_sync ? g_rx.hdr.length : 0u;
        if (got_sync) g_async_inflight = 0u;

        pv_fire_next_frame(p1, p2);

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)(sizeof(rsp) + rsp.async_bytes);
            if (abank && rsp.audio_bytes > 0u && off + rsp.audio_bytes <= plen) {
                adpcm4_decode_buf(abank, UOS_AUDIO_BANK_SAMPLES, pl + off, rsp.audio_bytes);
                UosAudioCommitExternalFill();
            }
            off = (uint16_t)(off + rsp.audio_bytes);
            if (has_force) {
                for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
            }
            g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
            g_big_strip = (rsp.strips_sent == 0u && (rsp.flags & COPROC_FSYNC_RSP_MORE_DIRTY)) ? 1u : 0u;
            if (rsp.strips_sent > 0u && off < plen) {
                pv_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                       rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    pv_drain_async();
    UosAudioService();
    uint8_t got_b = 0u;
    if (cp_uart_safe_now(0u)) {
        coproc_cmd_fb_read_dirty_batch_t br;
        memset(&br, 0, sizeof(br));
        br.strip_lines = 4u;
        br.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        br.max_bytes   = 360u;
        br.start_strip = g_scan_strip;
        br.flags       = has_force ? 0u : COPROC_FB_BATCH_AUTO_DIRTY;
        if (has_force) memcpy(br.dirty_mask, g_dirty_strips, 6u);
        got_b = cp_send_cmd(COPROC_CMD_FB_READ_DIRTY_BATCH, &br, sizeof(br), COPROC_RSP_FB_BATCH);
    }
    uint16_t bplen = got_b ? g_rx.hdr.length : 0u;
    pv_fire_next_frame(p1, p2);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            pv_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                   rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void pv_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    pv_drain_async();
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_SLOT : COPROC_SNAP_OP_SAVE_SLOT;
    sn.dst_slot  = SLOT_SNAP;
    sn.slot_mask = (uint16_t)(1u << SLOT_VM_DATA);
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) g_snap_saved = 1u;
                else {
                    g_force_redraw = 1u;
                    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
                    g_scan_strip = 0u;
                    g_adpcm_state = 0u;
                    g_adpcm_accum = 0x80u;
                }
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

    fb_fill_rows(0u, 208u, COL_NAVY);
    draw_pv_header();
    fb_draw_text_row(40u, 8u, PSTR("Z80 3.58MHZ RGB111"), COL_CYAN, COL_NAVY, 1u, 1u);
    fb_draw_text_row(70u, 8u, PSTR("MOUNTING SD CARD..."), COL_YELLOW, COL_NAVY, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_NAVY, 1u, 1u);

    if (!upv_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(92u, 8u, err, COL_RED, COL_NAVY, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    for (;;) {
        WaitVsync(1u);
        ReadControllers();
        uint16_t j0 = ReadJoypad(0);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (g_hud_toast_tmr && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            fb_draw_hud_bar();
        }

        if (((pressed0 & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR))) ||
            ((j0 & BTN_SELECT) && (pressed0 & (BTN_SL | BTN_SR)))) {
            pv_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        } else if (pressed0 & BTN_X) {
            pv_drain_async();
            run_sd_browser();
            continue;
        }

        uint8_t my_pad = encode_pv_pad(j0);
        uint8_t p1_pad = my_pad;
        uint8_t p2_pad = encode_pv_pad(ReadJoypad(1));

        if (g_net_state != NET_OFF) {
            pv_drain_async();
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

        pv_vblank_exchange(p1_pad, p2_pad);

    next_frame:;
    }
}
