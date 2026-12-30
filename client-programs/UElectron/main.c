/*
 * UElectron — Acorn Electron (1983) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (100% generic coprocessor primitives — ZERO Electron firmware hardcoding!):
 *   - 6502 @ 2.00 MHz (COPROC_CPU_6502): 33,333 cycles per 60 Hz Uzebox frame; the IO VM
 *     keeps the PAL frame (display end + RTC IRQ) at 40,000 guest cycles = 50 Hz guest time
 *   - Full 32 KiB Acorn Electron RAM (zero-flash-wear Arena mapping):
 *       * $0000-$2FFF (12 KiB) in SLOT_RAM_LO
 *       * $3000-$7FFF (20 KiB) in SLOT_VM_DATA (elk_vram — all Electron modes 0..6!)
 *   - Electron ULA ($FE00-$FE0F) trapped by COPROC_IO_HOOK_VM (elk_io_vm.c):
 *       * $FE00: Interrupt status (display end, RTC: each once per 50 Hz frame; POR) / enable
 *       * $FE02-$FE03: Screen start address (hardware scroll, wrap at $8000)
 *       * $FE05: Interrupt clear & ROM select ($8000-$BFFF: keyboard for ROM 8/9,
 *                BASIC.ROM for 10/11 if on SD, else $FF), remapped by the IO VM
 *       * $FE06-$FE07: ULA sound counter (31,250/(N+1) Hz) & video mode 0..6
 *       * $FE08-$FE0F: ULA palette (no hardware flash; the MOS flashes)
 *       * $FE10-$FE15: non-Electron 3-voice sound expansion (built-ins) -> APU voices 1..3
 *   - Clean-room Open MOS (banner + PS/2 echo, no BASIC) or SD ELKOS.ROM (+ BASIC.ROM)
 *   - Ships with 3 built-in MODE 2 8-color 6502 classics (Chuckie Elk, Elk Hopper, Zalaga Elk)
 *     + SD .ELK/.SSD/.BIN loader + [PUBLIC] & [NET2P] on UzeNet platform "electron"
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
#include "elk_io_vm_gen.h"
#include "elk_os_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match elk_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_RAM_LO           2u  /* 12 KiB Low Electron RAM ($0000-$2FFF) */
#define SLOT_OS_ROM           3u  /* 4 KiB Open Electron MOS (or 16 KiB SD ELKOS.ROM) */
#define SLOT_KBD              4u  /* ROM 8/9 keyboard bytes + language stub (elk_io_vm.c) */
#define SLOT_BASIC            5u  /* 16 KiB BASIC.ROM for ROM 10/11 (optional, from SD) */
#define UELK_KBD_BYTES        4099u
#define UELK_ARENA_BASE       (ELK_IO_VM_DATA_BYTES + ELK_IO_VM_CODE_BYTES + 12288ul + 4100ul)

/* host_io[16] cfg bits (must match elk_io_vm.c) */
#define CFG_HAS_BASIC         0x08u
#define CFG_FULL_VIEW         0x10u
#define CFG_LANG_STUB         0x20u
#define CFG_HAS_KBD           0x40u

#define UELK_FILE_MAX         32768ul /* Bank 1 SPI-RAM capacity for .ELK/.SSD/.BIN */
#define UELK_STEP_CYC         33333ul /* 2.00 MHz / 60 Uzebox frames; the PAL frame is 40,000 in the VM */
#define UELK_BOOT_STEPS       180u    /* max 3 s of guest time for a real MOS to reach the stub */
#define UELK_BUILTIN_N        4u      /* 0:Chuckie, 1:Hopper, 2:Zalaga, 3:Electron BASIC */
#define UELK_MAX_SD           12u
#define UELK_MAX_PUB          8u
#define UELK_MAX_ROOMS        6u
#define UELK_NET_CHUNK        192u

/* Palette indices (0..7 Acorn RGB, 8..15 Acorn Electron Browser/HUD theme) */
#define COL_BLACK     0u
#define COL_RED       1u
#define COL_GREEN     2u
#define COL_YELLOW    3u
#define COL_BLUE      4u
#define COL_MAGENTA   5u
#define COL_CYAN      6u
#define COL_WHITE     7u
#define COL_CHARCOAL  8u
#define COL_CREAM     9u
#define COL_CRIMSON  10u
#define COL_NAVY     11u
#define COL_SILVER   12u
#define COL_ORANGE   13u
#define COL_FOREST   14u
#define COL_SLATE    15u

#define UELK_RX_CAP     512u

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
    'U','E','L','E','C','T','0','1',
    0x01u, 0x00u, 0x00u, 0x00u
};

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[UELK_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_sd_os = 0u;
static uint8_t      g_has_basic = 0u;
static uint8_t      g_cfg_bits = 0u;     /* host_io[16] bits 3..6, sent every frame */
static uint32_t     g_arena_cap = 0ul;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_machine_lost = 0u; /* a failed load tore down the old machine: no resume */
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];  /* 48 strips of 4 rows = 192 lines */
static uint8_t      g_scan_strip = 0u;
static char         g_game_name[13];
static uint32_t     g_game_size = 0ul;
static uint32_t     g_game_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;

/* PS/2 Keyboard -> Electron 14x4 matrix + Fast ASCII queue */
static uint8_t      g_kb_cols[14];
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_nav_press = 0u;
static uint8_t      g_kb_ascii = 0u;
static uint8_t      g_force_redraw = 0u; /* carried in host_io[16] by the next per-frame upload */
static uint8_t      g_kb_ascii_seq = 0u;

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
static pub_rom_t  g_pub_roms[UELK_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UELK_MAX_ROOMS];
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

