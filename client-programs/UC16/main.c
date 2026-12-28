/*
 * UC16 — Commodore 16 / Plus/4 (1984, MOS 7501 + TED 7360) Emulator for Uzebox + UzeNet Coprocessor
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO C16 firmware hardcoding!):
 *   - MOS 7501 / 6502 @ 1.76 MHz PAL (COPROC_CPU_6502, 35,200 cycles/frame @ 50 Hz)
 *   - 24 KiB contiguous C16 RAM ($0000-$5FFF, $6000-$7FFF mirror) in SLOT_VM_DATA
 *   - Clean-Room C16 KERNAL + BASIC 3.5 ROM ($8000-$FFFF) in SLOT_ROM (or SD C16KERN.ROM)
 *   - TED 7360 ($FF00-$FF3F) trapped by COPROC_IO_HOOK_VM (c16_io_vm.c):
 *       * 40x24 PETSCII Color Text (4x8 = 160x192 exact) + blinking HW cursor ($FF0C/$FF0D)
 *       * 160x192 Multicolor Bitmap (1:1 NATIVE! 4 TED hues per cell) + 320x192 Hi-Res
 *       * TED 2-Channel Square + White Noise ($FF0E-$FF12) -> 3 generic APU voices -> ADPCM4
 *       * 8x8 Keyboard Matrix & Joystick 1/2 Latch ($FF08) + 2P UzeNet ports ($FF30-$FF33)
 *   - 3-Tab Commodore 16 Browser ([SD] / [PUBLIC] / [NET2P]) with strict .PRG/.C16/.P00 filter,
 *     Host->Client .PRG transfer & 2P lockstep netplay over uzenet-emunet ("c16").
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
#include "c16_io_vm_gen.h"
#include "c16_font.h"
#include "c16_rom.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_ROM              2u  /* 4 KiB Clean-Room KERNAL+BASIC (or 16 KiB SD C16KERN.ROM) */

#define C16_FRAME_CYC         35200ul /* Exact 1.76 MHz / 50 Hz PAL */
#define UC16_FILE_MAX         24576ul /* Max .PRG size (24 KiB RAM) */

/* Authentic 16-Hue Commodore TED Palette Indices */
#define COL_BLACK     0u
#define COL_WHITE     1u
#define COL_RED       2u
#define COL_CYAN      3u
#define COL_LILAC     4u
#define COL_GREEN     5u
#define COL_BLUE      6u
#define COL_YELLOW    7u
#define COL_ORANGE    8u
#define COL_BROWN     9u
#define COL_YELGRN   10u
#define COL_PINK     11u
#define COL_TEAL     12u
#define COL_LTBLUE   13u
#define COL_CHARCOAL 14u
#define COL_MINT     15u

#define UC16_RX_CAP     576u
#define UC16_MAX_ROMS   12u
#define UC16_MAX_PUB    8u
#define UC16_MAX_ROOMS  6u
#define UC16_NET_CHUNK  192u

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
#define EN_C_SPECTATE     0x2Cu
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
#define EN_S_SPEC_START   0xADu
#define EN_S_STEP_INPUTS  0xB0u

#define TAB_SD            0u
#define TAB_PUBLIC        1u
#define TAB_NETPLAY       2u

#define NET_OFF           0u
#define NET_PLAYING       1u
#define NET_SPECTATING    2u
#define NET_LEAD_STEPS    3u
#define NET_RING_SIZE     16u

