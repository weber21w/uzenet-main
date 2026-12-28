/*
 * USPEC — Sinclair ZX Spectrum 16K/48K (1982) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (100% generic coprocessor primitives — ZERO Spectrum firmware hardcoding!):
 *   - Zilog Z80A @ 3.50 MHz (69,888 T-states/frame @ 50 Hz PAL, IM 1 48-T-state /INT pulse)
 *   - Full 16-bit Z80 I/O port hooks (COPROC_IO_HOOK_FLAG_Z80_IO, 0x0000..0xFFFF) in spec_io_vm.c:
 *       * ULA ($xxFE, A0==0): 8x5 keyboard matrix (A8..A15), BORDER color, 1-bit EAR Beeper
 *         via cycle-accurate COPROC_APU_W_PIN_EDGE (@ 3,500,000 Hz!)
 *       * Kempston Joystick ($001F): active-high R/L/D/U/Fire
 *       * AY-3-8912 3-ch PSG ($FFFD/$BFFD): 3x PULSE + 1x LFSR generic APU voices
 *       * ULA Video: 256x192 bitmap ($4000-$57FF) + 32x24 attributes ($5800-$5AFF) -> 160x192 4bpp
 *         (exact 32 cols x 5 px = 160 px, 15 authentic ZX Spectrum colors + FLASH!)
 *   - Automatic 48K RAM (Web/CUzeBox, 56 KiB arena) with graceful 24K RAM fallback (real ESP8266)
 *   - Auto-detects real 16 KiB 48.ROM on SD card, else Clean-Room Open Spectrum OS + $3D00 font
 *   - Supports .SPX (16K Interface 2 Cart), .SNA (48K Snapshot), and .TAP (Sinclair Tape CODE)
 *   - Full PS/2 / Web Keyboard (8x5 matrix) + SNES P1 (Kempston + Sinclair 1) & P2 (Sinclair 2)
 *   - 3-tab Browser ([SD] / [PUBLIC] / [NET2P]) on UzeNet platform "spec" with Host->Client ROM
 *     transfer and 2-player lockstep netplay!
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
#include "spec_io_vm_gen.h"
#include "spec_os_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match spec_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_LUT_5PX          2u
#define SLOT_RAM_HI           3u  /* 32 KiB (48K mode) or 8 KiB (24K ESP8266 mode) */

#define USPEC_FILE_MAX        50000ul /* fits full 49,179 B 48K .SNA snapshot in SPI-RAM Bank 1! */
#define USPEC_FLASH_OS        0x00000ul /* Pages 0..3: 16K 48.ROM (or Clean-Room OS + $3D00 font) */
#define USPEC_FLASH_CART      0x04000ul /* Pages 4..7: 16K .SPX Interface 2 Cartridge */

/* Browser Menu UI palette indices (USPEC_PAL_MENU) */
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

#define USPEC_RX_CAP     560u
#define USPEC_FRAME_CYC  69888ul /* 3.50 MHz / 50 Hz PAL VBlank */
#define USPEC_MAX_ROMS   15u     /* +1 virtual "<SPECTRUM BASIC>" entry */
#define USPEC_MAX_PUB    8u
#define USPEC_MAX_ROOMS  6u
#define USPEC_NET_CHUNK  192u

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

/* Emunet App Opcodes */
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
#define EN_S_SPEC_JOINED  0xADu
#define EN_S_STEP_INPUTS  0xB0u

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF        0u
#define NET_PLAYING    1u
#define NET_SPECTATING 2u

#define NET_STEP_FRAMES 2u
#define NET_LEAD_STEPS  2u
#define NET_RING_SIZE   8u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1USPEC001";

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[USPEC_RX_CAP];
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
static uint32_t     g_snap_flash_off = 0x08000ul;
static uint32_t     g_snap_gen = 1ul;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_os_flash_ready = 0u;
static uint16_t     g_os_flash_page = 0u;
static uint16_t     g_cart_flash_page = 4u;
static uint8_t      g_ram_kb = 48u;     /* 48 (56K arena) or 24 (30K ESP8266 arena) */
static uint8_t      g_has_sd_os = 0u;
static uint8_t      g_has_cart = 0u;    /* 1 = 16K .SPX mapped at $0000-$3FFF */
static uint8_t      g_keep_ram = 0u;    /* 1 = .SNA or .TAP preloaded RAM */
static uint8_t      g_init_border = 7u;
static uint16_t     g_init_pc = 0x0000u;
static uint16_t     g_init_sp = 0x7FFEu;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_machine_lost = 0u; /* a failed load tore down the old machine: no resume */
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];
static uint32_t     g_cart_size = 0ul;
static uint32_t     g_cart_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;

/* Authentic ZX Spectrum 8x5 Keyboard Matrix (8 half-rows, active-low bits 0..4) */
static uint8_t      g_kb_rows[8];
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_nav_press = 0u; /* bit0=U bit1=D bit2=L bit3=R bit4=ENT bit5=ESC */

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
static uint8_t    g_net_seat = 0u;
static uint8_t    g_net_room = 0u;
static pub_rom_t  g_pub_roms[USPEC_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[USPEC_MAX_ROOMS];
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
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

/* Petit FatFs + SD ROM list (index 0 is always virtual "<SPECTRUM BASIC>") */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[USPEC_MAX_ROMS][13];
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
                                     uint8_t no_ack) {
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
    for (uint16_t i = 0u; i < len; i++) cp_put(0, src[i]);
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
    req.crc32 = crc32;
    if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT) ||
        g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) {
        *out_off = fallback_off;
        *out_st = COPROC_FSLOT_ST_MISS;
        return 1u;
    }
    coproc_rsp_flash_slot_t rsp;
    memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
    if (rsp.status != COPROC_FSLOT_ST_HIT && rsp.status != COPROC_FSLOT_ST_MISS) return 0u;
    *out_off = rsp.flash_offset;
    *out_st = rsp.status;
    return 1u;
}

static void cp_flash_slot_commit(const char *tag_p, uint32_t byte_len, uint32_t crc32) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op = COPROC_FSLOT_OP_COMMIT;
    memcpy_P(req.tag, tag_p, 8u);
    req.byte_len = byte_len;
    req.crc32 = crc32;
    (void)cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n);

