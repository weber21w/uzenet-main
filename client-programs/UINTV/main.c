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
#include "coproc/un_coproc_boot.h"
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
#define SLOT_SNAP      5u  /* Wave 2 STATE_SNAP quick-save slot (PAGE0+GROM/GRAM) */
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

#define INTV_RX_CAP     560u
#define INTV_FRAME_CYC  14915ul
#define INTV_MAX_ROMS   12u
#define INTV_MAX_PUB    8u
#define INTV_MAX_ROOMS  6u
#define INTV_CART_MAX   32768ul
/* SPI bank 1 [0, INTV_CART_MAX) is the staged cart (served to joiners, booted by netplay);
 * every other bank-1 access stays below INTV_CART_MAX, so system ROMs are staged above it. */
#define INTV_SYS_STAGE  ((uint16_t)INTV_CART_MAX)
#define INTV_NET_CHUNK  192u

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
#define EMUNET_SID      0x55454D55ul /* "UEMU" */
#define UMX_SVC_EMUNET  0x09u
#define UMX_FLAG_UNREL  0x01u

/* Emunet App Opcodes (matches uzenet-emunet/emunet_server.py) */
#define EN_C_HELLO        0x01u
#define EN_C_LIST_ROMS    0x10u
#define EN_C_GET_ROM      0x11u
#define EN_C_GET_SYS_ROM  0x12u
#define EN_C_LIST_ROOMS   0x20u
#define EN_C_CREATE_ROOM  0x21u
#define EN_C_JOIN_ROOM    0x22u
#define EN_C_LEAVE_ROOM   0x23u
#define EN_C_ROM_STATUS   0x24u
#define EN_C_ROM_CHUNK    0x25u
#define EN_C_ROM_ACK      0x26u
#define EN_C_SPECTATE     0x2Cu
#define EN_C_INPUT        0x30u

#define EN_S_HELLO_OK     0x81u
#define EN_S_ROM_LIST     0x90u
#define EN_S_ROM_DATA     0x91u
#define EN_S_SYS_ROM_DATA 0x92u
#define EN_S_ROOM_LIST    0xA0u
#define EN_S_ROOM_JOINED  0xA1u
#define EN_S_PEER_JOINED  0xA2u
#define EN_S_PEER_LEFT    0xA3u
#define EN_S_ROM_REQ      0xA4u
#define EN_S_ROM_CHUNK    0xA5u
#define EN_S_MATCH_START  0xA6u
#define EN_S_SPEC_START   0xADu
#define EN_S_STEP_INPUTS  0xB0u

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF        0u
#define NET_PLAYING    1u
#define NET_SPECTATING 2u

#define NET_STEP_FRAMES 2u /* 30 Hz lockstep steps, 60 Hz display */
#define NET_LEAD_STEPS  2u /* 66 ms pipelined input lead */
#define NET_RING_SIZE   8u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1UINTV001";

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[INTV_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_big_strip = 0u;
static uint8_t      g_snap_saved = 0u;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint32_t     g_cart_flash_off = INTV_CART_FLASH_BASE;
static uint16_t     g_cart_flash_page = 0u;
static uint8_t      g_use_flash_cart = 0u;
static uint8_t      g_cart_in_flash = 0u;
static uint8_t      g_has_sd_exec = 0u;
static uint8_t      g_has_sd_grom = 0u;
static uint8_t      g_cart_loaded = 0u;
static uint8_t      g_cart_lost = 0u;   /* load failed after the cart slot was overwritten */
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];
static uint32_t     g_cart_size = 0ul;
static uint32_t     g_cart_crc32 = 0ul;
static uint8_t      g_cart_pages_mask = 0u;

/* Menu + UzeNet Public Catalog + 2P Netplay State */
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

