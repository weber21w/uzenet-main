/*
 * UATOM — Acorn Atom (1980) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture:
 *   - 6502 CPU @ 1.0 MHz on ESP8266 / WebAssembly coprocessor
 *   - Intel 8255 PPI ($B000-$B3FF) & MOS 6522 VIA ($B800-$BFFF) in vmcc IO_HOOK_VM
 *   - Full Motorola MC6847 VDG (all 9 modes: Mode 0 32x16 text+SG4, CLEAR 1..4a
 *     4-color graphics, CLEAR 1a..4 256x192 hires) rendered on the coprocessor
 *     GPU into a 256x192 packed 2bpp framebuffer and streamed via DIRTY_RLE at
 *     1,789,772 bps into Uzebox SPI RAM Bank 0 (288x216 4+4 split-palette)!
 *   - Cycle-accurate 1-bit speaker (8255 Port C bit 2 & BSR) via coprocessor
 *     APU pin-stream integrator -> 15,734 Hz 8-bit PCM -> HSync double-buffered
 *     PCM audio!
 *   - Automatic SD ROM loading (ABASIC.ROM + AKERNEL.ROM + optional AFLOAT.ROM
 *     or combined ATOM.ROM) with built-in clean-room 6502 Atom OS fallback,
 *     plus SD card browser for loading .ATM programs!
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>

#include "uos_display.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "videoModeUzeOS/videoModeUzeOS.h"
#include "kernel/petitfatfs/pff.h"

#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/un_pa7.h"

#include "atom_io_vm_gen.h"
#include "atom_assets.h"

extern volatile uint8_t uzos_hires_r27_hi;
extern volatile uint8_t uzos_hires_r27_lo;
extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match atom_io_vm.c!) */
#define SLOT_RAM      0u
#define SLOT_ROM      1u
#define SLOT_VM_DATA  2u
#define SLOT_VM_CODE  3u
#define SLOT_FONT     4u
#define SLOT_LUT_1X   5u
#define SLOT_LUT_2X   6u
#define SLOT_C2_P1    7u
#define SLOT_C2_P2    8u
#define SLOT_C2_P3    9u

#define ATOM_FB_X_OFF   4u    /* 16px left border (4 bytes @ 2bpp) inside 288px */
#define ATOM_FB_Y_OFF   4u    /* 4px top border inside 200px workspace */
#define ATOM_STRIDE_B   64u   /* 256px @ 2bpp = 64 bytes/row */
#define ATOM_RX_CAP     560u  /* Wave 2 FRAME_SYNC adaptive 256/528 B + framing */
#define ATOM_MAX_PUB    10u
#define ATOM_NET_CHUNK  192u

/* UzeNet Emulator Hub (uzenet-emunet) UMX1 server defaults */
#ifndef EMUNET_IP_0
#define EMUNET_IP_0     54u
#define EMUNET_IP_1     91u
#define EMUNET_IP_2     103u
#define EMUNET_IP_3     195u
#endif
#ifndef EMUNET_PORT
#define EMUNET_PORT     8448u
#endif
#define EMUNET_SID        0x55454D55ul /* "UEMU" */
#define UMX_SVC_EMUNET    0x09u
#define UMX_FLAG_UNREL    0x01u

#define EN_C_HELLO        0x01u
#define EN_C_LIST_ROMS    0x10u
#define EN_C_GET_ROM      0x11u
#define EN_C_GET_SYS_ROM  0x12u
#define EN_S_HELLO_OK     0x81u
#define EN_S_ROM_LIST     0x90u
#define EN_S_ROM_DATA     0x91u
#define EN_S_SYS_ROM_DATA 0x92u

#define TAB_SD            0u
#define TAB_PUBLIC        1u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1UATOM001";

/* Column-major 5x7 HUD/menu font (ASCII 32..126) */
static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State (kept compact for >1 KiB AVR stack headroom)
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[ATOM_RX_CAP];
static uint8_t      g_row_buf[72];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_big_strip = 0u;
static uint8_t      g_snap_saved = 0u;
static uint32_t     g_snap_flash_off = 0x10000ul;
static uint32_t     g_snap_gen = 1ul;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static uint8_t      g_ram_pages = 4u;    /* 4 = 16 KiB ($0000-$3FFF), 3 = 12 KiB */
static uint8_t      g_has_ext_rom = 0u;  /* 0=built-in, 1=SD, 2=NET */
static uint8_t      g_init_err = 0u;
static uint8_t      g_last_vdg_mode = 0xFFu;
static uint8_t      g_last_vdg_css  = 0xFFu;

typedef struct {
    uint8_t  idx;
    uint32_t size;
    uint32_t crc32;
    char     name[13];
} pub_rom_t;

static uint8_t      g_menu_tab = TAB_SD;
static uint8_t      g_net_conn = 0u;
static uint8_t      g_net_sys_cnt = 0u;
static pub_rom_t    g_pub_roms[ATOM_MAX_PUB];
static uint8_t      g_pub_count = 0u;
static uint8_t      g_pub_sel = 0u;

/* Atom 10x6 keyboard matrix + modifiers (active low: 1 = released, 0 = pressed) */
static uint8_t g_kb_host[12];
static uint8_t g_kb_ps2_present = 0u;
static uint8_t g_kb_is_up = 0u;
static uint8_t g_kb_is_ext = 0u;
static uint8_t g_kb_f12_pressed = 0u;
static uint8_t      g_kb_nav_press = 0u;      /* bit0=UP bit1=DN bit2=ENT bit3=ESC */
static uint16_t     g_prev_joy = 0u;

/* FAST16 4-bit ADPCM decoder state (2:1 UART savings on 15,734 Hz audio!) */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

/* Petit FatFs state */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;

/* =========================================================================
 * Low-level UART @ 9600 / 115200 / 1,789,772 bps
 * ========================================================================= */
static __attribute__((unused)) void cp_uart_9600(void) {
    UCSR0A = 0u;
    UBRR0H = 0u;
    UBRR0L = 185u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static __attribute__((unused)) void cp_uart_115200(void) {
    UCSR0A = _BV(U2X0);
    UBRR0H = 0u;
    UBRR0L = 30u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static __attribute__((unused)) void cp_uart_1789k(void) {
    UCSR0A = _BV(U2X0);
    UBRR0H = 0u;
    UBRR0L = 1u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_put(void *u, uint8_t b) {
    (void)u;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UCSR0A |= _BV(TXC0);
    UDR0 = b;
}

static __attribute__((unused)) void cp_tx_drain(void) {
    while (!(UCSR0A & _BV(TXC0))) {}
}

static __attribute__((unused)) void cp_puts_P(const char *s) {
    uint8_t c;
    while ((c = pgm_read_byte(s++)) != 0u) cp_put(0, c);
}

static uint8_t cp_getc_timeout(uint8_t *out, uint32_t spins) {
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            *out = UDR0;
            return 1u;
        }
    }
    return 0u;
}

static __attribute__((unused)) uint8_t cp_wait_substr_P(const char *needle, uint32_t max_spins) {
    uint8_t nlen = (uint8_t)strlen_P(needle);
    uint8_t match = 0u, b;
    while (max_spins) {
        if (!cp_getc_timeout(&b, 4096ul)) {
            max_spins = (max_spins > 4096ul) ? (max_spins - 4096ul) : 0ul;
            continue;
        }
        if (b == pgm_read_byte(needle + match)) {
            if (++match == nlen) return 1u;
        } else {
            match = (b == pgm_read_byte(needle)) ? 1u : 0u;
        }
    }
    return 0u;
}

static uint8_t cp_next_seq(void) {
    uint8_t s = g_seq++;
    if (!g_seq) g_seq = 1u;
    return s;
}

static uint8_t cp_uart_safe_now(uint8_t need_long) {
    if (g_video_off) return 1u;
    if (uos_spi_video_request || uos_spi_video_active) return 0u;
    if (sync_phase != 3u) return 1u;
    if (sync_pulse <= 26u) return 1u;
    return need_long ? 0u : (uint8_t)(sync_pulse >= 231u);
}

static void cp_wait_uart_safe(uint8_t need_long) {
    if (!g_cp_ready || g_video_off) return;
    while (!cp_uart_safe_now(need_long)) {}
}

static uint8_t cp_wait_rsp(uint8_t expect_op, uint8_t expect_seq) {
    uint8_t b;
    uint32_t idle = 0ul;
    uint32_t max_idle = g_cp_ready ? 120000ul : 600000ul;
    ucp_avr_rx_reset(&g_rx);
    while (idle < max_idle) {
        if (!cp_getc_timeout(&b, 1024ul)) {
            idle += 1024ul;
            continue;
        }
        idle = 0ul;
        if (ucp_avr_rx_feed(&g_rx, b)) {
            return (g_rx.hdr.opcode == expect_op && g_rx.hdr.seq == expect_seq) ? 1u : 0u;
        }
    }
    return 0u;
}

static uint8_t cp_send_cmd_flags(uint8_t op, uint8_t extra_flags,
                                 const void *pl, uint16_t len, uint8_t expect_rsp) {
    if (expect_rsp) cp_wait_uart_safe((uint8_t)(op == COPROC_CMD_CPU_STEP));
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(op, seq, (uint8_t)(COPROC_FLAG_NO_CRC | extra_flags), pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}

static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    return cp_send_cmd_flags(op, 0u, pl, len, expect_rsp);
}

static uint8_t cp_flash_slot_open(const char *tag_p, uint32_t byte_len, uint32_t crc32,
                                  uint32_t fallback_off, uint32_t *out_off, uint8_t *out_st) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(req.tag, tag_p, 8u);
    req.byte_len = byte_len;
    req.crc32    = crc32;
    if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT) ||
        g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) {
        *out_off = fallback_off;
        *out_st  = COPROC_FSLOT_ST_MISS;
        return 1u;
    }
    coproc_rsp_flash_slot_t rsp;
    memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
    if (rsp.status != COPROC_FSLOT_ST_HIT && rsp.status != COPROC_FSLOT_ST_MISS) return 0u;
    *out_off = rsp.flash_offset;
    *out_st  = rsp.status;
    return 1u;
}

