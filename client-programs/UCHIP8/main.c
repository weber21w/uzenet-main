/*
 * UCHIP8 — CHIP-8 / Super-CHIP 1.1 Emulator for Uzebox + UzeNet Coprocessor
 *
 * Zero CHIP-8-specific firmware or WASM hardcoding — built 100% on generic primitives:
 *   - VM (chip8_vm.c, vmcc, COPROC_CMD_VM_STEP, ~14.1 KiB total arena):
 *       * Full CHIP-8 & Super-CHIP 1.1 ISA (4 KiB RAM, 4x5 & 8x10 built-in fonts,
 *         16x 8-bit V regs, I, PC, 16-level stack, 60 Hz DT/ST timers, 8 RPL flags,
 *         deterministic CXNN PRNG for 2P lockstep, scroll opcodes, 16-key hex pad)
 *       * Dual-resolution renderer: 64x32 Lo-Res (2.5x H x 6x V) & 128x64 Hi-Res
 *         (1.25x H x 3x V) -> 160x192 4bpp packed sprites with 4 switchable CRT themes
 *       * 440 Hz ST buzzer -> 15,734 Hz FAST16 4-bit ADPCM
 *   - Networking: 3-tab [SD]/[PUBLIC]/[NET2P] browser on uzenet-emunet ("chip8")
 *                 with Host->Client .CH8 transfer & 2P Hex-Keypad lockstep netplay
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
#include "chip8_vm_gen.h"
#include "c8_font_gen.h"

#define COLECO_FB_WIDTH   160u
#define COLECO_FB_HEIGHT  192u
#define COLECO_HUD_TOP    192u
#define COLECO_HUD_LINES  16u

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;

/* COSMAC VIP Obsidian / Amber Gold / Cyan UI Accents (indices 8..15) */
#define COL_BLACK    8u
#define COL_SLATE    9u
#define COL_AMBER    10u
#define COL_YELLOW   11u
#define COL_RED      12u
#define COL_EMERALD  13u
#define COL_CYAN     14u
#define COL_WHITE    15u
#define COL_NAVY     6u

/* Arena slots (~14.1 KiB total — fits effortlessly in any ESP8266 online heap!) */
#define SLOT_VM_CODE  0u
#define SLOT_VM_DATA  1u