static uint8_t    g_menu_tab = TAB_SD;
static uint8_t    g_net_conn = 0u;
static uint8_t    g_net_state = NET_OFF;
static uint8_t    g_net_seat = 0u;    /* 0 = Host (P1), 1 = Client (P2) */
static uint8_t    g_net_room = 0u;
static pub_rom_t  g_pub_roms[INTV_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[INTV_MAX_ROOMS];
static uint8_t    g_room_count = 0u;
static uint8_t    g_room_sel = 0u;

static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u;
static uint16_t   g_net_send_step = 0u;
static uint8_t    g_net_subframe = 0u;
static uint16_t   g_net_p1_j = 0u;
static uint16_t   g_net_p2_j = 0u;
static uint16_t   g_net_accum_j = 0u;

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
static __attribute__((unused)) void cp_uart_9600(void) {
    UCSR0A = 0u; UBRR0H = 0u; UBRR0L = 185u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static __attribute__((unused)) void cp_uart_115200(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 30u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static __attribute__((unused)) void cp_uart_1789k(void) {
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

static __attribute__((unused)) void cp_tx_drain(void) {
    while (!(UCSR0A & _BV(TXC0))) {}
}

static __attribute__((unused)) void cp_puts_P(const char *s) {
    uint8_t c;
    while ((c = pgm_read_byte(s++)) != 0u) cp_put(0, c);
}

static __attribute__((unused)) uint8_t cp_wait_substr_P(const char *needle_p, uint32_t spins) {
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
    if (expect_rsp) cp_wait_uart_safe(0u);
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
    if (!no_ack) cp_wait_uart_safe(0u);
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

static uint8_t cp_arena_alloc_fill(uint8_t slot, uint8_t buf_type, uint16_t total, uint8_t fill) {
    memset(g_io_buf, fill, 256u);
    for (uint16_t off = 0u; off < total; off = (uint16_t)(off + 256u)) {
        uint16_t n = (total - off > 256u) ? 256u : (uint16_t)(total - off);
        if (!cp_arena_upload_chunk(slot, buf_type, off, total, g_io_buf, n, 0u, 0u)) return 0u;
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
    if (g_net_state == NET_PLAYING) {
        memcpy_P(line + 0, g_net_seat ? PSTR("P2  ") : PSTR("P1  "), 4);
    } else if (g_net_state == NET_SPECTATING) {
        memcpy_P(line + 0, PSTR("SPC "), 4);
    } else {
        memcpy_P(line + 0, PSTR("INTV"), 4);
    }
    if (g_cart_loaded && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[5 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 5, PSTR("NO CART"), 7);
    }
    if (g_hud_toast == 1u)      memcpy_P(line + 18, PSTR("  SAVED!"), 8);
    else if (g_hud_toast == 2u) memcpy_P(line + 18, PSTR(" LOADED!"), 8);
    else memcpy_P(line + 18, (g_net_state != NET_OFF) ? PSTR("SEL:EXIT") : PSTR("SEL:MENU"), 8);

    uint8_t pair_bg = (uint8_t)((COL_BLUE << 4) | COL_BLUE);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? (g_net_state == NET_PLAYING ? COL_CYAN : COL_YELLOW)
                                   : (ci >= 18u ? COL_GREEN : COL_WHITE);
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
    adpcm4_decode_buf(dst, samples, pl + sizeof(coproc_rsp_apu_pcm_t),
                      (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t)));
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
        if (cart_pages_mask & 1u) { mm.r[5].kind  = COPROC_MAP_FLASH_RO; mm.r[5].slot_off  = (uint16_t)(g_cart_flash_page + 0u); }
        if (cart_pages_mask & 2u) { mm.r[6].kind  = COPROC_MAP_FLASH_RO; mm.r[6].slot_off  = (uint16_t)(g_cart_flash_page + 2u); }
        if (cart_pages_mask & 4u) { mm.r[13].kind = COPROC_MAP_FLASH_RO; mm.r[13].slot_off = (uint16_t)(g_cart_flash_page + 4u); }
        if (cart_pages_mask & 8u) { mm.r[15].kind = COPROC_MAP_FLASH_RO; mm.r[15].slot_off = (uint16_t)(g_cart_flash_page + 6u); }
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
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < 1728u; off = (uint16_t)(off + 256u)) {
        uint16_t n = (1728u - off > 256u) ? 256u : (uint16_t)(1728u - off);
        if (!cp_arena_upload_chunk(SLOT_PAGE0, COPROC_BUF_VM_DATA,
                                   (uint16_t)(INTV_IO_VM_page0_ram + off),
                                   INTV_IO_VM_DATA_BYTES, g_io_buf, n, 0u, 0u)) return 0u;
    }
    if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, 2048u, 2560u, g_io_buf, 256u, 0u, 0u)) return 0u;
    if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, 2304u, 2560u, g_io_buf, 256u, 0u, 0u)) return 0u;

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
    g_async_inflight = 0u;
    g_big_strip = 0u;
    g_snap_saved = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}

static uint8_t load_sd_system_roms(void) {
    if (g_sd_ok && sd_open_safe("EXEC.BIN") == FR_OK) {
        UINT br = 0u;
        uint16_t off = 0u;
        while (off < 8192u) {
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            for (uint16_t i = 0u; i + 1u < br; i += 2u) {
                uint8_t t = g_io_buf[i]; g_io_buf[i] = g_io_buf[i + 1u]; g_io_buf[i + 1u] = t;
            }
            if (!cp_arena_upload_chunk(SLOT_EXEC, COPROC_BUF_CPU_MEM, off, 8192u,
                                       g_io_buf, (uint16_t)br, 0u, 0u)) return 0u;
            off = (uint16_t)(off + br);
        }
        if (off >= 4096u) g_has_sd_exec = 1u;
    }
    if (!g_has_sd_exec) {
        if (!cp_arena_upload_progmem(SLOT_EXEC, COPROC_BUF_CPU_MEM, 0u, 8192u,
                                     intv_clean_exec, INTV_EXEC_BYTES)) return 0u;
    }

    if (g_sd_ok && sd_open_safe("GROM.BIN") == FR_OK) {
        UINT br = 0u;
        uint16_t off = 0u;
        while (off < 2048u) {
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, off, 2560u,
                                       g_io_buf, (uint16_t)br, 0u, 0u)) return 0u;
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
    ucp_avr_rx_init(&g_rx, g_rx_buf, INTV_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 34u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        g_video_off = 0u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_use_flash_cart = (pong.arena_cap < 34816ul) ? 1u : 0u;


    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = 192u;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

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

    /* Probe Wave 2 firmware (FRAME_SYNC + STATE_SNAP); falls back cleanly to Wave 1 */
    {
        coproc_cmd_frame_sync_t probe;
        memset(&probe, 0, sizeof(probe));
        probe.strip_lines = 4u;
        probe.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        probe.max_bytes   = 64u;
        g_has_wave2 = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &probe, sizeof(probe), COPROC_RSP_FRAME_SYNC) ? 1u : 0u;
    }

    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Unified Cartridge Loader (SPI RAM Bank 1 -> Coproc RAM/Flash)
 * Keeps every loaded ROM mirrored in SPI RAM Bank 1 (0x0000..0x7FFF) so Host
 * can stream it to joining Clients regardless of whether it came from SD or Net!
 * ========================================================================= */
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint32_t)(*p++);
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
        }
    }
    return crc;
}

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16);
}

