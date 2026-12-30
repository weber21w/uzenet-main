/*
 * U5200 — Atari 5200 SuperSystem (1982) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (generic coprocessor primitives, no Atari 5200 code in the firmware):
 *   - MOS 6502C ("SALLY") @ 1.7897725 MHz (29,868 cycles/frame NTSC) via COPROC_CPU_6502 + CPU_MEM_MAP
 *   - Client-side vmcc IO_HOOK_VM (a5200_io_vm.c) trapping $C000-$EFFF; see its header for
 *     what is and isn't emulated:
 *       * GTIA  ($C000-$CFFF): 16-colour palette, 4 players + 4 missiles, P/M-vs-P/M collisions,
 *                              TRIG0..3, CONSOL
 *       * ANTIC ($D400-$D7FF): display list modes 2-F (fetched through the 5200 memory map),
 *                              CHBASE fonts, DLI/VBI NMIs, VCOUNT
 *       * POKEY ($E800-$EFFF): 4-channel audio (pulse + LFSR @ 15,734 Hz ADPCM4), POT0..7,
 *                              top fire (SKSTAT b3), keypad (KBCODE + IRQ), RANDOM
 *   - Zero-flash-wear Arena RO for BIOS + all 3 built-in games + 4K/8K SD carts!
 *   - Built-in 3 Atari 5200 classics (Super Breakout, Missile Cmd 5200, Space Dungeon)
 *     + Open Atari 5200 Rainbow BIOS + SD .A52/.BIN/.ROM loader + [PUBLIC]/[NET2P] on "a5200"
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
#include "videoMode2600/videoMode2600.h"
#include "kernel/petitfatfs/pff.h"

#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/un_pa7.h"
#include "a5200_io_vm_gen.h"
#include "a5200_os_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match a5200_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_FONT4            2u
#define SLOT_FONT8            3u
#define SLOT_LUT_C1           4u
#define SLOT_LUT_C2           5u
#define SLOT_LUT_C3           6u
#define SLOT_BIOS_ROM         7u  /* 4 KiB ($F000-$FFFF) Open 5200 BIOS or SD 5200.ROM */
#define SLOT_CART_ROM         8u  /* 8 KiB Arena RO ($A000-$BFFF mirrored) — zero flash wear! */
#define SLOT_M4_C1            9u  /* 1 KiB each: mode 4/5 colour-mask charsets, filled by the VM */
#define SLOT_M4_C2            10u
#define SLOT_M4_C3            11u
#define SLOT_LUT_DS           12u /* 256 B: 8 px -> 4 px charset squeeze (mode 2/3) */
#define SLOT_IDENT            13u /* 256 B: identity, 1bpp bytes as 8x1 glyphs (modes 9/B/C) */
#define U5200_ARENA_KB        56u /* ~53 KiB of slots (VM data + code, fonts, LUTs, BIOS, cart) */

#define U5200_FILE_MAX        32768ul
#define U5200_FRAME_CYC       29868ul /* Exact 1.7897725 MHz 6502C @ 60 Hz NTSC */
#define U5200_BUILTIN_N       4u      /* 0:Super Breakout, 1:Missile Cmd, 2:Space Dungeon, 3:5200 BIOS */
#define U5200_MAX_SD          12u
#define U5200_MAX_PUB         8u
#define U5200_MAX_ROOMS       6u
#define U5200_NET_CHUNK       192u

/* Browser Menu UI Palette indices (U5200_PAL_MENU) */
#define COL_BLACK     0u
#define COL_DGRAY     1u
#define COL_LGRAY     2u
#define COL_WHITE     3u
#define COL_BROWN     4u
#define COL_YELLOW    5u
#define COL_ORANGE    6u
#define COL_RED       7u
#define COL_PINK      8u
#define COL_PURPLE    9u
#define COL_BLUE     10u
#define COL_SKYBLUE  11u
#define COL_CYAN     12u
#define COL_DGREEN   13u
#define COL_GREEN    14u
#define COL_OLIVE    15u

#define U5200_RX_CAP  512u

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

#define EN_C_HELLO        0x01u
#define EN_C_LIST_ROMS    0x10u
#define EN_C_GET_ROM      0x11u
#define EN_C_LIST_ROOMS   0x20u
#define EN_C_CREATE_ROOM  0x21u
#define EN_C_JOIN_ROOM    0x22u
#define EN_C_LEAVE_ROOM   0x23u
#define EN_C_ROM_STATUS   0x24u
#define EN_C_ROM_CHUNK    0x25u
#define EN_C_ROM_ACK      0x26u
#define EN_C_INPUT        0x30u

#define EN_S_HELLO_OK     0x81u
#define EN_S_ROM_LIST     0x90u
#define EN_S_ROM_DATA     0x91u
#define EN_S_ROOM_LIST    0xA0u
#define EN_S_ROOM_JOINED  0xA1u
#define EN_S_PEER_JOINED  0xA2u
#define EN_S_PEER_LEFT    0xA3u
#define EN_S_ROM_REQ      0xA4u
#define EN_S_ROM_CHUNK    0xA5u
#define EN_S_MATCH_START  0xA6u
#define EN_S_STEP_INPUTS  0xB0u

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF      0u
#define NET_PLAYING  1u
#define NET_STEP_FRAMES 2u
#define NET_LEAD_STEPS  2u
#define NET_RING_SIZE   8u

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32) */
static const uint8_t k_uzenet_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','5','2','0','0','0','0','1',
    0x01u, 0x00u, 0x00u, 0x00u
};

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[U5200_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_sd_bios = 0u;
static uint8_t      g_cart_mode = 0u;  /* 0=BIOS, 1=4K Arena, 2=8K Arena, 3=16K Flash, 4=32K Flash,
                                          5=16K two-chip Flash ($4000+$8000, each 8K mirrored) */
static uint8_t      g_emu_running = 0u;
static uint8_t      g_machine_lost = 0u; /* a failed load tore down the old machine: no resume */
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6]; /* 48 strips of 4 rows = 192 lines */
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];
static uint32_t     g_cart_size = 0ul;
static uint32_t     g_cart_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;
static uint8_t      g_kb_code = 0xFFu;
static uint8_t      g_kb_seq = 0u;
static uint8_t      g_kb_held = 0u;
static uint8_t      g_prev_kpad = 0u;
static uint8_t      g_force_redraw = 0u; /* carried in host_io[9] bit 0 by the next per-frame upload */
static uint8_t      g_in_menu = 1u;

typedef struct { uint8_t idx; uint32_t size; uint32_t crc32; char name[13]; } pub_rom_t;
typedef struct { uint8_t id; uint8_t players; uint32_t size; uint32_t crc32; char name[13]; } net_room_t;
typedef struct { uint16_t step; uint16_t p1; uint16_t p2; uint8_t valid; } net_step_t;