/* Petit FatFs + SD ROM list */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[UELK_MAX_SD][13];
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
    if (no_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

/* =========================================================================
 * PS/2 Keyboard -> Acorn Electron Keyboard & Fast ASCII Queue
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
    memset(g_kb_cols, 0, sizeof(g_kb_cols));
}

static void kb_init(void) {
    kb_clear_matrix();
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    ps2_start();
    (void)ps2_xfer(0x02u);
    for (uint8_t i = 0u; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer(0x01u);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    g_kb_ps2_present = (id == 0xCCu) ? 1u : 0u;
}

static uint8_t ps2_to_ascii(uint8_t sc) {
    switch (sc) {
        case 0x5Au: return 13u;
        case 0x29u: return ' ';
        case 0x45u: return '0'; case 0x16u: return '1'; case 0x1Eu: return '2';
        case 0x26u: return '3'; case 0x25u: return '4'; case 0x2Eu: return '5';
        case 0x36u: return '6'; case 0x3Du: return '7'; case 0x3Eu: return '8';
        case 0x46u: return '9';
        case 0x1Cu: return 'A'; case 0x32u: return 'B'; case 0x21u: return 'C';
        case 0x23u: return 'D'; case 0x24u: return 'E'; case 0x2Bu: return 'F';
        case 0x34u: return 'G'; case 0x33u: return 'H'; case 0x43u: return 'I';
        case 0x3Bu: return 'J'; case 0x42u: return 'K'; case 0x4Bu: return 'L';
        case 0x3Au: return 'M'; case 0x31u: return 'N'; case 0x44u: return 'O';
        case 0x4Du: return 'P'; case 0x15u: return 'Q'; case 0x2Du: return 'R';
        case 0x1Bu: return 'S'; case 0x2Cu: return 'T'; case 0x3Cu: return 'U';
        case 0x2Au: return 'V'; case 0x1Du: return 'W'; case 0x22u: return 'X';
        case 0x35u: return 'Y'; case 0x1Au: return 'Z';
        default: return 0u;
    }
}

/* PS/2 set-2 scancode -> Electron matrix (MAME electron.cpp LINE.0..13): {code, ext<<7 | column<<2 | row}.
 * Arrows/END(COPY)/right CTRL are E0-prefixed; FUNC/CAPS LK = left ALT or Caps Lock
 * (TAB and F12 open the menu). Read by a real MOS through ROM 8/9. */
static const uint8_t k_elk_keys[57][2] PROGMEM = {
    {0x74u, 0x80u}, {0x69u, 0x81u}, {0x29u, 0x03u}, {0x6Bu, 0x84u}, {0x72u, 0x85u}, {0x5Au, 0x06u},
    {0x66u, 0x07u}, {0x4Eu, 0x08u}, {0x75u, 0x89u}, {0x52u, 0x0Au}, {0x45u, 0x0Cu}, {0x4Du, 0x0Du},
    {0x4Cu, 0x0Eu}, {0x4Au, 0x0Fu}, {0x46u, 0x10u}, {0x44u, 0x11u}, {0x4Bu, 0x12u}, {0x49u, 0x13u},
    {0x3Eu, 0x14u}, {0x43u, 0x15u}, {0x42u, 0x16u}, {0x41u, 0x17u}, {0x3Du, 0x18u}, {0x3Cu, 0x19u},
    {0x3Bu, 0x1Au}, {0x3Au, 0x1Bu}, {0x36u, 0x1Cu}, {0x35u, 0x1Du}, {0x33u, 0x1Eu}, {0x31u, 0x1Fu},
    {0x2Eu, 0x20u}, {0x2Cu, 0x21u}, {0x34u, 0x22u}, {0x32u, 0x23u}, {0x25u, 0x24u}, {0x2Du, 0x25u},
    {0x2Bu, 0x26u}, {0x2Au, 0x27u}, {0x26u, 0x28u}, {0x24u, 0x29u}, {0x23u, 0x2Au}, {0x21u, 0x2Bu},
    {0x1Eu, 0x2Cu}, {0x1Du, 0x2Du}, {0x1Bu, 0x2Eu}, {0x22u, 0x2Fu}, {0x16u, 0x30u}, {0x15u, 0x31u},
    {0x1Cu, 0x32u}, {0x1Au, 0x33u}, {0x76u, 0x34u}, {0x11u, 0x35u}, {0x58u, 0x35u}, {0x14u, 0x36u},
    {0x14u, 0xB6u}, {0x12u, 0x37u}, {0x59u, 0x37u},
};

static void kb_matrix_key(uint8_t sc, uint8_t ext, uint8_t down) {
    for (uint8_t i = 0u; i < (uint8_t)(sizeof(k_elk_keys) / 2u); i++) {
        uint8_t c = pgm_read_byte(&k_elk_keys[i][1]);
        if (pgm_read_byte(&k_elk_keys[i][0]) != sc || (uint8_t)(c >> 7) != ext) continue;
        uint8_t col = (uint8_t)((c >> 2) & 15u), m = (uint8_t)(1u << (c & 3u));
        if (down) g_kb_cols[col] |= m; else g_kb_cols[col] &= (uint8_t)~m;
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
        kb_matrix_key(sc, ext, down);

        if (!ext && (sc == 0x07u || sc == 0x0Du)) {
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
            if (!ext) {
                uint8_t ch = ps2_to_ascii(sc);
                if (ch) { g_kb_ascii = ch; g_kb_ascii_seq++; }
            }
        }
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
    /* Sleek 16-line Acorn Electron HUD at rows 192..207 leaving all 192 MODE 2 lines 1:1 native! */
    fb_fill_rows(192u, 1u, COL_ORANGE);
    fb_fill_rows(193u, 1u, COL_CHARCOAL);
    char line[27];
    memset(line, ' ', 26); line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        memcpy_P(line + 0, g_net_seat ? PSTR("P2  ") : PSTR("P1  "), 4);
    } else {
        memcpy_P(line + 0, PSTR("ELK "), 4);
    }
    if (g_emu_running && g_game_name[0]) {
        uint8_t n = 0u;
        while (g_game_name[n] && n < 12u) { line[5 + n] = g_game_name[n]; n++; }
    } else {
        memcpy_P(line + 5, PSTR("1983 READY"), 10);
    }
    memcpy_P(line + 18, (g_net_state == NET_PLAYING) ? PSTR("SEL:EXIT") : PSTR("SEL:MENU"), 8);

    uint8_t pair_bg = (uint8_t)((COL_NAVY << 4) | COL_NAVY);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? COL_YELLOW : (ci >= 18u ? COL_GREEN : COL_WHITE);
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
 * Generic Coprocessor Init & Acorn Electron Machine Wiring
 * ========================================================================= */
static uint8_t cp_upload_vm_and_os(void) {
    /* 1. Allocate SLOT_VM_DATA (20 KiB Electron VRAM + ULA VM = 22,000 B) */
    memset(g_io_buf, 0, 16u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, 0u,
                               ELK_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 2. Upload SLOT_VM_CODE (elk_io_vm.c) */
    for (uint16_t off = 0u; off < ELK_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (ELK_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(ELK_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, elk_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   ELK_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 3. Allocate SLOT_RAM_LO (12 KiB Low Electron RAM $0000-$2FFF) */
    memset(g_io_buf, 0, 4u);
    if (!cp_arena_upload_chunk(SLOT_RAM_LO, COPROC_BUF_RAW, 0u, 12288u, g_io_buf, 4u, 0u)) return 0u;

    /* 4. SLOT_KBD: keyboard bytes (written by the VM) + 64-byte language ROM stub at
     *    0x100, entered by a real MOS while an SD program is booted (see elk_boot_mos). */
    {
        static const uint8_t k_lang_stub[19] PROGMEM = {
            0x4Cu, 0x10u, 0x80u,       /* $8000 language entry: JMP $8010 */
            0x60u, 0x00u, 0x00u,       /* $8003 service entry (unused, type has no b7) */
            0x40u, 0x0Bu, 0x00u,       /* type: language; (C) offset; version */
            'L', 'D', 0x00u, '(', 'C', ')', 0x00u,
            0x4Cu, 0x10u, 0x80u        /* $8010: JMP $8010 (AVR waits for this PC) */
        };
        memset(g_io_buf, 0, 4u);
        if (!cp_arena_upload_chunk(SLOT_KBD, COPROC_BUF_RAW, 0u, UELK_KBD_BYTES, g_io_buf, 4u, 0u)) return 0u;
        memcpy_P(g_io_buf, k_lang_stub, sizeof(k_lang_stub));
        if (!cp_arena_upload_chunk(SLOT_KBD, COPROC_BUF_RAW, 0x100u, UELK_KBD_BYTES,
                                   g_io_buf, sizeof(k_lang_stub), 0u)) return 0u;
    }

    /* 5. Load real 16 KiB ELKOS.ROM / OS100.ROM from SD if present and the arena has
     *    room, else the 4 KiB Open Electron MOS */
    g_has_sd_os = 0u;
    g_has_basic = 0u;
    if (g_sd_ok && g_arena_cap >= UELK_ARENA_BASE + 16384ul &&
        ((sd_open_safe("ELKOS.ROM") == FR_OK && g_fs.fsize == 16384ul) ||
         (sd_open_safe("OS100.ROM") == FR_OK && g_fs.fsize == 16384ul))) {
        for (uint16_t off = 0u; off < 16384u; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) return 0u;
            if (!cp_arena_upload_chunk(SLOT_OS_ROM, COPROC_BUF_RAW, off, 16384u, g_io_buf, 256u, 0u)) return 0u;
        }
        g_has_sd_os = 1u;
    } else {
        for (uint16_t off = 0u; off < 4096u; off += 256u) {
            memcpy_P(g_io_buf, elk_os_rom + off, 256u);
            if (!cp_arena_upload_chunk(SLOT_OS_ROM, COPROC_BUF_RAW, off, 4096u, g_io_buf, 256u, 0u)) return 0u;
        }
    }

    /* 6. BASIC for ROM 10/11 (real MOS only; the clean-room MOS has no language ROMs) */
    if (g_has_sd_os && g_arena_cap >= UELK_ARENA_BASE + 32768ul &&
        ((sd_open_safe("BASIC.ROM") == FR_OK && g_fs.fsize == 16384ul) ||
         (sd_open_safe("BASIC2.ROM") == FR_OK && g_fs.fsize == 16384ul))) {
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 16384u; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u ||
                !cp_arena_upload_chunk(SLOT_BASIC, COPROC_BUF_RAW, off, 16384u, g_io_buf, 256u, 0u)) {
                ok = 0u; break;
            }
        }
        g_has_basic = ok;
    }
    g_cfg_bits = (uint8_t)(CFG_HAS_KBD | (g_has_basic ? CFG_HAS_BASIC : 0u) |
                           (g_has_sd_os ? CFG_FULL_VIEW : 0u));
    return 1u;
}

/* host_io as the VM must see it when its IO hook is (re)installed: no keys, no pads,
 * current cfg bits, ASCII queue sequence unchanged (so no stale key is queued). */
static uint8_t cp_upload_idle_host_io(uint8_t extra_cfg) {
    uint8_t hio[19];
    memset(hio, 0, sizeof(hio));
    hio[16] = (uint8_t)(g_cfg_bits | extra_cfg);
    hio[18] = g_kb_ascii_seq;
    return cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, ELK_IO_VM_host_io,
                                 ELK_IO_VM_DATA_BYTES, hio, sizeof(hio), 0u);
}

static uint8_t cp_reset_elk_cpu(uint16_t start_pc, uint8_t extra_cfg) {
    /* 1. Map full 64 KiB Acorn Electron memory map (16 x 4 KiB pages, zero flash wear!) */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            if (p < 3u) {
                /* $0000-$2FFF: 12 KiB Low Electron RAM */
                mm.r[p].kind     = COPROC_MAP_ARENA_RW;
                mm.r[p].slot_id  = SLOT_RAM_LO;
                mm.r[p].slot_off = (uint16_t)p * 4096u;
            } else if (p < 8u) {
                /* $3000-$7FFF: 20 KiB Electron High/Video RAM */
                mm.r[p].kind     = COPROC_MAP_ARENA_RW;
                mm.r[p].slot_id  = SLOT_VM_DATA;
                mm.r[p].slot_off = (uint16_t)(ELK_IO_VM_elk_vram + (uint16_t)(p - 3u) * 4096u);
            } else if (p < 12u) {
                /* $8000-$BFFF: paged ROM; the IO VM maps it on INIT and on $FE05 writes */
                mm.r[p].kind      = COPROC_MAP_UNMAPPED;
                mm.r[p].fill_byte = 0xFFu;
            } else {
                /* $C000-$FFFF: 16 KiB MOS 1.00 (or 4 KiB Open Electron MOS mirrored) */
                mm.r[p].kind     = COPROC_MAP_ARENA_RO;
                mm.r[p].slot_id  = SLOT_OS_ROM;
                mm.r[p].slot_off = g_has_sd_os ? (uint16_t)(p - 12u) * 4096u : 0u;
            }
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 2. Reset MOS 6502A core FIRST */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = start_pc;
        cc.init_sp  = 0x01FFu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* 3. Install Acorn Electron ULA ($FE00-$FEFF) IO_HOOK_VM AFTER CPU_CONFIG;
     *    its INIT reads the cfg bits (ROM 8..11 mapping) from host_io[16]. */
    if (!cp_upload_idle_host_io(extra_cfg)) return 0u;
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0xFE00u;
        ih.io_hi      = 0xFEFFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = ELK_IO_VM_ENTRY_main;
        ih.stack_top  = ELK_IO_VM_STACK_TOP;
        ih.mbox_off   = ELK_IO_VM_mbox;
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

static uint8_t uelk_coproc_init(void) {
    /* The shared v2 open resets UART protocol state without dropping Wi-Fi. */
    ucp_boot_pong_t pong;
    /* 60 KiB covers the clean-room MOS; ask for more only when ELKOS.ROM (+16 KiB)
     * and BASIC.ROM (+16 KiB) are on the SD card. */
    uint8_t max_kb = 64u;
    if (g_sd_ok && (sd_open_safe("ELKOS.ROM") == FR_OK || sd_open_safe("OS100.ROM") == FR_OK) &&
        (sd_open_safe("BASIC.ROM") == FR_OK || sd_open_safe("BASIC2.ROM") == FR_OK)) max_kb = 80u;
    uint8_t opened=ucp_boot_open(UCP_BAUD_895K, 60u, max_kb,
        COPROC_OPEN_FLAG_AUTO_BORROW,&pong);
    if(opened!=UCP_BOOT_OK) {g_init_err=opened;return 0u;}
    if(pong.arena_cap<60UL*1024UL) {g_init_err=UCP_BOOT_ARENA_OOM;return 0u;}
    g_arena_cap = pong.arena_cap;
    ucp_avr_rx_init(&g_rx,g_rx_buf,UELK_RX_CAP);

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) { g_init_err = 4u; goto fail; }

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = 192u;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) { g_init_err = 5u; goto fail; }

    /* Configure 4 generic APU voices for Electron ULA + Plus-Sound @ 50 Hz PAL */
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

    if (!cp_upload_vm_and_os()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Built-in / .ELK / .BIN / .SSD Loader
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

static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd_le32(const uint8_t *p) { return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16); }
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) { wr_le16(p, (uint16_t)(v & 0xFFFFu)); wr_le16(p + 2, (uint16_t)(v >> 16)); }

/* A load failed after it started overwriting the running machine (cart slot,
 * flash, RAM, arena): the old machine must not be resumed, and the SPI mirror
 * no longer holds the program that g_game_size/g_game_crc32 describe. */
static void load_failed_cleanup(void) {
    g_emu_running = 0u;
    g_machine_lost = 1u;
    g_game_size = 0ul;
    g_game_crc32 = 0ul;
}

/* Called before the SPI bank-1 cart mirror is overwritten: stop hosting the old cart. */
static void cart_mirror_invalidate(void) { g_game_size = 0ul; g_game_crc32 = 0ul; }

static uint8_t load_basic_only(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    g_game_size = 0ul;
    g_game_crc32 = 0ul;
    /* Both MOSes start at their reset vector ($FFFC) */
    uint8_t ok = cp_reset_elk_cpu(0xFFFFu, 0u);
    if (ok) {
        strcpy_P(g_game_name, PSTR("ELK BASIC"));
        g_emu_running = 1u;
        g_machine_lost = 0u;
    } else {
        load_failed_cleanup();
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

/* Upload bytes from SPI-RAM Bank 1 into Electron Low RAM ($0000-$2FFF) or High RAM ($3000-$7FFF) */
static uint8_t upload_spiram_to_elk_ram(uint16_t spi_off, uint16_t elk_addr, uint16_t len) {
    uint16_t done = 0u;
    while (done < len) {
        uint16_t cur = (uint16_t)(elk_addr + done);
        uint16_t n = (len - done > 256u) ? 256u : (uint16_t)(len - done);
        if (cur < 0x3000u && (uint32_t)cur + n > 0x3000ul) {
            n = (uint16_t)(0x3000u - cur);
        }
        UosSpiRead(1u, (uint16_t)(spi_off + done), g_io_buf, n);
        if (cur < 0x3000u) {
            if (!cp_arena_upload_chunk(SLOT_RAM_LO, COPROC_BUF_RAW, cur, 12288u, g_io_buf, n, 0u)) return 0u;
        } else if (cur < 0x8000u) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                       (uint16_t)(ELK_IO_VM_elk_vram + (cur - 0x3000u)),
                                       ELK_IO_VM_DATA_BYTES, g_io_buf, n, 0u)) return 0u;
        }
        done = (uint16_t)(done + n);
    }
    return 1u;
}