static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    wr_le16(p, (uint16_t)(v & 0xFFFFu));
    wr_le16(p + 2, (uint16_t)(v >> 16));
}

static uint8_t cp_cart_write(uint8_t use_flash, uint16_t off, const uint8_t *buf, uint16_t len) {
    if (use_flash) return cp_flash_write_chunk(g_cart_flash_off + off, buf, len);
    return cp_arena_upload_chunk(SLOT_CART, COPROC_BUF_CPU_MEM, off, INTV_CART_RAM_BYTES,
                                 buf, len, 0u, 0u);
}

static uint8_t load_cartridge_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 4ul || fsize > INTV_CART_MAX) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u, touched = 0u;

    uint8_t hdr[4];
    UosSpiRead(1u, 0u, hdr, 4u);
    uint8_t is_rom = (hdr[0] == 0xA8u && (uint8_t)(hdr[1] ^ hdr[2]) == 0xFFu &&
                      hdr[1] > 0u && hdr[1] <= 16u) ? 1u : 0u;
    uint8_t use_flash = g_use_flash_cart;
    if (!use_flash && !is_rom && fsize > INTV_CART_RAM_BYTES) use_flash = 1u;
    if (!use_flash && is_rom && fsize > INTV_CART_RAM_BYTES + 256u) use_flash = 1u;

    uint8_t flash_st = COPROC_FSLOT_ST_MISS;
    if (use_flash) {
        if (!cp_flash_slot_open(PSTR("UINTVCRT"), INTV_CART_MAX, fcrc,
                                INTV_CART_FLASH_BASE, &g_cart_flash_off, &flash_st)) goto done;
        touched = 1u; /* slot opened: the cart's flash gets overwritten from here on */
        g_cart_flash_page = (uint16_t)(g_cart_flash_off >> 12);
    } else {
        touched = 1u; /* the fill below overwrites the running cart's arena slot */
        if (!cp_arena_alloc_fill(SLOT_CART, COPROC_BUF_CPU_MEM, INTV_CART_RAM_BYTES, 0xFFu)) goto done;
    }

    uint8_t pages_mask = 0u;
    if (is_rom) {
        uint8_t nseg = hdr[1];
        uint16_t pos = 3u;
        for (uint8_t s = 0u; s < nseg && (uint32_t)pos + 2ul <= fsize; s++) {
            uint8_t sh[2];
            UosSpiRead(1u, pos, sh, 2u);
            pos = (uint16_t)(pos + 2u);
            uint16_t w_lo = (uint16_t)sh[0] << 8;
            uint16_t w_hi = (uint16_t)(((uint16_t)sh[1] << 8) | 0xFFu);
            uint32_t rem = ((uint32_t)(w_hi - w_lo) + 1ul) * 2ul;
            uint16_t cur_w = w_lo;
            while (rem > 0ul && (uint32_t)pos < fsize) {
                uint16_t want = (rem > 256ul) ? 256u : (uint16_t)rem;
                if ((uint32_t)pos + want > fsize) want = (uint16_t)(fsize - pos);
                UosSpiRead(1u, pos, g_io_buf, want);
                pos = (uint16_t)(pos + want);
                for (uint16_t i = 0u; i + 1u < want; i += 2u) {
                    uint8_t t = g_io_buf[i]; g_io_buf[i] = g_io_buf[i + 1u]; g_io_buf[i + 1u] = t;
                }
                uint8_t pg = (uint8_t)(cur_w >> 12);
                uint16_t boff = (uint16_t)((cur_w & 0x0FFFu) * 2u);
                uint16_t slot_base = 0xFFFFu;
                if (pg == 5u)                    { slot_base = 0u;     pages_mask |= 1u; }
                else if (pg == 6u)               { slot_base = 8192u;  pages_mask |= 2u; }
                else if (pg == 13u && use_flash) { slot_base = 16384u; pages_mask |= 4u; }
                else if (pg == 15u && use_flash) { slot_base = 24576u; pages_mask |= 8u; }
                if (slot_base != 0xFFFFu && (uint32_t)boff + want <= 8192ul) {
                    if (!(use_flash && flash_st == COPROC_FSLOT_ST_HIT)) {
                        if (!cp_cart_write(use_flash, (uint16_t)(slot_base + boff), g_io_buf, want)) goto done;
                    }
                }
                cur_w = (uint16_t)(cur_w + (want >> 1));
                rem -= want;
            }
            pos = (uint16_t)(pos + 2u); /* skip segment CRC16 */
        }
    } else {
        uint32_t off = 0ul;
        uint32_t limit = use_flash ? INTV_CART_MAX : (uint32_t)INTV_CART_RAM_BYTES;
        if (fsize < limit) limit = fsize;
        if (!(use_flash && flash_st == COPROC_FSLOT_ST_HIT)) {
            while (off < limit) {
                uint16_t n = (limit - off > 256ul) ? 256u : (uint16_t)(limit - off);
                UosSpiRead(1u, (uint16_t)off, g_io_buf, n);
                for (uint16_t i = 0u; i + 1u < n; i += 2u) {
                    uint8_t t = g_io_buf[i]; g_io_buf[i] = g_io_buf[i + 1u]; g_io_buf[i + 1u] = t;
                }
                if (!cp_cart_write(use_flash, (uint16_t)off, g_io_buf, n)) goto done;
                off += n;
            }
        }
        pages_mask = 1u;
        if (limit > 8192ul)  pages_mask |= 2u;
        if (limit > 16384ul) pages_mask |= 4u;
        if (limit > 24576ul) pages_mask |= 8u;
    }

    if (use_flash && flash_st == COPROC_FSLOT_ST_MISS) {
        cp_flash_slot_commit(PSTR("UINTVCRT"), INTV_CART_MAX, fcrc);
    }

    g_cart_in_flash = use_flash;
    g_cart_pages_mask = pages_mask;
    if (pages_mask && cp_reset_intv_cpu(pages_mask)) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size = fsize;
        g_cart_crc32 = fcrc;
        g_cart_loaded = 1u;
        g_cart_lost = 0u;
        ok = 1u;
    }