/* =========================================================================
 * PS/2 Set-2 Keyboard -> Authentic ZX Spectrum 8x5 Keyboard Matrix
 * ========================================================================= */
#define PS2_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS() asm volatile("lpm\n\t")

static void ps2_start(void) {
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
}

static uint8_t ps2_xfer(uint8_t cmd) {
    uint8_t data = 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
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

static void kb_clear_matrix(void) {
    for (uint8_t i = 0u; i < 8u; i++) g_kb_rows[i] = 0xFFu;
}

static void kb_init(void) {
    kb_clear_matrix();
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    ps2_start();
    (void)ps2_xfer(0x02u); /* KB_SEND_DEVICE_ID */
    for (uint8_t i = 0u; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer(0x01u); /* KB_SEND_END */
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    g_kb_ps2_present = (id == 0xCCu) ? 1u : 0u;
}

static void kb_set_key(uint8_t row, uint8_t bit_idx, uint8_t down) {
    if (row >= 8u || bit_idx >= 5u) return;
    uint8_t mask = (uint8_t)(1u << bit_idx);
    if (down) g_kb_rows[row] &= (uint8_t)~mask;
    else      g_kb_rows[row] |= mask;
}

/* Map PS/2 Set-2 scancode -> ZX Spectrum (row << 4 | bit), 0xFF = unmapped
 * Rows: 0=$FEFE(CS,Z,X,C,V), 1=$FDFE(A,S,D,F,G), 2=$FBFE(Q,W,E,R,T),
 *       3=$F7FE(1,2,3,4,5),  4=$EFFE(0,9,8,7,6), 5=$DFFE(P,O,I,U,Y),
 *       6=$BFFE(ENT,L,K,J,H),7=$7FFE(SPC,SS,M,N,B) */
static uint8_t ps2_to_spec_rb(uint8_t sc, uint8_t ext) {
    if (ext) {
        /* Arrow keys -> Spectrum Sinclair 1 / Cursor keys (5,6,7,8 -> mapped to 6/7/8/9) */
        if (sc == 0x75u) return (4u << 4) | 1u; /* Up -> 9 */
        if (sc == 0x72u) return (4u << 4) | 2u; /* Down -> 8 */
        if (sc == 0x6Bu) return (4u << 4) | 4u; /* Left -> 6 */
        if (sc == 0x74u) return (4u << 4) | 3u; /* Right -> 7 */
        if (sc == 0x14u) return (7u << 4) | 1u; /* R-Ctrl -> Symbol Shift */
        return 0xFFu;
    }
    switch (sc) {
        case 0x12u: case 0x59u: return (0u << 4) | 0u; /* Shift -> CAPS SHIFT */
        case 0x1Au: return (0u << 4) | 1u; /* Z */
        case 0x22u: return (0u << 4) | 2u; /* X */
        case 0x21u: return (0u << 4) | 3u; /* C */
        case 0x2Au: return (0u << 4) | 4u; /* V */

        case 0x1Cu: return (1u << 4) | 0u; /* A */
        case 0x1Bu: return (1u << 4) | 1u; /* S */
        case 0x23u: return (1u << 4) | 2u; /* D */
        case 0x2Bu: return (1u << 4) | 3u; /* F */
        case 0x34u: return (1u << 4) | 4u; /* G */

        case 0x15u: return (2u << 4) | 0u; /* Q */
        case 0x1Du: return (2u << 4) | 1u; /* W */
        case 0x24u: return (2u << 4) | 2u; /* E */
        case 0x2Du: return (2u << 4) | 3u; /* R */
        case 0x2Cu: return (2u << 4) | 4u; /* T */

        case 0x16u: return (3u << 4) | 0u; /* 1 */
        case 0x1Eu: return (3u << 4) | 1u; /* 2 */
        case 0x26u: return (3u << 4) | 2u; /* 3 */
        case 0x25u: return (3u << 4) | 3u; /* 4 */
        case 0x2Eu: return (3u << 4) | 4u; /* 5 */

        case 0x45u: return (4u << 4) | 0u; /* 0 */
        case 0x46u: return (4u << 4) | 1u; /* 9 */
        case 0x3Eu: return (4u << 4) | 2u; /* 8 */
        case 0x3Du: return (4u << 4) | 3u; /* 7 */
        case 0x36u: return (4u << 4) | 4u; /* 6 */

        case 0x4Du: return (5u << 4) | 0u; /* P */
        case 0x44u: return (5u << 4) | 1u; /* O */
        case 0x43u: return (5u << 4) | 2u; /* I */
        case 0x3Cu: return (5u << 4) | 3u; /* U */
        case 0x35u: return (5u << 4) | 4u; /* Y */

        case 0x5Au: return (6u << 4) | 0u; /* ENTER */
        case 0x4Bu: return (6u << 4) | 1u; /* L */
        case 0x42u: return (6u << 4) | 2u; /* K */
        case 0x3Bu: return (6u << 4) | 3u; /* J */
        case 0x33u: return (6u << 4) | 4u; /* H */

        case 0x29u: return (7u << 4) | 0u; /* SPACE */
        case 0x14u: return (7u << 4) | 1u; /* L-Ctrl -> SYMBOL SHIFT */
        case 0x3Au: return (7u << 4) | 2u; /* M */
        case 0x31u: return (7u << 4) | 3u; /* N */
        case 0x32u: return (7u << 4) | 4u; /* B */
        default: return 0xFFu;
    }
}

static void kb_poll_ps2(void) {
    if (!g_kb_ps2_present) return;
    for (uint8_t limit = 0u; limit < 12u; limit++) {
        ps2_start();
        uint8_t sc = ps2_xfer(0x00u);
        (void)ps2_xfer(0x01u);
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        if (sc == 0u || sc == 0xFFu) break;
        if (sc == 0xF0u) { g_kb_is_up = 1u; continue; }
        if (sc == 0xE0u) { g_kb_is_ext = 1u; continue; }
        uint8_t down = g_kb_is_up ? 0u : 1u;
        uint8_t ext = g_kb_is_ext;
        g_kb_is_up = 0u;
        g_kb_is_ext = 0u;

        if (!ext && (sc == 0x07u || sc == 0x0Du)) { /* F12 or Tab -> Menu */
            if (down) g_kb_menu_req = 1u;
            continue;
        }
        if (down) {
            if (ext && sc == 0x75u)  g_kb_nav_press |= 0x01u;
            if (ext && sc == 0x72u)  g_kb_nav_press |= 0x02u;
            if (ext && sc == 0x6Bu)  g_kb_nav_press |= 0x04u;
            if (ext && sc == 0x74u)  g_kb_nav_press |= 0x08u;
            if (!ext && sc == 0x5Au) g_kb_nav_press |= 0x10u;
            if (!ext && sc == 0x76u) g_kb_nav_press |= 0x20u;
        }
        if (!ext && sc == 0x66u) {
            /* Backspace -> CAPS SHIFT + 0 (Spectrum DELETE!) */
            kb_set_key(0u, 0u, down);
            kb_set_key(4u, 0u, down);
            continue;
        }
        uint8_t rb = ps2_to_spec_rb(sc, ext);
        if (rb != 0xFFu) kb_set_key((uint8_t)(rb >> 4), (uint8_t)(rb & 0x0Fu), down);
    }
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
    uint8_t c_line, c_bg, c_tag, c_txt, c_act;
    if (!g_emu_running) {
        c_line = COL_CYAN; c_bg = COL_BLUE; c_tag = COL_YELLOW; c_txt = COL_WHITE; c_act = COL_GREEN;
    } else {
        /* Indices in USPEC_PAL_SPEC: 13=BrightCyan, 1=Blue, 14=BrightYellow, 15=BrightWhite, 12=BrightGreen */
        c_line = 13u; c_bg = 1u; c_tag = 14u; c_txt = 15u; c_act = 12u;
    }
    fb_fill_rows(192u, 1u, c_line);
    fb_fill_rows(193u, 15u, c_bg);
    char line[27];
    memset(line, ' ', 26);
    line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        memcpy_P(line + 0, g_net_seat ? PSTR("P2  ") : PSTR("P1  "), 4);
    } else if (g_net_state == NET_SPECTATING) {
        memcpy_P(line + 0, PSTR("SPC "), 4);
    } else {
        memcpy_P(line + 0, PSTR("ZX48"), 4);
    }
    if (g_emu_running && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[5 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 5, PSTR("READY"), 5);
    }
    if (g_hud_toast == 1u)      memcpy_P(line + 18, PSTR("SAVED!  "), 8);
    else if (g_hud_toast == 2u) memcpy_P(line + 18, PSTR("LOADED! "), 8);
    else memcpy_P(line + 18, (g_net_state != NET_OFF) ? PSTR("SEL:EXIT") : PSTR("SEL:MENU"), 8);

    uint8_t pair_bg = (uint8_t)((c_bg << 4) | c_bg);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? c_tag : (ci >= 18u ? c_act : c_txt);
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
    PORTD |= _BV(PD6);
    PORTA |= _BV(PA4);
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
 * Coprocessor Audio Callback (15,734 Hz FAST16 ADPCM4 -> HSync Mixer)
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
    while (out < samples) dst[out++] = 128u;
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
 * Generic Coprocessor Init & ZX Spectrum Machine Wiring
 * ========================================================================= */
static uint8_t cp_upload_os_and_luts(void) {
    /* 1. Allocate SLOT_VM_DATA (16 KiB Spectrum low RAM + ULA VM state = 17,408 B) */
    memset(g_io_buf, 0, 16u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, 0u,
                               SPEC_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 2. Upload SLOT_VM_CODE (spec_io_vm.c) */
    for (uint16_t off = 0u; off < SPEC_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (SPEC_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(SPEC_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, spec_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   SPEC_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 3. Generate & upload 8px->5px LUT (SLOT_LUT_5PX = 256 B; 32 cols x 5 px = 160 px exact!) */
    for (uint16_t i = 0u; i < 256u; i++) {
        uint8_t m = 0u;
        if (i & 0x80u) m |= 0x80u;
        if (i & 0x40u) m |= 0x40u;
        if (i & 0x10u) m |= 0x20u;
        if (i & 0x08u) m |= 0x10u;
        if (i & 0x02u) m |= 0x08u;
        g_io_buf[i] = m;
    }
    if (!cp_arena_upload_chunk(SLOT_LUT_5PX, COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;

    /* 4. Allocate SLOT_RAM_HI (32 KiB in 48K mode, or 8 KiB in 24K ESP8266 mode!) */
    memset(g_io_buf, 0, 4u);
    uint16_t hi_bytes = (g_ram_kb >= 48u) ? 32768u : 8192u;
    if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW, 0u, hi_bytes, g_io_buf, 4u, 0u)) return 0u;

    /* 5. Load real 16 KiB 48.ROM from SD if present, else Clean-Room OS + $3D00 font
     *    via firmware-managed COPROC_CMD_FLASH_SLOT (cached across reboots!) */
    if (!g_os_flash_ready) {
        g_has_sd_os = 0u;
        uint8_t sd_os_ok = (g_sd_ok && sd_open_safe("48.ROM") == FR_OK && g_fs.fsize == 16384ul) ? 1u : 0u;
        uint32_t ocrc = 0xFFFFFFFFul;
        if (sd_os_ok) {
            for (uint32_t off = 0ul; off < 16384ul; off += 256ul) {
                UINT br = 0u;
                if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) return 0u;
                UosSpiWrite(1u, (uint16_t)off, g_io_buf, 256u);
                ocrc = crc32_update(ocrc, g_io_buf, 256u);
            }
            g_has_sd_os = 1u;
        } else {
            for (uint32_t off = 0ul; off < 16384ul; off += 256ul) {
                if (off < 4096ul) {
                    memcpy_P(g_io_buf, spec_os_rom + off, 256u);
                } else if (off >= 0x3D00ul && off < 0x4000ul) {
                    memcpy_P(g_io_buf, spec_font8 + (off - 0x3D00ul), 256u);
                } else {
                    memset(g_io_buf, 0xFF, 256u);
                }
                ocrc = crc32_update(ocrc, g_io_buf, 256u);
            }
        }
        uint32_t fbase = USPEC_FLASH_OS;
        uint8_t fst = COPROC_FSLOT_ST_MISS;
        if (!cp_flash_slot_open(PSTR("USPECOS1"), 16384ul, ~ocrc, USPEC_FLASH_OS, &fbase, &fst)) return 0u;
        if (fst == COPROC_FSLOT_ST_MISS) {
            for (uint32_t off = 0ul; off < 16384ul; off += 256ul) {
                if (sd_os_ok) {
                    UosSpiRead(1u, (uint16_t)off, g_io_buf, 256u);
                } else if (off < 4096ul) {
                    memcpy_P(g_io_buf, spec_os_rom + off, 256u);
                } else if (off >= 0x3D00ul && off < 0x4000ul) {
                    memcpy_P(g_io_buf, spec_font8 + (off - 0x3D00ul), 256u);
                } else {
                    memset(g_io_buf, 0xFF, 256u);
                }
                if (!cp_flash_write_chunk(fbase + off, g_io_buf, 256u)) return 0u;
            }
            cp_flash_slot_commit(PSTR("USPECOS1"), 16384ul, ~ocrc);
        }
        g_os_flash_page = (uint16_t)(fbase >> 12);
        g_os_flash_ready = 1u;
    }
    return 1u;
}

static void spec_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    (void)cp_send_cmd(COPROC_CMD_ASYNC_POLL, 0, 0u, COPROC_RSP_CPU_RESULT);
}

static uint8_t cp_reset_uspec_cpu(void) {
    spec_drain_async();
    g_snap_saved = 0u;
    g_big_strip = 0u;
    /* 1. Configure Z80 16 x 4 KiB CPU_MEM_MAP */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF: 16 KiB ROM (either Interface 2 .SPX cart or Spectrum OS ROM) */
        uint16_t rom_base = g_has_cart ? g_cart_flash_page : g_os_flash_page;
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[p].kind     = COPROC_MAP_FLASH_RO;
            mm.r[p].slot_off = (uint16_t)(rom_base + p);
        }
        /* $4000-$7FFF: 16 KiB Low RAM (screen + attrs + sysvars) in SLOT_VM_DATA */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[4u + p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[4u + p].slot_id  = SLOT_VM_DATA;
            mm.r[4u + p].slot_off = (uint16_t)(SPEC_IO_VM_spec_ram + (uint16_t)p * 4096u);
        }
        /* $8000-$FFFF (48K) or $8000-$9FFF (24K ESP8266): Upper RAM in SLOT_RAM_HI */
        uint8_t hi_pages = (g_ram_kb >= 48u) ? 8u : 2u;
        for (uint8_t p = 0u; p < hi_pages; p++) {
            mm.r[8u + p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[8u + p].slot_id  = SLOT_RAM_HI;
            mm.r[8u + p].slot_off = (uint16_t)p * 4096u;
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 2. Seed host_io[9..10] (keep_ram_on_init | init_border) BEFORE VM INIT_TICK */
    {
        uint8_t cfg[2] = { (uint8_t)(g_keep_ram ? 2u : 0u), g_init_border };
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                   (uint16_t)(SPEC_IO_VM_host_io + 9u),
                                   SPEC_IO_VM_DATA_BYTES, cfg, 2u, 0u)) return 0u;
    }

    /* 3. Reset generic Zilog Z80A core FIRST */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_Z80;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = g_init_pc;
        cc.init_sp  = g_init_sp;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* 4. Reset 3.50 MHz 1-bit ULA Beeper pin stream (init_cycle=0 matches reset Z80 cycles!) */
    if (g_apu_ready) {
        coproc_apu_op_pin_cfg_t pc;
        pc.op         = COPROC_APU_W_PIN_CFG;
        pc.flags      = COPROC_APU_PIN_ENABLE | COPROC_APU_PIN_FILT_EN | COPROC_APU_PIN_AUTO_CPU_CYC;
        pc.vol        = 210u;
        pc.pan        = 0;
        pc.cpu_hz     = 3500000ul;
        pc.init_cycle = 0ul;
        (void)cp_send_cmd(COPROC_CMD_APU_WRITE, &pc, sizeof(pc), COPROC_RSP_ACK);
    }

    /* 5. Install 16-bit Z80 I/O port vmcc IO_HOOK_VM AFTER CPU_CONFIG so INIT_TICK stays armed! */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_Z80_IO | COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x0000u;
        ih.io_hi      = 0xFFFFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = SPEC_IO_VM_ENTRY_main;
        ih.stack_top  = SPEC_IO_VM_STACK_TOP;
        ih.mbox_off   = SPEC_IO_VM_mbox;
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


static uint8_t uspec_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, USPEC_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 56u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_ram_kb = (pong.arena_cap >= 57344ul) ? 48u : 24u;


    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = 192u;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    /* Configure 4 generic APU voices (AY-3-8912 3x PULSE + 1x LFSR) + 1-bit ULA Beeper pin stream */
    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u;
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

    if (!cp_upload_os_and_luts()) { g_init_err = 6u; goto fail; }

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
 * Bitwise CRC32 + Unified .SPX / .SNA / .TAP / BASIC Loader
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

/* A load failed after ARENA_RESET / SPI overwrite: the old machine and its staged
 * cart mirror are gone, so it must not be resumed or hosted. */
static void load_failed_cleanup(void) {
    g_emu_running = 0u;
    g_machine_lost = 1u;
    g_cart_size = 0ul;
    g_cart_crc32 = 0ul;
}

static uint8_t load_basic_only(void) {
    if (!g_cp_ready) return 0u;
    spec_drain_async();
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;

    g_has_cart = 0u;
    g_keep_ram = 0u;
    g_init_pc = 0x0000u;
    g_init_sp = 0x7FFEu;
    g_init_border = 7u;
    g_cart_size = 0ul;
    g_cart_crc32 = 0ul;
    uint8_t ok = cp_reset_uspec_cpu();
    if (ok) {
        strcpy_P(g_cart_name, PSTR("ZX BASIC"));
        g_emu_running = 1u;
        g_machine_lost = 0u;
    } else {
        load_failed_cleanup();
    }
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

/* Upload a byte range from SPI-RAM Bank 1 into Spectrum RAM ($4000-$FFFF) */
static uint8_t upload_spec_ram_from_spiram(uint16_t zaddr, uint16_t spi_off, uint32_t len) {
    uint32_t done = 0ul;
    uint32_t max_addr = (g_ram_kb >= 48u) ? 0x10000ul : 0xA000ul;
    uint16_t hi_total = (g_ram_kb >= 48u) ? 32768u : 8192u;
    while (done < len) {
        uint32_t cur = (uint32_t)zaddr + done;
        if (cur >= max_addr) break;
        uint16_t n = (len - done > 256ul) ? 256u : (uint16_t)(len - done);
        if (cur < 0x8000ul && cur + n > 0x8000ul) n = (uint16_t)(0x8000ul - cur);
        if (cur + n > max_addr) n = (uint16_t)(max_addr - cur);
        UosSpiRead(1u, (uint16_t)(spi_off + done), g_io_buf, n);
        if (cur >= 0x4000ul && cur < 0x8000ul) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                       (uint16_t)(SPEC_IO_VM_spec_ram + (cur - 0x4000ul)),
                                       SPEC_IO_VM_DATA_BYTES, g_io_buf, n, 0u)) return 0u;
        } else if (cur >= 0x8000ul) {
            if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW,
                                       (uint16_t)(cur - 0x8000ul),
                                       hi_total, g_io_buf, n, 0u)) return 0u;
        }
        done += n;
    }
    return 1u;
}