static void cp_flash_slot_commit(const char *tag_p, uint32_t byte_len, uint32_t crc32) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op = COPROC_FSLOT_OP_COMMIT;
    memcpy_P(req.tag, tag_p, 8u);
    req.byte_len = byte_len;
    req.crc32    = crc32;
    (void)cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT);
}

static uint8_t cp_arena_load_stream(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                    uint16_t byte_offset, uint16_t chunk_len,
                                    const uint8_t *pgm_src, uint8_t fill_byte, uint8_t use_pgm) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + chunk_len);
    coproc_cmd_arena_load_t cmd = {
        .slot_id = slot_id, .buf_type = buf_type,
        .byte_offset = byte_offset, .total_bytes = total_bytes
    };
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_ARENA_LOAD, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0; i < chunk_len; i++) {
        cp_put(0, use_pgm ? pgm_read_byte(pgm_src + i) : fill_byte);
    }
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_arena_load_ram(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                 uint16_t byte_offset, const uint8_t *src, uint16_t chunk_len,
                                 uint8_t no_ack) {
    if (!no_ack) cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + chunk_len);
    coproc_cmd_arena_load_t cmd = {
        .slot_id = slot_id, .buf_type = buf_type,
        .byte_offset = byte_offset, .total_bytes = total_bytes
    };
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_ARENA_LOAD, seq,
        (uint8_t)(COPROC_FLAG_NO_CRC | (no_ack ? COPROC_FLAG_NO_ACK : 0u)),
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0; i < chunk_len; i++) cp_put(0, src[i]);
    if (no_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

/* =========================================================================
 * SPI RAM 2bpp Drawing Helpers (288x216 = 72 B/row in Bank 0)
 * ========================================================================= */
static void fb_clear_region(uint16_t y0, uint16_t y1, uint8_t fill_col) {
    uint8_t fill = (uint8_t)((fill_col & 3u) * 0x55u);
    memset(g_row_buf, fill, UZEOS_FB_STRIDE);
    for (uint16_t y = y0; y < y1; y++) {
        UosSpiWrite(0u, (uint16_t)(y * UZEOS_FB_STRIDE), g_row_buf, UZEOS_FB_STRIDE);
    }
}

/* Draw a 5x7 ASCII string (RAM or PROGMEM) into Bank 0 SPI RAM at pixel (px, py) */
static void fb_draw_str_impl(uint16_t px, uint16_t py, const char *s, uint8_t is_pgm, uint8_t fg, uint8_t bg) {
    uint16_t len = 0u;
    while (len < 48u) {
        char c = is_pgm ? (char)pgm_read_byte(s + len) : s[len];
        if (!c) break;
        len++;
    }
    for (uint8_t r = 0u; r < 7u; r++) {
        uint16_t row_addr = (uint16_t)((py + r) * UZEOS_FB_STRIDE);
        UosSpiRead(0u, row_addr, g_row_buf, UZEOS_FB_STRIDE);
        uint16_t x = px;
        for (uint16_t ci = 0u; ci < len; ci++) {
            uint8_t ch = is_pgm ? pgm_read_byte(s + ci) : (uint8_t)s[ci];
            if (ch < 32u || ch > 126u) ch = 32u;
            uint8_t gi = (uint8_t)(ch - 32u);
            for (uint8_t gx = 0u; gx < 6u; gx++, x++) {
                if (x >= UZEOS_SCREEN_W) break;
                uint8_t on = (gx < 5u) ? ((pgm_read_byte(&hud_font5x7[gi][gx]) >> r) & 1u) : 0u;
                uint8_t col = on ? fg : bg;
                uint8_t bi = (uint8_t)(x >> 2);
                uint8_t sh = (uint8_t)(6u - ((uint8_t)(x & 3u) * 2u));
                g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & ~(3u << sh)) | ((col & 3u) << sh));
            }
        }
        UosSpiWrite(0u, row_addr, g_row_buf, UZEOS_FB_STRIDE);
    }
}

static void fb_draw_str(uint16_t px, uint16_t py, const char *s, uint8_t fg, uint8_t bg) {
    fb_draw_str_impl(px, py, s, 0u, fg, bg);
}

static void fb_draw_str_P(uint16_t px, uint16_t py, const char *s, uint8_t fg, uint8_t bg) {
    fb_draw_str_impl(px, py, s, 1u, fg, bg);
}

/* =========================================================================
 * Authentic MC6847 VDG Palette Switching (Bank 0) & Independent HUD (Bank 1)
 * ========================================================================= */
static void apply_mc6847_palette(uint8_t mode, uint8_t css) {
    uint8_t p[4];
    if ((mode & 1u) == 0u) {
        /* Mode 0: Text + Semigraphics 4 */
        if (!css) {
            p[0] = 0x00u; /* Black */
            p[1] = 0x38u; /* MC6847 Phosphor Green */
            p[2] = 0x3Fu; /* Yellow */
            p[3] = 0x07u; /* Red */
        } else {
            p[0] = 0x00u; /* Black */
            p[1] = 0xFFu; /* Buff/White */
            p[2] = 0xF8u; /* Cyan */
            p[3] = 0x1Fu; /* Orange */
        }
    } else if ((mode & 2u) == 0u) {
        /* 4-Color Graphics (CLEAR 1, 2, 3, 4a) */
        if (!css) {
            p[0] = 0x38u; /* Green */
            p[1] = 0x3Fu; /* Yellow */
            p[2] = 0xC0u; /* Blue */
            p[3] = 0x07u; /* Red */
        } else {
            p[0] = 0xFFu; /* Buff/White */
            p[1] = 0xF8u; /* Cyan */
            p[2] = 0xC7u; /* Magenta */
            p[3] = 0x1Fu; /* Orange */
        }
    } else {
        /* 2-Color Hires Graphics (CLEAR 1a, 2a, 3a, 4) */
        p[0] = 0x00u;
        p[1] = css ? 0xFFu : 0x38u;
        p[2] = css ? 0xADu : 0x18u;
        p[3] = 0xFFu;
    }
    for (uint8_t i = 0; i < 4u; i++) UosVideoSetPaletteBank(0u, i, p[i]);
}

static const char k_mode_names[9][9] PROGMEM = {
    "M0:TXT", "C1:64C", "C1A:128", "C2:128C",
    "C2A:128", "C3:128C", "C3A:128", "C4A:128C", "C4:256"
};

static uint8_t append_P(char *dst, uint8_t p, const char *src) {
    char c;
    while ((c = (char)pgm_read_byte(src++)) != 0 && p < 47u) dst[p++] = c;
    return p;
}

static void draw_hud_bar(uint8_t mode, uint8_t css) {
    uint8_t mi = ((mode & 1u) == 0u) ? 0u : (uint8_t)(1u + ((mode >> 1) & 7u));
    char line[48];
    uint8_t p = 0u;

    fb_clear_region(200u, 216u, 2u); /* Navy HUD bar */
    /* Thin gold divider line at y=200 */
    memset(g_row_buf, 0xFFu, UZEOS_FB_STRIDE);
    UosSpiWrite(0u, (uint16_t)(200u * UZEOS_FB_STRIDE), g_row_buf, UZEOS_FB_STRIDE);

    p = append_P(line, p, PSTR("UATOM 1MHZ "));
    p = append_P(line, p, k_mode_names[mi]);
    p = append_P(line, p, css ? PSTR(" CSS1 ") : PSTR(" CSS0 "));
    p = append_P(line, p, g_has_ext_rom ? PSTR("ROM:ATOM ") : PSTR("ROM:UATOM "));
    if (g_hud_toast == 1u)      p = append_P(line, p, PSTR("SAVED!    "));
    else if (g_hud_toast == 2u) p = append_P(line, p, PSTR("LOADED!   "));
    else                        p = append_P(line, p, PSTR("F12/SEL:SD"));
    line[p] = 0;

    fb_draw_str(4u, 205u, line, 1u, 2u);
}

