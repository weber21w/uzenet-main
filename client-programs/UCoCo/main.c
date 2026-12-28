/*
 * UCoCo — TRS-80 Color Computer 1/2 (1980) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (100% generic coprocessor primitives — ZERO CoCo firmware hardcoding!):
 *   - Motorola 6809E @ 0.895 MHz (14,917 cyc/frame) via COPROC_CPU_6809 + CPU_MEM_MAP
 *   - Client-side vmcc IO_HOOK_VM (coco_io_vm.c) trapping $FF00-$FFFF:
 *       * PIA0 ($FF00-$FF03): 7x8 keyboard matrix, analog joystick comparator, 60 Hz VSync IRQ
 *       * PIA1 ($FF20-$FF23): 6-bit DAC & 1-bit speaker via COPROC_APU_W_PIN_EDGE, MC6847 mode
 *       * MC6883 SAM ($FFC0-$FFDF): video mode V0..V2 & display start address F0..F6 (F * 512)
 *       * SAM vector redirection ($FFF0-$FFFF -> BASIC ROM $BFF0-$BFFF)
 *       * MC6847 VDG renderer (32x16 Text + 8-color SG4, CG1, PMODE 0/1/2/3, PMODE 4 NTSC
 *         Artifact 4-Color) driving COPROC_FB_OP_GLYPH_RUN / RECT / BLIT_COPY on 160x192 4bpp!
 *   - Auto-detects real BASIC.ROM (8K) + optional EXTBAS.ROM (8K) on SD card, with built-in
 *     4 KiB Clean-Room Open CoCo Mini-BASIC fallback + direct .CCC/.ROM/.BIN cart launching
 *   - Authentic 16-color MC6847 palette + 16-line HUD on custom 160x208 4bpp SPI-RAM video mode
 *   - 6-bit DAC + 1-bit speaker audio @ 15,734 Hz via FAST16 ADPCM4 -> HSync double-buffered PCM
 *   - Full SNES P1/P2 Joypad + Uzebox PS/2 / Web Keyboard support
 *   - 3-tab Browser ([SD] / [PUBLIC] / [NET2P]) with UzeNet Public catalog, Host->Client ROM
 *     transfer, and 2-player lockstep netplay on platform "coco"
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
#include "coco_io_vm_gen.h"
#include "coco_bios_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match coco_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_FONT             2u
#define SLOT_LUT_C1           3u
#define SLOT_LUT_C2           4u
#define SLOT_LUT_C3           5u
#define SLOT_LUT_1B           6u
#define SLOT_BIOS             7u

#define UCOCO_CART_MAX        16384ul
/* SPI bank 1 [0, UCOCO_CART_MAX) is the staged cart (served to joiners, booted by netplay);
 * every other bank-1 access stays below UCOCO_CART_MAX, so system ROMs are staged above it. */
#define UCOCO_SYS_STAGE       ((uint16_t)UCOCO_CART_MAX)
#define UCOCO_FLASH_BASIC     0x00000ul /* 8 KiB BASIC.ROM (or 4 KiB Clean-Room BIOS) */
#define UCOCO_FLASH_EXTBAS    0x02000ul /* 8 KiB optional EXTBAS.ROM */
#define UCOCO_FLASH_CART      0x04000ul /* 16 KiB Cartridge (.CCC / .ROM / .BIN) */

/* Browser Menu UI palette indices (UCOCO_PAL_MENU) */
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

#define UCOCO_RX_CAP     560u
#define UCOCO_FRAME_CYC  14917ul /* 0.894886 MHz / 60 Hz NTSC VSync */
#define UCOCO_MAX_ROMS   12u     /* +1 virtual "<COLOR BASIC>" entry */
#define UCOCO_MAX_PUB    8u
#define UCOCO_MAX_ROOMS  6u
#define UCOCO_NET_CHUNK  192u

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

#define NET_STEP_FRAMES 2u
#define NET_LEAD_STEPS  2u
#define NET_RING_SIZE   8u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1UCOCO001";

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[UCOCO_RX_CAP];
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
static uint32_t     g_basic_flash_off  = UCOCO_FLASH_BASIC;
static uint32_t     g_extbas_flash_off = UCOCO_FLASH_EXTBAS;
static uint32_t     g_cart_flash_off   = UCOCO_FLASH_CART;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static uint8_t      g_force_redraw = 0u;
static uint8_t      g_use_flash_bios = 0u;
static uint8_t      g_has_sd_basic = 0u;
static uint8_t      g_has_sd_extbas = 0u;
static uint8_t      g_has_cart = 0u;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_emu_lost = 0u;    /* load failed after the machine was reset: nothing to resume */
static uint8_t      g_init_err = 0u;
static uint8_t      g_scan_y = 0u;
static char         g_cart_name[13];
static uint32_t     g_cart_size = 0ul;
static uint32_t     g_cart_crc32 = 0ul;
static uint8_t      g_cart_kb = 4u;
static uint8_t      g_rg6_mode = 0u; /* 0=Artifact B/O, 1=Artifact O/B, 2=Mono */
static uint8_t      g_vec_table[16];
static uint16_t     g_prev_joy0 = 0u;