static uint8_t load_file_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 32ul || fsize > USPEC_FILE_MAX) return 0u;
    spec_drain_async();
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;

    const char *dot = strrchr(fname, '.');
    uint8_t is_sna = (dot && strcmp_P(dot, PSTR(".SNA")) == 0 && fsize == 49179ul) ? 1u : 0u;
    uint8_t is_tap = (dot && strcmp_P(dot, PSTR(".TAP")) == 0) ? 1u : 0u;

    /* Reset arena so CPU_MEM_MAP flash cache invalidates cleanly */
    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) goto done;
    if (!cp_upload_os_and_luts()) goto done;

    if (is_sna) {
        if (g_ram_kb < 48u) goto done; /* .SNA requires 48K RAM */
        uint8_t hdr[27];
        UosSpiRead(1u, 0u, hdr, 27u);
        if (!upload_spec_ram_from_spiram(0x4000u, 27u, 49152ul)) goto done;
        /* Read return PC from stack [SP] (standard 48K .SNA convention!) */
        uint16_t sp = rd_le16(hdr + 23u);
        uint8_t pcb[2] = { 0u, 0u };
        if (sp >= 0x4000u && sp <= 0xFFFEu) {
            UosSpiRead(1u, (uint16_t)(27u + (sp - 0x4000u)), pcb, 2u);
        }
        g_has_cart    = 0u;
        g_keep_ram    = 1u;
        g_init_border = (uint8_t)(hdr[26] & 7u);
        g_init_pc     = rd_le16(pcb);
        g_init_sp     = (uint16_t)(sp + 2u);
    } else if (is_tap) {
        /* Parse Sinclair .TAP blocks: find CODE header (type 3) + following data block */
        uint32_t pos = 0ul;
        uint16_t code_addr = 0x8000u;
        uint8_t  loaded = 0u;
        while (pos + 2ul <= fsize) {
            uint8_t lb[2];
            UosSpiRead(1u, (uint16_t)pos, lb, 2u);
            uint16_t blen = rd_le16(lb);
            pos += 2ul;
            if (blen < 2u || pos + blen > fsize) break;
            uint8_t bh[19];
            uint16_t peek = (blen < 19u) ? blen : 19u;
            UosSpiRead(1u, (uint16_t)pos, bh, peek);
            if (bh[0] == 0x00u && blen == 19u && bh[1] == 0x03u) {
                code_addr = rd_le16(bh + 14u);
            } else if (bh[0] == 0xFFu && blen > 2u) {
                uint16_t dlen = (uint16_t)(blen - 2u);
                if (!upload_spec_ram_from_spiram(code_addr, (uint16_t)(pos + 1u), dlen)) goto done;
                loaded = 1u;
            }
            pos += blen;
        }
        if (!loaded) goto done;
        g_has_cart    = 0u;
        g_keep_ram    = 1u;
        g_init_border = 0u;
        g_init_pc     = code_addr;
        g_init_sp     = (g_ram_kb >= 48u) ? 0xFF00u : 0x7FFEu;
    } else {
        /* 16 KiB Interface 2 Cartridge (.SPX) -> COPROC_CMD_FLASH_SLOT */
        uint32_t lim = (fsize > 16384ul) ? 16384ul : fsize;
        uint32_t fbase = USPEC_FLASH_CART;
        uint8_t fst = COPROC_FSLOT_ST_MISS;
        if (!cp_flash_slot_open(PSTR("USPECRT1"), 16384ul, fcrc, USPEC_FLASH_CART, &fbase, &fst)) goto done;
        if (fst == COPROC_FSLOT_ST_MISS) {
            for (uint32_t off = 0ul; off < 16384ul; off += 256ul) {
                uint16_t n = 256u;
                if (off < lim) {
                    uint16_t avail = (lim - off > 256ul) ? 256u : (uint16_t)(lim - off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf, avail);
                    if (avail < n) memset(g_io_buf + avail, 0xFF, (size_t)(n - avail));
                } else {
                    memset(g_io_buf, 0xFF, n);
                }
                if (!cp_flash_write_chunk(fbase + off, g_io_buf, n)) goto done;
            }
            cp_flash_slot_commit(PSTR("USPECRT1"), 16384ul, fcrc);
        }
        g_cart_flash_page = (uint16_t)(fbase >> 12);
        g_has_cart    = 1u;
        g_keep_ram    = 0u;
        g_init_border = 0u;
        g_init_pc     = 0x0000u;
        g_init_sp     = 0x7FFEu;
    }

    if (cp_reset_uspec_cpu()) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size = fsize;
        g_cart_crc32 = fcrc;
        g_emu_running = 1u;
        g_machine_lost = 0u;
        ok = 1u;
    }