/* =========================================================================
 * Coprocessor Audio Callback for UNOS Double-Buffered HSync Mixer (15,734 Hz)
 * Uses FAST16 4-bit ADPCM (131 B/frame = 0.73 ms @ 1.79 Mbps!)
 * ========================================================================= */
static uint8_t adpcm4_decode_nib(uint8_t code) {
    uint8_t step = pgm_read_byte(&k_adpcm4_steps[g_adpcm_state & 15u]);
    uint8_t mag = (uint8_t)(code & 7u);
    uint16_t prod = (uint16_t)((uint8_t)(mag * 2u + 1u)) * (uint16_t)step;
    uint8_t delta = (uint8_t)((prod + 4u) >> 3);
    if (delta == 0u) delta = 1u;
    else if (delta > 127u) delta = 127u;
    if (code & 8u) g_adpcm_accum = (uint8_t)(g_adpcm_accum - delta);
    else           g_adpcm_accum = (uint8_t)(g_adpcm_accum + delta);
    int8_t ns = (int8_t)(g_adpcm_state & 15u) + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (ns < 0) ns = 0;
    else if (ns > 15) ns = 15;
    g_adpcm_state = (uint8_t)ns;
    return g_adpcm_accum;
}

static void adpcm4_decode_buf(volatile uint8_t *dst, uint16_t samples,
                              const uint8_t *enc, uint16_t avail) {
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < avail && out < samples; i++) {
        uint8_t b = enc[i];
        dst[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < samples) dst[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < samples) dst[out++] = g_adpcm_accum;
}

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    coproc_cmd_apu_render_t ren;
    ren.sample_count = samples;
    ren.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ren.flags = 0u;
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    adpcm4_decode_buf(dst, samples, pl + sizeof(coproc_rsp_apu_pcm_t),
                      (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t)));
}

/* =========================================================================
 * PS/2 Set-2 Raw Make/Break -> Authentic Acorn Atom 10x6 Keyboard Matrix
 * ========================================================================= */
#define PS2_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS() asm volatile("lpm\n\t")

static void ps2_start(void) {
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0; i < 5u; i++) PS2_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    for (uint8_t i = 0; i < 5u; i++) PS2_WAIT_200NS();
}

static uint8_t ps2_xfer(uint8_t cmd) {
    uint8_t data = 0u;
    for (uint8_t i = 0; i < 8u; i++) {
        data <<= 1;
        if (cmd & 0x80u) JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
        else             JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        cmd <<= 1;
        PS2_WAIT_100NS();
        if (JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) data |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    }
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    return data;
}

static void kb_init(void) {
    for (uint8_t i = 0; i < 10u; i++) g_kb_host[i] = 0x3Fu;
    g_kb_host[10] = 0xC0u;
    g_kb_host[11] = 0x40u;

    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    ps2_start();
    (void)ps2_xfer(0x02u); /* KB_SEND_DEVICE_ID */
    for (uint8_t i = 0; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer(0x01u); /* KB_SEND_END */
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    g_kb_ps2_present = (id == 0xCCu) ? 1u : 0u;
}

static void kb_set_key(uint8_t row, uint8_t col, uint8_t down) {
    if (row >= 10u || col >= 6u) return;
    uint8_t bit = (uint8_t)(1u << col);
    if (down) g_kb_host[row] &= (uint8_t)~bit;
    else      g_kb_host[row] |= bit;
}

/* Map PS/2 Set-2 scancode -> Atom (row << 4 | col), 0xFF = unmapped */
static uint8_t ps2_to_atom_rc(uint8_t sc, uint8_t ext) {
    if (ext) {
        if (sc == 0x72u || sc == 0x75u) return (2u << 4) | 0u; /* Up/Down */
        if (sc == 0x6Bu || sc == 0x74u) return (3u << 4) | 0u; /* Left/Right */
        return 0xFFu;
    }
    switch (sc) {
        case 0x76u: return (0u << 4) | 5u; /* ESC */
        case 0x15u: return (0u << 4) | 4u; /* Q */
        case 0x34u: return (0u << 4) | 3u; /* G */
        case 0x4Eu: return (0u << 4) | 2u; /* - */
        case 0x26u: return (0u << 4) | 1u; /* 3 */

        case 0x1Au: return (1u << 4) | 5u; /* Z */
        case 0x4Du: return (1u << 4) | 4u; /* P */
        case 0x2Bu: return (1u << 4) | 3u; /* F */
        case 0x41u: return (1u << 4) | 2u; /* , */
        case 0x1Eu: return (1u << 4) | 1u; /* 2 */

        case 0x35u: return (2u << 4) | 5u; /* Y */
        case 0x44u: return (2u << 4) | 4u; /* O */
        case 0x24u: return (2u << 4) | 3u; /* E */
        case 0x4Cu: return (2u << 4) | 2u; /* ; */
        case 0x16u: return (2u << 4) | 1u; /* 1 */

        case 0x22u: return (3u << 4) | 5u; /* X */
        case 0x31u: return (3u << 4) | 4u; /* N */
        case 0x23u: return (3u << 4) | 3u; /* D */
        case 0x52u: return (3u << 4) | 2u; /* ' -> : */
        case 0x45u: return (3u << 4) | 1u; /* 0 */

        case 0x1Du: return (4u << 4) | 5u; /* W */
        case 0x3Au: return (4u << 4) | 4u; /* M */
        case 0x21u: return (4u << 4) | 3u; /* C */
        case 0x46u: return (4u << 4) | 2u; /* 9 */
        case 0x66u: return (4u << 4) | 1u; /* Backspace -> DEL */

        case 0x2Au: return (5u << 4) | 5u; /* V */
        case 0x4Bu: return (5u << 4) | 4u; /* L */
        case 0x32u: return (5u << 4) | 3u; /* B */
        case 0x3Eu: return (5u << 4) | 2u; /* 8 */
        case 0x55u: return (5u << 4) | 0u; /* = -> ^ */

        case 0x3Cu: return (6u << 4) | 5u; /* U */
        case 0x42u: return (6u << 4) | 4u; /* K */
        case 0x1Cu: return (6u << 4) | 3u; /* A */
        case 0x3Du: return (6u << 4) | 2u; /* 7 */
        case 0x5Au: return (6u << 4) | 1u; /* Enter -> RETURN */
        case 0x5Bu: return (6u << 4) | 0u; /* ] */

        case 0x2Cu: return (7u << 4) | 5u; /* T */
        case 0x3Bu: return (7u << 4) | 4u; /* J */
        case 0x0Eu: return (7u << 4) | 3u; /* ` -> @ */
        case 0x36u: return (7u << 4) | 2u; /* 6 */
        case 0x5Du: return (7u << 4) | 0u; /* \ */

        case 0x1Bu: return (8u << 4) | 5u; /* S */
        case 0x43u: return (8u << 4) | 4u; /* I */
        case 0x4Au: return (8u << 4) | 3u; /* / */
        case 0x2Eu: return (8u << 4) | 2u; /* 5 */
        case 0x54u: return (8u << 4) | 0u; /* [ */

        case 0x2Du: return (9u << 4) | 5u; /* R */
        case 0x33u: return (9u << 4) | 4u; /* H */
        case 0x49u: return (9u << 4) | 3u; /* . */
        case 0x25u: return (9u << 4) | 2u; /* 4 */
        case 0x29u: return (9u << 4) | 0u; /* SPACE */
        default: return 0xFFu;
    }
}

static void kb_poll_ps2(void) {
    if (!g_kb_ps2_present) return;
    for (uint8_t limit = 0u; limit < 12u; limit++) {
        ps2_start();
        uint8_t sc = ps2_xfer(0x00u); /* KB_SEND_KEY */
        (void)ps2_xfer(0x01u);        /* KB_SEND_END */
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        if (sc == 0u || sc == 0xFFu) break;
        if (sc == 0xF0u) { g_kb_is_up = 1u; continue; }
        if (sc == 0xE0u) { g_kb_is_ext = 1u; continue; }
        uint8_t down = g_kb_is_up ? 0u : 1u;
        uint8_t ext = g_kb_is_ext;
        g_kb_is_up = 0u;
        g_kb_is_ext = 0u;

        /* F12 (0x07) or Tab (0x0D) opens SD Browser */
        if (!ext && (sc == 0x07u || sc == 0x0Du)) {
            if (down) g_kb_f12_pressed = 1u;
            continue;
        }
        /* Track navigation keys for SD/PUBLIC browser overlay */
        if (down) {
            if (ext && sc == 0x75u)  g_kb_nav_press |= 0x01u; /* Up */
            if (ext && sc == 0x72u)  g_kb_nav_press |= 0x02u; /* Down */
            if (!ext && sc == 0x5Au) g_kb_nav_press |= 0x04u; /* Enter */
            if (!ext && sc == 0x76u) g_kb_nav_press |= 0x08u; /* Esc */
            if (ext && sc == 0x6Bu)  g_kb_nav_press |= 0x10u; /* Left */
            if (ext && sc == 0x74u)  g_kb_nav_press |= 0x20u; /* Right */
        }
        /* Shift (0x12 / 0x59) & Ctrl (0x14) */
        if (!ext && (sc == 0x12u || sc == 0x59u)) {
            if (down) g_kb_host[10] &= (uint8_t)~0x80u;
            else      g_kb_host[10] |= 0x80u;
            continue;
        }
        if (sc == 0x14u) {
            if (down) g_kb_host[10] &= (uint8_t)~0x40u;
            else      g_kb_host[10] |= 0x40u;
            continue;
        }
        uint8_t rc = ps2_to_atom_rc(sc, ext);
        if (rc != 0xFFu) {
            kb_set_key((uint8_t)(rc >> 4), (uint8_t)(rc & 0x0Fu), down);
        }
    }
}

/* =========================================================================
 * Safe SD Card Access Wrapper (Arbitrated with SPI-RAM Video)
 * ========================================================================= */
static void spi_restore_fast(void) {
    PORTD |= _BV(PD6); /* SD CS high */
    PORTA |= _BV(PA4); /* SPI RAM CS high */
    SPCR = _BV(MSTR) | _BV(SPE);
    SPSR = _BV(SPI2X);
}

static uint8_t sd_mount_safe(void) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast();
    SREG = sreg;
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static uint8_t sd_load_file_to_slot(const char *path, uint8_t slot_id, uint16_t slot_total,
                                    uint16_t slot_off, uint16_t max_bytes) {
    if (!g_sd_ok) return 0u;
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_open(path);
    spi_restore_fast();
    SREG = sreg;
    if (fr != FR_OK) return 0u;

    uint16_t off = 0u;
    while (off < max_bytes) {
        UINT br = 0u;
        uint16_t want = (uint16_t)(max_bytes - off);
        if (want > 256u) want = 256u;
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_read(g_rx_buf, want, &br);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || br == 0u) break;
        if (!cp_arena_load_ram(slot_id, COPROC_BUF_RAW, slot_total,
                               (uint16_t)(slot_off + off), g_rx_buf, (uint16_t)br, 0u)) {
            return 0u;
        }
        off = (uint16_t)(off + br);
    }
    return (off > 0u) ? 1u : 0u;
}