done:
    if (!ok && touched) {
        g_cart_loaded = 0u;
        g_cart_lost = 1u;
        g_cart_size = 0ul;
        g_cart_crc32 = 0ul;
        g_cart_name[0] = '\0';
    }
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_cartridge_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    if (sd_open_safe(fname) != FR_OK) return 0u;
    if (g_fs.fsize < 4ul || g_fs.fsize > INTV_CART_MAX) return 0u;

    UINT br = 0u;
    uint32_t total = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    while (total < INTV_CART_MAX) {
        if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
        if (total + br > INTV_CART_MAX) br = (UINT)(INTV_CART_MAX - total);
        if (total == 0ul) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* SPI mirror overwritten */
        UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }
    if (total < 4ul || total != g_fs.fsize) return 0u; /* SD read error: don't boot a truncated image */
    return load_cartridge_from_spiram(total, ~crc, fname);
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 4ul || want_size > INTV_CART_MAX) return 0u;
    for (uint8_t i = 0u; i < g_sd_count; i++) {
        if (sd_open_safe(g_sd_names[i]) != FR_OK) continue;
        if (g_fs.fsize != want_size) continue;
        uint32_t crc = 0xFFFFFFFFul;
        uint32_t got = 0ul;
        UINT br = 0u;
        while (got < want_size) {
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            crc = crc32_update(crc, g_io_buf, (uint16_t)br);
            got += br;
        }
        if (got == want_size && (~crc) == want_crc) {
            strncpy(out_name, g_sd_names[i], 12);
            out_name[12] = '\0';
            return 1u;
        }
    }
    return 0u;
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

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO):
 *   - Public Intellivision ROM catalog (list & download)
 *   - 2-Player room lobby (host/join/leave)
 *   - Automatic Host -> Client cartridge transfer (if Client lacks ROM)
 *   - 2-Player deterministic lockstep input exchange
 * ========================================================================= */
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

static void emunet_leave_room(void) {
    if (g_net_conn && (g_net_room || g_net_state == NET_PLAYING)) {
        uint8_t pkt = EN_C_LEAVE_ROOM;
        (void)emunet_send(&pkt, 1u);
    }
    g_net_state = NET_OFF;
    g_net_room  = 0u;
    g_net_seat  = 0u;
}

static uint8_t emunet_fetch_sys_to_spiram(const char *rname, uint32_t expect_sz) {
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
        uint16_t want = (total - off > INTV_NET_CHUNK) ? INTV_NET_CHUNK : (uint16_t)(total - off);
        wr_le16(req + 6u + nlen, want);
        (void)emunet_send(req, (uint16_t)(8u + nlen));
        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService();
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
                        UosSpiWrite(1u, (uint16_t)(INTV_SYS_STAGE + off), d + 10u, n);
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

static void emunet_sync_sys_roms(uint8_t sys_cnt) {
    if (sys_cnt == 0u) return;
    if (g_has_sd_exec == 0u && emunet_fetch_sys_to_spiram("EXEC.BIN", 8192ul)) {
        WaitVsync(1u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(INTV_SYS_STAGE + off), g_io_buf, 256u);
            for (uint16_t i = 0u; i + 1u < 256u; i += 2u) {
                uint8_t t = g_io_buf[i]; g_io_buf[i] = g_io_buf[i + 1u]; g_io_buf[i + 1u] = t;
            }
            if (!cp_arena_upload_chunk(SLOT_EXEC, COPROC_BUF_CPU_MEM, off, 8192u,
                                       g_io_buf, 256u, 0u, 0u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_sd_exec = 2u;
    }
    if (g_has_sd_grom == 0u && emunet_fetch_sys_to_spiram("GROM.BIN", 2048ul)) {
        WaitVsync(1u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 2048u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(INTV_SYS_STAGE + off), g_io_buf, 256u);
            if (!cp_arena_upload_chunk(SLOT_GROM_GRAM, COPROC_BUF_CPU_MEM, off, 2560u,
                                       g_io_buf, 256u, 0u, 0u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_sd_grom = 2u;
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

    /* Wait up to ~3 seconds (180 frames) for UMX1 HELLO_OK / WS open */
    uint8_t connected = rsp.connected;
    for (uint8_t f = 0u; f < 180u && !connected; f++) {
        WaitVsync(1u);
        UosAudioService();
        if (emunet_poll(&rsp, 0, 0) && rsp.connected) connected = 1u;
    }
    if (!connected) return 0u;

    /* Open Stream 0 (svc = UMX_SVC_EMUNET) */
    if (!emunet_umx_io(COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0, 0u, &rsp, 0, 0)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t f = 0u; f < 120u && !opened; f++) {
        WaitVsync(1u);
        UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x82u) opened = 1u;
    }
    if (!opened) return 0u;

    /* Send HELLO "intv" */
    uint8_t hello[6] = { EN_C_HELLO, 4u, 'i', 'n', 't', 'v' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u);
        UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 3u && d[0] == EN_S_HELLO_OK) {
            g_net_conn = 1u;
            if (dl >= 4u && d[3] > 0u) emunet_sync_sys_roms(d[3]);
            return 1u;
        }
    }
    return 0u;
}

static uint8_t emunet_fetch_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u;
    uint8_t start = 0u;
    while (g_pub_count < INTV_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u;
        uint8_t total = 0u;
        uint8_t cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < INTV_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx   = d[pos];
                        e->size  = rd_le32(d + pos + 1u);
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
                uint8_t cnt = d[1];
                uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < INTV_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    r->id      = d[pos];
                    r->started = (d[pos + 1u] & 0x80u) ? 1u : 0u;
                    r->players = (uint8_t)(d[pos + 1u] & 0x7Fu);
                    r->size    = rd_le32(d + pos + 2u);
                    r->crc32   = rd_le32(d + pos + 6u);
                    memcpy(r->name, d + pos + 10u, 12u);
                    r->name[12] = '\0';
                    pos = (uint16_t)(pos + 22u);
                }
                if (g_room_sel >= g_room_count) g_room_sel = 0u;
                return 1u;
            }
        }
    }
    return 0u;
}