static const uint8_t hud_font5x7[96][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[UC16_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_big_strip = 0u;
static uint8_t      g_snap_saved = 0u;
static uint32_t     g_snap_flash_off = 0x10000ul;
static uint32_t     g_snap_gen = 1ul;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_init_err = 0u;
static uint8_t      g_has_sd_rom = 0u;
static uint8_t      g_ted_mode = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static uint8_t      g_force_redraw = 0u;
static char         g_prog_name[13];
static uint32_t     g_prog_size = 0ul;
static uint8_t      g_machine_lost = 0u;   /* a failed load destroyed the running machine: no resume */
static uint32_t     g_prog_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;

/* PS/2 Keyboard -> C16 8x8 Matrix + Fast ASCII Queue + Menu Nav */
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_shift = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_nav_press = 0u;
static uint8_t      g_kb_pad_held = 0u;
static uint8_t      g_c16_keys[8];
static uint8_t      g_kb_ascii_ch = 0u;
static uint8_t      g_kb_ascii_seq = 0u;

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
static uint8_t    g_net_seat = 0u;
static uint8_t    g_net_room = 0u;
static pub_rom_t  g_pub_roms[UC16_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UC16_MAX_ROOMS];
static uint8_t    g_room_count = 0u;
static uint8_t    g_room_sel = 0u;

static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u;
static uint16_t   g_net_send_step = 0u;

/* FAST16 4-bit ADPCM decoder state */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[UC16_MAX_ROMS][13];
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
    if (expect_rsp) cp_wait_uart_safe(0u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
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

static uint8_t cp_arena_upload_chunk(uint8_t slot_id, uint8_t buf_type,
                                     uint16_t byte_off, uint16_t total_bytes,
                                     const uint8_t *data, uint16_t chunk_len,
                                     uint8_t expect_ack) {
    uint8_t seq = cp_next_seq();
    coproc_cmd_arena_load_t h;
    h.slot_id     = slot_id;
    h.buf_type    = buf_type;
    h.byte_offset = byte_off;
    h.total_bytes = total_bytes;
    uint16_t plen = (uint16_t)(sizeof(h) + chunk_len);
    uint8_t fflags = COPROC_FLAG_NO_CRC | (expect_ack ? 0u : COPROC_FLAG_NO_ACK);

    cp_wait_uart_safe((uint8_t)!expect_ack);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    cp_put(0, COPROC_SYNC_MAGIC);
    cp_put(0, COPROC_CMD_ARENA_LOAD);
    cp_put(0, seq);
    cp_put(0, fflags);
    cp_put(0, (uint8_t)(plen & 0xFFu));
    cp_put(0, (uint8_t)(plen >> 8));
    const uint8_t *hp = (const uint8_t *)&h;
    for (uint8_t i = 0u; i < sizeof(h); i++) cp_put(0, hp[i]);
    for (uint16_t i = 0u; i < chunk_len; i++) cp_put(0, data[i]);
    if (!expect_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

/* =========================================================================
 * PS/2 Keyboard Driver -> C16 8x8 Matrix + ASCII Queue + Menu Nav
 * ========================================================================= */
static uint8_t kb_ps2_tx(uint8_t cmd) {
    uint8_t data = 0u;
    if (cmd) {
        JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    }
    for (uint8_t i = 0u; i < 8u; i++) {
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        __asm__ volatile ("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop");
        data <<= 1;
        if (JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) data |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        __asm__ volatile ("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop");
    }
    if (cmd) {
        JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
        __asm__ volatile ("nop\nnop\nnop\nnop");
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    }
    return data;
}

static void kb_init_ps2(void) {
    g_kb_ps2_present = 0u;
    g_kb_is_up = 0u; g_kb_is_ext = 0u; g_kb_shift = 0u;
    g_kb_menu_req = 0u; g_kb_nav_press = 0u; g_kb_pad_held = 0u;
    memset(g_c16_keys, 0xFF, sizeof(g_c16_keys));
    if (kb_ps2_tx(1u) != 0xFFu) g_kb_ps2_present = 1u;
}

static uint8_t scancode_to_ascii(uint8_t sc, uint8_t shift) {
    switch (sc) {
        case 0x1Cu: return 'A'; case 0x32u: return 'B'; case 0x21u: return 'C';
        case 0x23u: return 'D'; case 0x24u: return 'E'; case 0x2Bu: return 'F';
        case 0x34u: return 'G'; case 0x33u: return 'H'; case 0x43u: return 'I';
        case 0x3Bu: return 'J'; case 0x42u: return 'K'; case 0x4Bu: return 'L';
        case 0x3Au: return 'M'; case 0x31u: return 'N'; case 0x44u: return 'O';
        case 0x4Du: return 'P'; case 0x15u: return 'Q'; case 0x2Du: return 'R';
        case 0x1Bu: return 'S'; case 0x2Cu: return 'T'; case 0x3Cu: return 'U';
        case 0x2Au: return 'V'; case 0x1Du: return 'W'; case 0x22u: return 'X';
        case 0x35u: return 'Y'; case 0x1Au: return 'Z';
        case 0x45u: return shift ? ')' : '0'; case 0x16u: return '1';
        case 0x1Eu: return shift ? '"' : '2'; case 0x26u: return '3';
        case 0x25u: return shift ? '$' : '4'; case 0x2Eu: return '5';
        case 0x36u: return '6'; case 0x3Du: return '7';
        case 0x3Eu: return shift ? '*' : '8'; case 0x46u: return shift ? '(' : '9';
        case 0x29u: return ' '; case 0x5Au: return 0x0Du; case 0x66u: return 0x08u;
        case 0x41u: return ','; case 0x49u: return '.'; case 0x4Au: return '/';
        case 0x4Cu: return shift ? ':' : ';'; case 0x52u: return '"';
        case 0x4Eu: return '-'; case 0x55u: return '=';
        default: return 0u;
    }
}

static void kb_poll_ps2(void) {
    if (!g_kb_ps2_present) return;
    for (uint8_t n = 0u; n < 4u; n++) {
        uint8_t sc = kb_ps2_tx(0u);
        if (sc == 0u || sc == 0xFFu) break;
        if (sc == 0xE0u) { g_kb_is_ext = 1u; continue; }
        if (sc == 0xF0u) { g_kb_is_up  = 1u; continue; }
        uint8_t down = (uint8_t)(!g_kb_is_up);
        uint8_t ext  = g_kb_is_ext;
        g_kb_is_up = 0u; g_kb_is_ext = 0u;

        if (!ext && (sc == 0x12u || sc == 0x59u)) { g_kb_shift = down; continue; }
        if (down) {
            if (!ext && (sc == 0x07u || sc == 0x76u || sc == 0x0Du)) g_kb_menu_req = 1u;
            if (ext && sc == 0x75u)  g_kb_nav_press |= 0x01u;
            if (ext && sc == 0x72u)  g_kb_nav_press |= 0x02u;
            if (ext && sc == 0x6Bu)  g_kb_nav_press |= 0x04u;
            if (ext && sc == 0x74u)  g_kb_nav_press |= 0x08u;
            if (!ext && sc == 0x5Au) g_kb_nav_press |= 0x10u;
            if (!ext) {
                uint8_t asc = scancode_to_ascii(sc, g_kb_shift);
                if (asc) { g_kb_ascii_ch = asc; g_kb_ascii_seq++; }
            }
        }
        uint8_t mask = 0u;
        if (ext) {
            if (sc == 0x74u)      mask = 0x01u;
            else if (sc == 0x6Bu) mask = 0x02u;
            else if (sc == 0x75u) mask = 0x04u;
            else if (sc == 0x72u) mask = 0x08u;
        } else {
            if (sc == 0x29u)      mask = 0x10u;
            else if (sc == 0x5Au) mask = 0x80u;
        }
        if (mask) {
            if (down) g_kb_pad_held |= mask;
            else      g_kb_pad_held &= (uint8_t)~mask;
        }
    }
}

/* =========================================================================
 * 16-Color 4bpp SPI-RAM Drawing Helpers + Commodore 16 Rainbow HUD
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
    if (x >= 160u) return;
    uint8_t idx = (uint8_t)(x >> 1);
    uint8_t c = (uint8_t)(col & 0x0Fu);
    if ((x & 1u) == 0u) row80[idx] = (uint8_t)((row80[idx] & 0x0Fu) | (uint8_t)(c << 4));
    else                row80[idx] = (uint8_t)((row80[idx] & 0xF0u) | c);
}

static void fb_draw_text_row(uint16_t y0, uint8_t x0, const char *str,
                             uint8_t fg, uint8_t bg, uint8_t is_progmem, uint8_t dbl_h) {
    uint8_t h = dbl_h ? 14u : 7u;
    for (uint8_t ry = 0u; ry < h; ry++) {
        uint8_t gy = dbl_h ? (uint8_t)(ry >> 1) : ry;
        memset(g_row_buf, (uint8_t)(((bg & 0x0Fu) << 4) | (bg & 0x0Fu)), COLECO_FB_STRIDE);
        uint8_t x = x0;
        for (uint8_t i = 0u; i < 26u; i++) {
            char ch = is_progmem ? (char)pgm_read_byte(str + i) : str[i];
            if (!ch) break;
            uint8_t uc = (uint8_t)ch;
            if (uc < 32u || uc > 127u) uc = (uint8_t)'?';
            uint8_t idx = (uint8_t)(uc - 32u);
            for (uint8_t col = 0u; col < 5u; col++) {
                uint8_t bits = pgm_read_byte(&hud_font5x7[idx][col]);
                if (bits & (uint8_t)(1u << gy)) row_set_px(g_row_buf, x, fg);
                x++;
            }
            x++;
            if (x >= 160u) break;
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static void fb_draw_hud_bar(void) {
    uint8_t rule_col = (g_net_state == NET_PLAYING) ? COL_GREEN
                     : (g_net_state == NET_SPECTATING ? COL_YELLOW : COL_LILAC);
    fb_fill_rows(192u, 2u, rule_col);
    char hud[27];
    memset(hud, ' ', 26); hud[26] = '\0';

    if (g_net_state == NET_PLAYING) {
        hud[0] = '2'; hud[1] = 'P'; hud[2] = (char)('1' + g_net_seat);
    } else if (g_net_state == NET_SPECTATING) {
        hud[0] = 'S'; hud[1] = 'P'; hud[2] = 'C';
    } else {
        static const char k_mtag[4][3] PROGMEM = { "TXT", "MCH", "HIR", "MCM" };
        hud[0] = (char)pgm_read_byte(&k_mtag[g_ted_mode & 3u][0]);
        hud[1] = (char)pgm_read_byte(&k_mtag[g_ted_mode & 3u][1]);
        hud[2] = (char)pgm_read_byte(&k_mtag[g_ted_mode & 3u][2]);
    }
    if (g_emu_running && g_prog_name[0]) {
        uint8_t n = 0u;
        while (g_prog_name[n] && n < 12u) { hud[4 + n] = g_prog_name[n]; n++; }
        if (g_hud_toast == 1u)      memcpy_P(hud + 18, PSTR("  SAVED!"), 8);
        else if (g_hud_toast == 2u) memcpy_P(hud + 18, PSTR(" LOADED!"), 8);
        else                        memcpy_P(hud + 18, PSTR("X:MENU"), 6);
    } else {
        memcpy_P(hud + 4,  PSTR("C16 TED7360"), 11);
        memcpy_P(hud + 18, PSTR("A:GO L/R"), 8);
    }

    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t gy = (uint8_t)(ry >> 1);
        memset(g_row_buf, (uint8_t)((COL_CHARCOAL << 4) | COL_CHARCOAL), COLECO_FB_STRIDE);
        uint8_t x = 2u;
        for (uint8_t i = 0u; i < 26u; i++) {
            uint8_t uc = (uint8_t)hud[i];
            if (uc < 32u || uc > 127u) uc = (uint8_t)' ';
            uint8_t col_fg = (i < 3u) ? COL_YELLOW : (i >= 18u ? COL_CYAN : COL_WHITE);
            uint8_t bits_idx = (uint8_t)(uc - 32u);
            for (uint8_t c = 0u; c < 5u; c++) {
                uint8_t bits = pgm_read_byte(&hud_font5x7[bits_idx][c]);
                if (bits & (uint8_t)(1u << gy)) row_set_px(g_row_buf, x, col_fg);
                x++;
            }
            x++;
        }
        fb_write_row((uint16_t)(194u + ry), g_row_buf);
    }
}

/* =========================================================================
 * SD Card Safe Access + Strict Commodore 16 (.PRG / .C16 / .P00) Scanner
 * ========================================================================= */
static void spi_restore_fast(void) {
    SPCR = _BV(SPE) | _BV(MSTR);
    SPSR = _BV(SPI2X);
}

static uint8_t sd_mount_safe(void) {
    WaitVsync(1u); g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT r = pf_mount(&g_fs);
    spi_restore_fast();
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_sd_ok = (r == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static FRESULT sd_open_safe(const char *path) {
    if (!g_sd_ok) return FR_NOT_READY;
    WaitVsync(1u); g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT r = pf_open(path);
    spi_restore_fast();
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return r;
}

static FRESULT sd_read_safe(void *buf, UINT btr, UINT *br) {
    if (!g_sd_ok) return FR_NOT_READY;
    WaitVsync(1u); g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT r = pf_read(buf, btr, br);
    spi_restore_fast();
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return r;
}

static uint8_t str_ieq_P(const char *s, const char *p) {
    for (;;) {
        char a = *s++, b = (char)pgm_read_byte(p++);
        if (a >= 'a' && a <= 'z') a = (char)(a - 'a' + 'A');
        if (b >= 'a' && b <= 'z') b = (char)(b - 'a' + 'A');
        if (a != b) return 0u;
        if (a == '\0') return 1u;
    }
}

static uint8_t is_c16_ext(const char *name) {
    const char *dot = 0;
    for (const char *p = name; *p; p++) if (*p == '.') dot = p;
    if (!dot) return 0u;
    if (str_ieq_P(dot, PSTR(".PRG"))) return 1u;
    if (str_ieq_P(dot, PSTR(".C16"))) return 1u;
    if (str_ieq_P(dot, PSTR(".P00"))) return 2u;
    return 0u;
}

/* Strict Commodore 16 .PRG validation: rejects .BIN decoys & bad load addresses! */
static uint8_t has_valid_prg_header(const char *fname) {
    uint8_t kind = is_c16_ext(fname);
    if (!kind || sd_open_safe(fname) != FR_OK) return 0u;
    DWORD sz = g_fs.fsize;
    if (kind == 2u) {
        /* PC64 .P00 header: "C64File\0" (26-byte prefix before PRG) */
        if (sz < 42ul || sz > UC16_FILE_MAX + 26ul) return 0u;
        UINT br = 0u;
        if (sd_read_safe(g_io_buf, 28u, &br) != FR_OK || br < 28u) return 0u;
        if (g_io_buf[0] != 'C' || g_io_buf[1] != '6' || g_io_buf[2] != '4') return 0u;
        uint16_t la = (uint16_t)g_io_buf[26] | ((uint16_t)g_io_buf[27] << 8);
        return (uint8_t)(la >= 0x0800u && la <= 0x4000u);
    }
    if (sz < 16ul || sz > UC16_FILE_MAX) return 0u;
    UINT br = 0u;
    if (sd_read_safe(g_io_buf, 4u, &br) != FR_OK || br < 4u) return 0u;
    uint16_t la = (uint16_t)g_io_buf[0] | ((uint16_t)g_io_buf[1] << 8);
    if (la < 0x0800u || la > 0x4000u) return 0u;
    if ((uint32_t)la + (sz - 2ul) > 0x6000ul) return 0u;
    return 1u;
}

static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    char cand[UC16_MAX_ROMS][13];
    uint8_t ccnt = 0u;

    WaitVsync(1u); g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (ccnt < UC16_MAX_ROMS) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (!is_c16_ext(fno.fname)) continue;
            strncpy(cand[ccnt], fno.fname, 12);
            cand[ccnt][12] = '\0';
            ccnt++;
        }
    }
    spi_restore_fast();
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);

    for (uint8_t i = 0u; i < ccnt && g_sd_count < UC16_MAX_ROMS; i++) {
        if (has_valid_prg_header(cand[i])) {
            memcpy(g_sd_names[g_sd_count], cand[i], 13u);
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * FAST16 4-Bit ADPCM Audio Callback (called by audio_buffered.c!)
 * ========================================================================= */
static inline uint8_t adpcm4_decode_nib(uint8_t code) {
    uint8_t step = pgm_read_byte(&k_adpcm4_steps[g_adpcm_state & 15u]);
    uint8_t mag  = (uint8_t)(code & 7u);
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
    adpcm4_decode_buf(dst, samples, pl + sizeof(coproc_rsp_apu_pcm_t),
                      (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t)));
}

/* =========================================================================
 * Coprocessor Init & Commodore 16 TED 7360 Machine Wiring
 * ========================================================================= */
static uint8_t cp_upload_c16_vm_and_rom(void) {
    /* 1. Zero SLOT_VM_DATA (24 KiB C16 RAM + VM state) */
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < C16_IO_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (C16_IO_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(C16_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off,
                                   C16_IO_VM_DATA_BYTES, g_io_buf, n, 1u)) return 0u;
    }

    /* 2. Upload 96-glyph 4x8 PETSCII Font (768 B) into c16_font[] */
    for (uint16_t off = 0u; off < 768u; off += 256u) {
        memcpy_P(g_io_buf, c16_font_4x8 + off, 256u);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                   (uint16_t)(C16_IO_VM_c16_font + off),
                                   C16_IO_VM_DATA_BYTES, g_io_buf, 256u, 1u)) return 0u;
    }

    /* 3. Upload TED 7360 Hardware & Video VM bytecode into SLOT_VM_CODE */
    for (uint16_t off = 0u; off < C16_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (C16_IO_VM_CODE_BYTES - off > 256u) ? 256u : (uint16_t)(C16_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, c16_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   C16_IO_VM_CODE_BYTES, g_io_buf, n, 1u)) return 0u;
    }

    /* 4. Load optional real C16KERN.ROM (16K) from SD, else Clean-Room Open C16 ROM (4K) */
    g_has_sd_rom = 0u;
    if (g_sd_ok && pf_open("C16KERN.ROM") == FR_OK && g_fs.fsize == 16384ul) {
        spi_restore_fast();
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 16384u; off += 256u) {
            UINT br = 0u;
            if (pf_read(g_io_buf, 256u, &br) != FR_OK || br != 256u) { ok = 0u; break; }
            spi_restore_fast();
            if (!cp_arena_upload_chunk(SLOT_ROM, COPROC_BUF_RAW, off, 16384u, g_io_buf, 256u, 1u)) { ok = 0u; break; }
        }
        spi_restore_fast();
        g_has_sd_rom = ok;
    } else {
        spi_restore_fast();
    }
    if (!g_has_sd_rom) {
        for (uint16_t off = 0u; off < 4096u; off += 256u) {
            memcpy_P(g_io_buf, c16_clean_rom + off, 256u);
            if (!cp_arena_upload_chunk(SLOT_ROM, COPROC_BUF_RAW, off, 4096u, g_io_buf, 256u, 1u)) return 0u;
        }
    }
    return 1u;
}

