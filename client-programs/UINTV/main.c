/*
 * UINTV — Mattel Intellivision (1979) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture:
 *   - General Instrument CP1610 16-bit CPU @ 894.886 kHz on ESP8266 / WASM
 *     coprocessor (COPROC_CPU_CP1610, 14,915 cycles/frame, NO_ACK pipelined)
 *   - Split MMIO VM hooks (COPROC_IO_HOOK_FLAG_INTV_SPLIT) in vmcc VM:
 *       * AY-3-8900 STIC ($0000-$003F) -> native GPU COPROC_FB_OP_STIC
 *         160x192 16-color 4bpp renderer (Color Stack, Colored Squares, FG/BG,
 *         scroll, border extend, 8 hardware MOBs, hardware collision latch)
 *       * GI AY-3-8914 3-voice + noise + envelope PSG ($01F0-$01FD) ->
 *         Coprocessor APU streamed at 15,734 Hz via FAST16 4-bit ADPCM ->
 *         UNOS double-buffered HSync PCM audio
 *       * Dual Intellivision hand controllers ($01FF left, $01FE right) mapped
 *         to SNES gamepad(s)
 *   - Custom 160x208 16-color 4bpp SPI-RAM video mode (exact 1,820 clks/line,
 *     authentic 16-color Intellivision palette, 160x192 game + 16-line HUD)
 *   - Auto-loads EXEC.BIN and GROM.BIN from SD if present, with built-in
 *     clean-room Mini-EXEC + 2 KiB GROM fallback, plus 16-color SD cartridge
 *     browser supporting .BIN / .INT and Intellicart .ROM files!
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
#include "videoModeIntv/videoModeIntv.h"
#include "kernel/petitfatfs/pff.h"

#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_pa7.h"

#include "intv_io_vm_gen.h"
#include "intv_assets.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (SLOT_PAGE0 & SLOT_GROM_GRAM must match intv_io_vm.c!) */
#define SLOT_VM_CODE   0u
#define SLOT_PAGE0     1u  /* 2,560 B: $0000-$035F RAM/STIC + VM data/stack */
#define SLOT_GROM_GRAM 2u  /* 2,560 B: $3000-$37FF GROM (RO) + $3800-$39FF GRAM (RW) */
#define SLOT_EXEC      3u  /* 8,192 B: $1000-$1FFF EXEC ROM */
#define SLOT_CART      4u  /* 16,384 B: 4K/8K-word Cartridge RAM ($5000-$6FFF) */
#define INTV_CART_RAM_BYTES   16384u
#define INTV_CART_FLASH_BASE  0x00000ul

/* Authentic Intellivision 16-color palette indices for HUD & SD browser */
#define COL_BLACK      0u
#define COL_BLUE       1u
#define COL_RED        2u
#define COL_TAN        3u
#define COL_DGREEN     4u
#define COL_GREEN      5u
#define COL_YELLOW     6u
#define COL_WHITE      7u
#define COL_GRAY       8u
#define COL_CYAN       9u
#define COL_ORANGE    10u
#define COL_BROWN     11u
#define COL_PINK      12u
#define COL_LBLUE     13u
#define COL_YGREEN    14u
#define COL_PURPLE    15u

#define INTV_RX_CAP     512u
#define INTV_FRAME_CYC  14915ul
#define INTV_MAX_ROMS   20u

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[INTV_RX_CAP];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_use_flash_cart = 0u;
static uint8_t      g_cart_in_flash = 0u;
static uint8_t      g_has_sd_exec = 0u;
static uint8_t      g_has_sd_grom = 0u;
static uint8_t      g_cart_loaded = 0u;
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];

/* Host -> VM 8-byte controller/flags block */
static uint8_t      g_host_in[8];
static uint16_t     g_prev_joy0 = 0u;

/* FAST16 4-bit ADPCM decoder state */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

/* Petit FatFs + ROM list */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[INTV_MAX_ROMS][13];
static uint8_t g_sd_count = 0u;
static uint8_t g_sd_sel = 0u;

/* =========================================================================
 * Low-level UART @ 9600 / 115200 / 1,789,772 bps + VBlank Guard
 * ========================================================================= */