/* Real MOS + SD program: boot the MOS from its reset vector with a language stub in
 * ROM 10/11 (SLOT_KBD+0x100), and run it until it has set up its vectors and workspace
 * and entered the stub's JMP $8010 loop. The caller then copies the program in and
 * jumps to it, so IRQ1V, WRCHV etc. are the MOS's own.
 * Returns 0 on a link error, 1 when the stub was reached, 2 on timeout (the MOS has
 * then still run for 3 s, which covers its reset code). */
static uint8_t elk_boot_mos(void) {
    if (!cp_reset_elk_cpu(0xFFFFu, CFG_LANG_STUB)) return 0u;
    for (uint8_t i = 0u; i < UELK_BOOT_STEPS; i++) {
        coproc_cmd_cpu_step_t cs;
        cs.cycle_budget = UELK_STEP_CYC;
        cs.out_offset   = 0u;
        cs.out_bytes    = 0u;
        if (!cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT)) return 0u;
        if (g_rx.hdr.length < sizeof(coproc_rsp_cpu_result_t)) return 0u;
        coproc_rsp_cpu_result_t rr;
        memcpy(&rr, ucp_avr_rx_payload(&g_rx), sizeof(rr));
        if (rr.pc >= 0x8010u && rr.pc <= 0x8012u) return 1u;
    }
    return 2u;
}