/* CoCo 7x8 Keyboard Matrix (8 columns, active-low bits 0..6 = rows 0..6) */
static uint8_t      g_kb_cols[8];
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
static pub_rom_t  g_pub_roms[UCOCO_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UCOCO_MAX_ROOMS];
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

/* Petit FatFs + SD ROM list (index 0 is always virtual "<COLOR BASIC>") */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[UCOCO_MAX_ROMS][13];
static uint8_t g_sd_count = 0u; /* number of .CCC/.ROM/.BIN files (not counting BASIC) */
static uint8_t g_sd_sel = 0u;   /* 0 = <COLOR BASIC>, 1..g_sd_count = SD carts */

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

/* =========================================================================
 * PS/2 Set-2 Keyboard -> Authentic TRS-80 CoCo 7x8 Keyboard Matrix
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
    for (uint8_t i = 0u; i < 8u; i++) g_kb_cols[i] = 0x7Fu;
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

static void kb_set_key(uint8_t row, uint8_t col, uint8_t down) {
    if (row >= 7u || col >= 8u) return;
    uint8_t bit = (uint8_t)(1u << row);
    if (down) g_kb_cols[col] &= (uint8_t)~bit;
    else      g_kb_cols[col] |= bit;
}

/* Map PS/2 Set-2 scancode -> CoCo (row << 4 | col), 0xFF = unmapped */
static uint8_t ps2_to_coco_rc(uint8_t sc, uint8_t ext) {
    if (ext) {
        if (sc == 0x75u) return (3u << 4) | 3u; /* Up */
        if (sc == 0x72u) return (3u << 4) | 4u; /* Down */
        if (sc == 0x6Bu) return (3u << 4) | 5u; /* Left */
        if (sc == 0x74u) return (3u << 4) | 6u; /* Right */
        if (sc == 0x6Cu || sc == 0x71u) return (6u << 4) | 1u; /* Home/Del -> CLEAR */
        return 0xFFu;
    }
    switch (sc) {
        case 0x0Eu: return (0u << 4) | 0u; /* ` -> @ */
        case 0x1Cu: return (0u << 4) | 1u; /* A */
        case 0x32u: return (0u << 4) | 2u; /* B */
        case 0x21u: return (0u << 4) | 3u; /* C */
        case 0x23u: return (0u << 4) | 4u; /* D */
        case 0x24u: return (0u << 4) | 5u; /* E */
        case 0x2Bu: return (0u << 4) | 6u; /* F */
        case 0x34u: return (0u << 4) | 7u; /* G */

        case 0x33u: return (1u << 4) | 0u; /* H */
        case 0x43u: return (1u << 4) | 1u; /* I */
        case 0x3Bu: return (1u << 4) | 2u; /* J */
        case 0x42u: return (1u << 4) | 3u; /* K */
        case 0x4Bu: return (1u << 4) | 4u; /* L */
        case 0x3Au: return (1u << 4) | 5u; /* M */
        case 0x31u: return (1u << 4) | 6u; /* N */
        case 0x44u: return (1u << 4) | 7u; /* O */

        case 0x4Du: return (2u << 4) | 0u; /* P */
        case 0x15u: return (2u << 4) | 1u; /* Q */
        case 0x2Du: return (2u << 4) | 2u; /* R */
        case 0x1Bu: return (2u << 4) | 3u; /* S */
        case 0x2Cu: return (2u << 4) | 4u; /* T */
        case 0x3Cu: return (2u << 4) | 5u; /* U */
        case 0x2Au: return (2u << 4) | 6u; /* V */
        case 0x1Du: return (2u << 4) | 7u; /* W */

        case 0x22u: return (3u << 4) | 0u; /* X */
        case 0x35u: return (3u << 4) | 1u; /* Y */
        case 0x1Au: return (3u << 4) | 2u; /* Z */
        case 0x66u: return (3u << 4) | 5u; /* Backspace -> LEFT */
        case 0x29u: return (3u << 4) | 7u; /* SPACE */

        case 0x45u: return (4u << 4) | 0u; /* 0 */
        case 0x16u: return (4u << 4) | 1u; /* 1 */
        case 0x1Eu: return (4u << 4) | 2u; /* 2 */
        case 0x26u: return (4u << 4) | 3u; /* 3 */
        case 0x25u: return (4u << 4) | 4u; /* 4 */
        case 0x2Eu: return (4u << 4) | 5u; /* 5 */
        case 0x36u: return (4u << 4) | 6u; /* 6 */
        case 0x3Du: return (4u << 4) | 7u; /* 7 */

        case 0x3Eu: return (5u << 4) | 0u; /* 8 */
        case 0x46u: return (5u << 4) | 1u; /* 9 */
        case 0x52u: return (5u << 4) | 2u; /* ' -> : */
        case 0x4Cu: return (5u << 4) | 3u; /* ; */
        case 0x41u: return (5u << 4) | 4u; /* , */
        case 0x4Eu: return (5u << 4) | 5u; /* - */
        case 0x49u: return (5u << 4) | 6u; /* . */
        case 0x4Au: return (5u << 4) | 7u; /* / */

        case 0x5Au: return (6u << 4) | 0u; /* ENTER */
        case 0x76u: return (6u << 4) | 2u; /* ESC -> BREAK */
        case 0x12u:
        case 0x59u: return (6u << 4) | 7u; /* L/R SHIFT */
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
        uint8_t rc = ps2_to_coco_rc(sc, ext);
        if (rc != 0xFFu) kb_set_key((uint8_t)(rc >> 4), (uint8_t)(rc & 0x0Fu), down);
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
        /* Indices in UCOCO_PAL_COCO */
        c_line = 6u; c_bg = 12u; c_tag = 2u; c_txt = 5u; c_act = 15u;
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
        memcpy_P(line + 0, PSTR("COCO"), 4);
    }
    if (g_emu_running && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[5 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 5, PSTR("READY"), 5);
    }
    if (g_hud_toast == 1u)      memcpy_P(line + 18, PSTR("  SAVED!"), 8);
    else if (g_hud_toast == 2u) memcpy_P(line + 18, PSTR(" LOADED!"), 8);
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
 * Generic Coprocessor Init & CoCo 1/2 Machine Wiring (6809 + PIA/SAM/VDG VM)
 * ========================================================================= */
static uint8_t cp_upload_bios_and_luts(void) {
    /* 1. Allocate & zero SLOT_VM_DATA (16 KiB CoCo RAM + VM state) */
    memset(g_io_buf, 0, 16u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, 0u,
                               COCO_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 2. Upload SLOT_VM_CODE (coco_io_vm.c) */
    for (uint16_t off = 0u; off < COCO_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (COCO_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(COCO_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, coco_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   COCO_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 3. Upload SLOT_FONT (MC6847 5x12 64-glyph font = 768 B) */
    for (uint16_t off = 0u; off < 768u; off += 256u) {
        memcpy_P(g_io_buf, coco_mc6847_font + off, 256u);
        if (!cp_arena_upload_chunk(SLOT_FONT, COPROC_BUF_RAW, off, 768u, g_io_buf, 256u, 0u)) return 0u;
    }

    /* 4. Generate & upload 2bpp -> 1bpp color masks (SLOT_LUT_C1..C3) + 1bpp identity (SLOT_LUT_1B) */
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
    for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = (uint8_t)i;
    if (!cp_arena_upload_chunk(SLOT_LUT_1B, COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;

    /* 5. Load real BASIC.ROM (8K) + optional EXTBAS.ROM (8K) from SD (or keep NET-synced flash ROMs), else Clean-Room 4K BIOS */
    if (g_has_sd_basic == 2u) {
        /* Already synced from uzenet-emunet into UCOCO_FLASH_BASIC / UCOCO_FLASH_EXTBAS */
    } else if (g_sd_ok && sd_open_safe("BASIC.ROM") == FR_OK && g_fs.fsize == 8192ul) {
        g_has_sd_basic = 0u;
        g_has_sd_extbas = 0u;
        uint8_t fst = COPROC_FSLOT_ST_MISS;
        if (!cp_flash_slot_open(PSTR("UCOCOBAS"), 8192ul, 0x53444231ul, UCOCO_FLASH_BASIC, &g_basic_flash_off, &fst)) return 0u;
        for (uint16_t off = 0u; off < 8192u; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) return 0u;
            if (fst == COPROC_FSLOT_ST_MISS) {
                if (!cp_flash_write_chunk(g_basic_flash_off + off, g_io_buf, 256u)) return 0u;
            }
            if (off == 8192u - 256u) memcpy(g_vec_table, g_io_buf + 240u, 16u);
        }
        if (fst == COPROC_FSLOT_ST_MISS) cp_flash_slot_commit(PSTR("UCOCOBAS"), 8192ul, 0x53444231ul);
        g_has_sd_basic = 1u;
        if (sd_open_safe("EXTBAS.ROM") == FR_OK && g_fs.fsize == 8192ul) {
            uint8_t est = COPROC_FSLOT_ST_MISS;
            if (cp_flash_slot_open(PSTR("UCOCOEXT"), 8192ul, 0x53444531ul, UCOCO_FLASH_EXTBAS, &g_extbas_flash_off, &est)) {
                for (uint16_t off = 0u; off < 8192u; off += 256u) {
                    UINT br = 0u;
                    if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) break;
                    if (est == COPROC_FSLOT_ST_MISS) {
                        if (!cp_flash_write_chunk(g_extbas_flash_off + off, g_io_buf, 256u)) break;
                    }
                    if (off == 8192u - 256u) g_has_sd_extbas = 1u;
                }
                if (g_has_sd_extbas && est == COPROC_FSLOT_ST_MISS) cp_flash_slot_commit(PSTR("UCOCOEXT"), 8192ul, 0x53444531ul);
            }
        }
    } else {
        g_has_sd_basic = 0u;
        g_has_sd_extbas = 0u;
        uint8_t fst = COPROC_FSLOT_ST_MISS;
        if (g_use_flash_bios) {
            if (!cp_flash_slot_open(PSTR("UCOCOCLN"), 4096ul, 0x434C4E31ul, UCOCO_FLASH_BASIC, &g_basic_flash_off, &fst)) return 0u;
        }
        for (uint16_t off = 0u; off < 4096u; off += 256u) {
            memcpy_P(g_io_buf, coco_bios_rom + off, 256u);
            if (g_use_flash_bios) {
                if (fst == COPROC_FSLOT_ST_MISS) {
                    if (!cp_flash_write_chunk(g_basic_flash_off + off, g_io_buf, 256u)) return 0u;
                }
            } else {
                if (!cp_arena_upload_chunk(SLOT_BIOS, COPROC_BUF_CPU_MEM, off, 4096u, g_io_buf, 256u, 0u)) return 0u;
            }
        }
        if (g_use_flash_bios && fst == COPROC_FSLOT_ST_MISS) cp_flash_slot_commit(PSTR("UCOCOCLN"), 4096ul, 0x434C4E31ul);
        memcpy_P(g_vec_table, coco_bios_rom + 0x0FF0u, 16u);
    }

    /* Copy 6809 hardware vectors ($FFF0-$FFFF) into VM vec_table */
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, COCO_IO_VM_vec_table,
                               COCO_IO_VM_DATA_BYTES, g_vec_table, 16u, 0u)) return 0u;
    return 1u;
}

static uint8_t cp_reset_ucoco_cpu(void) {
    /* Sync vec_table cleanly (coco_init() zeroes 16 KiB CoCo RAM natively in VM!) */
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, COCO_IO_VM_vec_table,
                               COCO_IO_VM_DATA_BYTES, g_vec_table, 16u, 0u)) return 0u;

    /* 1. Configure 6809 16 x 4 KiB CPU_MEM_MAP */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF (and mirrored $4000-$7FFF): 16 KiB CoCo RAM in SLOT_VM_DATA */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(COCO_IO_VM_coco_ram + (uint16_t)p * 4096u);
            mm.r[p + 4u]     = mm.r[p];
        }
        /* $8000-$9FFF: optional real EXTBAS.ROM in Flash */
        if (g_has_sd_extbas) {
            for (uint8_t p = 0u; p < 2u; p++) {
                mm.r[8u + p].kind     = COPROC_MAP_FLASH_RO;
                mm.r[8u + p].slot_off = (uint16_t)((g_extbas_flash_off >> 12) + p);
            }
        }
        /* $A000-$BFFF: Color BASIC ROM (real 8K in Flash or 4K Clean-Room mirrored) */
        for (uint8_t p = 0u; p < 2u; p++) {
            uint8_t bp = g_has_sd_basic ? p : 0u;
            uint8_t in_fl = (g_has_sd_basic || g_use_flash_bios) ? 1u : 0u;
            mm.r[10u + p].kind     = in_fl ? COPROC_MAP_FLASH_RO : COPROC_MAP_ARENA_RO;
            mm.r[10u + p].slot_id  = in_fl ? 0u : SLOT_BIOS;
            mm.r[10u + p].slot_off = in_fl ? (uint16_t)((g_basic_flash_off >> 12) + bp) : 0u;
        }
        /* $C000-$FEFF: optional Cartridge ROM in SPI Flash (mirrored for 4K/8K) */
        if (g_has_cart) {
            uint8_t cart_pages = (uint8_t)(g_cart_kb >> 2);
            if (cart_pages == 0u) cart_pages = 1u;
            for (uint8_t p = 0u; p < 4u; p++) {
                uint8_t mp = (uint8_t)(p % cart_pages);
                mm.r[12u + p].kind     = COPROC_MAP_FLASH_RO;
                mm.r[12u + p].slot_off = (uint16_t)((g_cart_flash_off >> 12) + mp);
            }
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 2. Reset generic Motorola 6809 core FIRST (uses exact BASIC reset vector!) */
    {
        uint16_t reset_pc = ((uint16_t)g_vec_table[14] << 8) | g_vec_table[15];
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6809;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = reset_pc;
        cc.init_sp  = 0x3FFEu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* 3. Reset 894,886 Hz APU pin stream init_cycle=0 to match reset CPU cycles */
    if (g_apu_ready) {
        coproc_apu_op_pin_cfg_t pc;
        pc.op         = COPROC_APU_W_PIN_CFG;
        pc.flags      = COPROC_APU_PIN_ENABLE | COPROC_APU_PIN_FILT_EN | COPROC_APU_PIN_AUTO_CPU_CYC;
        pc.vol        = 230u;
        pc.pan        = 0;
        pc.cpu_hz     = 894886ul;
        pc.init_cycle = 0ul;
        (void)cp_send_cmd(COPROC_CMD_APU_WRITE, &pc, sizeof(pc), COPROC_RSP_ACK);
    }

    /* 4. Install vmcc IO_HOOK_VM on $FF00-$FFFF AFTER CPU_CONFIG so INIT_TICK stays armed! */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0xFF00u;
        ih.io_hi      = 0xFFFFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = COCO_IO_VM_ENTRY_main;
        ih.stack_top  = COCO_IO_VM_STACK_TOP;
        ih.mbox_off   = COCO_IO_VM_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    g_scan_y = 0u;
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


static uint8_t ucoco_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UCOCO_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 30u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        g_video_off = 0u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_use_flash_bios = (pong.arena_cap < 28672ul) ? 1u : 0u;


    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = 192u;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    /* Configure APU + 894,886 Hz cycle-accurate 6-bit DAC / 1-bit speaker pin stream */
    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 1u;
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u;
    ac.out_rate   = 15734ul;
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha   = 200u;
    ac.hp_alpha   = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
        g_apu_ready = 1u;
    }

    if (!cp_upload_bios_and_luts()) { g_init_err = 6u; goto fail; }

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
 * Bitwise CRC32 + Unified Cartridge / BASIC Loader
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

static uint8_t load_basic_only(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u);
    g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;

    g_has_cart = 0u;
    g_cart_size = 0ul;
    g_cart_crc32 = 0ul;
    uint8_t ok = cp_reset_ucoco_cpu();
    if (ok) {
        strcpy_P(g_cart_name, PSTR("COLOR BASIC"));
        g_emu_running = 1u;
        g_emu_lost = 0u;
    } else {
        g_emu_running = 0u;
        g_emu_lost = 1u;
        g_cart_name[0] = '\0';
    }
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_cartridge_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 512ul || fsize > UCOCO_CART_MAX) return 0u;
    WaitVsync(1u);
    g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;

    uint32_t rom_sz = 4096ul;
    if (fsize <= 4096ul)       rom_sz = 4096ul;
    else if (fsize <= 8192ul)  rom_sz = 8192ul;
    else                       rom_sz = 16384ul;

    /* Reset arena so CPU_MEM_MAP flash cache invalidates cleanly for the new cartridge */
    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) goto done;
    if (!cp_upload_bios_and_luts()) goto done;

    uint8_t cst = COPROC_FSLOT_ST_MISS;
    if (!cp_flash_slot_open(PSTR("UCOCOCRT"), rom_sz, fcrc, UCOCO_FLASH_CART, &g_cart_flash_off, &cst)) goto done;
    if (cst == COPROC_FSLOT_ST_MISS) {
        for (uint32_t off = 0ul; off < rom_sz; off += 256ul) {
            uint16_t n = (rom_sz - off > 256ul) ? 256u : (uint16_t)(rom_sz - off);
            if (off < fsize) {
                uint16_t avail = (fsize - off > n) ? n : (uint16_t)(fsize - off);
                UosSpiRead(1u, (uint16_t)off, g_io_buf, avail);
                if (avail < n) memset(g_io_buf + avail, 0xFF, (size_t)(n - avail));
            } else {
                memset(g_io_buf, 0xFF, n);
            }
            if (!cp_flash_write_chunk(g_cart_flash_off + off, g_io_buf, n)) goto done;
        }
        cp_flash_slot_commit(PSTR("UCOCOCRT"), rom_sz, fcrc);
    }

    g_has_cart = 1u;
    g_cart_kb = (uint8_t)(rom_sz >> 10);
    if (cp_reset_ucoco_cpu()) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size = fsize;
        g_cart_crc32 = fcrc;
        g_emu_running = 1u;
        g_emu_lost = 0u;
        ok = 1u;
    }