#define C8_ROM_MIN     16ul
#define C8_ROM_MAX     3584ul /* $0200-$0FFF */
#define UC8_RX_CAP     512u
#define UC8_MAX_ROMS   16u
#define UC8_MAX_PUB    16u
#define UC8_MAX_ROOMS  8u
#define UC8_NET_CHUNK  192u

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
#define EN_S_STEP_INPUTS 0xB0u

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF        0u
#define NET_PLAYING    2u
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
static uint8_t      g_rx_buf[UC8_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t      g_seq = 1u;
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_io_buf[256];

/* Emulator State */
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static uint8_t      g_force_redraw = 0u;
static uint8_t      g_pal_mode = 0u; /* 0=Amber Gold, 1=B&W, 2=P31 Green, 3=Octo Cyan */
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
static pub_rom_t  g_pub_roms[UC8_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UC8_MAX_ROOMS];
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
static char    g_sd_names[UC8_MAX_ROMS][13];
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
    return (uint8_t)(ph != 2u || sp <= 16u || sp >= 231u);
}
static uint8_t cp_uart_safe_for_strip(void) {
    if (g_video_off) return 1u;
    uint8_t ph = sync_phase;
    uint8_t sp = sync_pulse;
    return (uint8_t)(ph != 2u || sp <= 14u || sp >= 235u);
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
    const uint8_t *ad = pl + sizeof(coproc_rsp_apu_pcm_t);
    uint16_t avail = (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t));
    uint16_t out_i = 0u;
    for (uint16_t bi = 0u; bi < avail && out_i < samples; bi++) {
        uint8_t b = ad[bi];
        dst[out_i++] = adpcm4_step((uint8_t)(b & 0x0Fu));
        if (out_i < samples) dst[out_i++] = adpcm4_step((uint8_t)(b >> 4));
    }
    while (out_i < samples) dst[out_i++] = g_adpcm_accum;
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
static void draw_c8_header(void) {
    fb_fill_rows(0u, 22u, COL_NAVY);
    fb_draw_text_row(4u, 22u, PSTR("CHIP-8 / SCHIP 1.1"), COL_AMBER, COL_NAVY, 1u, 1u);
    fb_fill_rows(22u, 2u, COL_AMBER);
    fb_fill_rows(24u, 2u, COL_CYAN);
    fb_fill_rows(26u, 2u, COL_BLACK);
}
static void fb_draw_hud_bar(void) {
    uint8_t sep = (g_net_state == NET_PLAYING) ? COL_EMERALD : COL_AMBER;
    fb_fill_rows(COLECO_HUD_TOP, 2u, sep);
    char line[27];
    memset(line, ' ', 26); line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        line[0] = '2'; line[1] = 'P'; line[2] = (char)('1' + g_net_seat);
    } else {
        line[0] = 'C'; line[1] = 'H'; line[2] = '8';
    }
    const char *src = g_rom_name[0] ? g_rom_name : "CHIP-8 SCHIP";
    for (uint8_t i = 0u; i < 13u && src[i]; i++) line[4u + i] = src[i];
    const char *hint = g_emu_running ? "X:MENU" : "A:GO L/R";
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
 * SD Card Helpers & Strict .CH8 / .C8 / .SC8 Filter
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
static uint8_t c8_ext_ok(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (uint8_t)(str_ieq_P(dot, PSTR(".CH8")) ||
                     str_ieq_P(dot, PSTR(".C8"))  ||
                     str_ieq_P(dot, PSTR(".SC8")));
}
static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (g_sd_count < UC8_MAX_ROMS) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (fno.fsize < C8_ROM_MIN || fno.fsize > C8_ROM_MAX) continue;
            if (!c8_ext_ok(fno.fname)) continue;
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
 * Coprocessor Init, CHIP-8 VM Upload & Single-Step Execution
 * ========================================================================= */
static uint8_t c8_vm_step(uint16_t keys, uint8_t ctl, uint8_t capture_status) {
    struct {
        coproc_cmd_vm_step_t st;
        uint8_t              hin[8];
    } pkt;
    pkt.st.fuel_limit = 65535u;
    pkt.st.in_offset  = C8_VM_host_in;
    pkt.st.in_bytes   = 8u;
    pkt.st.out_offset = C8_VM_host_status;
    pkt.st.out_bytes  = capture_status ? 16u : 0u;
    pkt.st.reset_pc   = 1u;
    pkt.st.reserved   = 0u;
    pkt.hin[0] = (uint8_t)(keys & 0xFFu);
    pkt.hin[1] = (uint8_t)(keys >> 8);
    pkt.hin[2] = 0u; pkt.hin[3] = 0u;
    pkt.hin[4] = ctl;
    pkt.hin[5] = 0u; pkt.hin[6] = 0u; pkt.hin[7] = 0u;

    if (!cp_send_cmd(COPROC_CMD_VM_STEP, &pkt, sizeof(pkt), COPROC_RSP_VM_RESULT)) return 0u;
    if (capture_status) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        if (plen >= sizeof(coproc_rsp_vm_result_t) + 16u) {
            const uint8_t *st = pl + sizeof(coproc_rsp_vm_result_t);
            for (uint8_t i = 0u; i < 6u; i++) {
                g_dirty_strips[i] |= st[4u + i];
            }
        }
    }
    return 1u;
}