static uint8_t    g_menu_tab = TAB_SD;
static uint8_t    g_net_conn = 0u;
static uint8_t    g_net_state = NET_OFF;
static uint8_t    g_net_seat = 0u;
static uint8_t    g_net_room = 0u;
static pub_rom_t  g_pub_roms[U5200_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[U5200_MAX_ROOMS];
static uint8_t    g_room_count = 0u;
static uint8_t    g_room_sel = 0u;

static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u;
static uint16_t   g_net_send_step = 0u;
static uint8_t    g_net_subframe = 0u;
static uint16_t   g_net_p1_j = 0u;
static uint16_t   g_net_p2_j = 0u;
static uint16_t   g_net_accum_j = 0u;

/* FAST16 4-bit ADPCM decoder state */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = { -1, -1, -1, 0, 1, 2, 3, 4 };

static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[U5200_MAX_SD][13];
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

static void cp_tx_drain(void) { while (!(UCSR0A & _BV(TXC0))) {} }

static void cp_puts_P(const char *s) {
    uint8_t c;
    while ((c = pgm_read_byte(s++)) != 0u) cp_put(0, c);
}

static uint8_t cp_wait_substr_P(const char *needle_p, uint32_t spins) {
    uint8_t matched = 0u, nlen = 0u;
    while (pgm_read_byte(needle_p + nlen)) nlen++;
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (b == pgm_read_byte(needle_p + matched)) {
                if (++matched == nlen) return 1u;
            } else {
                matched = (b == pgm_read_byte(needle_p)) ? 1u : 0u;
            }
        }
    }
    return 0u;
}

static uint8_t cp_next_seq(void) { uint8_t s = ++g_seq; if (!s) s = ++g_seq; return s; }

static uint8_t cp_uart_safe_now(uint8_t allow_active) {
    if (allow_active) return 1u;
    uint8_t ph = sync_phase, sp = sync_pulse;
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
            if (ucp_avr_rx_feed(&g_rx, UDR0)) {
                if (g_rx.hdr.seq == seq) return (uint8_t)(g_rx.hdr.opcode == expect_rsp);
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
                                     uint8_t no_ack) {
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
    for (uint16_t i = 0u; i < len; i++) cp_put(0, src[i]);
    return no_ack ? 1u : cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_flash_write_chunk(uint32_t off, const uint8_t *src, uint16_t len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_flash_write_t) + len);
    coproc_cmd_flash_write_t fw;
    fw.flash_offset = off; fw.byte_len = len; fw.reserved = 0u;
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_FLASH_WRITE, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *fp = (const uint8_t *)&fw;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(fw); i++) cp_put(0, fp[i]);
    for (uint16_t i = 0u; i < len; i++) cp_put(0, src[i]);
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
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
    for (uint16_t i = 0u; i < count; i++) fb_write_row((uint16_t)(y0 + i), g_row_buf);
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
    uint8_t c_bg = g_in_menu ? COL_BLUE    : 1u;  /* Deep Blue */
    uint8_t c_bd = g_in_menu ? COL_ORANGE  : 7u;  /* Atari Orange */
    uint8_t c_fg = g_in_menu ? COL_WHITE   : 3u;  /* White */
    uint8_t c_yl = g_in_menu ? COL_YELLOW  : 6u;  /* Gold */
    uint8_t c_gr = g_in_menu ? COL_GREEN   : 13u; /* Bright Green */

    fb_fill_rows(192u, 1u, c_bd);
    fb_fill_rows(193u, 1u, c_bg);
    char line[27];
    memset(line, ' ', 26); line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        memcpy_P(line + 0, g_net_seat ? PSTR("P2  ") : PSTR("P1  "), 4);
    } else {
        memcpy_P(line + 0, PSTR("5200"), 4);
    }
    if (g_emu_running && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[5 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 5, PSTR("1982 READY"), 10);
    }
    memcpy_P(line + 18, (g_net_state == NET_PLAYING) ? PSTR("SEL:EXIT") : PSTR("SEL:MENU"), 8);

    uint8_t pair_bg = (uint8_t)((c_bg << 4) | c_bg);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? c_yl : (ci >= 18u ? c_gr : c_fg);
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
 * Safe SD Card Access
 * ========================================================================= */
static void spi_restore_fast(void) {
    PORTD |= _BV(PD6); PORTA |= _BV(PA4);
    SPCR = _BV(MSTR) | _BV(SPE); SPSR = _BV(SPI2X);
}

static uint8_t sd_mount_safe(void) {
    UosSpiWaitSafe(); uint8_t sreg = SREG; cli(); PORTA |= _BV(PA4);
    FRESULT fr = pf_mount(&g_fs); spi_restore_fast(); SREG = sreg;
    g_sd_ok = (fr == FR_OK) ? 1u : 0u; return g_sd_ok;
}

static FRESULT sd_open_safe(const char *path) {
    UosSpiWaitSafe(); uint8_t sreg = SREG; cli(); PORTA |= _BV(PA4);
    FRESULT fr = pf_open(path); spi_restore_fast(); SREG = sreg; return fr;
}

static FRESULT sd_read_safe(void *buf, UINT want, UINT *br) {
    UosSpiWaitSafe(); uint8_t sreg = SREG; cli(); PORTA |= _BV(PA4);
    FRESULT fr = pf_read(buf, want, br); spi_restore_fast(); SREG = sreg; return fr;
}

/* =========================================================================
 * Coprocessor Audio Callback (15,734 Hz FAST16 ADPCM4 -> HSync Mixer)
 * ========================================================================= */