static uint8_t cp_reset_c16_cpu(void) {
    struct {
        coproc_cmd_cpu_mem_map_t h;
        coproc_mem_region_t      r[16];
    } mm;
    memset(&mm, 0, sizeof(mm));
    mm.h.enabled    = 1u;
    mm.h.first_page = 0u;
    mm.h.page_count = 16u;
    for (uint8_t p = 0u; p < 16u; p++) {
        if (p < 6u) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(C16_IO_VM_c16_ram + (uint16_t)p * 4096u);
        } else if (p < 8u) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(C16_IO_VM_c16_ram + (uint16_t)(p - 4u) * 4096u);
        } else {
            mm.r[p].kind     = COPROC_MAP_ARENA_RO;
            mm.r[p].slot_id  = SLOT_ROM;
            mm.r[p].slot_off = g_has_sd_rom ? (uint16_t)((p & 3u) * 4096u) : 0u;
        }
    }
    if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;

    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = 0xFFFFu; /* Use 6502 hardware reset vector $FFFC/$FFFD! */
        cc.init_sp  = 0x01FFu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0xFF00u;
        ih.io_hi      = 0xFF3Fu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = C16_IO_VM_ENTRY_main;
        ih.stack_top  = C16_IO_VM_STACK_TOP;
        ih.mbox_off   = C16_IO_VM_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_force_redraw = 1u;
    g_async_inflight = 0u;
    g_big_strip = 0u;
    g_snap_saved = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}