static void cp_uart_9600(void) {
    UCSR0A = 0u; UBRR0H = 0u; UBRR0L = 185u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_115200(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 30u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_1789k(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 1u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_put(void *u, uint8_t b) {
    (void)u;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UCSR0A |= _BV(TXC0);
    UDR0 = b;
}

static void cp_tx_drain(void) {
    while (!(UCSR0A & _BV(TXC0))) {}
}

static void cp_puts_P(const char *s) {
    uint8_t c;
    while ((c = pgm_read_byte(s++)) != 0u) cp_put(0, c);
}

static uint8_t cp_wait_substr_P(const char *needle_p, uint32_t spins) {
    uint8_t matched = 0u;
    uint8_t nlen = 0u;
    while (pgm_read_byte(needle_p + nlen)) nlen++;
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (b == pgm_read_byte(needle_p + matched)) {
                matched++;
                if (matched == nlen) return 1u;
            } else {
                matched = (b == pgm_read_byte(needle_p)) ? 1u : 0u;
            }
        }
    }
    return 0u;
}

static uint8_t cp_next_seq(void) {
    uint8_t s = ++g_seq;
    if (!s) s = ++g_seq;
    return s;
}

static uint8_t cp_uart_safe_now(uint8_t allow_active) {
    if (allow_active) return 1u;
    uint8_t ph = sync_phase;
    uint8_t sp = sync_pulse;
    return (uint8_t)(ph != 2u || sp <= 16u || sp >= 231u);
}

static void cp_wait_uart_safe(uint8_t allow_active) {
    if (allow_active) return;
    uint16_t guard = 0u;
    while (!cp_uart_safe_now(0u) && ++guard < 28000u) {}
}

static uint8_t cp_wait_rsp(uint8_t expect_rsp, uint8_t seq) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, sizeof(g_rx_buf));
    uint32_t spins = 240000ul;
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (ucp_avr_rx_feed(&g_rx, b)) {
                if (g_rx.hdr.seq == seq) {
                    return (uint8_t)(g_rx.hdr.opcode == expect_rsp);
                }
                ucp_avr_rx_init(&g_rx, g_rx_buf, sizeof(g_rx_buf));
            }
        }
    }
    return 0u;
}

static uint8_t cp_send_cmd_flags(uint8_t op, uint8_t extra_flags,
                                 const void *pl, uint16_t len, uint8_t expect_rsp) {
    uint8_t seq = cp_next_seq();
    uint8_t fflags = (uint8_t)(COPROC_FLAG_NO_CRC | extra_flags);
    cp_wait_uart_safe((uint8_t)(op == COPROC_CMD_CPU_STEP && !expect_rsp));
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_tx_frame(op, seq, fflags, pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}

static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    return cp_send_cmd_flags(op, 0u, pl, len, expect_rsp);
}

static uint8_t cp_arena_upload_chunk(uint8_t slot, uint8_t buf_type, uint16_t off,
                                     uint16_t total, const uint8_t *src, uint16_t len,
                                     uint8_t is_progmem, uint8_t no_ack) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + len);
    coproc_cmd_arena_load_t al;
    al.slot_id     = slot;
    al.buf_type    = buf_type;
    al.byte_offset = off;
    al.total_bytes = total;
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_ARENA_LOAD, seq,
        (uint8_t)(COPROC_FLAG_NO_CRC | (no_ack ? COPROC_FLAG_NO_ACK : 0u)),
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *ap = (const uint8_t *)&al;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(al); i++) cp_put(0, ap[i]);
    for (uint16_t i = 0u; i < len; i++) {
        cp_put(0, is_progmem ? pgm_read_byte(src + i) : src[i]);
    }
    if (no_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_flash_write_chunk(uint32_t flash_off, const uint8_t *src, uint16_t len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_flash_write_t) + len);
    coproc_cmd_flash_write_t cmd;
    cmd.flash_offset = flash_off;
    cmd.byte_len     = len;
    cmd.reserved     = 0u;
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_FLASH_WRITE, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0u; i < len; i++) cp_put(0, src[i]);
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_arena_alloc_fill(uint8_t slot, uint8_t buf_type, uint16_t total, uint8_t fill) {
    uint8_t buf[256];
    memset(buf, fill, sizeof(buf));
    for (uint16_t off = 0u; off < total; off = (uint16_t)(off + 256u)) {
        uint16_t n = (total - off > 256u) ? 256u : (uint16_t)(total - off);
        if (!cp_arena_upload_chunk(slot, buf_type, off, total, buf, n, 0u, 0u)) return 0u;
    }
    return 1u;
}

static uint8_t cp_arena_upload_progmem(uint8_t slot, uint8_t buf_type, uint16_t dst_off,
                                       uint16_t total, const uint8_t *src_p, uint16_t len) {
    for (uint16_t off = 0u; off < len; off = (uint16_t)(off + 256u)) {
        uint16_t n = (len - off > 256u) ? 256u : (uint16_t)(len - off);
        if (!cp_arena_upload_chunk(slot, buf_type, (uint16_t)(dst_off + off), total,
                                   src_p + off, n, 1u, 0u)) return 0u;
    }
    return 1u;
}

/* =========================================================================
 * 16-Color 4bpp SPI-RAM Drawing Helpers (160x208 = 80 B/row in Bank 0)
 * ========================================================================= */
static void fb_write_row(uint16_t y, const uint8_t *row80) {
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row80, COLECO_FB_STRIDE);
}

static void fb_fill_rows(uint16_t y0, uint16_t count, uint8_t col) {
    uint8_t c = (uint8_t)(col & 0x0Fu);
    memset(g_row_buf, (uint8_t)((c << 4) | c), COLECO_FB_STRIDE);
    for (uint16_t i = 0u; i < count; i++) {
        fb_write_row((uint16_t)(y0 + i), g_row_buf);
    }
}

static void row_set_px(uint8_t *row80, uint8_t x, uint8_t col) {
    if (x >= COLECO_FB_W) return;
    uint8_t bi = (uint8_t)(x >> 1);
    if (x & 1u) row80[bi] = (uint8_t)((row80[bi] & 0xF0u) | (col & 0x0Fu));
    else        row80[bi] = (uint8_t)((row80[bi] & 0x0Fu) | ((col & 0x0Fu) << 4));
}