static uint8_t adpcm4_decode_nib(uint8_t code) {
    uint8_t step = pgm_read_byte(&k_adpcm4_steps[g_adpcm_state & 15u]);
    uint8_t mag = (uint8_t)(code & 7u);
    uint16_t prod = (uint16_t)((uint8_t)(mag * 2u + 1u)) * (uint16_t)step;
    uint8_t delta = (uint8_t)((prod + 4u) >> 3);
    if (delta == 0u) delta = 1u; else if (delta > 127u) delta = 127u;
    if (code & 8u) g_adpcm_accum = (uint8_t)(g_adpcm_accum - delta);
    else           g_adpcm_accum = (uint8_t)(g_adpcm_accum + delta);
    int8_t ns = (int8_t)(g_adpcm_state & 15u) + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (ns < 0) ns = 0; else if (ns > 15) ns = 15;
    g_adpcm_state = (uint8_t)ns;
    return g_adpcm_accum;
}

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_emu_running) {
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
 * Generic Coprocessor Init & Atari 5200 Machine Wiring (Zero-Flash-Wear Arena!)
 * ========================================================================= */
/* Copy the part of PROGMEM piece p (placed at BIOS offset 'at') that falls in g_io_buf's
 * 256-byte window starting at 'off'. */
static void bios_piece(uint16_t off, const uint8_t *p, uint16_t at, uint16_t len) {
    uint16_t lo = (at > off) ? at : off;
    uint16_t hi = (uint16_t)(at + len);
    if (hi > (uint16_t)(off + 256u)) hi = (uint16_t)(off + 256u);
    if (lo < hi) memcpy_P(g_io_buf + (lo - off), p + (lo - at), (size_t)(hi - lo));
}

static uint8_t cp_upload_vm_and_bios(void) {
    /* 1. Allocate SLOT_VM_DATA (16 KiB Atari 5200 RAM + VM state) */
    memset(g_io_buf, 0, 16u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, 0u,
                               A5200_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 2. Upload SLOT_VM_CODE (a5200_io_vm.c) */
    for (uint16_t off = 0u; off < A5200_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (A5200_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(A5200_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, a5200_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   A5200_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 3. Upload SLOT_FONT4 (1,024 B) and SLOT_FONT8 (1,024 B) */
    for (uint16_t off = 0u; off < 1024u; off += 256u) {
        memcpy_P(g_io_buf, a5200_font4 + off, 256u);
        if (!cp_arena_upload_chunk(SLOT_FONT4, COPROC_BUF_RAW, off, 1024u, g_io_buf, 256u, 0u)) return 0u;
    }
    for (uint16_t off = 0u; off < 1024u; off += 256u) {
        memcpy_P(g_io_buf, a5200_font8 + off, 256u);
        if (!cp_arena_upload_chunk(SLOT_FONT8, COPROC_BUF_RAW, off, 1024u, g_io_buf, 256u, 0u)) return 0u;
    }

    /* 4. Generate & upload 2bpp -> 1bpp color masks (SLOT_LUT_C1..C3, 256 B each) */
    for (uint8_t col = 1u; col <= 3u; col++) {
        for (uint16_t i = 0u; i < 256u; i++) {
            uint8_t m = 0u;
            for (uint8_t p = 0u; p < 4u; p++) {
                if (((i >> (6u - p * 2u)) & 3u) == col) m |= (uint8_t)(1u << (7u - p));
            }
            g_io_buf[i] = m;
        }
        if (!cp_arena_upload_chunk((uint8_t)(SLOT_LUT_C1 + (col - 1u)),
                                   COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;
    }
    /* 4b. Squeeze LUT (2 hi-res pixels -> 1) and identity LUT; mode 4/5 charset slots */
    for (uint16_t i = 0u; i < 256u; i++) {
        uint8_t m = 0u;
        for (uint8_t k = 0u; k < 4u; k++) {
            if ((i >> (6u - k * 2u)) & 3u) m |= (uint8_t)(0x80u >> k);
        }
        g_io_buf[i] = m;
    }
    if (!cp_arena_upload_chunk(SLOT_LUT_DS, COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;
    for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = (uint8_t)i;
    if (!cp_arena_upload_chunk(SLOT_IDENT, COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;
    memset(g_io_buf, 0, 4u);
    for (uint8_t sl = SLOT_M4_C1; sl <= SLOT_M4_C3; sl++) {
        if (!cp_arena_upload_chunk(sl, COPROC_BUF_RAW, 0u, 1024u, g_io_buf, 4u, 0u)) return 0u;
    }

    /* 5. Upload SLOT_BIOS_ROM (4 KiB @ $F000-$FFFF: real SD 5200.ROM or Clean-Room Open BIOS!) */
    g_has_sd_bios = 0u;
    if (g_sd_ok && sd_open_safe("5200.ROM") == FR_OK && g_fs.fsize == 2048ul) {
        memset(g_io_buf, 0xFF, 256u);
        for (uint16_t off = 0u; off < 2048u; off += 256u) {
            if (!cp_arena_upload_chunk(SLOT_BIOS_ROM, COPROC_BUF_RAW, off, 4096u, g_io_buf, 256u, 0u)) return 0u;
        }
        for (uint16_t off = 0u; off < 2048u; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) return 0u;
            if (!cp_arena_upload_chunk(SLOT_BIOS_ROM, COPROC_BUF_RAW, (uint16_t)(2048u + off),
                                       4096u, g_io_buf, 256u, 0u)) return 0u;
        }
        g_has_sd_bios = 1u;
    } else {
        /* Clean-room BIOS pieces, plus the character set at $F800 where the real BIOS keeps
         * its font (CHBASE = $F8 after reset; the VM reads glyphs through CHBASE). */
        for (uint16_t off = 0u; off < 4096u; off += 256u) {
            memset(g_io_buf, 0xFF, 256u);
            bios_piece(off, a5200_bios_body, 0u, A5200_BIOS_BODY_LEN);
            bios_piece(off, a5200_font8, 0x800u, 1024u);
            bios_piece(off, a5200_bios_sys, A5200_BIOS_SYS_OFF, A5200_BIOS_SYS_LEN);
            bios_piece(off, a5200_bios_tail, 4090u, 6u);
            if (!cp_arena_upload_chunk(SLOT_BIOS_ROM, COPROC_BUF_RAW, off, 4096u, g_io_buf, 256u, 0u)) return 0u;
        }
    }

    /* 6. Allocate SLOT_CART_ROM (8 KiB zero-flash-wear Arena RO!) */
    memset(g_io_buf, 0xFF, 4u);
    if (!cp_arena_upload_chunk(SLOT_CART_ROM, COPROC_BUF_RAW, 0u, 8192u, g_io_buf, 4u, 0u)) return 0u;
    return 1u;
}

static uint8_t cp_reset_5200_cpu(void) {
    /* The VM restarts with last_kb_seq = 0: restart the keypad sequence too, so a
     * key pressed before a load or a netplay match isn't replayed on frame 1. */
    g_kb_seq = 0u; g_prev_kpad = 0u; g_kb_code = 0xFFu; g_kb_held = 0u;
    /* 1. Map full 64 KiB Atari 5200 memory map (16 x 4 KiB pages) */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF: 16 KiB Atari 5200 RAM in SLOT_VM_DATA */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(A5200_IO_VM_atari_ram + (uint16_t)p * 4096u);
        }
        /* $4000-$BFFF: 4K/8K Arena RO OR 16K/32K Flash RO Cartridge */
        if (g_cart_mode == 1u) {
            for (uint8_t p = 4u; p < 12u; p++) {
                mm.r[p].kind     = COPROC_MAP_ARENA_RO;
                mm.r[p].slot_id  = SLOT_CART_ROM;
                mm.r[p].slot_off = 0u;
            }
        } else if (g_cart_mode == 2u) {
            for (uint8_t p = 4u; p < 12u; p++) {
                mm.r[p].kind     = COPROC_MAP_ARENA_RO;
                mm.r[p].slot_id  = SLOT_CART_ROM;
                mm.r[p].slot_off = (p & 1u) ? 4096u : 0u;
            }
        } else if (g_cart_mode == 3u) {
            for (uint8_t p = 0u; p < 4u; p++) {
                mm.r[4u + p].kind = COPROC_MAP_FLASH_RO; mm.r[4u + p].slot_off = p;
                mm.r[8u + p].kind = COPROC_MAP_FLASH_RO; mm.r[8u + p].slot_off = p;
            }
        } else if (g_cart_mode == 4u) {
            for (uint8_t p = 0u; p < 8u; p++) {
                mm.r[4u + p].kind = COPROC_MAP_FLASH_RO; mm.r[4u + p].slot_off = p;
            }
        } else if (g_cart_mode == 5u) {
            /* two-chip 16K: chip 1 at $4000-$5FFF (+ mirror $6000), chip 2 at $8000-$9FFF (+ $A000) */
            for (uint8_t p = 0u; p < 8u; p++) {
                mm.r[4u + p].kind = COPROC_MAP_FLASH_RO;
                mm.r[4u + p].slot_off = (uint16_t)(((p >> 2) << 1) | (p & 1u));
            }
        }
        /* $F000-$FFFF: 4 KiB Atari 5200 BIOS ROM in SLOT_BIOS_ROM */
        mm.r[15].kind     = COPROC_MAP_ARENA_RO;
        mm.r[15].slot_id  = SLOT_BIOS_ROM;
        mm.r[15].slot_off = 0u;

        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 2. Reset generic MOS 6502C core FIRST (init_pc=0xFFFF reads $FFFC/$FFFD reset vector!) */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = 0xFFFFu;
        cc.init_sp  = 0xFDu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* 3. Install Atari 5200 GTIA/ANTIC/POKEY IO_HOOK_VM ($C000-$EFFF) AFTER CPU_CONFIG */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0xC000u;
        ih.io_hi      = 0xEFFFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = A5200_IO_VM_ENTRY_main;
        ih.stack_top  = A5200_IO_VM_STACK_TOP;
        ih.mbox_off   = A5200_IO_VM_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}

static uint8_t u5200_coproc_init(void) {
    /* The shared v2 open resets UART protocol state without dropping Wi-Fi. */
    ucp_boot_pong_t pong;
    uint8_t opened=ucp_boot_open(UCP_BAUD_895K, U5200_ARENA_KB, U5200_ARENA_KB,
        COPROC_OPEN_FLAG_AUTO_BORROW,&pong);
    if(opened!=UCP_BOOT_OK) {g_init_err=opened;return 0u;}
    if(pong.arena_cap<(uint32_t)U5200_ARENA_KB*1024UL) {g_init_err=UCP_BOOT_ARENA_OOM;return 0u;}
    ucp_avr_rx_init(&g_rx,g_rx_buf,U5200_RX_CAP);

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) { g_init_err = 4u; goto fail; }

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width = 160u; fc.height = 192u;
    fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) { g_init_err = 5u; goto fail; }

    /* Configure 4 generic APU voices for POKEY @ 15,734 Hz */
    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u; ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 235u; ac.out_rate = 15734ul; ac.synth_rate = 15734ul;
    ac.tick_hz = 60u; ac.flags = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode = COPROC_APU_FILT_LP1_HP1; ac.lp_alpha = 210u; ac.hp_alpha = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;

    if (!cp_upload_vm_and_bios()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Built-in / SD / SPI-RAM Cartridge Loader
 * ========================================================================= */
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint32_t)(*p++);
        for (uint8_t b = 0u; b < 8u; b++) crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
    }
    return crc;
}

static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd_le32(const uint8_t *p) { return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16); }
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) { wr_le16(p, (uint16_t)(v & 0xFFFFu)); wr_le16(p + 2, (uint16_t)(v >> 16)); }

/* A load failed after it started overwriting the running machine (cart slot,
 * flash, RAM, arena): the old machine must not be resumed, and the SPI mirror
 * no longer holds the cart that g_cart_size/g_cart_crc32 describe. */
static void load_failed_cleanup(void) {
    g_emu_running = 0u;
    g_machine_lost = 1u;
    g_cart_size = 0ul;
    g_cart_crc32 = 0ul;
}

/* Called before the SPI bank-1 cart mirror is overwritten: stop hosting the old cart. */
static void cart_mirror_invalidate(void) { g_cart_size = 0ul; g_cart_crc32 = 0ul; }

static uint8_t load_bios_only(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    g_cart_mode = 0u; g_cart_size = 0ul; g_cart_crc32 = 0ul;
    uint8_t ok = cp_reset_5200_cpu();
    if (ok) { strcpy_P(g_cart_name, PSTR("5200 BIOS")); g_emu_running = 1u; g_machine_lost = 0u; }
    else load_failed_cleanup();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_file_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 32ul || fsize > U5200_FILE_MAX) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t ok = 0u;

    if (fsize <= 8192ul) {
        uint16_t lim = (fsize <= 4096ul) ? 4096u : 8192u;
        for (uint16_t off = 0u; off < lim; off += 256u) {
            if (off < fsize) {
                uint16_t avail = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
                UosSpiRead(1u, off, g_io_buf, avail);
                if (avail < 256u) memset(g_io_buf + avail, 0xFF, (size_t)(256u - avail));
            } else {
                memset(g_io_buf, 0xFF, 256u);
            }
            if (!cp_arena_upload_chunk(SLOT_CART_ROM, COPROC_BUF_RAW, off, 8192u, g_io_buf, 256u, 0u)) goto done;
        }
        g_cart_mode = (fsize <= 4096ul) ? 1u : 2u;
    } else {
        uint32_t target = (fsize <= 16384ul) ? 16384ul : 32768ul;
        /* 16K carts are one-chip (16K at $4000, mirrored at $8000) or two-chip (8K at $4000
         * and 8K at $8000). .A52 files don't say which, so guess from where the JSR/JMP
         * operands point: two-chip code calls into $4000-$5FFF and $8000-$BFFF but hardly
         * ever $6000-$7FFF. Anything unclear stays one-chip. */
        uint16_t n_lo = 0u, n_mid = 0u, n_hi = 0u;
        for (uint32_t off = 0ul; off < target; off += 256ul) {
            if (off < fsize) {
                uint16_t avail = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
                UosSpiRead(1u, (uint16_t)off, g_io_buf, avail);
                if (avail < 256u) memset(g_io_buf + avail, 0xFF, (size_t)(256u - avail));
                if (target == 16384ul) {
                    for (uint8_t i = 0u; i < 253u; i++) {
                        uint8_t op = g_io_buf[i];
                        if (op != 0x20u && op != 0x4Cu) continue;
                        uint8_t hi = g_io_buf[i + 2u];
                        if (hi >= 0x40u && hi < 0x60u) n_lo++;
                        else if (hi >= 0x60u && hi < 0x80u) n_mid++;
                        else if (hi >= 0x80u && hi < 0xC0u) n_hi++;
                    }
                }
            } else {
                memset(g_io_buf, 0xFF, 256u);
            }
            if (!cp_flash_write_chunk(off, g_io_buf, 256u)) goto done;
        }
        if (target > 16384ul) g_cart_mode = 4u;
        else if (n_lo >= 16u && n_hi >= 16u && (uint16_t)(n_mid * 4u) < n_lo && (uint16_t)(n_mid * 4u) < n_hi)
            g_cart_mode = 5u;
        else g_cart_mode = 3u;
    }

    if (cp_reset_5200_cpu()) {
        strncpy(g_cart_name, fname, 12); g_cart_name[12] = '\0';
        g_cart_size = fsize; g_cart_crc32 = fcrc;
        g_emu_running = 1u; g_machine_lost = 0u; ok = 1u;
    }

done:
    if (!ok) load_failed_cleanup(); /* the cart slot / flash is rewritten from the first chunk */
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_builtin_cart(uint8_t which) {
    const uint8_t *body, *tail; uint16_t blen; char name[13];
    if (which == 0u) {
        body = a5200_sbreak_body; tail = a5200_sbreak_tail; blen = A5200_SBREAK_BODY_LEN;
        strcpy_P(name, PSTR("SBREAK.A52"));
    } else if (which == 1u) {
        body = a5200_missile_body; tail = a5200_missile_tail; blen = A5200_MISSILE_BODY_LEN;
        strcpy_P(name, PSTR("MISSILE.A52"));
    } else {
        body = a5200_dungeon_body; tail = a5200_dungeon_tail; blen = A5200_DUNGEON_BODY_LEN;
        strcpy_P(name, PSTR("DUNGEON.A52"));
    }

    uint32_t crc = 0xFFFFFFFFul;
    cart_mirror_invalidate();
    for (uint16_t off = 0u; off < 4096u; off += 256u) {
        memset(g_io_buf, 0xFF, 256u);
        if (off < blen) {
            uint16_t n = (blen - off > 256u) ? 256u : (uint16_t)(blen - off);
            memcpy_P(g_io_buf, body + off, n);
        }
        if (off == 3840u) memcpy_P(g_io_buf + 232u, tail, 24u);
        UosSpiWrite(1u, off, g_io_buf, 256u);
        crc = crc32_update(crc, g_io_buf, 256u);
    }
    return load_file_from_spiram(4096ul, ~crc, name);
}

static uint8_t load_file_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    if (sd_open_safe(fname) != FR_OK) return 0u;
    if (g_fs.fsize < 32ul || g_fs.fsize > U5200_FILE_MAX) return 0u;
    UINT br = 0u; uint32_t total = 0ul, crc = 0xFFFFFFFFul;
    uint32_t fsize = g_fs.fsize;
    cart_mirror_invalidate();
    while (total < fsize) {
        if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
        if (total + br > fsize) br = (UINT)(fsize - total);
        UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }
    if (total != fsize) return 0u; /* short read: don't boot a truncated image */
    return load_file_from_spiram(total, ~crc, fname);
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok) return 0u;
    for (uint8_t i = 0u; i < g_sd_count; i++) {
        if (sd_open_safe(g_sd_names[i]) != FR_OK || g_fs.fsize != want_size) continue;
        uint32_t total = 0ul, crc = 0xFFFFFFFFul; UINT br = 0u;
        while (total < want_size) {
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            crc = crc32_update(crc, g_io_buf, (uint16_t)br);
            total += br;
        }
        if (total == want_size && (~crc) == want_crc) {
            strcpy(out_name, g_sd_names[i]);
            return 1u;
        }
    }
    return 0u;
}

static uint8_t is_a52_file(const char *name) {
    if (strcmp_P(name, PSTR("5200.ROM")) == 0) return 0u;
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".A52")) == 0 || strcmp_P(dot, PSTR(".BIN")) == 0 ||
            strcmp_P(dot, PSTR(".ROM")) == 0) ? 1u : 0u;
}