/* =========================================================================
 * Coprocessor Session + Atom Machine Setup
 * ========================================================================= */

static uint8_t atom_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, ATOM_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 24u, 60u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_ram_pages = (pong.arena_cap >= 61440ul) ? 4u : 3u;


    /* Pause active scanout briefly during 1.79 Mbps bulk slot upload (~0.25s)
     * so boot finishes in <1.5s with zero UART/VBlank stalls. */
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    /* 1. Allocate & clear SLOT_RAM (16 KiB or 12 KiB) */
    uint16_t ram_bytes = (uint16_t)g_ram_pages * 4096u;
    for (uint16_t off = 0u; off < ram_bytes; off += 1024u) {
        if (!cp_arena_load_stream(SLOT_RAM, COPROC_BUF_RAW, ram_bytes, off, 1024u, 0, 0x00u, 0u)) { g_init_err = 4u; return 0u; }
    }

    /* 2. Load SLOT_ROM (12 KiB: $C000 ABASIC, $D000 AFLOAT, $F000 AKERNEL) */
    for (uint16_t off = 0u; off < 12288u; off += 1024u) {
        if (!cp_arena_load_stream(SLOT_ROM, COPROC_BUF_RAW, 12288u, off, 1024u, 0, 0xFFu, 0u)) { g_init_err = 5u; return 0u; }
    }
    g_has_ext_rom = 0u;
    if (g_sd_ok) {
        uint8_t got_kern = sd_load_file_to_slot("AKERNEL.ROM", SLOT_ROM, 12288u, 0x2000u, 4096u);
        uint8_t got_bas  = sd_load_file_to_slot("ABASIC.ROM",  SLOT_ROM, 12288u, 0x0000u, 4096u);
        (void)sd_load_file_to_slot("AFLOAT.ROM", SLOT_ROM, 12288u, 0x1000u, 4096u);
        if (got_kern && got_bas) {
            g_has_ext_rom = 1u;
        } else if (sd_load_file_to_slot("ATOM.ROM", SLOT_ROM, 12288u, 0x0000u, 12288u)) {
            g_has_ext_rom = 1u;
        }
    }
    if (!g_has_ext_rom) {
        /* Fallback to built-in clean-room 6502 Atom OS ROM at $F000-$FFFF */
        for (uint16_t off = 0u; off < 4096u; off += 512u) {
            if (!cp_arena_load_stream(SLOT_ROM, COPROC_BUF_RAW, 12288u,
                                      (uint16_t)(0x2000u + off), 512u,
                                      atom_builtin_rom_f000 + off, 0u, 1u)) { g_init_err = 6u; return 0u; }
        }
    }

    /* 3. Allocate & clear SLOT_VM_DATA (8 KiB: holds $8000-$97FF VRAM + VM state) */
    for (uint16_t off = 0u; off < ATOM_IO_VM_DATA_BYTES; off += 1024u) {
        if (!cp_arena_load_stream(SLOT_VM_DATA, COPROC_BUF_RAW, ATOM_IO_VM_DATA_BYTES,
                                  off, 1024u, 0, 0x00u, 0u)) { g_init_err = 7u; return 0u; }
    }

    /* 4. Upload SLOT_VM_CODE (vmcc I/O + MC6847 GPU renderer) */
    for (uint16_t off = 0u; off < ATOM_IO_VM_CODE_BYTES; off += 512u) {
        uint16_t chunk = (uint16_t)(ATOM_IO_VM_CODE_BYTES - off);
        if (chunk > 512u) chunk = 512u;
        if (!cp_arena_load_stream(SLOT_VM_CODE, COPROC_BUF_VM_CODE, ATOM_IO_VM_CODE_BYTES,
                                  off, chunk, atom_io_vm_code + off, 0u, 1u)) { g_init_err = 8u; return 0u; }
    }

    /* 5. Upload SLOT_FONT (MC6847 8x12 64-glyph font = 768 B) */
    if (!cp_arena_load_stream(SLOT_FONT, COPROC_BUF_RAW, 768u, 0u, 768u,
                              atom_mc6847_font, 0u, 1u)) { g_init_err = 9u; return 0u; }

    /* 6. Generate & upload fast MC6847 GPU bit-expansion LUTs (1,536 B total):
     *    SLOT_LUT_1X (256 B): 1bpp identity (CLEAR 4 256x192)
     *    SLOT_LUT_2X (512 B): 1bpp 2x horizontal doubled (CLEAR 1a/2a/3a)
     *    SLOT_C2_P1..P3 (256 B each): 2bpp -> 2x doubled color mask (CLEAR 2/3/4a)
     *    Uses g_rx_buf+128 as scratch so we don't allocate 256 B on the stack. */
    {
        uint8_t *t = g_rx_buf + 128u;
        for (uint16_t i = 0; i < 256u; i++) t[i] = (uint8_t)i;
        if (!cp_arena_load_ram(SLOT_LUT_1X, COPROC_BUF_RAW, 256u, 0u, t, 256u, 0u)) { g_init_err = 10u; return 0u; }

        /* 2x doubled 1bpp: 2 bytes per input byte, upload in two 256-byte halves */
        for (uint8_t half = 0u; half < 2u; half++) {
            for (uint8_t j = 0u; j < 128u; j++) {
                uint8_t v = (uint8_t)(half * 128u + j);
                uint16_t d = 0u;
                for (uint8_t b = 0u; b < 8u; b++) {
                    if (v & (uint8_t)(1u << b)) d |= (uint16_t)(3u << (b * 2u));
                }
                t[(uint16_t)j * 2u]     = (uint8_t)(d >> 8);   /* MSB byte first (row-major) */
                t[(uint16_t)j * 2u + 1u] = (uint8_t)(d & 0xFFu);
            }
            if (!cp_arena_load_ram(SLOT_LUT_2X, COPROC_BUF_RAW, 512u,
                                   (uint16_t)half * 256u, t, 256u, 0u)) { g_init_err = 11u; return 0u; }
        }

        /* 2bpp color masks for color 1, 2, 3 (each pixel doubled to 2 bits -> 1 byte!) */
        for (uint8_t col = 1u; col <= 3u; col++) {
            for (uint16_t i = 0; i < 256u; i++) {
                uint8_t m = 0u;
                for (uint8_t p = 0u; p < 4u; p++) {
                    uint8_t pv = (uint8_t)((i >> (6u - p * 2u)) & 3u);
                    if (pv == col) m |= (uint8_t)(3u << (6u - p * 2u));
                }
                t[i] = m;
            }
            if (!cp_arena_load_ram((uint8_t)(SLOT_C2_P1 + (col - 1u)),
                                   COPROC_BUF_RAW, 256u, 0u, t, 256u, 0u)) { g_init_err = 12u; return 0u; }
        }
    }

    /* 7. Configure Coprocessor GPU: 256x192 packed 2bpp (12,288 B in arena!) */
    {
        coproc_cmd_fb_config_t fc;
        memset(&fc, 0, sizeof(fc));
        fc.width = 256u;
        fc.height = 192u;
        fc.out_fmt = COPROC_FMT_2BPP;
        fc.clear_color = 0u;
        fc.flags = COPROC_FB_FLAG_PACKED_2BPP;
        if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) { g_init_err = 13u; return 0u; }
    }

    /* 8. Install 6502 sparse 4 KiB memory map (CPU_MEM_MAP) */
    {
        struct {
            coproc_cmd_cpu_mem_map_t h;
            coproc_mem_region_t      r[16];
        } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u;
        mm.h.first_page = 0u;
        mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF (or $2FFF): Atom RAM */
        for (uint8_t p = 0u; p < g_ram_pages; p++) {
            mm.r[p].kind = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id = SLOT_RAM;
            mm.r[p].slot_off = (uint16_t)p * 4096u;
        }
        /* $8000-$97FF: 6 KiB Atom VRAM mapped directly into SLOT_VM_DATA! */
        mm.r[8].kind = COPROC_MAP_ARENA_RW;
        mm.r[8].slot_id = SLOT_VM_DATA;
        mm.r[8].slot_off = ATOM_IO_VM_atom_vram;
        mm.r[8].limit_bytes = 4096u;

        mm.r[9].kind = COPROC_MAP_ARENA_RW;
        mm.r[9].slot_id = SLOT_VM_DATA;
        mm.r[9].slot_off = (uint16_t)(ATOM_IO_VM_atom_vram + 4096u);
        mm.r[9].limit_bytes = 2048u;

        /* $A000: read-only status mailbox alias for AVR */
        mm.r[10].kind = COPROC_MAP_ARENA_RO;
        mm.r[10].slot_id = SLOT_VM_DATA;
        mm.r[10].slot_off = ATOM_IO_VM_host_status;
        mm.r[10].limit_bytes = 8u;

        /* $C000, $D000, $F000: Atom ROMs */
        mm.r[12].kind = COPROC_MAP_ARENA_RO; mm.r[12].slot_id = SLOT_ROM; mm.r[12].slot_off = 0x0000u;
        mm.r[13].kind = COPROC_MAP_ARENA_RO; mm.r[13].slot_id = SLOT_ROM; mm.r[13].slot_off = 0x1000u;
        mm.r[15].kind = COPROC_MAP_ARENA_RO; mm.r[15].slot_id = SLOT_ROM; mm.r[15].slot_off = 0x2000u;

        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) { g_init_err = 14u; return 0u; }
    }

    /* 9. Configure Coprocessor APU + 1 MHz Cycle-Accurate Speaker Pin-Stream */
    g_apu_ready = 0u;
    {
        coproc_cmd_apu_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.num_voices = 1u;
        ac.out_rate = 15734u;
        ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.master_vol = 255u;
        ac.flags = COPROC_APU_FLAG_SOFT_CLIP;
        ac.filt_mode = COPROC_APU_FILT_LP1_HP1;
        ac.lp_alpha = 200u;
        ac.hp_alpha = 250u;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
            coproc_apu_op_pin_cfg_t pc;
            pc.op = COPROC_APU_W_PIN_CFG;
            pc.flags = COPROC_APU_PIN_ENABLE | COPROC_APU_PIN_FILT_EN | COPROC_APU_PIN_AUTO_CPU_CYC;
            pc.vol = 230u;
            pc.pan = 0;
            pc.cpu_hz = 1000000ul;
            pc.init_cycle = 0ul;
            if (cp_send_cmd(COPROC_CMD_APU_WRITE, &pc, sizeof(pc), COPROC_RSP_ACK)) {
                g_apu_ready = 1u;
            }
        }
    }

    /* 10. Reset 6502 CPU via $FFFC/$FFFD reset vector BEFORE IO_HOOK INIT_TICK
     *     (CPU_CONFIG RESET clears io_next_event, so IO_HOOK INIT_TICK must run after!) */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_RAM;
        cc.init_pc = 0xFFFFu;
        cc.init_sp = 0xFDu;
        cc.flags = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) { g_init_err = 15u; return 0u; }
    }

    /* 11. Install vmcc IO_HOOK_VM on $B000-$BFFF & run INIT (arms first 16667-cyc TICK!) */
    {
        coproc_cmd_cpu_io_hook_t ih;
        ih.mode = COPROC_IO_HOOK_VM;
        ih.flags = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo = 0xB000u;
        ih.io_hi = 0xBFFFu;
        ih.code_slot = SLOT_VM_CODE;
        ih.data_slot = SLOT_VM_DATA;
        ih.entry_pc = ATOM_IO_VM_ENTRY_main;
        ih.stack_top = ATOM_IO_VM_STACK_TOP;
        ih.mbox_off = ATOM_IO_VM_io_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) { g_init_err = 16u; return 0u; }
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

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_async_inflight = 0u;
    g_big_strip = 0u;
    g_cp_ready = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 1u;
}