static void fb_draw_text_row(uint8_t y0, uint8_t x0, const char *s,
                             uint8_t fg, uint8_t bg, uint8_t is_progmem, uint8_t scale_y) {
    uint8_t pair_bg = (uint8_t)(((bg & 0x0Fu) << 4) | (bg & 0x0Fu));
    uint8_t rows = scale_y ? 14u : 7u;
    for (uint8_t ry = 0u; ry < rows; ry++) {
        uint8_t fy = scale_y ? (uint8_t)(ry >> 1) : ry;
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        uint8_t cx = x0;
        const char *p = s;
        for (;;) {
            uint8_t ch = is_progmem ? pgm_read_byte(p++) : (uint8_t)(*p++);
            if (!ch || cx + 6u > COLECO_FB_W) break;
            if (ch >= 32u && ch <= 126u) {
                uint8_t gi = (uint8_t)(ch - 32u);
                for (uint8_t gx = 0u; gx < 5u; gx++) {
                    uint8_t colbits = pgm_read_byte(&hud_font5x7[gi][gx]);
                    if ((colbits >> fy) & 1u) row_set_px(g_row_buf, (uint8_t)(cx + gx), fg);
                }
            }
            cx = (uint8_t)(cx + 6u);
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static void fb_draw_hud_bar(void) {
    fb_fill_rows(192u, 1u, COL_CYAN);
    fb_fill_rows(193u, 15u, COL_BLUE);
    char line[27];
    memset(line, ' ', 26);
    line[26] = '\0';
    memcpy_P(line + 0, PSTR("INTV"), 4);
    if (g_cart_loaded && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[6 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 6, PSTR("NO CART"), 7);
    }
    memcpy_P(line + 20, PSTR("SEL:SD"), 6);

    uint8_t pair_bg = (uint8_t)((COL_BLUE << 4) | COL_BLUE);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? COL_YELLOW : (ci >= 20u ? COL_GREEN : COL_WHITE);
            if (ch >= 32u && ch <= 126u) {
                uint8_t gi = (uint8_t)(ch - 32u);
                uint8_t cx = (uint8_t)(2u + ci * 6u);
                for (uint8_t gx = 0u; gx < 5u; gx++) {
                    uint8_t colbits = pgm_read_byte(&hud_font5x7[gi][gx]);
                    if ((colbits >> fy) & 1u) row_set_px(g_row_buf, (uint8_t)(cx + gx), fg);
                }
            }
        }
        fb_write_row((uint16_t)(194u + ry), g_row_buf);
    }
}

/* =========================================================================
 * Safe SD Card Access (Arbitrated with SPI-RAM Video)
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

static FRESULT sd_open_safe(const char *path) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_open(path);
    spi_restore_fast();
    SREG = sreg;
    return fr;
}

static FRESULT sd_read_safe(void *buf, UINT want, UINT *br) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_read(buf, want, br);
    spi_restore_fast();
    SREG = sreg;
    return fr;
}

static FRESULT sd_lseek_safe(DWORD ofs) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_lseek(ofs);
    spi_restore_fast();
    SREG = sreg;
    return fr;
}

/* =========================================================================
 * Coprocessor Audio Callback for UNOS Double-Buffered HSync Mixer (15,734 Hz)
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

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_cart_loaded) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    coproc_cmd_apu_render_t ren;
    ren.sample_count = samples;
    ren.out_fmt      = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ren.flags        = 0u;
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *enc = pl + sizeof(coproc_rsp_apu_pcm_t);
    uint16_t avail = (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t));
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < avail && out < samples; i++) {
        uint8_t b = enc[i];
        dst[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < samples) dst[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < samples) dst[out++] = 128u;
}

/* =========================================================================
 * CP1610 Memory Map, Reset, and Coprocessor Initialization
 * ========================================================================= */
static uint8_t cp_configure_mem_map(uint8_t cart_pages_mask) {
    struct {
        coproc_cmd_cpu_mem_map_t hdr;
        coproc_mem_region_t      r[16];
    } mm;
    memset(&mm, 0, sizeof(mm));
    mm.hdr.enabled    = 1u;
    mm.hdr.first_page = 0u;
    mm.hdr.page_count = 16u;
    for (uint8_t i = 0u; i < 16u; i++) {
        mm.r[i].kind = COPROC_MAP_UNMAPPED;
        mm.r[i].fill_byte = 0xFFu;
    }
    mm.r[0].kind        = COPROC_MAP_ARENA_RW;
    mm.r[0].slot_id     = SLOT_PAGE0;
    mm.r[0].slot_off    = INTV_IO_VM_page0_ram;
    mm.r[0].limit_bytes = 2048u;

    mm.r[1].kind        = COPROC_MAP_ARENA_RO;
    mm.r[1].slot_id     = SLOT_EXEC;
    mm.r[1].slot_off    = 0u;
    mm.r[1].limit_bytes = 8192u;

    mm.r[3].kind        = COPROC_MAP_ARENA_RW8;
    mm.r[3].slot_id     = SLOT_GROM_GRAM;
    mm.r[3].slot_off    = 0u;
    mm.r[3].limit_bytes = 2560u;
    mm.r[3].reserved    = 8u; /* low 2048 B ($3000-$37FF GROM) RO; $3800-$39FF GRAM RW */

    if (g_cart_in_flash) {
        if (cart_pages_mask & 1u) { mm.r[5].kind  = COPROC_MAP_FLASH_RO; mm.r[5].slot_off  = 0u; }
        if (cart_pages_mask & 2u) { mm.r[6].kind  = COPROC_MAP_FLASH_RO; mm.r[6].slot_off  = 2u; }
        if (cart_pages_mask & 4u) { mm.r[13].kind = COPROC_MAP_FLASH_RO; mm.r[13].slot_off = 4u; }
        if (cart_pages_mask & 8u) { mm.r[15].kind = COPROC_MAP_FLASH_RO; mm.r[15].slot_off = 6u; }
    } else {
        /* 16 KiB RAM cart slot maps up to two 4K-word pages ($5000/$6000) */
        if (cart_pages_mask & 1u) {
            mm.r[5].kind = COPROC_MAP_ARENA_RO; mm.r[5].slot_id = SLOT_CART;
            mm.r[5].slot_off = 0u; mm.r[5].limit_bytes = 8192u;
        }
        if (cart_pages_mask & 2u) {
            mm.r[6].kind = COPROC_MAP_ARENA_RO; mm.r[6].slot_id = SLOT_CART;
            mm.r[6].slot_off = 8192u; mm.r[6].limit_bytes = 8192u;
        }
    }
    return cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK);
}