done:
    if (!ok) load_failed_cleanup(); /* ARENA_RESET is the first step: any failure tears it down */
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_file_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    if (sd_open_safe(fname) != FR_OK) return 0u;
    if (g_fs.fsize < 32ul || g_fs.fsize > USPEC_FILE_MAX) return 0u;

    UINT br = 0u;
    uint32_t total = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    while (total < USPEC_FILE_MAX) {
        if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
        if (total + br > USPEC_FILE_MAX) br = (UINT)(USPEC_FILE_MAX - total);
        UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }
    if (total < 32ul) { if (total) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } return 0u; } /* mirror overwritten */
    return load_file_from_spiram(total, ~crc, fname);
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 32ul || want_size > USPEC_FILE_MAX) return 0u;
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
 * SD File Scanner (strictly .SPX / .SNA / .TAP — hides unrelated .BIN/.ROM!)
 * ========================================================================= */
static uint8_t is_spectrum_file(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".SPX")) == 0 ||
            strcmp_P(dot, PSTR(".SNA")) == 0 ||
            strcmp_P(dot, PSTR(".TAP")) == 0) ? 1u : 0u;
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
    while (g_sd_count < USPEC_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_spectrum_file(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "spec")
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
    if (g_net_conn && (g_net_room || g_net_state != NET_OFF)) {
        uint8_t pkt = EN_C_LEAVE_ROOM;
        (void)emunet_send(&pkt, 1u);
    }
    g_net_state = NET_OFF;
    g_net_room  = 0u;
    g_net_seat  = 0u;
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

    /* Send HELLO "spec" */
    uint8_t hello[6] = { EN_C_HELLO, 4u, 's', 'p', 'e', 'c' };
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
    while (g_pub_count < USPEC_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u;
        uint8_t total = 0u, page_cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    uint8_t cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < USPEC_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx   = d[pos];
                        e->size  = rd_le32(d + pos + 1u);
                        e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u);
                        e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    page_cnt = cnt;
                    start = (uint8_t)(start + cnt);
                    got = 1u;
                    break;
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
                for (uint8_t i = 0u; i < cnt && g_room_count < USPEC_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    uint8_t pbyte = d[pos + 1u];
                    r->id      = d[pos];
                    r->players = (uint8_t)(pbyte & 0x7Fu);
                    r->started = (pbyte & 0x80u) ? 1u : 0u;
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
    if (rom->size < 32ul || rom->size > USPEC_FILE_MAX) return 0u;

    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > USPEC_NET_CHUNK) ? USPEC_NET_CHUNK : (uint16_t)(rom->size - off);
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
                    g_cart_size = 0ul; g_cart_crc32 = 0ul; /* staged mirror is being overwritten */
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
    return load_file_from_spiram(rom->size, rom->crc32, rom->name);
}