/* =========================================================================
 * Wave 2 FRAME_SYNC + DEFER_RSP + STATE_SNAP (with Wave 1 Fallback)
 * ========================================================================= */
static void atom_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    coproc_cmd_cpu_step_t cs = { 0ul, 0u, 0u };
    (void)cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT);
}

static void atom_decode_batch_strips(const uint8_t *pl, uint16_t len,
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
                    while (run-- && out_x < ATOM_STRIDE_B) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && sp < next_pos) {
                        uint8_t v = pl[sp++];
                        if (out_x < ATOM_STRIDE_B) g_row_buf[out_x++] = v;
                    }
                }
            }
            while (out_x < ATOM_STRIDE_B) g_row_buf[out_x++] = 0u;
            if (y0 + i < 192u) {
                uint16_t dst_addr = (uint16_t)((uint16_t)(y0 + i + ATOM_FB_Y_OFF) * UZEOS_FB_STRIDE + ATOM_FB_X_OFF);
                UosSpiWrite(0u, dst_addr, g_row_buf, ATOM_STRIDE_B);
            }
        }
        pos = next_pos;
    }
}

static void atom_apply_vdg_status(const uint8_t *st) {
    uint8_t vmode = st[0];
    uint8_t vcss  = st[1];
    if (vmode != g_last_vdg_mode || vcss != g_last_vdg_css) {
        g_last_vdg_mode = vmode;
        g_last_vdg_css  = vcss;
        apply_mc6847_palette(vmode, vcss);
        draw_hud_bar(vmode, vcss);
        memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    }
}

static void atom_fire_next_frame(void) {
    (void)cp_arena_load_ram(SLOT_VM_DATA, COPROC_BUF_RAW, ATOM_IO_VM_DATA_BYTES,
                            ATOM_IO_VM_host_kb, g_kb_host, 12u, 1u);
    g_kb_host[11] &= (uint8_t)~0x01u;
    coproc_cmd_cpu_step_t st;
    st.cycle_budget = 16667u;
    st.out_offset   = ATOM_IO_VM_host_status;
    st.out_bytes    = 8u;
    (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_DEFER_RSP, &st, sizeof(st), 0u);
    g_async_inflight = 1u;
}

static void atom_vblank_exchange(void) {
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

        atom_fire_next_frame();

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)sizeof(rsp);
            if (rsp.async_bytes >= (uint16_t)(sizeof(coproc_rsp_cpu_result_t) + 8u) &&
                off + rsp.async_bytes <= plen) {
                atom_apply_vdg_status(pl + off + sizeof(coproc_rsp_cpu_result_t));
            }
            off = (uint16_t)(off + rsp.async_bytes);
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
                atom_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                         rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    atom_drain_async();
    UosAudioService();
    coproc_cmd_cpu_mem_io_t mio = { COPROC_MEM_OP_READ, 0u, 0xA000u, 8u, 0u };
    if (cp_send_cmd(COPROC_CMD_CPU_MEM_IO, &mio, sizeof(mio), COPROC_RSP_CPU_MEM) &&
        g_rx.hdr.length >= sizeof(coproc_rsp_cpu_mem_t) + 7u) {
        atom_apply_vdg_status(ucp_avr_rx_payload(&g_rx) + sizeof(coproc_rsp_cpu_mem_t));
    }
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
    atom_fire_next_frame();
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            atom_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                     rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void atom_quick_snap(uint8_t is_load) {
    if (!g_has_wave2) return;
    if (is_load && !g_snap_saved) return;
    atom_drain_async();
    if (!is_load) {
        uint8_t fst = 0u;
        g_snap_gen++;
        if (!cp_flash_slot_open(PSTR("UATOMSNP"), 65536ul, g_snap_gen, 0x10000ul, &g_snap_flash_off, &fst)) return;
    }
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_FLASH : COPROC_SNAP_OP_SAVE_FLASH;
    sn.slot_mask = (uint16_t)((1u << SLOT_RAM) | (1u << SLOT_VM_DATA));
    sn.flash_off = g_snap_flash_off;
    sn.max_bytes = 65536ul;
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) {
                    cp_flash_slot_commit(PSTR("UATOMSNP"), 65536ul, g_snap_gen);
                    g_snap_saved = 1u;
                } else {
                    g_last_vdg_mode = 0xFFu;
                    g_kb_host[11] |= 0x01u;
                    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
                    g_scan_strip = 0u;
                    g_adpcm_state = 0u;
                    g_adpcm_accum = 0x80u;
                }
                g_hud_toast = is_load ? 2u : 1u;
                g_hud_toast_tmr = 90u;
                draw_hud_bar(g_last_vdg_mode == 0xFFu ? 0u : g_last_vdg_mode,
                             g_last_vdg_css  == 0xFFu ? 0u : g_last_vdg_css);
            }
        }
    }
}