/* Jump the (booted) CPU to pc with a fresh stack, keeping the MOS's flags */
static uint8_t elk_set_pc(uint16_t pc) {
    struct { coproc_cmd_cpu_ctl_t c; coproc_cpu_regs_6502_t r; } sr;
    memset(&sr, 0, sizeof(sr));
    sr.c.op = COPROC_CPU_CTL_GET_REGS;
    if (!cp_send_cmd(COPROC_CMD_CPU_CTL, &sr.c, sizeof(sr.c), COPROC_RSP_CPU_REGS)) return 0u;
    if (g_rx.hdr.length < sizeof(coproc_cpu_regs_6502_t)) return 0u;
    memcpy(&sr.r, ucp_avr_rx_payload(&g_rx), sizeof(sr.r));
    sr.c.op  = COPROC_CPU_CTL_SET_REGS;
    sr.r.pc  = pc;
    sr.r.sp  = 0xFFu;
    sr.r.p   = (uint8_t)(sr.r.p & (uint8_t)~0x08u); /* binary mode */
    return cp_send_cmd(COPROC_CMD_CPU_CTL, &sr, sizeof(sr), COPROC_RSP_ACK);
}

static uint8_t load_file_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 32ul || fsize > UELK_FILE_MAX) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;

    uint8_t hdr[16];
    UosSpiRead(1u, 0u, hdr, 16u);
    uint16_t load_addr = 0x1900u;
    uint16_t exec_addr = 0x1900u;
    uint16_t src_off   = 0u;
    uint16_t pay_len   = (uint16_t)fsize;

    if (memcmp_P(hdr, PSTR("ELK1"), 4u) == 0 && fsize > 16ul) {
        load_addr = rd_le16(hdr + 4u);
        exec_addr = rd_le16(hdr + 6u);
        pay_len   = rd_le16(hdr + 8u);
        src_off   = 16u;
        if ((uint32_t)pay_len > fsize - 16ul) pay_len = (uint16_t)(fsize - 16ul);
    }
    if (load_addr < 0x0400u || load_addr >= 0x7F00u) load_addr = 0x1900u;
    if ((uint32_t)load_addr + pay_len > 0x8000ul) pay_len = (uint16_t)(0x8000u - load_addr);

    if (g_has_sd_os) {
        /* Real MOS: boot it first, then load the program over its RAM and jump */
        if (elk_boot_mos() == 0u) goto done;
        if (!upload_spiram_to_elk_ram(src_off, load_addr, pay_len)) goto done;
        if (!cp_upload_idle_host_io(0u)) goto done; /* stub off: ROM 10/11 = BASIC or $FF */
        if (!elk_set_pc(exec_addr)) goto done;
    } else {
        /* Clean-room MOS needs no workspace: reset first (the VM INIT clears $3000-$7FFF),
         * clear zero page & workspace ($0000-$07FF), upload, start at exec. */
        if (!cp_reset_elk_cpu(exec_addr, 0u)) goto done;
        memset(g_io_buf, 0, 256u);
        for (uint16_t z = 0u; z < 0x0800u; z += 256u) {
            if (!cp_arena_upload_chunk(SLOT_RAM_LO, COPROC_BUF_RAW, z, 12288u, g_io_buf, 256u, 0u)) goto done;
        }
        if (!upload_spiram_to_elk_ram(src_off, load_addr, pay_len)) goto done;
    }

    {
        strncpy(g_game_name, fname, 12);
        g_game_name[12] = '\0';
        g_game_size = fsize;
        g_game_crc32 = fcrc;
        g_emu_running = 1u;
        g_machine_lost = 0u;
        ok = 1u;
    }