static void net_begin_match(uint8_t seat) {
    g_net_seat = seat;
    g_net_state = (seat == 0xFFu) ? NET_SPECTATING : NET_PLAYING;
    g_net_exec_step = 0u;
    g_net_send_step = 0u;
    g_net_subframe = 0u;
    g_net_p1_j = 0u;
    g_net_p2_j = 0u;
    g_net_accum_j = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    kb_clear_matrix();
    /* Cold-reset Z80/ULA identically on both consoles */
    (void)cp_reset_uspec_cpu();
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
    uspec_video_set_palette(USPEC_PAL_SPEC);
    fb_fill_rows(0u, 192u, 0u);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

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
    fb_draw_text_row(130u, 8u, PSTR("B:CANCEL"), COL_LGRAY, COL_BLACK, 1u, 1u);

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
                    uint16_t n = (g_cart_size - off > USPEC_NET_CHUNK) ? USPEC_NET_CHUNK : (uint16_t)(g_cart_size - off);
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

static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count || !emunet_connect()) return 0u;
    uint8_t rid = g_rooms[list_pos].id;
    uint8_t spectate = g_rooms[list_pos].started;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u,
                     spectate ? PSTR("SPECTATING ROOM...") : PSTR("JOINING ROOM..."),
                     COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[2] = { spectate ? EN_C_SPECTATE : EN_C_JOIN_ROOM, rid };
    (void)emunet_send(req, 2u);

    uint8_t joined = 0u;
    uint32_t rsize = 0ul, rcrc = 0ul;
    char rname[13];
    for (uint8_t f = 0u; f < 90u && !joined; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (!spectate && rsp.ev_type == 0x03u && dl >= 24u && d[0] == EN_S_ROOM_JOINED) {
                if (d[1] != 0u) return 0u;
                g_net_room = d[2];
                g_net_seat = d[3];
                rsize = rd_le32(d + 4u);
                rcrc  = rd_le32(d + 8u);
                memcpy(rname, d + 12u, 12u);
                rname[12] = '\0';
                joined = 1u;
                break;
            }
            if (spectate && rsp.ev_type == 0x03u && dl >= 25u && d[0] == EN_S_SPEC_JOINED) {
                if (d[1] != 0u) return 0u;
                g_net_room = d[2];
                g_net_seat = 0xFFu;
                rsize = rd_le32(d + 3u);
                rcrc  = rd_le32(d + 7u);
                memcpy(rname, d + 11u, 12u);
                rname[12] = '\0';
                joined = 1u;
                break;
            }
        }
    }
    if (!joined || rsize < 32ul || rsize > USPEC_FILE_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_cart_size == rsize && g_cart_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) {
            fb_draw_text_row(78u, 8u, PSTR("MATCH ON SD! LOAD.."), COL_GREEN, COL_BLACK, 1u, 1u);
            have_rom = load_file_from_sd(match_name);
        }
    }

    if (spectate) {
        if (!have_rom) {
            if (g_pub_count == 0u) (void)emunet_fetch_roms();
            for (uint8_t i = 0u; i < g_pub_count; i++) {
                if (g_pub_roms[i].size == rsize && g_pub_roms[i].crc32 == rcrc) {
                    have_rom = emunet_download_public_rom(i);
                    break;
                }
            }
        }
        if (!have_rom) { emunet_leave_room(); return 0u; }
        net_begin_match(0xFFu);
        return 1u;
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
                    g_cart_size = 0ul; g_cart_crc32 = 0ul; /* staged mirror is being overwritten */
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
        if ((~crc) != rcrc || !load_file_from_spiram(rsize, rcrc, rname)) {
            emunet_leave_room();
            return 0u;
        }
    }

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
            if (rsp.ev_type == 0x03u && dl >= 1u && d[0] == EN_S_PEER_LEFT) {
                emunet_leave_room(); return 0u;
            }
        }
    }
    emunet_leave_room();
    return 0u;
}