static void draw_progress_bar(uint8_t y, uint32_t cur, uint32_t total) {
    uint8_t pct = (total > 0ul) ? (uint8_t)((cur * 100ul) / total) : 0u;
    if (pct > 100u) pct = 100u;
    char msg[22];
    strcpy_P(msg, PSTR("TRANSFER   0%"));
    msg[9]  = (pct >= 100u) ? '1' : ' ';
    msg[10] = (pct >= 10u)  ? (char)('0' + ((pct / 10u) % 10u)) : ' ';
    msg[11] = (char)('0' + (pct % 10u));
    fb_draw_text_row(y, 16u, msg, COL_CYAN, COL_BLACK, 0u, 1u);
}

static uint8_t emunet_download_public_rom(uint8_t list_pos) {
    if (list_pos >= g_pub_count || !emunet_connect()) return 0u;
    const pub_rom_t *rom = &g_pub_roms[list_pos];
    if (rom->size < 4ul || rom->size > INTV_CART_MAX) return 0u;

    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > INTV_NET_CHUNK) ? INTV_NET_CHUNK : (uint16_t)(rom->size - off);
        uint8_t req[8];
        req[0] = EN_C_GET_ROM;
        req[1] = rom->idx;
        wr_le32(req + 2u, off);
        wr_le16(req + 6u, want);
        (void)emunet_send(req, sizeof(req));

        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService(); ReadControllers();
            if (ReadJoypad(0) & BTN_B) return 0u;
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl > 6u && d[0] == EN_S_ROM_DATA &&
                    d[1] == rom->idx && rd_le32(d + 2u) == off) {
                    uint16_t n = (uint16_t)(dl - 6u);
                    if (off + n > rom->size) n = (uint16_t)(rom->size - off);
                    if (off == 0ul) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* SPI mirror overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                    crc = crc32_update(crc, d + 6u, n);
                    off += n;
                    got = 1u;
                    retries = 0u;
                    break;
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    if ((~crc) != rom->crc32) return 0u;
    return load_cartridge_from_spiram(rom->size, rom->crc32, rom->name);
}