done:
    if (!ok) load_failed_cleanup(); /* the CPU/IO VM were reset by the first step */
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_builtin_game(uint8_t which) {
    const uint8_t *src;
    uint16_t slen;
    char name[13];
    if (which == 0u) {
        src = elk_rom_chuckie; slen = ELK_CHUCKIE_LEN;
        strcpy_P(name, PSTR("CHUCKIE.ELK"));
    } else if (which == 1u) {
        src = elk_rom_hopper; slen = ELK_HOPPER_LEN;
        strcpy_P(name, PSTR("HOPPER.ELK"));
    } else {
        src = elk_rom_zalaga; slen = ELK_ZALAGA_LEN;
        strcpy_P(name, PSTR("ZALAGA.ELK"));
    }

    uint8_t hdr[16];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'E'; hdr[1] = 'L'; hdr[2] = 'K'; hdr[3] = '1';
    wr_le16(hdr + 4u, 0x1900u);
    wr_le16(hdr + 6u, 0x1900u);
    wr_le16(hdr + 8u, slen);

    cart_mirror_invalidate();
    UosSpiWrite(1u, 0u, hdr, 16u);
    uint32_t crc = crc32_update(0xFFFFFFFFul, hdr, 16u);
    for (uint16_t off = 0u; off < slen; off += 256u) {
        uint16_t n = (slen - off > 256u) ? 256u : (uint16_t)(slen - off);
        memcpy_P(g_io_buf, src + off, n);
        UosSpiWrite(1u, (uint16_t)(16u + off), g_io_buf, n);
        crc = crc32_update(crc, g_io_buf, n);
    }
    return load_file_from_spiram((uint32_t)slen + 16ul, ~crc, name);
}