/* =========================================================================
 * SD Card .ATM File Browser & Loader
 * ========================================================================= */
#define SD_MAX_FILES 16u
static char g_sd_names[SD_MAX_FILES][13];
static uint8_t g_sd_count = 0u;

static uint8_t ends_with_ci(const char *name, const char *ext) {
    uint8_t nl = 0u, el = 0u;
    while (name[nl]) nl++;
    while (ext[el]) el++;
    if (nl < el) return 0u;
    for (uint8_t i = 0u; i < el; i++) {
        char a = name[nl - el + i];
        char b = ext[i];
        if (a >= 'a' && a <= 'z') a = (char)(a - 32);
        if (a != b) return 0u;
    }
    return 1u;
}

static void sd_scan_atm_files(void) {
    g_sd_count = 0u;
    if (!g_sd_ok && !sd_mount_safe()) return;
    DIR dir;
    FILINFO fno;
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_opendir(&dir, "");
    while (fr == FR_OK && g_sd_count < SD_MAX_FILES) {
        fr = pf_readdir(&dir, &fno);
        if (fr != FR_OK || fno.fname[0] == 0) break;
        if (fno.fattrib & AM_DIR) continue;
        if (ends_with_ci(fno.fname, ".ATM")) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12u);
            g_sd_names[g_sd_count][12] = 0;
            g_sd_count++;
        }
    }
    spi_restore_fast();
    SREG = sreg;
}

static uint8_t sd_load_and_run_atm(const char *fname) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_open(fname);
    UINT br = 0u;
    uint8_t hdr[22];
    if (fr == FR_OK) fr = pf_read(hdr, 22u, &br);
    spi_restore_fast();
    SREG = sreg;
    if (fr != FR_OK || br != 22u) return 0u;

    uint16_t load_addr = (uint16_t)hdr[16] | ((uint16_t)hdr[17] << 8);
    uint16_t exec_addr = (uint16_t)hdr[18] | ((uint16_t)hdr[19] << 8);
    uint16_t data_len  = (uint16_t)hdr[20] | ((uint16_t)hdr[21] << 8);

    uint16_t done = 0u;
    while (done < data_len) {
        uint16_t want = (uint16_t)(data_len - done);
        if (want > 200u) want = 200u;
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_read(g_rx_buf + sizeof(coproc_cmd_cpu_mem_io_t), want, &br);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || br == 0u) break;

        coproc_cmd_cpu_mem_io_t mio;
        mio.op = COPROC_MEM_OP_WRITE;
        mio.flags = 0u;
        mio.addr = (uint16_t)(load_addr + done);
        mio.len = (uint16_t)br;
        mio.reserved = 0u;
        memcpy(g_rx_buf, &mio, sizeof(mio));
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_IO, g_rx_buf,
                         (uint16_t)(sizeof(mio) + br), COPROC_RSP_ACK)) return 0u;
        done = (uint16_t)(done + br);
    }

    /* Jump 6502 to exec_addr if inside RAM or ROM (not BASIC-only $C2B2) */
    if (exec_addr != 0u && exec_addr != 0xC2B2u) {
        coproc_cmd_cpu_ctl_t ctl = { COPROC_CPU_CTL_GET_REGS, 0u, 0u };
        if (cp_send_cmd(COPROC_CMD_CPU_CTL, &ctl, sizeof(ctl), COPROC_RSP_CPU_REGS) &&
            g_rx.hdr.length >= sizeof(coproc_cpu_regs_6502_t)) {
            struct {
                coproc_cmd_cpu_ctl_t    h;
                coproc_cpu_regs_6502_t  r;
            } pkt;
            pkt.h.op = COPROC_CPU_CTL_SET_REGS;
            pkt.h.arg0 = 0u; pkt.h.arg1 = 0u;
            memcpy(&pkt.r, ucp_avr_rx_payload(&g_rx), sizeof(pkt.r));
            pkt.r.pc = exec_addr;
            pkt.r.sp = 0xFDu;
            (void)cp_send_cmd(COPROC_CMD_CPU_CTL, &pkt, sizeof(pkt), COPROC_RSP_ACK);
        }
    }
    return 1u;
}

/* =========================================================================
 * UzeNet Emulator Hub (uzenet-emunet, platform = "atom")
 * ========================================================================= */
static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    for (uint16_t i = 0u; i < n; i++) {
        crc ^= p[i];
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
        }
    }
    return crc;
}

static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    wr_le16(p, (uint16_t)(v & 0xFFFFu));
    wr_le16(p + 2, (uint16_t)(v >> 16));
}

static uint8_t emunet_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                             const void *tx_data, uint16_t tx_len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_umx_io_t) + tx_len);
    coproc_cmd_umx_io_t cmd;
    cmd.op        = op;
    cmd.stream_id = stream_id;
    cmd.arg0      = arg0;
    cmd.reserved  = 0u;
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_UMX_IO, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    const uint8_t *dp = (const uint8_t *)tx_data;
    for (uint16_t i = 0u; i < tx_len; i++) cp_put(0, dp[i]);
    if (!cp_wait_rsp(COPROC_RSP_UMX_IO, seq)) return 0u;
    if (g_rx.hdr.length < sizeof(coproc_rsp_umx_io_t)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    if (rsp_out) memcpy(rsp_out, pl, sizeof(coproc_rsp_umx_io_t));
    if (rx_data) *rx_data = pl + sizeof(coproc_rsp_umx_io_t);
    if (rx_len)  *rx_len  = (uint16_t)(g_rx.hdr.length - sizeof(coproc_rsp_umx_io_t));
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

static uint8_t emunet_fetch_sys_to_spiram(const char *rname, uint16_t spi_off, uint32_t expect_sz) {
    uint8_t nlen = (uint8_t)strlen(rname);
    if (nlen == 0u || nlen > 16u) return 0u;
    uint32_t off = 0ul;
    uint32_t total = expect_sz;
    uint8_t retries = 0u;
    while (off < total) {
        uint8_t req[24];
        req[0] = EN_C_GET_SYS_ROM;
        req[1] = nlen;
        memcpy(req + 2u, rname, nlen);
        wr_le32(req + 2u + nlen, off);
        uint16_t want = (total - off > ATOM_NET_CHUNK) ? ATOM_NET_CHUNK : (uint16_t)(total - off);
        wr_le16(req + 6u + nlen, want);
        (void)emunet_send(req, (uint16_t)(8u + nlen));
        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            UosAudioWaitFrame(); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 10u && d[0] == EN_S_SYS_ROM_DATA) {
                    if (d[1] != 0u) return 0u;
                    uint32_t srv_sz = rd_le32(d + 2u);
                    uint32_t roff   = rd_le32(d + 6u);
                    if (expect_sz && srv_sz != expect_sz) return 0u;
                    total = srv_sz;
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 10u);
                        if (n == 0u) return 0u;
                        if (off + n > total) n = (uint16_t)(total - off);
                        UosSpiWrite(1u, (uint16_t)(spi_off + off), d + 10u, n);
                        off += n;
                        got = 1u;
                        retries = 0u;
                        break;
                    }
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    return (total > 0ul && off == total) ? 1u : 0u;
}