static void sd_scan_roms(void) {
    g_sd_count = 0u; if (!g_sd_ok) return;
    DIR dir; FILINFO fno;
    UosSpiWaitSafe(); uint8_t sreg = SREG; cli(); PORTA |= _BV(PA4);
    FRESULT fr = pf_opendir(&dir, ""); spi_restore_fast(); SREG = sreg;
    if (fr != FR_OK) return;
    while (g_sd_count < U5200_MAX_SD) {
        UosSpiWaitSafe(); sreg = SREG; cli(); PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno); spi_restore_fast(); SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_a52_file(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0'; g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "a5200")
 * ========================================================================= */
static uint8_t emunet_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                             const void *tx_data, uint16_t tx_len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_umx_io_t) + tx_len);
    coproc_cmd_umx_io_t cmd = { op, stream_id, arg0, 0u };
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
        uint8_t pkt = EN_C_LEAVE_ROOM; (void)emunet_send(&pkt, 1u);
    }
    g_net_state = NET_OFF; g_net_room = 0u; g_net_seat = 0u;
}

static uint8_t emunet_connect(void) {
    if (g_net_conn) return 1u;
    coproc_umx_start_t st;
    st.session_id = EMUNET_SID; st.port = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1; st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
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

    /* Send HELLO "a5200" */
    uint8_t hello[7] = { EN_C_HELLO, 5u, 'a', '5', '2', '0', '0' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 3u && d[0] == EN_S_HELLO_OK) {
            g_net_conn = 1u; return 1u;
        }
    }
    return 0u;
}