static void net_begin_match(uint8_t seat) {
    g_net_seat = seat;
    g_net_state = NET_PLAYING;
    g_net_exec_step = 0u;
    g_net_send_step = 0u;
    g_net_subframe = 0u;
    g_net_p1_j = 0u;
    g_net_p2_j = 0u;
    g_net_accum_j = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    /* Cold-reset CP1610/STIC/RAM/GRAM identically on both consoles */
    (void)cp_reset_intv_cpu(g_cart_pages_mask);
    /* Pre-seed NET_LEAD_STEPS neutral steps so lockstep runs smooth 60fps */
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_cart_loaded = 1u;
    fb_fill_rows(0u, 192u, COL_BLACK);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

static void net_begin_spectate(void) {
    g_net_seat = 0xFEu;
    g_net_state = NET_SPECTATING;
    g_net_exec_step = 0u;
    g_net_send_step = 0u;
    g_net_subframe = 0u;
    g_net_p1_j = 0u;
    g_net_p2_j = 0u;
    g_net_accum_j = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    (void)cp_reset_intv_cpu(g_cart_pages_mask);
    g_cart_loaded = 1u;
    fb_fill_rows(0u, 192u, COL_BLACK);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

/* Host creates a room with the currently loaded cartridge, waits for P2,
 * streams ROM chunks if P2 lacks it, then starts 2P lockstep! */
static uint8_t emunet_host_room(void) {
    if (!g_cart_size || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING 2P ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[21];
    memset(req, 0, sizeof(req));
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_cart_size);
    wr_le32(req + 5u, g_cart_crc32);
    strncpy((char *)(req + 9u), g_cart_name, 12);
    (void)emunet_send(req, sizeof(req));

    uint8_t created = 0u;
    for (uint8_t f = 0u; f < 90u && !created; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 12u && d[0] == EN_S_ROOM_JOINED && d[1] == 0u) {
                g_net_room = d[2];
                g_net_seat = 0u;
                created = 1u;
                break;
            }
        }
    }
    if (!created) return 0u;

    char line[24];
    strcpy_P(line, PSTR("HOSTING ROOM #00"));
    line[14] = (char)('0' + ((g_net_room / 10u) % 10u));
    line[15] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(54u, 8u, line, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_cart_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(92u, 8u, PSTR("WAITING FOR P2..."), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(130u, 8u, PSTR("B:CANCEL"), COL_GRAY, COL_BLACK, 1u, 1u);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_JOINED) {
                fb_draw_text_row(92u, 8u, PSTR("P2 JOINED! SYNC..."), COL_YELLOW, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t off = rd_le32(d + 1u);
                if (off < g_cart_size) {
                    uint16_t n = (g_cart_size - off > INTV_NET_CHUNK) ? INTV_NET_CHUNK : (uint16_t)(g_cart_size - off);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf + 5u, n);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + n));
                    fb_draw_text_row(92u, 8u, PSTR("SENDING ROM TO P2"), COL_YELLOW, COL_BLACK, 1u, 1u);
                    draw_progress_bar(110u, off + n, g_cart_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                net_begin_match(d[1]);
                return 1u;
            } else if (d[0] == EN_S_PEER_LEFT) {
                fb_draw_text_row(92u, 8u, PSTR("P2 LEFT. WAITING.."), COL_RED, COL_BLACK, 1u, 1u);
            }
        }
    }
}