static void emunet_sync_sys_roms(void) {
    if (g_has_ext_rom != 0u || g_net_sys_cnt == 0u) return;
    /* Try AKERNEL.ROM + ABASIC.ROM (+ optional AFLOAT.ROM), else combined 12K ATOM.ROM */
    uint8_t got_ok = 0u;
    uint8_t got_flt = 0u;
    if (emunet_fetch_sys_to_spiram("AKERNEL.ROM", 0x2000u, 4096ul) &&
        emunet_fetch_sys_to_spiram("ABASIC.ROM",  0x0000u, 4096ul)) {
        got_flt = emunet_fetch_sys_to_spiram("AFLOAT.ROM", 0x1000u, 4096ul);
        got_ok = 1u;
    } else if (emunet_fetch_sys_to_spiram("ATOM.ROM", 0x0000u, 12288ul)) {
        got_flt = 1u;
        got_ok = 1u;
    }
    if (!got_ok) return;

    uint8_t prev_ready = g_cp_ready;
    g_cp_ready = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uint8_t ok = 1u;
    for (uint16_t off = 0u; off < 12288u && ok; off += 256u) {
        if (!got_flt && off >= 0x1000u && off < 0x2000u) {
            memset(g_rx_buf, 0xFFu, 256u);
        } else {
            UosSpiRead(1u, off, g_rx_buf, 256u);
        }
        if (!cp_arena_load_ram(SLOT_ROM, COPROC_BUF_RAW, 12288u, off, g_rx_buf, 256u, 0u)) ok = 0u;
    }
    if (ok) {
        uint16_t ram_bytes = (uint16_t)g_ram_pages * 4096u;
        for (uint16_t off = 0u; off < ram_bytes && ok; off += 1024u) {
            if (!cp_arena_load_stream(SLOT_RAM, COPROC_BUF_RAW, ram_bytes, off, 1024u, 0, 0x00u, 0u)) ok = 0u;
        }
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_6502, SLOT_RAM, 0xFFFFu, 0xFDu, COPROC_CPU_CFG_RESET };
        if (ok) ok = cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK);
        coproc_cmd_cpu_io_hook_t ih;
        ih.mode = COPROC_IO_HOOK_VM;
        ih.flags = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo = 0xB000u; ih.io_hi = 0xBFFFu;
        ih.code_slot = SLOT_VM_CODE; ih.data_slot = SLOT_VM_DATA;
        ih.entry_pc = ATOM_IO_VM_ENTRY_main; ih.stack_top = ATOM_IO_VM_STACK_TOP;
        ih.mbox_off = ATOM_IO_VM_io_mbox; ih.fuel_limit = 65535u;
        if (ok) ok = cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK);
    }
    g_cp_ready = prev_ready;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    if (ok) {
        g_has_ext_rom = 2u;
        g_adpcm_state = 0u;
        g_adpcm_accum = 0x80u;
    }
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
        UosAudioWaitFrame(); UosAudioService();
        if (emunet_poll(&rsp, 0, 0) && rsp.connected) connected = 1u;
    }
    if (!connected) return 0u;

    if (!emunet_umx_io(COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0, 0u, &rsp, 0, 0)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t f = 0u; f < 120u && !opened; f++) {
        UosAudioWaitFrame(); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x82u) opened = 1u;
    }
    if (!opened) return 0u;

    uint8_t hello[6] = { EN_C_HELLO, 4u, 'a', 't', 'o', 'm' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        UosAudioWaitFrame(); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 3u && d[0] == EN_S_HELLO_OK) {
            g_net_conn = 1u;
            g_net_sys_cnt = (dl >= 4u) ? d[3] : 0u;
            emunet_sync_sys_roms();
            return 1u;
        }
    }
    return 0u;
}

static uint8_t emunet_fetch_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u;
    uint8_t start = 0u;
    while (g_pub_count < ATOM_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u;
        uint8_t total = 0u;
        uint8_t cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            UosAudioWaitFrame(); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < ATOM_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx  = d[pos];
                        e->size = rd_le32(d + pos + 1u);
                        e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u);
                        e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    start = (uint8_t)(start + cnt);
                    got = 1u;
                    break;
                }
            }
        }
        if (!got || cnt == 0u || start >= total || start == 0u) break; /* cnt==0: no progress */
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u;
    return 1u;
}

static uint8_t spiram_load_and_run_atm(uint32_t fsize) {
    if (fsize < 23ul || fsize > 32768ul) return 0u;
    uint8_t hdr[22];
    UosSpiRead(1u, 0u, hdr, 22u);
    uint16_t load_addr = (uint16_t)hdr[16] | ((uint16_t)hdr[17] << 8);
    uint16_t exec_addr = (uint16_t)hdr[18] | ((uint16_t)hdr[19] << 8);
    uint16_t data_len  = (uint16_t)hdr[20] | ((uint16_t)hdr[21] << 8);
    if ((uint32_t)data_len + 22ul > fsize) data_len = (uint16_t)(fsize - 22ul);

    uint16_t done = 0u;
    while (done < data_len) {
        uint16_t want = (uint16_t)(data_len - done);
        if (want > 200u) want = 200u;
        UosSpiRead(1u, (uint16_t)(22u + done), g_rx_buf + sizeof(coproc_cmd_cpu_mem_io_t), want);
        coproc_cmd_cpu_mem_io_t mio;
        mio.op = COPROC_MEM_OP_WRITE;
        mio.flags = 0u;
        mio.addr = (uint16_t)(load_addr + done);
        mio.len = want;
        mio.reserved = 0u;
        memcpy(g_rx_buf, &mio, sizeof(mio));
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_IO, g_rx_buf,
                         (uint16_t)(sizeof(mio) + want), COPROC_RSP_ACK)) return 0u;
        done = (uint16_t)(done + want);
    }

    if (exec_addr != 0u && exec_addr != 0xC2B2u) {
        coproc_cmd_cpu_ctl_t ctl = { COPROC_CPU_CTL_GET_REGS, 0u, 0u };
        if (cp_send_cmd(COPROC_CMD_CPU_CTL, &ctl, sizeof(ctl), COPROC_RSP_CPU_REGS) &&
            g_rx.hdr.length >= sizeof(coproc_cpu_regs_6502_t)) {
            struct {
                coproc_cmd_cpu_ctl_t    h;
                coproc_cpu_regs_6502_t  r;
            } pkt;
            pkt.h.op = COPROC_CPU_CTL_SET_REGS;
            pkt.h.arg0 = 0u; pkt.h.arg1 = 0u;
            memcpy(&pkt.r, ucp_avr_rx_payload(&g_rx), sizeof(pkt.r));
            pkt.r.pc = exec_addr;
            pkt.r.sp = 0xFDu;
            (void)cp_send_cmd(COPROC_CMD_CPU_CTL, &pkt, sizeof(pkt), COPROC_RSP_ACK);
        }
    }
    return 1u;
}

static uint8_t emunet_download_and_run_atm(uint8_t sel) {
    if (sel >= g_pub_count) return 0u;
    const pub_rom_t *e = &g_pub_roms[sel];
    if (e->size < 23ul || e->size > 32768ul) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < e->size) {
        uint8_t req[8];
        req[0] = EN_C_GET_ROM;
        req[1] = e->idx;
        wr_le32(req + 2u, off);
        uint16_t want = (e->size - off > ATOM_NET_CHUNK) ? ATOM_NET_CHUNK : (uint16_t)(e->size - off);
        wr_le16(req + 6u, want);
        (void)emunet_send(req, sizeof(req));
        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            UosAudioWaitFrame(); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl > 6u && d[0] == EN_S_ROM_DATA && d[1] == e->idx) {
                    uint32_t roff = rd_le32(d + 2u);
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 6u);
                        if (off + n > e->size) n = (uint16_t)(e->size - off);
                        UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                        crc = crc32_update(crc, d + 6u, n);
                        off += n;
                        got = 1u;
                        retries = 0u;
                        break;
                    }
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    if ((~crc) != e->crc32) return 0u; /* catalog CRC */
    return spiram_load_and_run_atm(e->size);
}