static uint8_t emunet_fetch_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u; uint8_t start = 0u;
    while (g_pub_count < U5200_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start }; (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u, page_cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1]; uint8_t cnt = d[3]; uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < U5200_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx = d[pos]; e->size = rd_le32(d + pos + 1u); e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u); e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    start = (uint8_t)(start + cnt); got = 1u; page_cnt = cnt; break;
                }
            }
        }
        if (!got || page_cnt == 0u || start >= total) break; /* cnt==0 page: no progress, stop */
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u;
    return 1u;
}

static uint8_t emunet_fetch_rooms(void) {
    if (!emunet_connect()) return 0u;
    g_room_count = 0u; uint8_t req = EN_C_LIST_ROOMS; (void)emunet_send(&req, 1u);
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 2u && d[0] == EN_S_ROOM_LIST) {
                uint8_t cnt = d[1]; uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < U5200_MAX_ROOMS && pos + 22u <= dl; i++) {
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
    return 0u;
}

static void draw_progress_bar(uint8_t y, uint32_t cur, uint32_t total) {
    uint8_t pct = (total > 0ul) ? (uint8_t)((cur * 100ul) / total) : 0u;
    if (pct > 100u) pct = 100u;
    char msg[22]; strcpy_P(msg, PSTR("TRANSFER   0%"));
    msg[9]  = (pct >= 100u) ? '1' : ' ';
    msg[10] = (pct >= 10u)  ? (char)('0' + ((pct / 10u) % 10u)) : ' ';
    msg[11] = (char)('0' + (pct % 10u));
    fb_draw_text_row(y, 16u, msg, COL_CYAN, COL_BLACK, 0u, 1u);
}

static uint8_t emunet_download_public_rom(uint8_t list_pos) {
    if (list_pos >= g_pub_count || !emunet_connect()) return 0u;
    const pub_rom_t *rom = &g_pub_roms[list_pos];
    if (rom->size < 32ul || rom->size > U5200_FILE_MAX) return 0u;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);
    uint32_t off = 0ul, crc = 0xFFFFFFFFul; uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > U5200_NET_CHUNK) ? U5200_NET_CHUNK : (uint16_t)(rom->size - off);
        uint8_t req[8] = { EN_C_GET_ROM, rom->idx };
        wr_le32(req + 2u, off); wr_le16(req + 6u, want);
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
                    cart_mirror_invalidate(); /* staged mirror is being overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                    crc = crc32_update(crc, d + 6u, n);
                    off += n; got = 1u; retries = 0u; break;
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    if ((~crc) != rom->crc32) return 0u;
    return load_file_from_spiram(rom->size, rom->crc32, rom->name);
}

/* Lead step 0 carries each peer's machine config instead of a pad state; both
 * peers compare the pair at step 0 and leave on a mismatch (no server change). */
#define NET_CFG_MARK 0xA000u
static uint16_t net_cfg_tag(void) { return (uint16_t)(NET_CFG_MARK | (g_has_sd_bios ? 1u : 0u)); }

static void net_cfg_mismatch(void) {
    emunet_leave_room();
    fb_fill_rows(0u, 192u, 0u);
    fb_draw_text_row(80u, 8u, PSTR("PEER HAS OTHER BIOS"), COL_RED, COL_BLACK, 1u, 1u);
    fb_draw_text_row(98u, 8u, PSTR("(5200.ROM ON SD?)"), COL_LGRAY, COL_BLACK, 1u, 1u);
    WaitVsync(120u);
}