static uint8_t uc16_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UC16_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 24u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }


    g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    {
        coproc_cmd_fb_config_t fc;
        memset(&fc, 0, sizeof(fc));
        fc.width = 160u; fc.height = 192u;
        fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));
    }

    {
        coproc_cmd_apu_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.num_voices = 3u;
        ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.master_vol = 235u;
        ac.out_rate   = 15734ul;
        ac.synth_rate = 15734ul;
        ac.tick_hz    = 50u;
        ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
        ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
        ac.lp_alpha   = 210u;
        ac.hp_alpha   = 250u;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
            g_apu_ready = 1u;
        }
    }

    if (!cp_upload_c16_vm_and_rom()) { g_init_err = 6u; goto fail; }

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
 * Bitwise CRC32 + Authentic Commodore 16 .PRG / .P00 Loader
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

static void cp_clear_c16_ram(void) {
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < 24576u; off += 256u) {
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                    (uint16_t)(C16_IO_VM_c16_ram + off),
                                    C16_IO_VM_DATA_BYTES, g_io_buf, 256u, 1u);
    }
}

/* A load failed after C16 RAM (or the staged program in SPI bank 1) was already overwritten:
 * nothing valid is left to resume or to serve to a joiner. */
static void uc16_machine_lost(void) {
    g_emu_running = 0u;
    g_prog_size = 0ul;
    g_prog_crc32 = 0ul;
    g_prog_name[0] = '\0';
    g_machine_lost = 1u;
}