/* Client joins an open room; uses local/SD ROM if CRC matches, else receives ROM from Host! */
static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count || !emunet_connect()) return 0u;
    uint8_t rid = g_rooms[list_pos].id;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("JOINING ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);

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
                g_net_room = d[2];
                g_net_seat = d[3];
                if (d[3] == 0xFEu) is_spec = 1u;
                rsize = rd_le32(d + 4u);
                rcrc  = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u);
                rname[12] = '\0';
                joined = 1u;
                break;
            }
        }
    }
    if (!joined || rsize < 4ul || rsize > INTV_CART_MAX) return 0u;

    /* Check if we already have this exact ROM loaded or on SD */
    uint8_t have_rom = 0u;
    if (g_cart_size == rsize && g_cart_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) {
            fb_draw_text_row(78u, 8u, PSTR("MATCH ON SD! LOAD.."), COL_GREEN, COL_BLACK, 1u, 1u);
            have_rom = load_cartridge_from_sd(match_name);
        }
    }
    if (is_spec && !have_rom) {
        if (emunet_fetch_roms()) {
            for (uint8_t i = 0u; i < g_pub_count; i++) {
                if (g_pub_roms[i].size == rsize && g_pub_roms[i].crc32 == rcrc) {
                    if (emunet_download_public_rom(i)) { have_rom = 1u; break; }
                }
            }
        }
    }

    if (!have_rom) {
        fb_draw_text_row(58u, 8u, PSTR("RX ROM FROM HOST:"), COL_YELLOW, COL_BLACK, 1u, 1u);
        fb_draw_text_row(76u, 8u, rname, COL_WHITE, COL_BLACK, 0u, 1u);
        uint8_t need[2] = { EN_C_ROM_STATUS, 0u };
        (void)emunet_send(need, 2u);

        uint32_t off = 0ul;
        uint32_t crc = 0xFFFFFFFFul;
        uint8_t idle_frames = 0u;
        uint8_t retries = 0u;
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
                    if (off == 0ul) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* SPI mirror overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 5u, n);
                    crc = crc32_update(crc, d + 5u, n);
                    off += n;
                    draw_progress_bar(98u, off, rsize);
                    if (off < rsize) {
                        uint8_t ack[5];
                        ack[0] = EN_C_ROM_ACK;
                        wr_le32(ack + 1u, off);
                        (void)emunet_send(ack, sizeof(ack));
                    }
                    got_any = 1u;
                    idle_frames = 0u;
                    retries = 0u;
                }
            }
            if (!got_any && ++idle_frames >= 45u) {
                idle_frames = 0u;
                if (++retries >= 6u) { emunet_leave_room(); return 0u; }
                uint8_t ack[5];
                ack[0] = EN_C_ROM_ACK;
                wr_le32(ack + 1u, off);
                (void)emunet_send(ack, sizeof(ack));
            }
        }
        if ((~crc) != rcrc || !load_cartridge_from_spiram(rsize, rcrc, rname)) {
            emunet_leave_room();
            return 0u;
        }
    }

    /* Notify server ROM is ready and wait for MATCH_START */
    uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u };
    (void)emunet_send(rdy, 2u);
    fb_draw_text_row(116u, 8u, PSTR("READY! STARTING..."), COL_GREEN, COL_BLACK, 1u, 1u);
    for (uint8_t f = 0u; f < 180u; f++) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_MATCH_START) {
                net_begin_match(d[1]);
                return 1u;
            }
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_SPEC_START) {
                net_begin_spectate();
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

static void draw_browser_ui(void) {
    fb_fill_rows(0u,  6u, COL_BLACK);
    fb_fill_rows(6u,  2u, COL_RED);
    fb_fill_rows(8u,  2u, COL_YELLOW);
    fb_fill_rows(10u, 2u, COL_GREEN);
    fb_fill_rows(12u, 2u, COL_CYAN);
    fb_fill_rows(14u, 15u, COL_BLUE);
    fb_draw_text_row(14u, 4u, PSTR("UINTV INTELLIVISION"), COL_WHITE, COL_BLUE, 1u, 1u);
    fb_fill_rows(29u, 1u, COL_CYAN);
    fb_fill_rows(30u, 15u, COL_BLACK);

    /* Tab bar: [SD] [PUBLIC] [NET] */
    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[SD]   ") : PSTR(" SD    "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P]")  : PSTR(" NET2P "), 7);
    fb_draw_text_row(31u, 4u, tabs, COL_CYAN, COL_BLACK, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_BLUE);

    fb_fill_rows(46u, 108u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        if (!g_sd_ok) {
            fb_draw_text_row(64u, 8u, PSTR("NO SD CARD DETECTED"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("PRESS R FOR PUBLIC"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else if (g_sd_count == 0u) {
            fb_draw_text_row(64u, 6u, PSTR("NO SD ROMS FOUND"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 6u, PSTR("PRESS R FOR PUBLIC"), COL_CYAN, COL_BLACK, 1u, 1u);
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
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_sd_names[idx], 12); line[14] = '\0';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_GRAY, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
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
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_GRAY, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST LOADED ROM"), COL_GREEN, COL_BLACK, 1u, 1u);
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
                } else {
                    line[18] = (char)('0' + g_rooms[row].players);
                    line[19] = '/'; line[20] = '2';
                }
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    }

    fb_fill_rows(154u, 1u, COL_BLUE);
    fb_fill_rows(155u, 37u, COL_BLACK);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(157u, 4u, PSTR("A:JOIN X:HOST Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
    } else {
        fb_draw_text_row(157u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_BLACK, 1u, 1u);
    }
    char info[27];
    memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  (g_has_sd_exec == 1u) ? PSTR("EX:SD ") :
                        (g_has_sd_exec == 2u) ? PSTR("EX:NET") : PSTR("EX:CLN"), 6);
    memcpy_P(info + 7,  (g_has_sd_grom == 1u) ? PSTR("GR:SD ") :
                        (g_has_sd_grom == 2u) ? PSTR("GR:NET") : PSTR("GR:CLN"), 6);
    memcpy_P(info + 14, g_use_flash_cart ? PSTR("FLSH") : PSTR("16K "), 4);
    memcpy_P(info + 19, g_net_conn ? PSTR("NET:OK") : PSTR("L/R:NT"), 6);
    fb_draw_text_row(173u, 4u, info, COL_GRAY, COL_BLACK, 0u, 1u);
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC || tab == TAB_NETPLAY) {
        fb_fill_rows(46u, 108u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("CONNECTING UZENET.."), COL_CYAN, COL_BLACK, 1u, 1u);
        if (tab == TAB_PUBLIC) (void)emunet_fetch_roms();
        else                   (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void run_sd_browser(void) {
    uint8_t saved_loaded = g_cart_loaded;
    if (g_net_state != NET_OFF) {
        emunet_leave_room();
    }
    g_cart_loaded = 0u; /* mute audio during browser */
    sd_scan_roms();
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
    if (!saved_loaded && g_sd_count == 0u) {
        browser_enter_tab(TAB_PUBLIC);
    } else {
        draw_browser_ui();
    }

    uint16_t prev = ReadJoypad(0);
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        uint16_t now = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(now & (uint16_t)~prev);
        prev = now;

        if (pressed & (BTN_SR | BTN_RIGHT)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u));
            continue;
        }
        if (pressed & (BTN_SL | BTN_LEFT)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u));
            continue;
        }

        if (g_menu_tab == TAB_SD) {
            if ((pressed & BTN_UP) && g_sd_count > 0u) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_sd_count > 0u) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_sd_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(46u, 108u, COL_BLACK);
                fb_draw_text_row(84u, 10u, PSTR("LOADING CARTRIDGE..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                if (load_cartridge_from_sd(g_sd_names[g_sd_sel])) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    fb_fill_rows(0u, 192u, COL_BLACK);
                    fb_draw_hud_bar();
                    g_prev_joy0 = ReadJoypad(0);
                    return;
                }
                fb_draw_text_row(102u, 10u, PSTR("LOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if ((pressed & BTN_UP) && g_pub_count > 0u) {
                g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_pub_count > 0u) {
                g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count);
                draw_browser_ui();
            } else if (pressed & BTN_Y) {
                g_net_conn = 0u;
                browser_enter_tab(TAB_PUBLIC);
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_pub_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                if (emunet_download_public_rom(g_pub_sel)) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    fb_fill_rows(0u, 192u, COL_BLACK);
                    fb_draw_hud_bar();
                    g_prev_joy0 = ReadJoypad(0);
                    return;
                }
                fb_draw_text_row(120u, 10u, PSTR("DOWNLOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                draw_browser_ui();
            }
        } else {
            if ((pressed & BTN_UP) && g_room_count > 0u) {
                g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_room_count > 0u) {
                g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count);
                draw_browser_ui();
            } else if (pressed & BTN_Y) {
                browser_enter_tab(TAB_NETPLAY);
            } else if (pressed & BTN_X) {
                if (!g_cart_size && g_sd_count > 0u) (void)load_cartridge_from_sd(g_sd_names[g_sd_sel]);
                if (g_cart_size && emunet_host_room()) return;
                fb_draw_text_row(120u, 8u, PSTR("LOAD A ROM FIRST!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                fb_draw_text_row(120u, 8u, PSTR("JOIN FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_loaded && !g_cart_lost) {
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
 * Wave 2 FRAME_SYNC + DEFER_RSP + STATE_SNAP (with Wave 1 Fallback)
 * ========================================================================= */
static void intv_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    coproc_cmd_cpu_step_t cs = { 0ul, 0u, 0u };
    (void)cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT);
}

static void intv_decode_batch_strips(const uint8_t *pl, uint16_t len,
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

static void intv_fire_next_frame(uint16_t j0, uint16_t j1) {
    g_host_in[0] = encode_intv_pad(j0);
    g_host_in[1] = encode_intv_pad(j1);
    (void)cp_arena_upload_chunk(SLOT_PAGE0, COPROC_BUF_VM_DATA,
                                INTV_IO_VM_host_io, INTV_IO_VM_DATA_BYTES,
                                g_host_in, 3u, 0u, 1u);
    g_host_in[2] = 0u;
    coproc_cmd_cpu_step_t cs = { INTV_FRAME_CYC, 0u, 0u };
    (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_DEFER_RSP,
                            &cs, sizeof(cs), 0u);
    g_async_inflight = 1u;
}

static void intv_vblank_exchange(uint16_t j0, uint16_t j1) {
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

        intv_fire_next_frame(j0, j1);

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
                intv_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                         rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    intv_drain_async();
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
    intv_fire_next_frame(j0, j1);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            intv_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                     rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void intv_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    intv_drain_async();
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_SLOT : COPROC_SNAP_OP_SAVE_SLOT;
    sn.dst_slot  = SLOT_SNAP;
    sn.slot_mask = (uint16_t)((1u << SLOT_PAGE0) | (1u << SLOT_GROM_GRAM));
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) g_snap_saved = 1u;
                else {
                    g_host_in[2] = 1u;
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

    /* Main 60 Hz pipelined emulation loop (Wave 2 FRAME_SYNC + DEFER_RSP) */
    for (;;) {
        WaitVsync(1u);
        ReadControllers();
        uint16_t j0 = ReadJoypad(0);
        uint16_t j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (g_hud_toast_tmr && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            fb_draw_hud_bar();
        }

        if ((pressed0 & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR))) {
            intv_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        } else if (pressed0 & BTN_SELECT) {
            intv_drain_async();
            run_sd_browser();
            continue;
        }

        if (g_net_state != NET_OFF) {
            intv_drain_async();
            /* Lockstep 2-player input exchange / Live Spectator Mode */
            g_net_accum_j |= j0;
            if (g_net_subframe == 0u) {
                uint8_t slot = (uint8_t)(g_net_exec_step & (NET_RING_SIZE - 1u));
                uint16_t wait_frames = 0u;
                uint8_t resend_cnt = 0u;
                for (;;) {
                    coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
                    while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                        if (rsp.ev_type != 0x03u || dl < 1u) continue;
                        if (d[0] == EN_S_PEER_LEFT) {
                            emunet_leave_room();
                            run_sd_browser();
                            goto next_frame;
                        }
                        if (d[0] == EN_S_STEP_INPUTS && dl >= 7u) {
                            uint16_t st = rd_le16(d + 1u);
                            if ((uint16_t)(st - g_net_exec_step) < NET_RING_SIZE) {
                                uint8_t si = (uint8_t)(st & (NET_RING_SIZE - 1u));
                                g_net_ring[si].step  = st;
                                g_net_ring[si].p1    = rd_le16(d + 3u);
                                g_net_ring[si].p2    = rd_le16(d + 5u);
                                g_net_ring[si].valid = 1u;
                            }
                        }
                    }
                    if (g_net_ring[slot].valid && g_net_ring[slot].step == g_net_exec_step) break;
                    WaitVsync(1u);
                    UosAudioService();
                    ReadControllers();
                    uint16_t cj = ReadJoypad(0);
                    if ((cj & BTN_SELECT) && !(g_prev_joy0 & BTN_SELECT)) {
                        g_prev_joy0 = cj;
                        run_sd_browser();
                        goto next_frame;
                    }
                    g_prev_joy0 = cj;
                    if (g_net_state == NET_PLAYING && ++resend_cnt >= 15u) {
                        /* Re-request missing step in case of UDP packet drop */
                        resend_cnt = 0u;
                        uint8_t rp[5];
                        rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step);
                        wr_le16(rp + 3u, g_net_accum_j);
                        (void)emunet_send(rp, sizeof(rp));
                    }
                    if (++wait_frames >= 600u) {
                        emunet_leave_room();
                        run_sd_browser();
                        goto next_frame;
                    }
                }
                g_net_p1_j = g_net_ring[slot].p1;
                g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u;
                g_net_exec_step++;
                /* Send our next pipelined input step */
                if (g_net_state == NET_PLAYING) {
                    uint8_t pkt[5];
                    pkt[0] = EN_C_INPUT;
                    wr_le16(pkt + 1u, g_net_send_step++);
                    wr_le16(pkt + 3u, g_net_accum_j);
                    (void)emunet_send(pkt, sizeof(pkt));
                }
                g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j;
            j1 = g_net_p2_j;
        }

        intv_vblank_exchange(j0, j1);
    next_frame:;
    }
}