static uint8_t cp_reset_intv_cpu(uint8_t cart_pages_mask) {
    uint8_t z[256];
    memset(z, 0, sizeof(z));
    for (uint16_t off = 0u; off < 1728u; off = (uint16_t)(off + 256u)) {
        uint16_t n = (1728u - off > 256u) ? 256u : (uint16_t)(1728u - off);
        if (!cp_arena_upload_chunk(SLOT_PAGE0, COPROC_BUF_VM_DATA,
                                   (uint16_t)(INTV_IO_VM_page0_ram + off),
                                   INTV_IO_VM_DATA_BYTES, z, n, 0u, 0u)) return 0u;
    }
    if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, 2048u, 2560u, z, 256u, 0u, 0u)) return 0u;
    if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, 2304u, 2560u, z, 256u, 0u, 0u)) return 0u;

    if (!cp_configure_mem_map(cart_pages_mask)) return 0u;

    coproc_cmd_cpu_config_t cc;
    cc.cpu_kind = COPROC_CPU_CP1610;
    cc.mem_slot = SLOT_PAGE0;
    cc.init_pc  = 0x1000u;
    cc.init_sp  = 0x02F1u;
    cc.flags    = COPROC_CPU_CFG_RESET;
    if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;

    coproc_cmd_cpu_io_hook_t ih;
    ih.mode       = COPROC_IO_HOOK_VM;
    ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK |
                    COPROC_IO_HOOK_FLAG_INTV_SPLIT;
    ih.io_lo      = 0x0000u;
    ih.io_hi      = 0x01FFu;
    ih.code_slot  = SLOT_VM_CODE;
    ih.data_slot  = SLOT_PAGE0;
    ih.entry_pc   = INTV_IO_VM_ENTRY_main;
    ih.stack_top  = INTV_IO_VM_STACK_TOP;
    ih.mbox_off   = INTV_IO_VM_mbox;
    ih.fuel_limit = 4096u;
    if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;

    g_host_in[0] = 0xFFu;
    g_host_in[1] = 0xFFu;
    g_host_in[2] = 1u;
    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}

static uint8_t load_sd_system_roms(void) {
    if (g_sd_ok && sd_open_safe("EXEC.BIN") == FR_OK) {
        uint8_t buf[256];
        UINT br = 0u;
        uint16_t off = 0u;
        while (off < 8192u) {
            if (sd_read_safe(buf, 256u, &br) != FR_OK || br == 0u) break;
            for (uint16_t i = 0u; i + 1u < br; i += 2u) {
                uint8_t t = buf[i]; buf[i] = buf[i + 1u]; buf[i + 1u] = t;
            }
            if (!cp_arena_upload_chunk(SLOT_EXEC, COPROC_BUF_CPU_MEM, off, 8192u,
                                       buf, (uint16_t)br, 0u, 0u)) return 0u;
            off = (uint16_t)(off + br);
        }
        if (off >= 4096u) g_has_sd_exec = 1u;
    }
    if (!g_has_sd_exec) {
        if (!cp_arena_upload_progmem(SLOT_EXEC, COPROC_BUF_CPU_MEM, 0u, 8192u,
                                     intv_clean_exec, INTV_EXEC_BYTES)) return 0u;
    }

    if (g_sd_ok && sd_open_safe("GROM.BIN") == FR_OK) {
        uint8_t buf[256];
        UINT br = 0u;
        uint16_t off = 0u;
        while (off < 2048u) {
            if (sd_read_safe(buf, 256u, &br) != FR_OK || br == 0u) break;
            if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, off, 2560u,
                                       buf, (uint16_t)br, 0u, 0u)) return 0u;
            off = (uint16_t)(off + br);
        }
        if (off == 2048u) g_has_sd_grom = 1u;
    }
    if (!g_has_sd_grom) {
        if (!cp_arena_upload_progmem(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, 0u, 2560u,
                                     intv_clean_grom, INTV_GROM_BYTES)) return 0u;
    }
    return 1u;
}