static uint8_t load_prg_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (fsize < 16ul || fsize > UC16_FILE_MAX + 26ul) return 0u;

    WaitVsync(1u); g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;

    uint16_t hdr_skip = 0u;
    if (is_c16_ext(fname) == 2u) hdr_skip = 26u;
    UosSpiRead(1u, hdr_skip, g_io_buf, 2u);
    uint16_t load_a = (uint16_t)g_io_buf[0] | ((uint16_t)g_io_buf[1] << 8);
    uint8_t ok = 0u, clobbered = 0u;
    if (load_a < 0x0800u || load_a >= 0x5FF0u) goto done;

    uint16_t body = (uint16_t)(fsize - hdr_skip - 2ul);
    if ((uint32_t)load_a + body > 24576ul) body = (uint16_t)(24576u - load_a);

    clobbered = 1u; /* from here a failure leaves no machine */
    cp_clear_c16_ram();
    for (uint16_t off = 0u; off < body; off += 256u) {
        uint16_t n = (body - off > 256u) ? 256u : (uint16_t)(body - off);
        UosSpiRead(1u, (uint16_t)(hdr_skip + 2u + off), g_io_buf, n);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                    (uint16_t)(C16_IO_VM_c16_ram + load_a + off),
                                    C16_IO_VM_DATA_BYTES, g_io_buf, n, 1u);
    }

    if (cp_reset_c16_cpu()) {
        strncpy(g_prog_name, fname, 12);
        g_prog_name[12] = '\0';
        g_prog_size  = fsize;
        g_prog_crc32 = fcrc;
        g_emu_running = 1u;
        ok = 1u;
    }

done:
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    if (ok) g_machine_lost = 0u;
    else if (clobbered) uc16_machine_lost();
    return ok;
}

static uint8_t load_prg_from_sd(const char *fname) {
    if (sd_open_safe(fname) != FR_OK) return 0u;
    DWORD fsize = g_fs.fsize;
    if (fsize < 16ul || fsize > UC16_FILE_MAX + 26ul) return 0u;

    WaitVsync(1u); g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;

    uint32_t total = 0ul, crc = 0xFFFFFFFFul;
    while (total < fsize) {
        UINT br = 0u;
        FRESULT r = pf_read(g_io_buf, 256u, &br);
        spi_restore_fast();
        if (r != FR_OK || br == 0u) break;
        if (total + br > fsize) br = (UINT)(fsize - total);
        if (total == 0ul) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* staged copy is being replaced */
        UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }

    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    if (total != fsize) return 0u;
    return load_prg_from_spiram(total, ~crc, fname);
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 16ul || want_size > UC16_FILE_MAX + 26ul) return 0u;
    for (uint8_t i = 0u; i < g_sd_count; i++) {
        if (sd_open_safe(g_sd_names[i]) != FR_OK) continue;
        if (g_fs.fsize != want_size) continue;
        uint32_t total = 0ul, crc = 0xFFFFFFFFul;
        while (total < want_size) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            if (total + br > want_size) br = (UINT)(want_size - total);
            crc = crc32_update(crc, g_io_buf, (uint16_t)br);
            total += br;
        }
        if (total == want_size && (~crc) == want_crc) {
            strncpy(out_name, g_sd_names[i], 12);
            out_name[12] = '\0';
            return 1u;
        }
    }
    return 0u;
}