static uint8_t load_file_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    if (sd_open_safe(fname) != FR_OK) return 0u;
    if (g_fs.fsize < 32ul || g_fs.fsize > UELK_FILE_MAX) return 0u;

    UINT br = 0u;
    uint32_t total = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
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
    if (!g_sd_ok || want_size < 32ul || want_size > UELK_FILE_MAX) return 0u;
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

static uint8_t is_elk_file(const char *name) {
    if (strcmp_P(name, PSTR("ELKOS.ROM")) == 0 || strcmp_P(name, PSTR("OS100.ROM")) == 0) return 0u;
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".ELK")) == 0 ||
            strcmp_P(dot, PSTR(".BIN")) == 0) ? 1u : 0u;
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
    while (g_sd_count < UELK_MAX_SD) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_elk_file(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "electron")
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

    /* Send HELLO "electron" */
    uint8_t hello[10] = { EN_C_HELLO, 8u, 'e', 'l', 'e', 'c', 't', 'r', 'o', 'n' };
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
    while (g_pub_count < UELK_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u, total = 0u, page_cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    uint8_t cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UELK_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx   = d[pos];
                        e->size  = rd_le32(d + pos + 1u);
                        e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u);
                        e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    start = (uint8_t)(start + cnt);
                    page_cnt = cnt;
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
                for (uint8_t i = 0u; i < cnt && g_room_count < UELK_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    r->id      = d[pos];
                    r->players = d[pos + 1u];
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
    if (rom->size < 32ul || rom->size > UELK_FILE_MAX) return 0u;

    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > UELK_NET_CHUNK) ? UELK_NET_CHUNK : (uint16_t)(rom->size - off);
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
                    cart_mirror_invalidate(); /* staged mirror is being overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                    crc = crc32_update(crc, d + 6u, n);
                    off += n; got = 1u; retries = 0u;
                    break;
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
static uint16_t net_cfg_tag(void) {
    return (uint16_t)(NET_CFG_MARK | (g_has_sd_os ? 1u : 0u) | (g_has_basic ? 2u : 0u));
}

static void net_cfg_mismatch(void) {
    emunet_leave_room();
    fb_fill_rows(0u, 192u, 0u);
    fb_draw_text_row(80u, 8u, PSTR("PEER HAS OTHER OS"), COL_RED, COL_BLACK, 1u, 1u);
    fb_draw_text_row(98u, 8u, PSTR("(ELKOS.ROM ON SD?)"), COL_SILVER, COL_BLACK, 1u, 1u);
    WaitVsync(120u);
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
    kb_clear_matrix();
    /* Restart from the program image in SPI bank 1 on both sides (RAM and, with a real
     * MOS, the MOS boot are then identical); a built-in BASIC session just resets. */
    if (g_game_size) {
        char nm[13];
        memcpy(nm, g_game_name, sizeof(nm));
        if (!load_file_from_spiram(g_game_size, g_game_crc32, nm)) (void)cp_reset_elk_cpu(0xFFFFu, 0u);
    } else {
        (void)cp_reset_elk_cpu(0xFFFFu, 0u);
    }
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, (i == 0u) ? net_cfg_tag() : 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_emu_running = 1u;
    fb_fill_rows(0u, 192u, 0u);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

static uint8_t emunet_host_room(void) {
    if (!g_game_size || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING 2P ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[21];
    memset(req, 0, sizeof(req));
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_game_size);
    wr_le32(req + 5u, g_game_crc32);
    strncpy((char *)(req + 9u), g_game_name, 12);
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

    char line[24];
    strcpy_P(line, PSTR("HOSTING ROOM #00"));
    line[14] = (char)('0' + ((g_net_room / 10u) % 10u));
    line[15] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(54u, 8u, line, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_game_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(92u, 8u, PSTR("WAITING FOR P2..."), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(130u, 8u, PSTR("B:CANCEL"), COL_SILVER, COL_BLACK, 1u, 1u);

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
                if (off < g_game_size) {
                    uint16_t n = (g_game_size - off > UELK_NET_CHUNK) ? UELK_NET_CHUNK : (uint16_t)(g_game_size - off);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf + 5u, n);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + n));
                    fb_draw_text_row(92u, 8u, PSTR("SENDING ROM TO P2"), COL_YELLOW, COL_BLACK, 1u, 1u);
                    draw_progress_bar(110u, off + n, g_game_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                net_begin_match(d[1]); return 1u;
            } else if (d[0] == EN_S_PEER_LEFT) {
                fb_draw_text_row(92u, 8u, PSTR("P2 LEFT. WAITING.."), COL_RED, COL_BLACK, 1u, 1u);
            }
        }
    }
}