static uint8_t intv_coproc_init(void) {
    UnPa7Release();
    DDRD |= _BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
    WaitVsync(3u);
    PORTD |= _BV(PD3);
    WaitVsync(25u);

    cp_uart_9600();
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    cp_puts_P(PSTR("AT\r\n"));
    if (!cp_wait_substr_P(PSTR("OK"), 250000ul)) {
        cp_uart_115200();
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        cp_puts_P(PSTR("AT\r\n"));
        if (!cp_wait_substr_P(PSTR("OK"), 80000ul)) {
            cp_uart_9600();
            while (UCSR0A & _BV(RXC0)) (void)UDR0;
        }
    }

    /* Target 34 KiB arena (16 KiB RAM cart = covers all classic 4K/8K-word games);
     * fall back to 20 KiB arena + SPI-Flash cart on tight physical ESP8266 DRAM! */
    g_use_flash_cart = 0u;
    cp_puts_P(PSTR("AT+COPROC=1,0,34816\r\n"));
    if (!cp_wait_substr_P(PSTR("OK"), 500000ul)) {
        g_use_flash_cart = 1u;
        cp_puts_P(PSTR("AT+COPROC=1,0,20480\r\n"));
        if (!cp_wait_substr_P(PSTR("OK"), 500000ul)) {
            cp_puts_P(PSTR("AT+COPROC=1,0,20480,1\r\n"));
            if (!cp_wait_substr_P(PSTR("OK"), 500000ul)) { g_init_err = 1u; return 0u; }
        }
    }

    ucp_avr_rx_init(&g_rx, g_rx_buf, INTV_RX_CAP);
    {
        uint8_t seq = cp_next_seq();
        ucp_avr_ping(seq, COPROC_FLAG_NO_CRC, cp_put, 0);
        if (!cp_wait_rsp(COPROC_RSP_PONG, seq)) { g_init_err = 2u; return 0u; }
    }

    /* Switch to exact 1,789,772 bps */
    {
        uint8_t seq = cp_next_seq();
        ucp_avr_set_baud(seq, 1789772ul, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, cp_put, 0);
        cp_tx_drain();
        WaitVsync(1u);
        cp_uart_1789k();
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        uint8_t pong_ok = 0u;
        for (uint8_t tries = 0u; tries < 4u && !pong_ok; tries++) {
            seq = cp_next_seq();
            ucp_avr_ping(seq, COPROC_FLAG_NO_CRC, cp_put, 0);
            if (cp_wait_rsp(COPROC_RSP_PONG, seq)) pong_ok = 1u;
        }
        if (!pong_ok) { g_init_err = 3u; return 0u; }
    }

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) { g_init_err = 4u; goto fail; }

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = 192u;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) { g_init_err = 5u; goto fail; }

    if (!cp_arena_upload_progmem(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u,
                                 INTV_IO_VM_CODE_BYTES, intv_io_vm_code, INTV_IO_VM_CODE_BYTES)) {
        g_init_err = 6u; goto fail;
    }
    if (!cp_arena_alloc_fill(SLOT_PAGE0, COPROC_BUF_VM_DATA, INTV_IO_VM_DATA_BYTES, 0u)) { g_init_err = 7u; goto fail; }
    if (!cp_arena_alloc_fill(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, 2560u, 0u)) { g_init_err = 8u; goto fail; }
    if (!cp_arena_alloc_fill(SLOT_EXEC, COPROC_BUF_CPU_MEM, 8192u, 0u)) { g_init_err = 9u; goto fail; }
    if (!g_use_flash_cart) {
        if (!cp_arena_alloc_fill(SLOT_CART, COPROC_BUF_CPU_MEM, INTV_CART_RAM_BYTES, 0xFFu)) {
            g_init_err = 10u; goto fail;
        }
    }

    if (!load_sd_system_roms()) { g_init_err = 11u; goto fail; }

    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u;
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 235u;
    ac.out_rate   = 15734ul;
    ac.synth_rate = 15734ul;
    ac.tick_hz    = 60u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
        g_apu_ready = 1u;
    }

    if (!cp_reset_intv_cpu(0u)) { g_init_err = 12u; goto fail; }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * SD Cartridge Loader (.BIN / .INT flat BE words + .ROM Intellicart format)
 * Uses 16 KiB RAM slot for <=16 KiB carts; SPI Flash for >16 KiB or low-DRAM ESP
 * ========================================================================= */
static uint8_t cp_cart_write(uint8_t use_flash, uint16_t off, const uint8_t *buf, uint16_t len) {
    if (use_flash) return cp_flash_write_chunk(INTV_CART_FLASH_BASE + off, buf, len);
    return cp_arena_upload_chunk(SLOT_CART, COPROC_BUF_CPU_MEM, off, INTV_CART_RAM_BYTES,
                                 buf, len, 0u, 0u);
}