static void run_sd_browser_overlay(void) {
    uint8_t sel = 0u;
    uint8_t redraw = 1u;
    uint16_t last_j = ReadJoypad(0);

    sd_scan_atm_files();
    /* Switch Bank 0 to crisp menu palette (Black / White / Navy / Gold) */
    UosVideoSetPaletteBank(0u, 0u, 0x00u);
    UosVideoSetPaletteBank(0u, 1u, 0xFFu);
    UosVideoSetPaletteBank(0u, 2u, 0xC0u);
    UosVideoSetPaletteBank(0u, 3u, 0x3Fu);

    for (;;) {
        if (redraw) {
            fb_clear_region(0u, 200u, 0u);
            fb_draw_str_P(12u, 8u, PSTR("UATOM"), 3u, 0u);
            fb_draw_str_P(56u, 8u, PSTR("[SD]"), (g_menu_tab == TAB_SD) ? 3u : 1u, (g_menu_tab == TAB_SD) ? 2u : 0u);
            fb_draw_str_P(92u, 8u, PSTR("[PUBLIC]"), (g_menu_tab == TAB_PUBLIC) ? 3u : 1u, (g_menu_tab == TAB_PUBLIC) ? 2u : 0u);
            fb_draw_str_P(156u, 8u,
                          (g_has_ext_rom == 1u) ? PSTR("ROM:SD") :
                          (g_has_ext_rom == 2u) ? PSTR("ROM:NET") : PSTR("ROM:OPEN"),
                          3u, 0u);
            fb_draw_str_P(12u, 20u,
                          (g_menu_tab == TAB_PUBLIC) ? PSTR("L/R:TAB  A:GET  Y:SYNC  B:EXIT") :
                                                       PSTR("L/R:TAB  A:RUN  B/ESC:EXIT"),
                          1u, 0u);
            if (g_menu_tab == TAB_SD) {
                if (!g_sd_ok) {
                    fb_draw_str_P(16u, 44u, PSTR("NO SD CARD DETECTED."), 3u, 0u);
                    fb_draw_str_P(16u, 58u, PSTR("SWITCH TO [PUBLIC] FOR NET ROMS."), 1u, 0u);
                } else if (g_sd_count == 0u) {
                    fb_draw_str_P(16u, 44u, PSTR("NO .ATM FILES IN SD ROOT."), 3u, 0u);
                    fb_draw_str_P(16u, 58u, PSTR("USE [PUBLIC] OR ADD SD FILE."), 1u, 0u);
                } else {
                    for (uint8_t i = 0u; i < g_sd_count && i < 14u; i++) {
                        char row[24];
                        row[0] = (i == sel) ? '>' : ' ';
                        row[1] = ' ';
                        strncpy(row + 2, g_sd_names[i], 13u);
                        row[15] = 0;
                        fb_draw_str(20u, (uint16_t)(42u + i * 10u), row,
                                    (i == sel) ? 3u : 1u, (i == sel) ? 2u : 0u);
                    }
                }
            } else {
                if (!g_net_conn) {
                    fb_draw_str_P(16u, 44u, PSTR("EMUNET OFFLINE."), 3u, 0u);
                    fb_draw_str_P(16u, 58u, PSTR("PRESS Y TO RECONNECT."), 1u, 0u);
                } else if (g_pub_count == 0u) {
                    fb_draw_str_P(16u, 44u, PSTR("NO PUBLIC .ATM FILES YET."), 3u, 0u);
                    fb_draw_str_P(16u, 58u, PSTR("PRESS Y TO REFRESH / SYNC ROMS."), 1u, 0u);
                } else {
                    for (uint8_t i = 0u; i < g_pub_count && i < 14u; i++) {
                        char row[24];
                        row[0] = (i == g_pub_sel) ? '>' : ' ';
                        row[1] = ' ';
                        strncpy(row + 2, g_pub_roms[i].name, 13u);
                        row[15] = 0;
                        fb_draw_str(20u, (uint16_t)(42u + i * 10u), row,
                                    (i == g_pub_sel) ? 3u : 1u, (i == g_pub_sel) ? 2u : 0u);
                    }
                }
            }
            redraw = 0u;
        }
        UosAudioWaitFrame();
        UosAudioService();
        g_kb_nav_press = 0u;
        g_kb_f12_pressed = 0u;
        kb_poll_ps2();
        ReadControllers();
        uint16_t j = ReadJoypad(0);
        uint16_t p = (uint16_t)(j & (uint16_t)~last_j);
        last_j = j;
        if ((p & (BTN_LEFT | BTN_RIGHT | BTN_SL | BTN_SR)) || (g_kb_nav_press & 0x30u)) {
            g_menu_tab = (g_menu_tab == TAB_SD) ? TAB_PUBLIC : TAB_SD;
            if (g_menu_tab == TAB_PUBLIC) {
                fb_draw_str_P(16u, 184u, PSTR("CONNECTING EMUNET...          "), 3u, 0u);
                (void)emunet_fetch_roms();
            }
            redraw = 1u;
            continue;
        }
        if ((p & (BTN_B | BTN_SELECT)) || (g_kb_nav_press & 0x08u) || g_kb_f12_pressed) break;
        if (g_menu_tab == TAB_SD) {
            if (((p & BTN_UP) || (g_kb_nav_press & 0x01u)) && sel > 0u) { sel--; redraw = 1u; }
            if (((p & BTN_DOWN) || (g_kb_nav_press & 0x02u)) && sel + 1u < g_sd_count) { sel++; redraw = 1u; }
            if (((p & (BTN_A | BTN_START)) || (g_kb_nav_press & 0x04u)) && g_sd_count > 0u) {
                fb_draw_str_P(16u, 184u, PSTR("LOADING .ATM INTO 6502 RAM..."), 3u, 0u);
                (void)sd_load_and_run_atm(g_sd_names[sel]);
                break;
            }
        } else {
            if (((p & BTN_UP) || (g_kb_nav_press & 0x01u)) && g_pub_sel > 0u) { g_pub_sel--; redraw = 1u; }
            if (((p & BTN_DOWN) || (g_kb_nav_press & 0x02u)) && g_pub_sel + 1u < g_pub_count) { g_pub_sel++; redraw = 1u; }
            if (p & BTN_Y) {
                g_net_conn = 0u;
                fb_draw_str_P(16u, 184u, PSTR("SYNCING EMUNET...             "), 3u, 0u);
                (void)emunet_fetch_roms();
                redraw = 1u;
            }
            if (((p & (BTN_A | BTN_START)) || (g_kb_nav_press & 0x04u)) && g_pub_count > 0u) {
                fb_draw_str_P(16u, 184u, PSTR("DOWNLOADING .ATM...           "), 3u, 0u);
                if (emunet_download_and_run_atm(g_pub_sel)) break;
                fb_draw_str_P(16u, 184u, PSTR("DOWNLOAD FAILED!              "), 3u, 0u);
            }
        }
    }
    g_kb_nav_press = 0u;
    g_kb_f12_pressed = 0u;

    /* Restore Atom palette & request full GPU repaint */
    fb_clear_region(0u, 200u, 0u);
    g_last_vdg_mode = 0xFFu;
    g_kb_host[11] |= 0x01u; /* force_redraw */
    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
}

/* =========================================================================
 * Main Entry
 * ========================================================================= */
int main(void) {
    DDRC = 0xFFu;
    PORTC = 0u;
    /* Disable UNOS 80-col code band so all 200 top lines stay 288px 2bpp */
    uzos_hires_r27_hi = 0xFFu;
    uzos_hires_r27_lo = 0xFFu;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    /* Deselect SD (PD6) before initializing 23LC1024 SPI RAM in Sequential Mode */
    spi_restore_fast();
    SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);
    UosSpiInit();
    InitializeVideoMode();

    /* Set HUD taskbar Bank 1 palette (Black / White / Navy / Gold) */
    UosVideoSetPaletteBank(1u, 0u, 0x00u);
    UosVideoSetPaletteBank(1u, 1u, 0xFFu);
    UosVideoSetPaletteBank(1u, 2u, 0x80u);
    UosVideoSetPaletteBank(1u, 3u, 0x3Fu);

    apply_mc6847_palette(0u, 0u);
    fb_clear_region(0u, 216u, 0u);
    fb_draw_str_P(16u, 84u, PSTR("UATOM - ACORN ATOM EMULATOR"), 1u, 0u);
    fb_draw_str_P(16u, 98u, PSTR("CONNECTING UZENET COPROCESSOR..."), 2u, 0u);

    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    (void)sd_mount_safe();
    kb_init();

    if (!atom_coproc_init()) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        char ebuf[12];
        ebuf[0] = 'E'; ebuf[1] = 'R'; ebuf[2] = 'R'; ebuf[3] = ' ';
        ebuf[4] = (char)('0' + (g_init_err / 10u));
        ebuf[5] = (char)('0' + (g_init_err % 10u));
        ebuf[6] = 0;
        fb_clear_region(0u, 200u, 0u);
        fb_draw_str_P(16u, 80u, PSTR("UZENET COPROCESSOR NOT FOUND!"), 3u, 0u);
        fb_draw_str_P(16u, 96u, PSTR("UPDATE ESP8266 FW WITH UNTOOL"), 1u, 0u);
        fb_draw_str(16u, 112u, ebuf, 2u, 0u);
        for (;;) { UosAudioWaitFrame(); UosAudioService(); }
    }

    fb_clear_region(0u, 200u, 0u);
    draw_hud_bar(0u, 0u);
    g_kb_host[11] |= 0x01u;

    for (;;) {
        UosAudioWaitFrame();

        /* Poll PS/2 keyboard + SNES P1 */
        kb_poll_ps2();
        ReadControllers();
        uint16_t joy = ReadJoypad(0);
        uint16_t jp  = (uint16_t)(joy & (uint16_t)~g_prev_joy);
        g_prev_joy = joy;

        if (g_hud_toast_tmr && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            draw_hud_bar(g_last_vdg_mode == 0xFFu ? 0u : g_last_vdg_mode,
                         g_last_vdg_css  == 0xFFu ? 0u : g_last_vdg_css);
        }

        /* Quick-Save / Quick-Load on L+SELECT / R+SELECT; Browser on F12 / Tab / SELECT */
        if ((jp & BTN_SELECT) && (joy & (BTN_SL | BTN_SR))) {
            atom_quick_snap((joy & BTN_SR) ? 1u : 0u);
        } else if (g_kb_f12_pressed || (jp & BTN_SELECT)) {
            g_kb_f12_pressed = 0u;
            atom_drain_async();
            run_sd_browser_overlay();
            continue;
        }

        /* Map SNES A -> SPACE (for demos/games without keyboard) & B -> ESC */
        if (!g_kb_ps2_present) {
            kb_set_key(9u, 0u, (joy & BTN_A) ? 1u : 0u);
            kb_set_key(0u, 5u, (joy & BTN_B) ? 1u : 0u);
            kb_set_key(6u, 1u, (joy & BTN_START) ? 1u : 0u);
        }

        atom_vblank_exchange();
    }
}