/* =========================================================================
 * 3-Tab Browser UI ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    /* Iconic Sinclair ZX Spectrum Red / Yellow / Green / Cyan rainbow stripe! */
    fb_fill_rows(0u,  6u, COL_BLACK);
    fb_fill_rows(6u,  2u, COL_RED);
    fb_fill_rows(8u,  2u, COL_YELLOW);
    fb_fill_rows(10u, 2u, COL_GREEN);
    fb_fill_rows(12u, 2u, COL_CYAN);
    fb_fill_rows(14u, 15u, COL_BLACK);
    fb_draw_text_row(14u, 6u, PSTR("USPEC ZX SPECTRUM"), COL_WHITE, COL_BLACK, 1u, 1u);
    fb_fill_rows(29u, 1u, COL_CYAN);
    fb_fill_rows(30u, 15u, COL_BLACK);

    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[SD]   ") : PSTR(" SD    "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P]")  : PSTR(" NET2P "), 7);
    fb_draw_text_row(31u, 4u, tabs, COL_CYAN, COL_BLACK, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_RED);

    fb_fill_rows(46u, 108u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        uint8_t total_items = (uint8_t)(g_sd_count + 1u); /* item 0 = <SPECTRUM BASIC> */
        uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t idx = (uint8_t)(first + row);
            if (idx >= total_items) break;
            uint8_t y = (uint8_t)(48u + row * 15u);
            uint8_t sel = (idx == g_sd_sel);
            uint8_t fg = sel ? COL_YELLOW : (idx == 0u ? COL_CYAN : COL_WHITE);
            uint8_t bg = sel ? COL_BLUE : COL_BLACK;
            char line[24];
            line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u) {
                strcpy_P(line + 2, PSTR("<SPECTRUM BASIC>"));
            } else {
                strncpy(line + 2, g_sd_names[idx - 1u], 12);
                line[14] = '\0';
            }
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
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_LGRAY, COL_BLACK, 1u, 1u);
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
                    memcpy_P(line + 18, PSTR("LIVE"), 4);
                } else {
                    line[18] = (char)('0' + g_rooms[row].players);
                    line[19] = '/'; line[20] = '2';
                }
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    }

    fb_fill_rows(154u, 1u, COL_RED);
    fb_fill_rows(155u, 37u, COL_BLACK);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(157u, 4u, PSTR("A:JOIN X:HOST Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
    } else {
        fb_draw_text_row(157u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_BLACK, 1u, 1u);
    }
    char info[27];
    memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  (g_ram_kb >= 48u) ? PSTR("Z80A 48K ") : PSTR("Z80A 24K "), 9);
    memcpy_P(info + 9,  g_has_sd_os ? PSTR("ROM:SD ") : PSTR("OPEN   "), 7);
    memcpy_P(info + 17, g_net_conn ? PSTR("NET:OK") : PSTR("L/R:TB"), 6);
    fb_draw_text_row(173u, 4u, info, COL_LGRAY, COL_BLACK, 0u, 1u);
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
    spec_drain_async();
    uspec_video_set_palette(USPEC_PAL_MENU);
    uint8_t saved_running = g_emu_running;
    if (g_net_state != NET_OFF) {
        emunet_leave_room();
    }
    g_emu_running = 0u; /* mute audio during browser */
    sd_scan_roms();
    uint8_t total_items = (uint8_t)(g_sd_count + 1u);
    if (g_sd_sel >= total_items) g_sd_sel = 0u;
    if (!saved_running && g_sd_count == 0u) {
        browser_enter_tab(TAB_PUBLIC);
    } else {
        draw_browser_ui();
    }

    uint16_t prev = ReadJoypad(0);
    g_kb_nav_press = 0u;
    g_kb_menu_req = 0u;
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        kb_poll_ps2();
        uint16_t now = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(now & (uint16_t)~prev);
        prev = now;
        if (g_kb_nav_press & 0x01u) pressed |= BTN_UP;
        if (g_kb_nav_press & 0x02u) pressed |= BTN_DOWN;
        if (g_kb_nav_press & 0x04u) pressed |= BTN_LEFT;
        if (g_kb_nav_press & 0x08u) pressed |= BTN_RIGHT;
        if (g_kb_nav_press & 0x10u) pressed |= BTN_A;
        if (g_kb_nav_press & 0x20u) pressed |= BTN_B;
        g_kb_nav_press = 0u;
        if (g_kb_menu_req) { g_kb_menu_req = 0u; pressed |= BTN_B; }

        if (pressed & (BTN_SR | BTN_RIGHT)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u));
            continue;
        }
        if (pressed & (BTN_SL | BTN_LEFT)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u));
            continue;
        }

        if (g_menu_tab == TAB_SD) {
            if (pressed & BTN_UP) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(total_items - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if (pressed & BTN_DOWN) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % total_items);
                draw_browser_ui();
            } else if (pressed & (BTN_A | BTN_START | BTN_X)) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(46u, 108u, COL_BLACK);
                uint8_t ok;
                if (g_sd_sel == 0u) {
                    fb_draw_text_row(84u, 10u, PSTR("BOOTING ZX BASIC..."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_basic_only();
                    host_after = 0u;
                } else {
                    fb_draw_text_row(84u, 10u, PSTR("LOADING SPECTRUM..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                    ok = load_file_from_sd(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    uspec_video_set_palette(USPEC_PAL_SPEC);
                    fb_fill_rows(0u, 192u, 0u);
                    fb_draw_hud_bar();
                    kb_clear_matrix();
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
                    uspec_video_set_palette(USPEC_PAL_SPEC);
                    fb_fill_rows(0u, 192u, 0u);
                    fb_draw_hud_bar();
                    kb_clear_matrix();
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
                if (!g_cart_size && g_sd_count > 0u) (void)load_file_from_sd(g_sd_names[0]);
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

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && !g_machine_lost) {
            g_emu_running = 1u;
            uspec_video_set_palette(USPEC_PAL_SPEC);
            fb_fill_rows(0u, 192u, 0u);
            fb_draw_hud_bar();
            uint8_t cfg = 1u;
            (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                        (uint16_t)(SPEC_IO_VM_host_io + 9u),
                                        SPEC_IO_VM_DATA_BYTES, &cfg, 1u, 1u);
            memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
            g_prev_joy0 = ReadJoypad(0);
            return;
        }
    }
}

/* =========================================================================
 * Encode ZX Spectrum 8x5 Keyboard + Kempston + Sinclair 1/2 -> VM host_io[16]
 * ========================================================================= */
static void encode_uspec_host_io(uint16_t j0, uint16_t j1, uint8_t out[16]) {
    memset(out, 0, 16u);
    if (g_net_state != NET_OFF) {
        for (uint8_t i = 0u; i < 8u; i++) out[i] = 0xFFu;
    } else {
        for (uint8_t i = 0u; i < 8u; i++) out[i] = g_kb_rows[i];
    }

    /* Kempston Joystick ($1F, active-high: bit0=R, 1=L, 2=D, 3=U, 4=Fire) */
    uint8_t kemp = 0u;
    if (j0 & BTN_RIGHT) kemp |= 0x01u;
    if (j0 & BTN_LEFT)  kemp |= 0x02u;
    if (j0 & BTN_DOWN)  kemp |= 0x04u;
    if (j0 & BTN_UP)    kemp |= 0x08u;
    if (j0 & (BTN_A | BTN_B | BTN_Y)) kemp |= 0x10u;
    out[8] = kemp;

    /* Sinclair Interface 2 Port 1 (Row 4 $EFFE: bit0=0(F), bit1=9(U), bit2=8(D), bit3=7(R), bit4=6(L)) */
    if (j0 & (BTN_A | BTN_B | BTN_Y)) out[4] &= (uint8_t)~0x01u;
    if (j0 & BTN_UP)                  out[4] &= (uint8_t)~0x02u;
    if (j0 & BTN_DOWN)                out[4] &= (uint8_t)~0x04u;
    if (j0 & BTN_RIGHT)               out[4] &= (uint8_t)~0x08u;
    if (j0 & BTN_LEFT)                out[4] &= (uint8_t)~0x10u;

    /* Sinclair Interface 2 Port 2 (Row 3 $F7FE: bit0=1(L), bit1=2(R), bit2=3(D), bit3=4(U), bit4=5(F)) */
    if (j1 & BTN_LEFT)                out[3] &= (uint8_t)~0x01u;
    if (j1 & BTN_RIGHT)               out[3] &= (uint8_t)~0x02u;
    if (j1 & BTN_DOWN)                out[3] &= (uint8_t)~0x04u;
    if (j1 & BTN_UP)                  out[3] &= (uint8_t)~0x08u;
    if (j1 & (BTN_A | BTN_B | BTN_Y)) out[3] &= (uint8_t)~0x10u;

    /* START -> ENTER (Row 6 bit 0) for instant game starts on real Spectrum games */
    if (j0 & BTN_START) out[6] &= (uint8_t)~0x01u;
}

/* =========================================================================
 * Wave 1+2 Pipelined VBlank Frame Sync (FRAME_SYNC + DEFER_RSP + STATE_SNAP)
 * ========================================================================= */
static void spec_decode_batch_strips(const uint8_t *pl, uint16_t plen,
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
            if (y0 + i < 192u) fb_write_row((uint16_t)(y0 + i), g_row_buf);
        }
        pos = next_pos;
    }
}