/* =========================================================================
 * UzeNet Emulator Hub (uzenet-emunet) UMX1 Client ("c16" Platform!)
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

    /* Send HELLO "c16" */
    uint8_t hello[5] = { EN_C_HELLO, 3u, 'c', '1', '6' };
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
    while (g_pub_count < UC16_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u, page_cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1]; uint8_t cnt = d[3]; uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UC16_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx = d[pos]; e->size = rd_le32(d + pos + 1u); e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u); e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    start = (uint8_t)(start + cnt); page_cnt = cnt; got = 1u; break;
                }
            }
        }
        if (!got || page_cnt == 0u || start >= total) break; /* empty page: no progress */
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
                for (uint8_t i = 0u; i < cnt && g_room_count < UC16_MAX_ROOMS && pos + 22u <= dl; i++) {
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
        memset(g_row_buf, 0u, COLECO_FB_STRIDE);
        for (uint8_t x = 10u; x < 150u; x++) {
            uint8_t col = (ry == 0u || ry == 9u || x == 10u || x == 149u)
                        ? COL_WHITE : ((uint8_t)(x - 10u) < fill ? COL_CYAN : COL_CHARCOAL);
            row_set_px(g_row_buf, x, col);
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static uint8_t emunet_download_public_rom(uint8_t sel) {
    if (sel >= g_pub_count) return 0u;
    const pub_rom_t *rom = &g_pub_roms[sel];
    if (rom->size < 16ul || rom->size > UC16_FILE_MAX + 26ul) return 0u;

    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("DOWNLOADING .PRG:"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(76u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(98u, off, rom->size);
        uint16_t want = (rom->size - off > UC16_NET_CHUNK) ? UC16_NET_CHUNK : (uint16_t)(rom->size - off);
        uint8_t req[8];
        req[0] = EN_C_GET_ROM; req[1] = rom->idx;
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
                    if (off == 0ul) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* staged copy is being replaced */
                    UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                    crc = crc32_update(crc, d + 6u, n);
                    off += n; got = 1u; retries = 0u; break;
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    if ((~crc) != rom->crc32) return 0u;
    return load_prg_from_spiram(rom->size, rom->crc32, rom->name);
}

static void enter_game_display(void) {
    fb_fill_rows(0u, 192u, COL_BLACK);
    fb_draw_hud_bar();
    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_force_redraw = 1u;
    g_prev_joy0 = ReadJoypad(0);
}

static uint8_t net_begin_match(uint8_t seat) {
    /* Boot the shared program first: a match must never start (or set running) on a failed load */
    if (!load_prg_from_spiram(g_prog_size, g_prog_crc32, g_prog_name)) {
        emunet_leave_room();
        return 0u;
    }
    g_net_seat = seat;
    g_net_state = NET_PLAYING;
    g_net_exec_step = 0u; g_net_send_step = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_emu_running = 1u;
    enter_game_display();
    return 1u;
}

static uint8_t net_begin_spectate(void) {
    if (!load_prg_from_spiram(g_prog_size, g_prog_crc32, g_prog_name)) {
        emunet_leave_room();
        return 0u;
    }
    g_net_seat = 0xFEu;
    g_net_state = NET_SPECTATING;
    g_net_exec_step = 0u; g_net_send_step = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    g_emu_running = 1u;
    enter_game_display();
    return 1u;
}

static uint8_t emunet_host_room(void) {
    if (!g_prog_size || g_prog_size > UC16_FILE_MAX + 26ul || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING 2P ROOM.."), COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[21];
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_prog_size);
    wr_le32(req + 5u, g_prog_crc32);
    memset(req + 9u, 0, 12u);
    uint8_t nlen = (uint8_t)strlen(g_prog_name);
    if (nlen > 12u) nlen = 12u;
    memcpy(req + 9u, g_prog_name, nlen);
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
    strcpy_P(msg, PSTR("C16 ROOM #00"));
    msg[10] = (char)('0' + ((g_net_room / 10u) % 10u));
    msg[11] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 114u, COL_BLACK);
    fb_draw_text_row(54u, 8u, msg, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_prog_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(90u, 8u, PSTR("WAITING FOR P2..."), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(126u, 8u, PSTR("B:CANCEL"), COL_LTBLUE, COL_BLACK, 1u, 1u);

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
                uint16_t rlen = UC16_NET_CHUNK;
                if (roff < g_prog_size) {
                    if (roff + rlen > g_prog_size) rlen = (uint16_t)(g_prog_size - roff);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, roff);
                    UosSpiRead(1u, (uint16_t)roff, g_io_buf + 5u, rlen);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + rlen));
                    draw_progress_bar(108u, roff + rlen, g_prog_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                return net_begin_match(d[1]);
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
                g_net_room = d[2]; g_net_seat = d[3];
                if (d[3] == 0xFEu) is_spec = 1u;
                rsize = rd_le32(d + 4u); rcrc = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u); rname[12] = '\0';
                joined = 1u; break;
            }
        }
    }
    if (!joined || rsize < 16ul || rsize > UC16_FILE_MAX + 26ul) return 0u;

    uint8_t have_rom = 0u;
    if (g_prog_size == rsize && g_prog_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) {
            fb_draw_text_row(78u, 8u, PSTR("MATCH ON SD! LOAD.."), COL_GREEN, COL_BLACK, 1u, 1u);
            have_rom = load_prg_from_sd(match_name);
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
        fb_draw_text_row(58u, 8u, PSTR("RX .PRG FROM HOST:"), COL_YELLOW, COL_BLACK, 1u, 1u);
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
                    if (off == 0ul) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* staged copy is being replaced */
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
        g_prog_size = rsize; g_prog_crc32 = rcrc;
        strncpy(g_prog_name, rname, 12); g_prog_name[12] = '\0';
    }

    uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u };
    (void)emunet_send(rdy, 2u);
    fb_draw_text_row(116u, 8u, PSTR("READY! STARTING.."), COL_GREEN, COL_BLACK, 1u, 1u);
    for (uint8_t f = 0u; f < 180u; f++) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_MATCH_START) {
                return net_begin_match(d[1]);
            }
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_SPEC_START) {
                return net_begin_spectate();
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
 * 3-Tab Iconic Commodore 16 Charcoal/Silver/Rainbow Browser
 * ========================================================================= */
static void draw_c16_header(void) {
    /* Dark charcoal C16 chassis + silver nameplate + classic 5-band Commodore rainbow! */
    fb_fill_rows(0u, 22u, COL_CHARCOAL);
    fb_draw_text_row(4u, 6u, PSTR("COMMODORE 16"), COL_WHITE, COL_CHARCOAL, 1u, 1u);
    fb_fill_rows(22u, 1u, COL_RED);
    fb_fill_rows(23u, 1u, COL_ORANGE);
    fb_fill_rows(24u, 1u, COL_YELLOW);
    fb_fill_rows(25u, 1u, COL_GREEN);
    fb_fill_rows(26u, 2u, COL_CYAN);
}

static void draw_browser_ui(void) {
    draw_c16_header();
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
            fb_draw_text_row(66u, 8u, PSTR("NO .PRG FILES ON SD"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(86u, 8u, PSTR("PRESS R FOR PUBLIC"), COL_WHITE, COL_BLACK, 1u, 1u);
            fb_draw_text_row(106u, 8u, PSTR("START: BASIC V3.5"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_sd_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_sd_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_LILAC : COL_BLACK;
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
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC .PRGS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 7u) ? (uint8_t)(g_pub_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_pub_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_LILAC : COL_BLACK;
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
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN C16 ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST 2P ROOM"), COL_GREEN, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (row == g_room_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_LILAC : COL_BLACK;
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

    fb_fill_rows(160u, 1u, COL_LILAC);
    fb_fill_rows(161u, 31u, COL_CHARCOAL);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(161u, 4u, PSTR("A:JOIN X:HOST Y:REFR"), COL_GREEN, COL_CHARCOAL, 1u, 1u);
    } else {
        fb_draw_text_row(161u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_CHARCOAL, 1u, 1u);
    }
    fb_draw_text_row(177u, 4u, PSTR("7501 1.76MHZ TED7360"), COL_WHITE, COL_CHARCOAL, 1u, 1u);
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

static void run_sd_browser(void) {
    uint8_t saved_running = g_emu_running;
    if (g_net_state != NET_OFF) emunet_leave_room();
    g_emu_running = 0u;
    g_machine_lost = 0u;
    sd_scan_roms();
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
    if (!saved_running && g_sd_count == 0u) {
        browser_enter_tab(TAB_PUBLIC);
    } else {
        draw_browser_ui();
    }

    uint16_t prev = ReadJoypad(0);
    g_kb_nav_press = 0u; g_kb_menu_req = 0u;
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
        uint16_t now = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(now & (uint16_t)~prev);
        prev = now;
        if (g_kb_nav_press & 0x01u) pressed |= BTN_UP;
        if (g_kb_nav_press & 0x02u) pressed |= BTN_DOWN;
        if (g_kb_nav_press & 0x04u) pressed |= BTN_LEFT;
        if (g_kb_nav_press & 0x08u) pressed |= BTN_RIGHT;
        if (g_kb_nav_press & 0x10u) pressed |= BTN_A;
        g_kb_nav_press = 0u;
        if (g_kb_menu_req) { g_kb_menu_req = 0u; pressed |= BTN_B; }

        if (pressed & (BTN_SR | BTN_RIGHT)) { browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u)); continue; }
        if (pressed & (BTN_SL | BTN_LEFT))  { browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u)); continue; }

        if (g_menu_tab == TAB_SD) {
            if ((pressed & BTN_UP) && g_sd_count > 0u) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_sd_count > 0u) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_sd_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(46u, 114u, COL_BLACK);
                fb_draw_text_row(84u, 10u, PSTR("LOADING C16 .PRG.."), COL_YELLOW, COL_BLACK, 1u, 1u);
                if (load_prg_from_sd(g_sd_names[g_sd_sel])) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui(); continue;
                    }
                    enter_game_display(); return;
                }
                fb_draw_text_row(102u, 10u, PSTR("LOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            } else if ((pressed & BTN_START) && g_sd_count == 0u) {
                WaitVsync(1u); g_video_off = 1u;
                SetRenderingParameters(FIRST_RENDER_LINE, 0u);
                cp_clear_c16_ram();
                (void)cp_reset_c16_cpu();
                g_video_off = 0u;
                SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
                strcpy_P(g_prog_name, PSTR("BASIC V3.5"));
                g_emu_running = 1u; enter_game_display(); return;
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
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui(); continue;
                    }
                    enter_game_display(); return;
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
                if (!g_prog_size && g_sd_count > 0u) (void)load_prg_from_sd(g_sd_names[0]);
                if (g_prog_size && emunet_host_room()) return;
                fb_draw_text_row(120u, 8u, PSTR("LOAD A .PRG FIRST!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                fb_draw_text_row(120u, 8u, PSTR("JOIN FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & BTN_B) && saved_running && !g_machine_lost) {
            g_emu_running = 1u; enter_game_display(); return;
        }
    }
}