static uint8_t cp_upload_c8_vm(void) {
    /* 1. Upload CHIP-8 / SCHIP 1.1 VM bytecode into SLOT_VM_CODE */
    for (uint16_t off = 0u; off < C8_VM_CODE_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (C8_VM_CODE_BYTES - off > 256u) ? 256u : (uint16_t)(C8_VM_CODE_BYTES - off);
        for (uint16_t i = 0u; i < chunk; i++) {
            g_io_buf[i] = pgm_read_byte(&c8_vm_code[off + i]);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   C8_VM_CODE_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    /* 2. Zero-initialize SLOT_VM_DATA (6,080 B) */
    memset(g_io_buf, 0, sizeof(g_io_buf));
    for (uint16_t off = 0u; off < C8_VM_DATA_BYTES; off = (uint16_t)(off + 256u)) {
        uint16_t chunk = (C8_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(C8_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off,
                                   C8_VM_DATA_BYTES, g_io_buf, chunk, 1u)) return 0u;
    }
    /* 3. Upload built-in 4x5 CHIP-8 & 8x10 SCHIP font tables at $0050-$0103 */
    for (uint16_t i = 0u; i < C8_FONT_BYTES; i++) {
        g_io_buf[i] = pgm_read_byte(&c8_font_rom[i]);
    }
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                               (uint16_t)(C8_VM_c8_mem + C8_FONT_OFFSET),
                               C8_VM_DATA_BYTES, g_io_buf, C8_FONT_BYTES, 1u)) return 0u;

    /* 4. Bind generic RISC VM to SLOT_VM_CODE / SLOT_VM_DATA */
    {
        coproc_cmd_vm_config_t vc;
        vc.code_slot = SLOT_VM_CODE;
        vc.data_slot = SLOT_VM_DATA;
        vc.entry_pc  = C8_VM_ENTRY_main;
        vc.stack_top = C8_VM_STACK_TOP;
        vc.reserved  = 0u;
        if (!cp_send_cmd(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc), COPROC_RSP_ACK)) return 0u;
    }
    return 1u;
}

static uint8_t cp_reset_c8_vm(void) {
    if (!c8_vm_step(0u, (uint8_t)(0x40u | (g_pal_mode & 3u)), 0u)) return 0u;

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, (uint8_t)((g_pal_mode & 3u) << 1) };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_force_redraw = 0u;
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