static void spec_fire_next_frame(uint16_t j0, uint16_t j1) {
    uint8_t hio[16];
    encode_uspec_host_io(j0, j1, hio);
    /* Upload only the input rows [0..8]: host_io[9] cfg_flags is owned by the VM (it clears the
     * force_redraw bit once consumed), so a per-frame zero must not wipe it before a CPU step. */
    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, SPEC_IO_VM_host_io,
                                SPEC_IO_VM_DATA_BYTES, hio, 9u, 1u);
    coproc_cmd_cpu_step_t cs = { USPEC_FRAME_CYC, 0u, 0u };
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, seq,
                     (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP),
                     &cs, sizeof(cs), cp_put, 0);
    g_async_inflight = 1u;
}

static void spec_vblank_exchange(uint16_t j0, uint16_t j1) {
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
        spec_fire_next_frame(j0, j1);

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
                spec_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                         rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    spec_drain_async();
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
    spec_fire_next_frame(j0, j1);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            spec_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                     rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void spec_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    spec_drain_async();
    if (!is_load) {
        uint8_t fst = 0u;
        g_snap_gen++;
        if (!cp_flash_slot_open(PSTR("USPECSNP"), 65536ul, g_snap_gen, 0x08000ul, &g_snap_flash_off, &fst)) return;
    }
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_FLASH : COPROC_SNAP_OP_SAVE_FLASH;
    sn.slot_mask = (uint16_t)((1u << SLOT_VM_DATA) | (1u << SLOT_RAM_HI));
    sn.flash_off = g_snap_flash_off;
    sn.max_bytes = 65536ul;
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) {
                    cp_flash_slot_commit(PSTR("USPECSNP"), 65536ul, g_snap_gen);
                    g_snap_saved = 1u;
                } else {
                    uint8_t cfg = 1u;
                    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                                (uint16_t)(SPEC_IO_VM_host_io + 9u),
                                                SPEC_IO_VM_DATA_BYTES, &cfg, 1u, 1u);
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
    kb_init();

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(4u, 2u, COL_RED);
    fb_fill_rows(6u, 2u, COL_YELLOW);
    fb_fill_rows(8u, 2u, COL_GREEN);
    fb_fill_rows(10u, 2u, COL_CYAN);
    fb_draw_text_row(18u, 8u, PSTR("USPEC ZX SPECTRUM"), COL_WHITE, COL_BLACK, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("Z80A ULA BEEPER AY"), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLACK, 1u, 1u);

    if (!uspec_coproc_init()) {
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
        kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0);
        uint16_t j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if (g_hud_toast_tmr && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            fb_draw_hud_bar();
        }

        if ((pressed0 & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR))) {
            spec_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        } else if ((pressed0 & BTN_SELECT) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            run_sd_browser();
            continue;
        }

        if (g_net_state != NET_OFF) {
            spec_drain_async();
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

        spec_vblank_exchange(j0, j1);
    next_frame:;
    }
}