static uint8_t encode_c16_pad(uint16_t j) {
    uint8_t p = g_kb_pad_held;
    if (j & BTN_RIGHT)       p |= 0x01u;
    if (j & BTN_LEFT)        p |= 0x02u;
    if (j & BTN_UP)          p |= 0x04u;
    if (j & BTN_DOWN)        p |= 0x08u;
    if (j & (BTN_A | BTN_Y)) p |= 0x10u;
    if (j & BTN_B)           p |= 0x20u;
    if (j & BTN_SELECT)      p |= 0x40u;
    if (j & BTN_START)       p |= 0x80u;
    return p;
}

static void c16_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    coproc_cmd_cpu_step_t cs = { 0ul, 0u, 0u };
    (void)cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT);
}

static void c16_decode_batch_strips(const uint8_t *pl, uint16_t len,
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

static void c16_fire_next_frame(uint8_t pad1, uint8_t pad2) {
    uint8_t hio[20];
    memcpy(hio, g_c16_keys, 8u);
    hio[8]  = pad1;
    hio[9]  = pad2;
    hio[10] = (uint8_t)((g_force_redraw ? 1u : 0u) |
                        (g_net_state != NET_OFF ? 2u : 0u) |
                        (g_net_seat == 1u ? 4u : 0u));
    g_force_redraw = 0u;
    hio[11] = g_kb_ascii_ch;
    hio[12] = g_kb_ascii_seq;
    memset(hio + 13u, 0, 7u);
    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, C16_IO_VM_host_io,
                                C16_IO_VM_DATA_BYTES, hio, 20u, 0u);
    coproc_cmd_cpu_step_t cs = { C16_FRAME_CYC, C16_IO_VM_c16_status, 16u };
    (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_DEFER_RSP, &cs, sizeof(cs), 0u);
    g_async_inflight = 1u;
}