static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count || !emunet_connect()) return 0u;
    uint8_t rid = g_rooms[list_pos].id;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("JOINING ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);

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
    if (!joined || rsize < 32ul || rsize > UELK_FILE_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_game_size == rsize && g_game_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) {
            fb_draw_text_row(78u, 8u, PSTR("MATCH ON SD! LOAD.."), COL_GREEN, COL_BLACK, 1u, 1u);
            have_rom = load_file_from_sd(match_name);
        }
    }

    if (!have_rom) {
        fb_draw_text_row(58u, 8u, PSTR("RX ROM FROM HOST:"), COL_YELLOW, COL_BLACK, 1u, 1u);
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
                    cart_mirror_invalidate(); /* staged mirror is being overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 5u, n);
                    crc = crc32_update(crc, d + 5u, n);
                    off += n;
                    draw_progress_bar(98u, off, rsize);
                    if (off < rsize) {
                        uint8_t ack[5]; ack[0] = EN_C_ROM_ACK; wr_le32(ack + 1u, off);
                        (void)emunet_send(ack, sizeof(ack));
                    }
                    got_any = 1u; idle_frames = 0u; retries = 0u;
                }
            }
            if (!got_any && ++idle_frames >= 45u) {
                idle_frames = 0u;
                if (++retries >= 6u) { emunet_leave_room(); return 0u; }
                uint8_t ack[5]; ack[0] = EN_C_ROM_ACK; wr_le32(ack + 1u, off);
                (void)emunet_send(ack, sizeof(ack));
            }
        }
        if ((~crc) != rcrc || !load_file_from_spiram(rsize, rcrc, rname)) {
            emunet_leave_room(); return 0u;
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
                net_begin_match(d[1]); return 1u;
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
 * 3-Tab Browser UI ([GAMES] / [PUBLIC] / [NET2P]) — Iconic Acorn Electron 1983
 * ========================================================================= */
static void draw_browser_ui(void) {
    /* Sleek 1983 Acorn Electron wedge styling: Charcoal + Silver + Acorn Orange/Crimson */
    fb_fill_rows(0u,  5u, COL_CHARCOAL);
    fb_fill_rows(5u,  2u, COL_ORANGE);
    fb_fill_rows(7u,  2u, COL_CRIMSON);
    fb_fill_rows(9u,  2u, COL_SILVER);
    fb_fill_rows(11u, 16u, COL_NAVY);
    fb_draw_text_row(12u, 6u, PSTR("UELECTRON  1983"), COL_CREAM, COL_NAVY, 1u, 1u);
    fb_fill_rows(27u, 1u, COL_ORANGE);
    fb_fill_rows(28u, 16u, COL_SLATE);

    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[GAMES]") : PSTR(" GAMES "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P]")  : PSTR(" NET2P "), 7);
    fb_draw_text_row(29u, 4u, tabs, COL_WHITE, COL_SLATE, 0u, 1u);
    fb_fill_rows(44u, 1u, COL_YELLOW);

    fb_fill_rows(45u, 110u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        uint8_t total_items = (uint8_t)(UELK_BUILTIN_N + g_sd_count);
        uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t idx = (uint8_t)(first + row);
            if (idx >= total_items) break;
            uint8_t y = (uint8_t)(47u + row * 15u);
            uint8_t sel = (idx == g_sd_sel);
            uint8_t fg = sel ? COL_YELLOW : (idx < 3u ? COL_CYAN : (idx == 3u ? COL_ORANGE : COL_WHITE));
            uint8_t bg = sel ? COL_BLUE : COL_BLACK;
            char line[24];
            line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u)      strcpy_P(line + 2, PSTR("*CHUCKIE ELK"));
            else if (idx == 1u) strcpy_P(line + 2, PSTR("*ELK HOPPER"));
            else if (idx == 2u) strcpy_P(line + 2, PSTR("*ZALAGA ELK"));
            else if (idx == 3u) strcpy_P(line + 2, PSTR("<ELECTRON BASIC>"));
            else {
                strncpy(line + 2, g_sd_names[idx - UELK_BUILTIN_N], 12);
                line[14] = '\0';
            }
            fb_fill_rows(y, 14u, bg);
            fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_SILVER, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 7u) ? (uint8_t)(g_pub_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(47u + row * 15u);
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
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_SILVER, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST LOADED ROM"), COL_GREEN, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(47u + row * 15u);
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
                line[18] = (char)('0' + g_rooms[row].players);
                line[19] = '/'; line[20] = '2';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    }

    fb_fill_rows(155u, 1u, COL_ORANGE);
    fb_fill_rows(156u, 36u, COL_CHARCOAL);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(159u, 4u, PSTR("A:JOIN X:HOST Y:REFR"), COL_GREEN, COL_CHARCOAL, 1u, 1u);
    } else {
        fb_draw_text_row(159u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_CHARCOAL, 1u, 1u);
    }
    char info[27];
    memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  PSTR("6502A 32K "), 10);
    memcpy_P(info + 10, g_has_sd_os ? PSTR("MOS:SD ") : PSTR("OPEN   "), 7);
    memcpy_P(info + 17, g_net_conn ? PSTR("NET:OK") : PSTR("ULA M2"), 6);
    fb_draw_text_row(175u, 4u, info, COL_SILVER, COL_CHARCOAL, 0u, 1u);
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
    if (g_net_state == NET_PLAYING) {
        emunet_leave_room();
    }
    g_emu_running = 0u;
    sd_scan_roms();
    uint8_t total_items = (uint8_t)(UELK_BUILTIN_N + g_sd_count);
    if (g_sd_sel >= total_items) g_sd_sel = 0u;
    draw_browser_ui();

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
                fb_fill_rows(45u, 110u, COL_BLACK);
                uint8_t ok;
                if (g_sd_sel < 3u) {
                    fb_draw_text_row(84u, 10u, PSTR("LOADING ELECTRON..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                    ok = load_builtin_game(g_sd_sel);
                } else if (g_sd_sel == 3u) {
                    fb_draw_text_row(84u, 10u, PSTR("BOOTING ELK BASIC.."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_basic_only();
                    host_after = 0u;
                } else {
                    fb_draw_text_row(84u, 10u, PSTR("LOADING FROM SD...."), COL_YELLOW, COL_BLACK, 1u, 1u);
                    ok = load_file_from_sd(g_sd_names[g_sd_sel - UELK_BUILTIN_N]);
                }
                if (ok) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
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
                if (!g_game_size) (void)load_builtin_game(2u); /* Zalaga 2P default */
                if (g_game_size && emunet_host_room()) return;
                fb_draw_text_row(120u, 8u, PSTR("HOST FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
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
            fb_fill_rows(0u, 192u, 0u);
            fb_draw_hud_bar();
            g_force_redraw = 1u; /* sent with the next host_io upload, right before a CPU step */
            memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
            g_prev_joy0 = ReadJoypad(0);
            return;
        }
    }
}

/* =========================================================================
 * Encode Electron Keyboard + Dual Plus-1 Gamepads -> host_io[24]
 * ========================================================================= */
static uint8_t encode_elk_pad(uint16_t j) {
    uint8_t b = 0u;
    if (j & BTN_RIGHT)         b |= 0x01u;
    if (j & BTN_LEFT)          b |= 0x02u;
    if (j & BTN_UP)            b |= 0x04u;
    if (j & BTN_DOWN)          b |= 0x08u;
    if (j & (BTN_A | BTN_B))   b |= 0x10u;
    if (j & (BTN_X | BTN_Y))   b |= 0x20u;
    if (j & BTN_SELECT)        b |= 0x40u;
    if (j & BTN_START)         b |= 0x80u;
    return b;
}

static void encode_elk_host_io(uint16_t j0, uint16_t j1, uint8_t out[24]) {
    memset(out, 0, 24u);
    if (g_net_state != NET_PLAYING) {
        memcpy(out, g_kb_cols, 14u);
    }
    out[14] = encode_elk_pad(j0);
    if ((j1 & 0x0FFFu) != 0x0FFFu) {
        out[15] = encode_elk_pad(j1);
    }
    out[16] = (uint8_t)((g_force_redraw ? 1u : 0u) | g_cfg_bits);
    out[17] = (g_net_state == NET_PLAYING) ? 0u : g_kb_ascii; /* PS/2 typing is local-only in netplay */
    out[18] = g_kb_ascii_seq;
}

/* =========================================================================
 * GPU DIRTY_RLE Strip Blitter (48 strips of 4 rows = 192 lines, round-robin)
 * ========================================================================= */
static void elk_pull_video_strips(void) {
    for (uint8_t sent = 0u; sent < 18u; sent++) {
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
    kb_init();

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    fb_fill_rows(0u, COLECO_FB_H, COL_NAVY);
    fb_fill_rows(4u, 2u, COL_ORANGE);
    fb_fill_rows(6u, 2u, COL_CRIMSON);
    fb_fill_rows(8u, 2u, COL_SILVER);
    fb_draw_text_row(18u, 8u, PSTR("UELECTRON  1983"), COL_CREAM, COL_NAVY, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("ACORN 6502A + ULA"), COL_CYAN, COL_NAVY, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_SILVER, COL_NAVY, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("INIT COPROCESSOR..."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_NAVY, 1u, 1u);

    if (!uelk_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(90u, 8u, err, COL_RED, COL_NAVY, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    /* Main 60 Hz pipelined emulation loop (steps MOS 6502A @ 2.00 MHz PAL frame budget) */
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0);
        uint16_t j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if ((pressed0 & BTN_SELECT) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            run_sd_browser();
            continue;
        }

        if (g_net_state == NET_PLAYING) {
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
                    if (++resend_cnt >= 15u) {
                        resend_cnt = 0u;
                        uint8_t rp[5];
                        rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step);
                        wr_le16(rp + 3u, (g_net_exec_step == 0u) ? net_cfg_tag() : g_net_accum_j);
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
                if (g_net_exec_step == 0u) { /* config handshake step, not a pad state */
                    uint8_t same = (g_net_p1_j == g_net_p2_j) ? 1u : 0u;
                    g_net_p1_j = 0u; g_net_p2_j = 0u;
                    if (!same) { net_cfg_mismatch(); run_sd_browser(); goto next_frame; }
                }
                g_net_exec_step++;
                uint8_t pkt[5];
                pkt[0] = EN_C_INPUT;
                wr_le16(pkt + 1u, g_net_send_step++);
                wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt));
                g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j;
            j1 = g_net_p2_j;
        }

        /* 1. Upload Electron Keyboard + Dual Plus-1 Gamepads (19 B NO_ACK) */
        uint8_t hio[24];
        encode_elk_host_io(j0, j1, hio);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, ELK_IO_VM_host_io,
                                    ELK_IO_VM_DATA_BYTES, hio, 19u, 1u);
        g_force_redraw = 0u; /* the CPU step below consumes it */

        /* 2. Pull dirty 160x192 MODE 2/5/1/4/6/0 strips in VBlank */
        memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
        elk_pull_video_strips();

        /* 3. Fire pipelined NO_ACK 6502 + ULA VM step: 33,333 cycles per 60 Hz frame = 2 MHz */
        coproc_cmd_cpu_step_t cs;
        cs.cycle_budget = UELK_STEP_CYC;
        cs.out_offset   = 0u;
        cs.out_bytes    = 0u;
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK,
                                &cs, sizeof(cs), 0u);
    next_frame:;
    }
}