static uint8_t load_cartridge_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uint8_t ok = 0u;

    if (sd_open_safe(fname) != FR_OK) goto done;

    uint8_t hdr[4];
    UINT br = 0u;
    if (sd_read_safe(hdr, 4u, &br) != FR_OK || br < 4u) goto done;

    uint8_t is_rom = (hdr[0] == 0xA8u && (uint8_t)(hdr[1] ^ hdr[2]) == 0xFFu &&
                      hdr[1] > 0u && hdr[1] <= 16u) ? 1u : 0u;
    /* Use RAM for <=16 KiB .BIN/.INT when available; Flash for low-DRAM ESP or >16 KiB */
    uint8_t use_flash = g_use_flash_cart;
    if (!use_flash && !is_rom && g_fs.fsize > INTV_CART_RAM_BYTES) {
        use_flash = 1u;
    }
    if (!use_flash && is_rom && g_fs.fsize > INTV_CART_RAM_BYTES + 256u) {
        use_flash = 1u;
    }

    if (!use_flash) {
        if (!cp_arena_alloc_fill(SLOT_CART, COPROC_BUF_CPU_MEM, INTV_CART_RAM_BYTES, 0xFFu)) goto done;
    }

    uint8_t pages_mask = 0u;
    if (is_rom) {
        uint8_t nseg = hdr[1];
        uint8_t first_lo = hdr[3];
        for (uint8_t s = 0u; s < nseg; s++) {
            uint8_t sh[2];
            if (s == 0u) {
                sh[0] = first_lo;
                if (sd_read_safe(&sh[1], 1u, &br) != FR_OK || br != 1u) break;
            } else {
                if (sd_read_safe(sh, 2u, &br) != FR_OK || br != 2u) break;
            }
            uint16_t w_lo = (uint16_t)sh[0] << 8;
            uint16_t w_hi = (uint16_t)(((uint16_t)sh[1] << 8) | 0xFFu);
            uint32_t rem = ((uint32_t)(w_hi - w_lo) + 1ul) * 2ul;
            uint16_t cur_w = w_lo;
            uint8_t buf[256];
            while (rem > 0ul) {
                uint16_t want = (rem > 256ul) ? 256u : (uint16_t)rem;
                if (sd_read_safe(buf, want, &br) != FR_OK || br == 0u) { rem = 0ul; break; }
                for (uint16_t i = 0u; i + 1u < br; i += 2u) {
                    uint8_t t = buf[i]; buf[i] = buf[i + 1u]; buf[i + 1u] = t;
                }
                uint8_t pg = (uint8_t)(cur_w >> 12);
                uint16_t boff = (uint16_t)((cur_w & 0x0FFFu) * 2u);
                uint16_t slot_base = 0xFFFFu;
                if (pg == 5u)       { slot_base = 0u;     pages_mask |= 1u; }
                else if (pg == 6u)  { slot_base = 8192u;  pages_mask |= 2u; }
                else if (pg == 13u && use_flash) { slot_base = 16384u; pages_mask |= 4u; }
                else if (pg == 15u && use_flash) { slot_base = 24576u; pages_mask |= 8u; }
                if (slot_base != 0xFFFFu && (uint32_t)boff + br <= 8192ul) {
                    if (!cp_cart_write(use_flash, (uint16_t)(slot_base + boff), buf, (uint16_t)br)) goto done;
                }
                cur_w = (uint16_t)(cur_w + (br >> 1));
                rem -= br;
            }
            uint8_t crc[2];
            (void)sd_read_safe(crc, 2u, &br);
        }
    } else {
        if (sd_lseek_safe(0u) != FR_OK) goto done;
        uint8_t buf[256];
        uint32_t total = 0ul;
        uint32_t max_len = use_flash ? 32768ul : (uint32_t)INTV_CART_RAM_BYTES;
        while (total < max_len) {
            if (sd_read_safe(buf, 256u, &br) != FR_OK || br == 0u) break;
            for (uint16_t i = 0u; i + 1u < br; i += 2u) {
                uint8_t t = buf[i]; buf[i] = buf[i + 1u]; buf[i + 1u] = t;
            }
            if (!cp_cart_write(use_flash, (uint16_t)total, buf, (uint16_t)br)) goto done;
            total += br;
        }
        if (total == 0ul) goto done;
        pages_mask = 1u;
        if (total > 8192ul)  pages_mask |= 2u;
        if (total > 16384ul) pages_mask |= 4u;
        if (total > 24576ul) pages_mask |= 8u;
    }

    g_cart_in_flash = use_flash;
    if (pages_mask && cp_reset_intv_cpu(pages_mask)) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_loaded = 1u;
        ok = 1u;
    }

done:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

/* =========================================================================
 * SD File Scanner & 16-Color Cartridge Browser
 * ========================================================================= */
static uint8_t is_intv_cart_name(const char *name) {
    if (strcmp_P(name, PSTR("EXEC.BIN")) == 0 || strcmp_P(name, PSTR("GROM.BIN")) == 0) return 0u;
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".BIN")) == 0 ||
            strcmp_P(dot, PSTR(".INT")) == 0 ||
            strcmp_P(dot, PSTR(".ROM")) == 0) ? 1u : 0u;
}