static void c16_vblank_exchange(uint8_t pad1, uint8_t pad2) {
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
        fs.max_bytes     = g_big_strip ? 544u : 256u;
        fs.flags         = has_force ? 0u : COPROC_FSYNC_AUTO_DIRTY;
        if (g_async_inflight) fs.flags |= COPROC_FSYNC_INCLUDE_ASYNC;
        if (abank && g_apu_ready) fs.flags |= COPROC_FSYNC_INCLUDE_AUDIO;
        if (has_force) memcpy(fs.dirty_mask, g_dirty_strips, 6u);

        uint8_t got_sync = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC);
        uint16_t plen = got_sync ? g_rx.hdr.length : 0u;
        if (got_sync) g_async_inflight = 0u;

        c16_fire_next_frame(pad1, pad2);

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)sizeof(rsp);
            if (rsp.async_bytes >= (uint16_t)(sizeof(coproc_rsp_cpu_result_t) + 2u) &&
                off + rsp.async_bytes <= plen) {
                uint8_t nm = pl[off + sizeof(coproc_rsp_cpu_result_t) + 1u];
                if (nm != g_ted_mode) { g_ted_mode = nm; fb_draw_hud_bar(); }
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
                c16_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                        rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    c16_drain_async();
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
    c16_fire_next_frame(pad1, pad2);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            c16_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                    rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void c16_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    c16_drain_async();
    if (!is_load) {
        uint8_t fst = 0u;
        g_snap_gen++;
        if (!cp_flash_slot_open(PSTR("UC16SNP1"), 65536ul, g_snap_gen, 0x10000ul, &g_snap_flash_off, &fst)) return;
    }
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_FLASH : COPROC_SNAP_OP_SAVE_FLASH;
    sn.slot_mask = (uint16_t)(1u << SLOT_VM_DATA);
    sn.flash_off = g_snap_flash_off;
    sn.max_bytes = 65536ul;
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) {
                    cp_flash_slot_commit(PSTR("UC16SNP1"), 65536ul, g_snap_gen);
                    g_snap_saved = 1u;
                } else {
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
    kb_init_ps2();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);

    fb_fill_rows(0u, 208u, COL_CHARCOAL);
    draw_c16_header();
    fb_draw_text_row(40u, 8u, PSTR("MOS 7501 + TED 7360"), COL_CYAN, COL_CHARCOAL, 1u, 1u);
    fb_draw_text_row(70u, 8u, PSTR("MOUNTING SD CARD..."), COL_YELLOW, COL_CHARCOAL, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_CHARCOAL, 1u, 1u);

    if (!uc16_coproc_init()) {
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
        kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (g_hud_toast_tmr && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            fb_draw_hud_bar();
        }

        if (((pressed0 & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR))) ||
            ((j0 & BTN_SELECT) && (pressed0 & (BTN_SL | BTN_SR)))) {
            c16_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        } else if ((pressed0 & BTN_X) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            c16_drain_async();
            run_sd_browser();
            continue;
        }

        uint8_t my_pad = encode_c16_pad(j0);
        uint8_t p1_pad = my_pad;
        uint8_t p2_pad = encode_c16_pad(ReadJoypad(1));

        if (g_net_state != NET_OFF) {
            c16_drain_async();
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

        c16_vblank_exchange(p1_pad, p2_pad);

    next_frame:;
    }
}