done:
    if (!ok) {
        /* every goto here is after ARENA_RESET: the old machine is gone */
        g_emu_running = 0u;
        g_emu_lost = 1u;
        g_has_cart = 0u;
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
    if (g_fs.fsize < 512ul || g_fs.fsize > UCOCO_CART_MAX) return 0u;

    UINT br = 0u;
    uint32_t total = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    while (total < UCOCO_CART_MAX) {
        if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
        if (total + br > UCOCO_CART_MAX) br = (UINT)(UCOCO_CART_MAX - total);
        if (total == 0ul) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* SPI mirror overwritten */
        UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }
    if (total < 512ul || total != g_fs.fsize) return 0u; /* SD read error: don't boot a truncated image */
    return load_cartridge_from_spiram(total, ~crc, fname);
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 512ul || want_size > UCOCO_CART_MAX) return 0u;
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
 * SD File Scanner
 * ========================================================================= */
static uint8_t is_coco_cart_name(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".CCC")) == 0) ? 1u : 0u;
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
    while (g_sd_count < UCOCO_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_coco_cart_name(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "coco")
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
        uint16_t want = (total - off > UCOCO_NET_CHUNK) ? UCOCO_NET_CHUNK : (uint16_t)(total - off);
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
                        UosSpiWrite(1u, (uint16_t)(UCOCO_SYS_STAGE + off), d + 10u, n);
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
    if (g_has_sd_basic != 0u || sys_cnt == 0u) return;
    if (!emunet_fetch_sys_to_spiram("BASIC.ROM", 8192ul)) return;
    WaitVsync(1u);
    g_video_off = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t ok = 1u, bst = COPROC_FSLOT_ST_MISS;
    if (!cp_flash_slot_open(PSTR("UCOCOBAS"), 8192ul, 0x4E455431ul, UCOCO_FLASH_BASIC, &g_basic_flash_off, &bst)) ok = 0u;
    for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
        UosSpiRead(1u, (uint16_t)(UCOCO_SYS_STAGE + off), g_io_buf, 256u);
        if (bst == COPROC_FSLOT_ST_MISS) {
            if (!cp_flash_write_chunk(g_basic_flash_off + off, g_io_buf, 256u)) ok = 0u;
        }
        if (ok && off == 8192u - 256u) memcpy(g_vec_table, g_io_buf + 240u, 16u);
    }
    if (ok && bst == COPROC_FSLOT_ST_MISS) cp_flash_slot_commit(PSTR("UCOCOBAS"), 8192ul, 0x4E455431ul);
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    if (!ok) return;
    g_has_sd_basic = 2u;
    if (emunet_fetch_sys_to_spiram("EXTBAS.ROM", 8192ul)) {
        WaitVsync(1u);
        g_video_off = 1u;
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t eok = 1u, est = COPROC_FSLOT_ST_MISS;
        if (!cp_flash_slot_open(PSTR("UCOCOEXT"), 8192ul, 0x4E455432ul, UCOCO_FLASH_EXTBAS, &g_extbas_flash_off, &est)) eok = 0u;
        for (uint16_t off = 0u; off < 8192u && eok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(UCOCO_SYS_STAGE + off), g_io_buf, 256u);
            if (est == COPROC_FSLOT_ST_MISS) {
                if (!cp_flash_write_chunk(g_extbas_flash_off + off, g_io_buf, 256u)) eok = 0u;
            }
        }
        if (eok && est == COPROC_FSLOT_ST_MISS) cp_flash_slot_commit(PSTR("UCOCOEXT"), 8192ul, 0x4E455432ul);
        g_video_off = 0u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (eok) g_has_sd_extbas = 2u;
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

    /* Send HELLO "coco" */
    uint8_t hello[6] = { EN_C_HELLO, 4u, 'c', 'o', 'c', 'o' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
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
    while (g_pub_count < UCOCO_MAX_PUB) {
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
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UCOCO_MAX_PUB && pos + 21u <= dl; i++) {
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
                for (uint8_t i = 0u; i < cnt && g_room_count < UCOCO_MAX_ROOMS && pos + 22u <= dl; i++) {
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
    if (rom->size < 512ul || rom->size > UCOCO_CART_MAX) return 0u;

    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > UCOCO_NET_CHUNK) ? UCOCO_NET_CHUNK : (uint16_t)(rom->size - off);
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
    kb_clear_matrix();
    /* Cold-reset 6809/PIA/SAM/VDG identically on both consoles */
    (void)cp_reset_ucoco_cpu();
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_emu_running = 1u;
    ucoco_video_set_palette(UCOCO_PAL_COCO);
    fb_fill_rows(0u, 192u, 0u);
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
    kb_clear_matrix();
    (void)cp_reset_ucoco_cpu();
    g_emu_running = 1u;
    ucoco_video_set_palette(UCOCO_PAL_COCO);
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
                    uint16_t n = (g_cart_size - off > UCOCO_NET_CHUNK) ? UCOCO_NET_CHUNK : (uint16_t)(g_cart_size - off);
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
    if (!joined || rsize < 512ul || rsize > UCOCO_CART_MAX) return 0u;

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

/* =========================================================================
 * 3-Tab Browser UI ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    /* Classic TRS-80 CoCo Red/Yellow/Green/Blue rainbow stripe header */
    fb_fill_rows(0u,  6u, COL_BLACK);
    fb_fill_rows(6u,  2u, COL_RED);
    fb_fill_rows(8u,  2u, COL_YELLOW);
    fb_fill_rows(10u, 2u, COL_GREEN);
    fb_fill_rows(12u, 2u, COL_SKYBLUE);
    fb_fill_rows(14u, 15u, COL_BLUE);
    fb_draw_text_row(14u, 6u, PSTR("UCOCO TRS-80 COCO 2"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_fill_rows(29u, 1u, COL_GREEN);
    fb_fill_rows(30u, 15u, COL_BLACK);

    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[SD]   ") : PSTR(" SD    "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P]")  : PSTR(" NET2P "), 7);
    fb_draw_text_row(31u, 4u, tabs, COL_CYAN, COL_BLACK, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_DGREEN);

    fb_fill_rows(46u, 108u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        uint8_t total_items = (uint8_t)(g_sd_count + 1u); /* item 0 = <COLOR BASIC> */
        uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t idx = (uint8_t)(first + row);
            if (idx >= total_items) break;
            uint8_t y = (uint8_t)(48u + row * 15u);
            uint8_t sel = (idx == g_sd_sel);
            uint8_t fg = sel ? COL_YELLOW : (idx == 0u ? COL_GREEN : COL_WHITE);
            uint8_t bg = sel ? COL_BLUE : COL_BLACK;
            char line[24];
            line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u) {
                strcpy_P(line + 2, PSTR("<COLOR BASIC>"));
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

    fb_fill_rows(154u, 1u, COL_DGREEN);
    fb_fill_rows(155u, 37u, COL_BLACK);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(157u, 4u, PSTR("A:JOIN X:HOST Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
    } else {
        fb_draw_text_row(157u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_BLACK, 1u, 1u);
    }
    char info[27];
    memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  PSTR("6809E 16K "), 10);
    memcpy_P(info + 10, (g_has_sd_basic == 1u) ? PSTR("ROM:SD ") :
                        (g_has_sd_basic == 2u) ? PSTR("ROM:NET") : PSTR("OPEN   "), 7);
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
    ucoco_video_set_palette(UCOCO_PAL_MENU);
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
                    fb_draw_text_row(84u, 10u, PSTR("BOOTING COLOR BASIC.."), COL_GREEN, COL_BLACK, 1u, 1u);
                    ok = load_basic_only();
                    host_after = 0u;
                } else {
                    fb_draw_text_row(84u, 10u, PSTR("LOADING CARTRIDGE..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                    ok = load_cartridge_from_sd(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    ucoco_video_set_palette(UCOCO_PAL_COCO);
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
                    ucoco_video_set_palette(UCOCO_PAL_COCO);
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
                if (!g_cart_size && g_sd_count > 0u) (void)load_cartridge_from_sd(g_sd_names[0]);
                if (g_cart_size && emunet_host_room()) return;
                fb_draw_text_row(120u, 8u, PSTR("LOAD A CART FIRST!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                fb_draw_text_row(120u, 8u, PSTR("JOIN FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && !g_emu_lost) {
            g_emu_running = 1u;
            ucoco_video_set_palette(UCOCO_PAL_COCO);
            fb_fill_rows(0u, 192u, 0u);
            fb_draw_hud_bar();
            /* Force full VDG repaint on resume. A direct write to host_io[13] was
             * overwritten by coco_fire_next_frame's 16-byte upload before any step ran;
             * the flag must ride that upload. */
            g_force_redraw = 1u;
            g_scan_y = 0u;
            g_prev_joy0 = ReadJoypad(0);
            return;
        }
    }
}

/* =========================================================================
 * Encode SNES Pads + CoCo Keyboard Matrix -> VM host_io[16]
 * ========================================================================= */
static void encode_ucoco_host_io(uint16_t j0, uint16_t j1, uint8_t out[16], uint8_t force_redraw) {
    if (g_net_state != NET_OFF) {
        /* Deterministic lockstep netplay: clear local keyboard to keep both peers in sync */
        for (uint8_t i = 0u; i < 8u; i++) out[i] = 0x7Fu;
    } else {
        for (uint8_t i = 0u; i < 8u; i++) out[i] = g_kb_cols[i];
    }
    /* CoCo Analog Joysticks (0..63, center 31) */
    out[8]  = (j0 & BTN_RIGHT) ? 58u : ((j0 & BTN_LEFT) ? 5u : 31u);
    out[9]  = (j0 & BTN_DOWN)  ? 58u : ((j0 & BTN_UP)   ? 5u : 31u);
    out[10] = (j1 & BTN_RIGHT) ? 58u : ((j1 & BTN_LEFT) ? 5u : 31u);
    out[11] = (j1 & BTN_DOWN)  ? 58u : ((j1 & BTN_UP)   ? 5u : 31u);

    uint8_t fire = 0xFFu;
    if (j0 & (BTN_A | BTN_B | BTN_Y | BTN_START)) fire &= (uint8_t)~0x01u; /* P1 Right Fire -> PA0 */
    if (j1 & (BTN_A | BTN_B | BTN_Y | BTN_START)) fire &= (uint8_t)~0x02u; /* P2 Left  Fire -> PA1 */
    out[12] = fire;

    out[13] = (uint8_t)((force_redraw ? 1u : 0u) |
                        (g_rg6_mode == 1u ? 2u : 0u) |
                        (g_rg6_mode == 2u ? 4u : 0u) |
                        (g_has_cart ? 8u : 0u));
    out[14] = 0u;
    out[15] = 0u;
}

/* =========================================================================
 * Wave 2 FRAME_SYNC + DEFER_RSP + STATE_SNAP (with Wave 1 Fallback)
 * ========================================================================= */
static void coco_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    coproc_cmd_cpu_step_t cs = { 0ul, 0u, 0u };
    (void)cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT);
}

static void coco_decode_batch_strips(const uint8_t *pl, uint16_t len,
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

static void coco_fire_next_frame(uint16_t j0, uint16_t j1) {
    uint8_t hio[16];
    encode_ucoco_host_io(j0, j1, hio, g_force_redraw);
    g_force_redraw = 0u;
    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, COCO_IO_VM_host_io,
                                COCO_IO_VM_DATA_BYTES, hio, 16u, 1u);
    coproc_cmd_cpu_step_t cs = { UCOCO_FRAME_CYC, 0u, 0u };
    (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_DEFER_RSP, &cs, sizeof(cs), 0u);
    g_async_inflight = 1u;
}

static void coco_vblank_exchange(uint16_t j0, uint16_t j1) {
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

        coco_fire_next_frame(j0, j1);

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
                coco_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                         rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    coco_drain_async();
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
    coco_fire_next_frame(j0, j1);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            coco_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                     rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void coco_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    coco_drain_async();
    if (!is_load) {
        uint8_t fst = 0u;
        g_snap_gen++;
        if (!cp_flash_slot_open(PSTR("UCOCOSNP"), 65536ul, g_snap_gen, 0x10000ul, &g_snap_flash_off, &fst)) return;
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
                    cp_flash_slot_commit(PSTR("UCOCOSNP"), 65536ul, g_snap_gen);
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
    fb_fill_rows(10u, 2u, COL_SKYBLUE);
    fb_draw_text_row(18u, 8u, PSTR("UCOCO TRS-80 COCO 2"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("6809E + MC6847 + DAC"), COL_GREEN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLACK, 1u, 1u);

    if (!ucoco_coproc_init()) {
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
            coco_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        } else if ((pressed0 & BTN_SELECT) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            coco_drain_async();
            run_sd_browser();
            continue;
        } else if ((pressed0 & (BTN_SL | BTN_SR)) && !(j0 & BTN_SELECT)) {
            g_rg6_mode = (uint8_t)((g_rg6_mode + 1u) % 3u);
            g_force_redraw = 1u;
            memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
            g_scan_strip = 0u;
        }

        if (g_net_state != NET_OFF) {
            coco_drain_async();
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

        coco_vblank_exchange(j0, j1);
    next_frame:;
    }
}