static void net_begin_match(uint8_t seat) {
    g_net_seat = seat; g_net_state = NET_PLAYING;
    g_net_exec_step = 0u; g_net_send_step = 0u; g_net_subframe = 0u;
    g_net_p1_j = 0u; g_net_p2_j = 0u; g_net_accum_j = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    (void)cp_reset_5200_cpu();
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5] = { EN_C_INPUT };
        wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, (i == 0u) ? net_cfg_tag() : 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_emu_running = 1u;
    g_in_menu = 0u;
    u5200_video_set_palette(U5200_PAL_ATARI);
    fb_fill_rows(0u, 192u, 0u);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

static uint8_t emunet_host_room(void) {
    if (!g_cart_size || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING 2P ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);
    uint8_t req[21]; memset(req, 0, sizeof(req));
    req[0] = EN_C_CREATE_ROOM; wr_le32(req + 1u, g_cart_size); wr_le32(req + 5u, g_cart_crc32);
    strncpy((char *)(req + 9u), g_cart_name, 12);
    (void)emunet_send(req, sizeof(req));
    uint8_t created = 0u;
    for (uint8_t f = 0u; f < 90u && !created; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 12u && d[0] == EN_S_ROOM_JOINED && d[1] == 0u) {
                g_net_room = d[2]; g_net_seat = 0u; created = 1u; break;
            }
        }
    }
    if (!created) return 0u;
    char line[24]; strcpy_P(line, PSTR("HOSTING ROOM #00"));
    line[14] = (char)('0' + ((g_net_room / 10u) % 10u)); line[15] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(54u, 8u, line, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_cart_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(92u, 8u, PSTR("WAITING FOR P2..."), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(130u, 8u, PSTR("B:CANCEL"), COL_LGRAY, COL_BLACK, 1u, 1u);
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_JOINED) fb_draw_text_row(92u, 8u, PSTR("P2 JOINED! SYNC..."), COL_YELLOW, COL_BLACK, 1u, 1u);
            else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t off = rd_le32(d + 1u);
                if (off < g_cart_size) {
                    uint16_t n = (g_cart_size - off > U5200_NET_CHUNK) ? U5200_NET_CHUNK : (uint16_t)(g_cart_size - off);
                    g_io_buf[0] = EN_C_ROM_CHUNK; wr_le32(g_io_buf + 1u, off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf + 5u, n);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + n));
                    fb_draw_text_row(92u, 8u, PSTR("SENDING ROM TO P2"), COL_YELLOW, COL_BLACK, 1u, 1u);
                    draw_progress_bar(110u, off + n, g_cart_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) { net_begin_match(d[1]); return 1u; }
            else if (d[0] == EN_S_PEER_LEFT) fb_draw_text_row(92u, 8u, PSTR("P2 LEFT. WAITING.."), COL_RED, COL_BLACK, 1u, 1u);
        }
    }
}