static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    DIR dir;
    FILINFO fno;
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_opendir(&dir, "");
    spi_restore_fast();
    SREG = sreg;
    if (fr != FR_OK) return;
    while (g_sd_count < INTV_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_intv_cart_name(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
}

static void draw_sd_browser(void) {
    fb_fill_rows(0u,  6u, COL_BLACK);
    fb_fill_rows(6u,  2u, COL_RED);
    fb_fill_rows(8u,  2u, COL_YELLOW);
    fb_fill_rows(10u, 2u, COL_GREEN);
    fb_fill_rows(12u, 2u, COL_CYAN);
    fb_fill_rows(14u, 14u, COL_BLUE);
    fb_draw_text_row(15u, 4u, PSTR("UINTV INTELLIVISION"), COL_WHITE, COL_BLUE, 1u, 1u);
    fb_fill_rows(28u, 1u, COL_CYAN);

    char info[27];
    memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  g_has_sd_exec ? PSTR("EX:SD ") : PSTR("EX:CLN"), 6);
    memcpy_P(info + 8,  g_has_sd_grom ? PSTR("GR:SD ") : PSTR("GR:CLN"), 6);
    memcpy_P(info + 16, g_use_flash_cart ? PSTR("ROM:FLSH") : PSTR("ROM:16K "), 8);
    fb_draw_text_row(30u, 4u, info, COL_CYAN, COL_BLACK, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_BLUE);

    fb_fill_rows(46u, 108u, COL_BLACK);
    if (!g_sd_ok) {
        fb_draw_text_row(66u, 10u, PSTR("NO SD CARD DETECTED"), COL_RED, COL_BLACK, 1u, 1u);
    } else if (g_sd_count == 0u) {
        fb_draw_text_row(66u, 4u, PSTR("NO .BIN/.INT/.ROM FILES"), COL_YELLOW, COL_BLACK, 1u, 1u);
    } else {
        uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t idx = (uint8_t)(first + row);
            if (idx >= g_sd_count) break;
            uint8_t y = (uint8_t)(48u + row * 15u);
            uint8_t sel = (idx == g_sd_sel);
            uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
            uint8_t bg = sel ? COL_BLUE : COL_BLACK;
            char line[24];
            line[0] = sel ? '>' : ' ';
            line[1] = ' ';
            strncpy(line + 2, g_sd_names[idx], 12);
            line[14] = '\0';
            fb_fill_rows(y, 14u, bg);
            fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
        }
    }

    fb_fill_rows(154u, 1u, COL_BLUE);
    fb_fill_rows(155u, 37u, COL_BLACK);
    fb_draw_text_row(157u, 4u, PSTR("A/ST:LOAD  B:RESUME"), COL_GREEN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(173u, 4u, PSTR("DPAD+A/B=FIRE ST=ENT"), COL_GRAY, COL_BLACK, 1u, 1u);
    fb_draw_hud_bar();
}

static void run_sd_browser(void) {
    uint8_t saved_loaded = g_cart_loaded;
    g_cart_loaded = 0u; /* mute audio during browser */
    sd_scan_roms();
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
    draw_sd_browser();

    uint16_t prev = ReadJoypad(0);
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        uint16_t now = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(now & (uint16_t)~prev);
        prev = now;

        if ((pressed & BTN_UP) && g_sd_count > 0u) {
            g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u);
            draw_sd_browser();
        } else if ((pressed & BTN_DOWN) && g_sd_count > 0u) {
            g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count);
            draw_sd_browser();
        } else if ((pressed & (BTN_A | BTN_START)) && g_sd_count > 0u) {
            fb_fill_rows(46u, 108u, COL_BLACK);
            fb_draw_text_row(84u, 10u, PSTR("LOADING CARTRIDGE..."), COL_YELLOW, COL_BLACK, 1u, 1u);
            if (load_cartridge_from_sd(g_sd_names[g_sd_sel])) {
                fb_fill_rows(0u, 192u, COL_BLACK);
                fb_draw_hud_bar();
                g_prev_joy0 = ReadJoypad(0);
                return;
            }
            fb_draw_text_row(102u, 10u, PSTR("LOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
            WaitVsync(45u);
            draw_sd_browser();
        } else if ((pressed & (BTN_B | BTN_SELECT)) && saved_loaded) {
            g_cart_loaded = 1u;
            fb_fill_rows(0u, 192u, COL_BLACK);
            fb_draw_hud_bar();
            g_host_in[2] = 1u;
            memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
            g_prev_joy0 = ReadJoypad(0);
            return;
        }
    }
}

/* =========================================================================
 * SNES Pad -> Intellivision Active-Low Hand Controller Encoding
 * ========================================================================= */
static uint8_t encode_intv_pad(uint16_t j) {
    if (j & BTN_START) return (uint8_t)(~0x28u); /* ENTER */
    if (j & BTN_Y)     return (uint8_t)(~0x81u); /* Key 1 */
    if (j & BTN_SL)    return (uint8_t)(~0x88u); /* CLEAR */
    if (j & BTN_SR)    return (uint8_t)(~0x48u); /* Key 0 */

    uint8_t disc = 0u;
    uint8_t u = (j & BTN_UP)    ? 1u : 0u;
    uint8_t d = (j & BTN_DOWN)  ? 1u : 0u;
    uint8_t l = (j & BTN_LEFT)  ? 1u : 0u;
    uint8_t r = (j & BTN_RIGHT) ? 1u : 0u;
    if (u && r)      disc = 0x16u;
    else if (d && r) disc = 0x13u;
    else if (d && l) disc = 0x19u;
    else if (u && l) disc = 0x1Cu;
    else if (u)      disc = 0x04u;
    else if (r)      disc = 0x02u;
    else if (d)      disc = 0x01u;
    else if (l)      disc = 0x08u;

    uint8_t act = 0u;
    if (j & BTN_A)      act = 0xA0u; /* Top Action */
    else if (j & BTN_B) act = 0x60u; /* Lower-Left Action */
    else if (j & BTN_X) act = 0xC0u; /* Lower-Right Action */

    return (uint8_t)(~(disc | act));
}