static uint8_t uc8_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UC8_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    ucp_boot_release_pins();
    ucp_boot_uart_break();
    ucp_boot_set_uart(185u, 0u); /* 9600 baud */

    /* Only ~14.1 KiB arena needed — fits in 16K/32K/48K with Wi-Fi active! */
    if (!cp_try_open(32768u, 0u)) {
        if (!cp_try_open(16384u, 0u)) {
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

    if (!cp_upload_c8_vm()) {
        g_init_err = 6u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    g_cp_ready = 1u;
    return 1u;
}

/* =========================================================================
 * IEEE CRC32 & $0200-$0FFF Program Loader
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
    if (fsize < C8_ROM_MIN || fsize > C8_ROM_MAX) return 0u;
    uint16_t rsz = (uint16_t)fsize;

    /* Load program into $0200-$0FFF, zero-padding remaining CHIP-8 RAM */
    for (uint16_t off = 0u; off < 3584u; off = (uint16_t)(off + 256u)) {
        if (off < rsz) {
            uint16_t c = (rsz - off >= 256u) ? 256u : (uint16_t)(rsz - off);
            UosSpiRead(1u, off, g_io_buf, c);
            if (c < 256u) memset(g_io_buf + c, 0, (uint16_t)(256u - c));
        } else {
            memset(g_io_buf, 0, 256u);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                   (uint16_t)(C8_VM_c8_mem + 0x0200u + off),
                                   C8_VM_DATA_BYTES, g_io_buf, 256u, 1u)) {
            return 0u;
        }
    }
    if (!cp_reset_c8_vm()) return 0u;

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
    if (fsize < C8_ROM_MIN || fsize > C8_ROM_MAX) {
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
 * UzeNet Emulator Hub (uzenet-emunet) UMX1 Client ("chip8" Platform)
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

    /* Identify platform: "chip8" (5 chars) */
    uint8_t hello[7] = { EN_C_HELLO, 5u, 'c', 'h', 'i', 'p', '8' };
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
    while (g_pub_count < UC8_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1]; uint8_t cnt = d[3]; uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UC8_MAX_PUB && pos + 21u <= dl; i++) {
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
                for (uint8_t i = 0u; i < cnt && g_room_count < UC8_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    r->id = d[pos]; r->players = d[pos + 1u];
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
                        ? COL_WHITE : ((uint8_t)(x - 10u) < fill ? COL_AMBER : COL_SLATE);
            row_set_px(g_row_buf, x, col);
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static uint8_t emunet_download_public_rom(uint8_t sel) {
    if (sel >= g_pub_count) return 0u;
    const pub_rom_t *rom = &g_pub_roms[sel];
    if (rom->size < C8_ROM_MIN || rom->size > C8_ROM_MAX) return 0u;

    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("DOWNLOADING .CH8:"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(76u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    draw_progress_bar(98u, 0ul, rom->size);
    while (off < rom->size) {
        draw_progress_bar(98u, off, rom->size);
        uint16_t want = (rom->size - off > UC8_NET_CHUNK) ? UC8_NET_CHUNK : (uint16_t)(rom->size - off);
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
    fb_fill_rows(0u, COLECO_FB_HEIGHT, (uint8_t)((g_pal_mode & 3u) << 1));
    fb_draw_hud_bar();
    memset(g_dirty_strips, 0, sizeof(g_dirty_strips));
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
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_emu_running = 1u;
    enter_game_display();
}

static uint8_t emunet_host_room(void) {
    if (!g_rom_size || g_rom_size > C8_ROM_MAX || !emunet_connect()) return 0u;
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
    strcpy_P(msg, PSTR("CHIP-8 ROOM #00"));
    msg[13] = (char)('0' + ((g_net_room / 10u) % 10u));
    msg[14] = (char)('0' + (g_net_room % 10u));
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
                uint16_t rlen = UC8_NET_CHUNK;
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

    uint8_t req[2] = { EN_C_JOIN_ROOM, rid };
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
                rsize = rd_le32(d + 4u); rcrc = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u); rname[12] = '\0';
                joined = 1u; break;
            }
        }
    }
    if (!joined || rsize < C8_ROM_MIN || rsize > C8_ROM_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_rom_size == rsize && g_rom_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_fn[13];
        if (sd_find_matching_rom(rsize, rcrc, match_fn)) {
            if (load_rom_from_sd(match_fn)) have_rom = 1u;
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
 * 3-Tab CHIP-8 / SCHIP Browser ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    draw_c8_header();

    fb_fill_rows(28u, 16u, COL_SLATE);
    fb_draw_text_row(29u, 2u,
                     g_menu_tab == TAB_SD ? PSTR("[SD]     PUBLIC   NET2P") :
                     g_menu_tab == TAB_PUBLIC ? PSTR(" SD     [PUBLIC]  NET2P") :
                                                PSTR(" SD      PUBLIC  [NET2P]"),
                     COL_YELLOW, COL_SLATE, 1u, 1u);
    fb_fill_rows(44u, 2u, COL_AMBER);
    fb_fill_rows(46u, 114u, COL_BLACK);

    if (g_menu_tab == TAB_SD) {
        if (!g_sd_ok || g_sd_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO .CH8 ROMS ON SD"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(90u, 8u, PSTR("PRESS R FOR PUBLIC"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_sd_sel >= 6u) ? (uint8_t)(g_sd_sel - 5u) : 0u;
            for (uint8_t row = 0u; row < 6u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_sd_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_sd_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_NAVY : COL_BLACK;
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
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC .CH8 ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 6u) ? (uint8_t)(g_pub_sel - 5u) : 0u;
            for (uint8_t row = 0u; row < 6u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_pub_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_NAVY : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                uint8_t n = 0u;
                while (g_pub_roms[idx].name[n] && n < 12u) { line[2 + n] = g_pub_roms[idx].name[n]; n++; }
                uint16_t sz = (uint16_t)g_pub_roms[idx].size;
                if (sz >= 1024u) {
                    uint8_t kb = (uint8_t)((sz + 1023u) >> 10);
                    line[16] = (kb >= 10u) ? (char)('0' + (kb / 10u)) : ' ';
                    line[17] = (char)('0' + (kb % 10u));
                    line[18] = 'K';
                } else {
                    line[16] = (sz >= 100u) ? (char)('0' + ((sz / 100u) % 10u)) : ' ';
                    line[17] = (sz >= 10u)  ? (char)('0' + ((sz / 10u) % 10u)) : ' ';
                    line[18] = (char)('0' + (sz % 10u));
                    line[19] = 'B';
                }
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
            fb_draw_text_row(84u, 8u, PSTR("X:HOST 2P ROOM"), COL_EMERALD, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (row == g_room_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_NAVY : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                line[1] = '#';
                line[2] = (char)('0' + ((g_rooms[row].id / 10u) % 10u));
                line[3] = (char)('0' + (g_rooms[row].id % 10u));
                uint8_t n = 0u;
                while (g_rooms[row].name[n] && n < 12u) { line[5 + n] = g_rooms[row].name[n]; n++; }
                line[18] = (char)('0' + g_rooms[row].players);
                line[19] = '/';
                line[20] = '2';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    }

    fb_fill_rows(160u, 2u, COL_AMBER);
    fb_fill_rows(162u, 30u, COL_NAVY);
    fb_draw_text_row(163u, 4u,
                     g_menu_tab == TAB_NETPLAY ? PSTR("A:JOIN X:HOST Y:REFR")
                                               : PSTR("A:PLAY X:HOST L/R:TB"),
                     COL_EMERALD, COL_NAVY, 1u, 1u);
    fb_draw_text_row(177u, 4u, PSTR("64X32 / 128X64 SCHIP"), COL_CYAN, COL_NAVY, 1u, 1u);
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
                fb_draw_text_row(70u, 8u, PSTR("LOADING .CH8 ROM.."), COL_YELLOW, COL_BLACK, 1u, 1u);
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
 * 16-Key CHIP-8 Hex Keypad Encoding (Non-Overlapping P1 & P2) & Video Pull
 * ========================================================================= */
/* P1: Up=2, Left=4, A=5, Right=6, Down=8, B=0, Y=1, L=7, R=9, Start=A */
static uint16_t encode_c8_p1(uint16_t j) {
    uint16_t k = 0u;
    if (j & BTN_B)     k |= (uint16_t)(1u << 0x0);
    if (j & BTN_Y)     k |= (uint16_t)(1u << 0x1);
    if (j & BTN_UP)    k |= (uint16_t)(1u << 0x2);
    if (j & BTN_LEFT)  k |= (uint16_t)(1u << 0x4);
    if (j & BTN_A)     k |= (uint16_t)(1u << 0x5);
    if (j & BTN_RIGHT) k |= (uint16_t)(1u << 0x6);
    if (j & BTN_SL)    k |= (uint16_t)(1u << 0x7);
    if (j & BTN_DOWN)  k |= (uint16_t)(1u << 0x8);
    if (j & BTN_SR)    k |= (uint16_t)(1u << 0x9);
    if (j & BTN_START) k |= (uint16_t)(1u << 0xA);
    return k;
}
/* P2: Up=C, Down=D, Left=3, Right=E, A=F, B=B (zero overlap with P1!) */
static uint16_t encode_c8_p2(uint16_t j) {
    uint16_t k = 0u;
    if (j & BTN_LEFT)  k |= (uint16_t)(1u << 0x3);
    if (j & BTN_B)     k |= (uint16_t)(1u << 0xB);
    if (j & BTN_UP)    k |= (uint16_t)(1u << 0xC);
    if (j & BTN_DOWN)  k |= (uint16_t)(1u << 0xD);
    if (j & BTN_RIGHT) k |= (uint16_t)(1u << 0xE);
    if (j & BTN_A)     k |= (uint16_t)(1u << 0xF);
    return k;
}

static void c8_pull_video_strips(void) {
    for (uint8_t sent = 0u; sent < 16u; sent++) {
        if (!cp_uart_safe_for_strip()) break;
        uint8_t found = 0xFFu;
        for (uint8_t k = 0u; k < 48u; k++) {
            uint8_t s = (uint8_t)(g_scan_strip + k);
            if (s >= 48u) s = (uint8_t)(s - 48u);
            if (g_dirty_strips[s >> 3] & (uint8_t)(1u << (s & 7u))) { found = s; break; }
        }
        if (found == 0xFFu) break;

        uint16_t y0 = (uint16_t)found * 4u;
        coproc_cmd_fb_read_lines_t req = { y0, 4u, COPROC_FB_PACK_DIRTY_RLE, 0u };
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;

        g_dirty_strips[found >> 3] &= (uint8_t)~(1u << (found & 7u));
        g_scan_strip = (uint8_t)(found + 1u);
        if (g_scan_strip >= 48u) g_scan_strip = 0u;

        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        if (plen < sizeof(coproc_rsp_fb_lines_t) + 1u) continue;
        coproc_rsp_fb_lines_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = (rsp.line_count > 4u) ? 4u : rsp.line_count;
        uint16_t mbytes = (uint16_t)((lc + 7u) >> 3);
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + mbytes);
        if (pos > plen) continue;
        const uint8_t *dmask = pl + sizeof(coproc_rsp_fb_lines_t);

        for (uint16_t i = 0u; i < lc; i++) {
            if (!(dmask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
            uint8_t out_x = 0u;
            while (pos < plen) {
                uint8_t ctrl = pl[pos++];
                if (ctrl == COPROC_RLE_EOL) break;
                if (ctrl & 0x80u) {
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                    if (pos >= plen) break;
                    uint8_t v = pl[pos++];
                    while (run-- && out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && pos < plen) {
                        uint8_t v = pl[pos++];
                        if (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                    }
                }
            }
            while (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = 0u;
            fb_write_row((uint16_t)(y0 + i), g_row_buf);
        }
    }
}

static void c8_step_one_frame(uint16_t keys) {
    uint8_t ctl = (uint8_t)(g_pal_mode & 3u);
    if (g_force_redraw) {
        ctl |= 0x80u;
        g_force_redraw = 0u;
    }
    (void)c8_vm_step(keys, ctl, 1u);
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
    draw_c8_header();
    fb_draw_text_row(40u, 8u, PSTR("64X32 / 128X64 SCHIP"), COL_CYAN, COL_NAVY, 1u, 1u);
    fb_draw_text_row(70u, 8u, PSTR("MOUNTING SD CARD..."), COL_YELLOW, COL_NAVY, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_EMERALD : COL_YELLOW, COL_NAVY, 1u, 1u);

    if (!uc8_coproc_init()) {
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

        if (pressed0 & BTN_X) {
            run_sd_browser();
            continue;
        }
        if (pressed0 & BTN_SELECT) {
            g_pal_mode = (uint8_t)((g_pal_mode + 1u) & 3u);
        }

        uint16_t keys16 = (uint16_t)(encode_c8_p1(j0) | encode_c8_p2(ReadJoypad(1)));

        if (g_net_state == NET_PLAYING) {
            uint16_t my_keys = (g_net_seat == 0u) ? encode_c8_p1(j0) : encode_c8_p2(j0);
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
                if (++resend_cnt >= 15u) {
                    resend_cnt = 0u;
                    uint8_t rp[5];
                    rp[0] = EN_C_INPUT; wr_le16(rp + 1u, g_net_exec_step); wr_le16(rp + 3u, my_keys);
                    (void)emunet_send(rp, sizeof(rp));
                }
                if (++wait_frames >= 600u) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
            }
            keys16 = (uint16_t)(g_net_ring[slot].p1 | g_net_ring[slot].p2);
            g_net_ring[slot].valid = 0u;
            g_net_exec_step++;

            uint8_t pkt[5];
            pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, my_keys);
            (void)emunet_send(pkt, sizeof(pkt));
        }

        /* Single VBLANK-safe VM_STEP right at start of VBLANK, then audio & strips */
        c8_step_one_frame(keys16);
        UosAudioService();
        c8_pull_video_strips();

    next_frame:;
    }
}