static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count || !emunet_connect()) return 0u;
    uint8_t req[2] = { EN_C_JOIN_ROOM, g_rooms[list_pos].id };
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("JOINING ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);
    (void)emunet_send(req, 2u);
    uint8_t joined = 0u; uint32_t rsize = 0ul, rcrc = 0ul; char rname[13];
    for (uint8_t f = 0u; f < 90u && !joined; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 24u && d[0] == EN_S_ROOM_JOINED) {
                if (d[1] != 0u) return 0u;
                g_net_room = d[2]; g_net_seat = d[3]; rsize = rd_le32(d + 4u); rcrc = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u); rname[12] = '\0'; joined = 1u; break;
            }
        }
    }
    if (!joined || rsize < 32ul || rsize > U5200_FILE_MAX) return 0u;
    uint8_t have_rom = (g_cart_size == rsize && g_cart_crc32 == rcrc) ? 1u : 0u;
    if (!have_rom) {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) have_rom = load_file_from_sd(match_name);
    }
    if (!have_rom) {
        fb_draw_text_row(58u, 8u, PSTR("RX ROM FROM HOST:"), COL_YELLOW, COL_BLACK, 1u, 1u);
        fb_draw_text_row(76u, 8u, rname, COL_WHITE, COL_BLACK, 0u, 1u);
        uint8_t need[2] = { EN_C_ROM_STATUS, 0u }; (void)emunet_send(need, 2u);
        uint32_t off = 0ul, crc = 0xFFFFFFFFul; uint8_t idle_frames = 0u, retries = 0u;
        while (off < rsize) {
            WaitVsync(1u); UosAudioService(); ReadControllers();
            if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u; uint8_t got_any = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type != 0x03u || dl < 1u) continue;
                if (d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); return 0u; }
                if (d[0] == EN_S_ROM_CHUNK && dl > 5u && rd_le32(d + 1u) == off) {
                    uint16_t n = (uint16_t)(dl - 5u);
                    if (off + n > rsize) n = (uint16_t)(rsize - off);
                    cart_mirror_invalidate(); /* staged mirror is being overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 5u, n);
                    crc = crc32_update(crc, d + 5u, n); off += n;
                    draw_progress_bar(98u, off, rsize);
                    if (off < rsize) { uint8_t ack[5] = { EN_C_ROM_ACK }; wr_le32(ack + 1u, off); (void)emunet_send(ack, 5u); }
                    got_any = 1u; idle_frames = 0u; retries = 0u;
                }
            }
            if (!got_any && ++idle_frames >= 45u) {
                idle_frames = 0u; if (++retries >= 6u) { emunet_leave_room(); return 0u; }
                uint8_t ack[5] = { EN_C_ROM_ACK }; wr_le32(ack + 1u, off); (void)emunet_send(ack, 5u);
            }
        }
        if ((~crc) != rcrc || !load_file_from_spiram(rsize, rcrc, rname)) { emunet_leave_room(); return 0u; }
    }
    uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u }; (void)emunet_send(rdy, 2u);
    fb_draw_text_row(116u, 8u, PSTR("READY! STARTING..."), COL_GREEN, COL_BLACK, 1u, 1u);
    for (uint8_t f = 0u; f < 180u; f++) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_MATCH_START) { net_begin_match(d[1]); return 1u; }
            if (rsp.ev_type == 0x03u && dl >= 1u && d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); return 0u; }
        }
    }
    emunet_leave_room(); return 0u;
}

/* =========================================================================
 * 3-Tab Browser UI ([GAMES] / [PUBLIC] / [NET2P]) — Iconic Atari 5200 1982
 * ========================================================================= */
static void draw_browser_ui(void) {
    u5200_video_set_palette(U5200_PAL_MENU);
    /* Iconic Atari 5200 1982 rainbow header stripes */
    fb_fill_rows(0u,  3u, COL_RED);
    fb_fill_rows(3u,  3u, COL_ORANGE);
    fb_fill_rows(6u,  3u, COL_YELLOW);
    fb_fill_rows(9u,  2u, COL_SKYBLUE);
    fb_fill_rows(11u, 16u, COL_BLUE);
    fb_draw_text_row(12u, 6u, PSTR("U5200 SUPERSYSTEM"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_fill_rows(27u, 1u, COL_ORANGE);
    fb_fill_rows(28u, 16u, COL_BLUE);

    char tabs[27]; memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[GAMES]")  : PSTR(" GAMES "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P]")  : PSTR(" NET2P "), 7);
    fb_draw_text_row(29u, 4u, tabs, COL_WHITE, COL_BLUE, 0u, 1u);
    fb_fill_rows(44u, 1u, COL_YELLOW);

    fb_fill_rows(45u, 110u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        uint8_t total_items = (uint8_t)(U5200_BUILTIN_N + g_sd_count);
        uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t idx = (uint8_t)(first + row);
            if (idx >= total_items) break;
            uint8_t y = (uint8_t)(47u + row * 15u);
            uint8_t sel = (idx == g_sd_sel);
            uint8_t fg = sel ? COL_YELLOW : (idx < 3u ? COL_CYAN : (idx == 3u ? COL_ORANGE : COL_WHITE));
            uint8_t bg = sel ? COL_BLUE : COL_BLACK;
            char line[24]; line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u)      strcpy_P(line + 2, PSTR("*SUPER BREAKOUT"));
            else if (idx == 1u) strcpy_P(line + 2, PSTR("*MISSILE CMD 5200"));
            else if (idx == 2u) strcpy_P(line + 2, PSTR("*SPACE DUNGEON"));
            else if (idx == 3u) strcpy_P(line + 2, PSTR("<ATARI 5200 BIOS>"));
            else { strncpy(line + 2, g_sd_names[idx - U5200_BUILTIN_N], 12); line[14] = '\0'; }
            fb_fill_rows(y, 14u, bg);
            fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_LGRAY, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 7u) ? (uint8_t)(g_pub_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row); if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(47u + row * 15u); uint8_t sel = (idx == g_pub_sel);
                char line[25]; memset(line, ' ', 24); line[24] = '\0'; line[0] = sel ? '>' : ' ';
                uint8_t n = 0u; while (g_pub_roms[idx].name[n] && n < 12u) { line[2 + n] = g_pub_roms[idx].name[n]; n++; }
                uint8_t kb = (uint8_t)((g_pub_roms[idx].size + 1023ul) >> 10);
                line[16] = (kb >= 10u) ? (char)('0' + (kb / 10u)) : ' ';
                line[17] = (char)('0' + (kb % 10u)); line[18] = 'K';
                fb_fill_rows(y, 14u, sel ? COL_BLUE : COL_BLACK);
                fb_draw_text_row(y, 4u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_BLUE : COL_BLACK, 0u, 1u);
            }
        }
    } else {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_LGRAY, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST LOADED ROM"), COL_GREEN, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(47u + row * 15u); uint8_t sel = (row == g_room_sel);
                char line[25]; memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' '; line[1] = '#';
                line[2] = (char)('0' + ((g_rooms[row].id / 10u) % 10u));
                line[3] = (char)('0' + (g_rooms[row].id % 10u));
                uint8_t n = 0u; while (g_rooms[row].name[n] && n < 12u) { line[5 + n] = g_rooms[row].name[n]; n++; }
                line[18] = (char)('0' + g_rooms[row].players); line[19] = '/'; line[20] = '2';
                fb_fill_rows(y, 14u, sel ? COL_BLUE : COL_BLACK);
                fb_draw_text_row(y, 4u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_BLUE : COL_BLACK, 0u, 1u);
            }
        }
    }

    fb_fill_rows(155u, 1u, COL_ORANGE);
    fb_fill_rows(156u, 36u, COL_BLUE);
    fb_draw_text_row(159u, 4u,
                     (g_menu_tab == TAB_NETPLAY) ? PSTR("A:JOIN X:HOST Y:REFR") : PSTR("A:PLAY X:HOST L/R:TB"),
                     COL_GREEN, COL_BLUE, 1u, 1u);
    char info[27]; memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  PSTR("6502C 1.79 "), 11);
    memcpy_P(info + 11, g_has_sd_bios ? PSTR("5200  ") : PSTR("OPEN  "), 6);
    memcpy_P(info + 17, g_net_conn ? PSTR("NET:OK") : PSTR("POKEY4"), 6);
    fb_draw_text_row(175u, 4u, info, COL_LGRAY, COL_BLUE, 0u, 1u);
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC || tab == TAB_NETPLAY) {
        fb_fill_rows(45u, 110u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("CONNECTING UZENET.."), COL_CYAN, COL_BLACK, 1u, 1u);
        if (tab == TAB_PUBLIC) (void)emunet_fetch_roms();
        else                   (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void run_sd_browser(void) {
    uint8_t saved_running = g_emu_running;
    if (g_net_state == NET_PLAYING) emunet_leave_room();
    g_emu_running = 0u;
    g_in_menu = 1u;
    sd_scan_roms();
    uint8_t total_items = (uint8_t)(U5200_BUILTIN_N + g_sd_count);
    if (g_sd_sel >= total_items) g_sd_sel = 0u;
    draw_browser_ui();

    uint16_t prev = ReadJoypad(0);
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t now = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(now & (uint16_t)~prev);
        prev = now;

        if (pressed & (BTN_SR | BTN_RIGHT)) { browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u)); continue; }
        if (pressed & (BTN_SL | BTN_LEFT))  { browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u)); continue; }

        if (g_menu_tab == TAB_SD) {
            if (pressed & BTN_UP) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(total_items - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if (pressed & BTN_DOWN) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % total_items);
                draw_browser_ui();
            } else if (pressed & (BTN_A | BTN_START | BTN_X)) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(45u, 110u, COL_BLACK);
                uint8_t ok;
                if (g_sd_sel < 3u) {
                    fb_draw_text_row(84u, 10u, PSTR("BOOTING ATARI 5200."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_builtin_cart(g_sd_sel);
                } else if (g_sd_sel == 3u) {
                    fb_draw_text_row(84u, 10u, PSTR("BOOTING 5200 BIOS.."), COL_YELLOW, COL_BLACK, 1u, 1u);
                    ok = load_bios_only(); host_after = 0u;
                } else {
                    fb_draw_text_row(84u, 10u, PSTR("LOADING CART ROM..."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_file_from_sd(g_sd_names[g_sd_sel - U5200_BUILTIN_N]);
                }
                if (ok) {
                    if (host_after) { if (emunet_host_room()) return; draw_browser_ui(); continue; }
                    g_in_menu = 0u;
                    u5200_video_set_palette(U5200_PAL_ATARI);
                    fb_fill_rows(0u, 192u, 0u); fb_draw_hud_bar();
                    g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(102u, 10u, PSTR("LOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if ((pressed & BTN_UP) && g_pub_count > 0u) {
                g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_pub_count > 0u) {
                g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count);
                draw_browser_ui();
            } else if (pressed & BTN_Y) {
                g_net_conn = 0u; browser_enter_tab(TAB_PUBLIC);
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_pub_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                if (emunet_download_public_rom(g_pub_sel)) {
                    if (host_after) { if (emunet_host_room()) return; draw_browser_ui(); continue; }
                    g_in_menu = 0u;
                    u5200_video_set_palette(U5200_PAL_ATARI);
                    fb_fill_rows(0u, 192u, 0u); fb_draw_hud_bar();
                    g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(120u, 10u, PSTR("DOWNLOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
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
                if (!g_cart_size) (void)load_builtin_cart(0u);
                if (g_cart_size && emunet_host_room()) return;
                fb_draw_text_row(120u, 8u, PSTR("HOST FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                fb_draw_text_row(120u, 8u, PSTR("JOIN FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && !g_machine_lost) {
            g_emu_running = 1u;
            g_in_menu = 0u;
            u5200_video_set_palette(U5200_PAL_ATARI);
            fb_fill_rows(0u, 192u, 0u); fb_draw_hud_bar();
            g_force_redraw = 1u; /* sent with the next host_io upload, right before a CPU step */
            memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
            g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

/* =========================================================================
 * Encode Atari 5200 Analog Pots + Fire Buttons + Keypad -> host_io[16]
 * ========================================================================= */
static uint8_t pad_axis_pot(uint16_t joy, uint16_t neg_btn, uint16_t pos_btn) {
    if (joy & neg_btn) return 0x20u;
    if (joy & pos_btn) return 0xC4u;
    return 0x72u; /* Exact Atari 5200 analog center */
}

static void encode_5200_host_io(uint16_t j0, uint16_t j1, uint8_t out[16]) {
    uint8_t kpad = 0u;
    if (j0 & BTN_START) kpad = 0x19u;   /* 5200 START */
    else if (j0 & BTN_SL) kpad = 0x11u; /* 5200 PAUSE */
    else if (j0 & BTN_SR) kpad = 0x09u; /* 5200 RESET */
    if (kpad != 0u && kpad != g_prev_kpad) { g_kb_code = kpad; g_kb_seq++; }
    g_prev_kpad = kpad;
    g_kb_held = (kpad != 0u) ? 1u : 0u;

    uint8_t trig_bot = 0xFFu, trig_top = 0xFFu;
    if (j0 & (BTN_A | BTN_B)) trig_bot &= (uint8_t)~0x01u;
    if (j0 & (BTN_X | BTN_Y)) trig_top &= (uint8_t)~0x01u;
    if ((j1 & 0x0FFFu) != 0x0FFFu) {
        if (j1 & (BTN_A | BTN_B)) trig_bot &= (uint8_t)~0x02u;
        if (j1 & (BTN_X | BTN_Y)) trig_top &= (uint8_t)~0x02u;
    } else {
        j1 = 0u;
    }

    memset(out, 0, 16u);
    out[0] = pad_axis_pot(j0, BTN_LEFT, BTN_RIGHT);
    out[1] = pad_axis_pot(j0, BTN_UP,   BTN_DOWN);
    out[2] = pad_axis_pot(j1, BTN_LEFT, BTN_RIGHT);
    out[3] = pad_axis_pot(j1, BTN_UP,   BTN_DOWN);
    out[4] = trig_bot;
    out[5] = trig_top;
    out[6] = g_kb_code;
    out[7] = g_kb_seq;
    out[8] = g_kb_held;
    out[9] = (uint8_t)((g_cart_mode ? 2u : 0u) | (g_force_redraw ? 1u : 0u));
    out[10] = g_cart_mode; /* the VM's ANTIC fetches cart ROM through the same map */
}

/* =========================================================================
 * GPU DIRTY_RLE Strip Blitter (48 strips of 4 rows = 192 lines, round-robin)
 * ========================================================================= */
static void a5200_pull_video_strips(void) {
    for (uint8_t sent = 0u; sent < 18u; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        uint8_t found = 0xFFu;
        for (uint8_t k = 0u; k < 48u; k++) {
            uint8_t s = (uint8_t)(g_scan_strip + k);
            if (s >= 48u) s = (uint8_t)(s - 48u);
            if (g_dirty_strips[s >> 3] & (uint8_t)(1u << (s & 7u))) { found = s; break; }
        }
        if (found == 0xFFu) break;
        g_dirty_strips[found >> 3] &= (uint8_t)~(1u << (found & 7u));
        g_scan_strip = (uint8_t)(found + 1u);
        if (g_scan_strip >= 48u) g_scan_strip = 0u;

        uint16_t y0 = (uint16_t)found * 4u;
        coproc_cmd_fb_read_lines_t req = { y0, 4u, COPROC_FB_PACK_DIRTY_RLE, 0u };
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;

        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        if (plen < sizeof(coproc_rsp_fb_lines_t) + 1u) continue;
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = (rsp.line_count > 4u) ? 4u : rsp.line_count;
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + ((lc + 7u) >> 3));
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
    fb_fill_rows(0u, COLECO_FB_H, COL_BLUE);
    fb_fill_rows(2u, 2u, COL_RED);
    fb_fill_rows(4u, 2u, COL_ORANGE);
    fb_fill_rows(6u, 2u, COL_YELLOW);
    fb_fill_rows(8u, 2u, COL_SKYBLUE);
    fb_draw_text_row(18u, 8u, PSTR("U5200 SUPERSYSTEM"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("6502C ANTIC+GTIA"), COL_CYAN, COL_BLUE, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLUE, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("INIT COPROCESSOR..."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLUE, 1u, 1u);

    if (!u5200_coproc_init()) {
        char err[24]; strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u)); err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(90u, 8u, err, COL_RED, COL_BLUE, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    /* Main 60 Hz pipelined emulation loop (steps 6502C @ 1.7897725 MHz NTSC) */
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t j0 = ReadJoypad(0), j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (pressed0 & BTN_SELECT) {
            run_sd_browser(); continue;
        }

        if (g_net_state == NET_PLAYING) {
            g_net_accum_j |= j0;
            if (g_net_subframe == 0u) {
                uint8_t slot = (uint8_t)(g_net_exec_step & (NET_RING_SIZE - 1u));
                uint16_t wait_frames = 0u; uint8_t resend_cnt = 0u;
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
                    if ((cj & BTN_SELECT) && !(g_prev_joy0 & BTN_SELECT)) { g_prev_joy0 = cj; run_sd_browser(); goto next_frame; }
                    g_prev_joy0 = cj;
                    if (++resend_cnt >= 15u) {
                        resend_cnt = 0u;
                        uint8_t rp[5] = { EN_C_INPUT };
                        wr_le16(rp + 1u, g_net_exec_step);
                        wr_le16(rp + 3u, (g_net_exec_step == 0u) ? net_cfg_tag() : g_net_accum_j);
                        (void)emunet_send(rp, 5u);
                    }
                    if (++wait_frames >= 600u) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
                }
                g_net_p1_j = g_net_ring[slot].p1; g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u;
                if (g_net_exec_step == 0u) { /* config handshake step, not a pad state */
                    uint8_t same = (g_net_p1_j == g_net_p2_j) ? 1u : 0u;
                    g_net_p1_j = 0u; g_net_p2_j = 0u;
                    if (!same) { net_cfg_mismatch(); run_sd_browser(); goto next_frame; }
                }
                g_net_exec_step++;
                uint8_t pkt[5] = { EN_C_INPUT };
                wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, 5u); g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j; j1 = g_net_p2_j;
        }

        uint8_t hio[16];
        encode_5200_host_io(j0, j1, hio);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, A5200_IO_VM_host_io,
                                    A5200_IO_VM_DATA_BYTES, hio, 11u, 1u);
        g_force_redraw = 0u; /* the CPU step below consumes it */

        memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
        a5200_pull_video_strips();

        coproc_cmd_cpu_step_t cs = { U5200_FRAME_CYC, 0u, 0u };
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK, &cs, sizeof(cs), 0u);
    next_frame:;
    }
}