/* =========================================================================
 * GPU DIRTY_RLE Strip Blitter (48 strips of 4 rows = 192 lines, round-robin)
 * ========================================================================= */
static void intv_pull_video_strips(void) {
    for (uint8_t sent = 0u; sent < 16u; sent++) {
        if (!cp_uart_safe_now(0u)) break;

        uint8_t found = 0xFFu;
        for (uint8_t k = 0u; k < 48u; k++) {
            uint8_t s = (uint8_t)(g_scan_strip + k);
            if (s >= 48u) s = (uint8_t)(s - 48u);
            if (g_dirty_strips[s >> 3] & (uint8_t)(1u << (s & 7u))) {
                found = s;
                break;
            }
        }
        if (found == 0xFFu) break;

        g_dirty_strips[found >> 3] &= (uint8_t)~(1u << (found & 7u));
        g_scan_strip = (uint8_t)(found + 1u);
        if (g_scan_strip >= 48u) g_scan_strip = 0u;

        uint16_t y0 = (uint16_t)found * 4u;
        coproc_cmd_fb_read_lines_t req;
        req.start_line = y0;
        req.line_count = 4u;
        req.pack_mode  = COPROC_FB_PACK_DIRTY_RLE;
        req.reserved   = 0u;
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;

        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        if (plen < sizeof(coproc_rsp_fb_lines_t) + 1u) continue;
        coproc_rsp_fb_lines_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = rsp.line_count;
        if (lc > 4u) lc = 4u;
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

/* =========================================================================
 * Main Entry Point
 * ========================================================================= */
int main(void) {
    DDRC = 0xFFu;
    PORTC = 0x00u;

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
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(4u, 2u, COL_RED);
    fb_fill_rows(6u, 2u, COL_YELLOW);
    fb_fill_rows(8u, 2u, COL_GREEN);
    fb_fill_rows(10u, 2u, COL_CYAN);
    fb_draw_text_row(18u, 8u, PSTR("UINTV INTELLIVISION"), COL_WHITE, COL_BLACK, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("CP1610 + STIC + AYPSG"), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_GRAY, COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLACK, 1u, 1u);

    if (!intv_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(90u, 8u, err, COL_RED, COL_BLACK, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    /* Main 60 Hz pipelined emulation loop */
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        uint16_t j0 = ReadJoypad(0);
        uint16_t j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (pressed0 & BTN_SELECT) {
            run_sd_browser();
            continue;
        }

        /* 1. Upload controller state (3 bytes @ INTV_IO_VM_host_io) */
        g_host_in[0] = encode_intv_pad(j0);
        g_host_in[1] = encode_intv_pad(j1);
        (void)cp_arena_upload_chunk(SLOT_PAGE0, COPROC_BUF_VM_DATA,
                                    INTV_IO_VM_host_io, INTV_IO_VM_DATA_BYTES,
                                    g_host_in, 3u, 0u, 1u);
        g_host_in[2] = 0u;

        /* 2. Read [dmin, dmax, dcnt] written by previous frame's STIC render */
        coproc_cmd_cpu_mem_io_t mio;
        mio.op       = COPROC_MEM_OP_READ;
        mio.flags    = 0u;
        mio.addr     = (uint16_t)((INTV_IO_VM_host_io - INTV_IO_VM_page0_ram) + 4u);
        mio.len      = 4u;
        mio.reserved = 0u;
        if (cp_send_cmd(COPROC_CMD_CPU_MEM_IO, &mio, sizeof(mio), COPROC_RSP_CPU_MEM) &&
            g_rx.hdr.length >= sizeof(coproc_rsp_cpu_mem_t) + 4u) {
            const uint8_t *st = ucp_avr_rx_payload(&g_rx) + sizeof(coproc_rsp_cpu_mem_t);
            uint8_t dmin = st[0], dmax = st[1], dcnt = st[2];
            if (dcnt > 0u) {
                uint8_t s0 = (uint8_t)(dmin >> 2);
                uint8_t s1 = (uint8_t)(dmax >> 2);
                if (s1 > 47u) s1 = 47u;
                for (uint8_t s = s0; s <= s1; s++) {
                    g_dirty_strips[s >> 3] |= (uint8_t)(1u << (s & 7u));
                }
            }
        }
        intv_pull_video_strips();

        /* 3. Fire pipelined NO_ACK CP1610 step (14,915 cycles = 1 full 60 Hz frame) */
        coproc_cmd_cpu_step_t cs;
        cs.cycle_budget = INTV_FRAME_CYC;
        cs.out_offset   = 0u;
        cs.out_bytes    = 0u;
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK,
                                &cs, sizeof(cs), 0u);
    }
}
