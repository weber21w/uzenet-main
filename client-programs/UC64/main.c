/*
 * UC64 — Commodore 64 (1982) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (100% generic coprocessor primitives — ZERO C64 firmware hardcoding!):
 *   - MOS 6510-compatible CPU @ 1.022727 MHz NTSC (17,045 cyc/frame) via COPROC_CPU_6502
 *   - Up to 44 KiB usable RAM ($0000-$9FFF + $C000-$CFFF) on 64 KiB hosts; 16 KiB fallback on ESP8266
 *   - Client-side vmcc IO_HOOK_VM (c64_io_vm.c) trapping $D000-$DFFF:
 *       * VIC-II ($D000-$D3FF): 40x25 Text, Multicolor Text, ECM, Hi-Res & Multicolor Bitmap,
 *         all 8 Hardware Sprites (Multicolor, X/Y expand, HW collisions), Raster IRQ
 *       * SID 6581/8580 ($D400-$D7FF): 3 native APU voices (SID_COMBO, ADSR_EXP, Hard Sync,
 *         Ring Mod, 23-bit LFSR Noise, SVF LP/BP/HP Filter) @ 15,734 Hz FAST16 ADPCM4
 *       * Color RAM ($D800-$DBFF): 1000-byte 4-bit C64 Pepto 16-color RAM
 *       * CIA1 & CIA2 ($DC00-$DDFF): 8x8 Keyboard Matrix, Dual Joysticks (Port 2 & Port 1), 60 Hz IRQ
 *   - Auto-loads real KERNAL.ROM / BASIC.ROM / CHAR.ROM from SD or uzenet-emunet ("c64"),
 *     with built-in Clean-Room Open KERNAL + BASIC V2 + 4x8 PETSCII font fallback
 *   - Loads .PRG (auto-detects BASIC SYS stubs), .CRT (8K/16K CCS64/VICE carts), and .BIN/.ROM
 *   - 3-tab Browser ([SD] / [PUBLIC] / [NET2P]) on uzenet-emunet platform "c64"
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
#include "../common/emunet_party.h"
#include "c64_io_vm_gen.h"
#include "c64_os_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (slots 0..3 must match c64_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_FONT             2u
#define SLOT_LUT_1B           3u
#define SLOT_RAM_HI           4u  /* Optional 28 KiB ($4000-$9FFF 24K + $C000-$CFFF 4K) on 64K hosts */

#define UC64_PROG_MAX         40960ul
/* Scratch area in SPI bank 1 for system ROMs (KERNAL/BASIC/CHAR, <= 8 KiB) on their way to
 * flash/arena. It sits above the staged program (0..UC64_PROG_MAX-1), which must survive an
 * emunet connect because it is what a host serves to joiners. */
#define UC64_SPI_SYS_STAGE    ((uint16_t)UC64_PROG_MAX)
typedef char uc64_sys_stage_fits_bank1[(UC64_PROG_MAX + 8192ul <= 65536ul) ? 1 : -1];
#define UC64_RAM_HI_BYTES     28672u  /* 24 KiB ($4000-$9FFF) + 4 KiB ($C000-$CFFF) */
#define UC64_FLASH_BASIC      0x00000ul /* 8 KiB BASIC.ROM  ($A000-$BFFF, pages 0..1) */
#define UC64_FLASH_KERNAL     0x02000ul /* 8 KiB KERNAL.ROM ($E000-$FFFF, pages 2..3) */
#define UC64_FLASH_OPEN_K     0x03000ul /* 4 KiB Open KERNAL ($F000-$FFFF, page 3)    */
#define UC64_FLASH_CART       0x05000ul /* Up to 16 KiB .CRT/.BIN ($8000-$BFFF, pages 5..8) */
#define UC64_FLASH_SCRATCH_SZ 36864ul   /* 9 pages (36 KiB): BASIC + KERNAL + 16K Cart */
static uint32_t g_flash_base    = 0ul;
static uint16_t g_flash_base_pg = 0u;

/* Browser Menu UI palette indices (UC64_PAL_MENU) */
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

#define UC64_RX_CAP     512u
#define UC64_FRAME_CYC  17045ul /* 1.022727 MHz / 60 Hz NTSC */
#define UC64_MAX_ROMS   15u     /* +1 virtual "<C64 BASIC V2>" entry */
#define UC64_MAX_PUB    8u
#define UC64_MAX_ROOMS  6u
#define UC64_NET_CHUNK  192u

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
#define EN_S_STEP_INPUTS  0xB0u

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF      0u
#define NET_PLAYING  1u

#define NET_STEP_FRAMES 2u
#define NET_LEAD_STEPS  2u
#define NET_RING_SIZE   8u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1UC640001";

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[UC64_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_44k = 0u;     /* 1 = 64 KiB arena (44K RAM); 0 = 30 KiB (16K RAM) */
static uint8_t      g_has_kernal = 0u;  /* 0=Open KERNAL, 1=SD, 2=NET */
static uint8_t      g_has_basic  = 0u;  /* 0=Open, 1=SD, 2=NET */
static uint8_t      g_has_char   = 0u;  /* 0=Open PETSCII, 1=SD, 2=NET */
static uint8_t      g_cart_pages = 0u;  /* 0=none, 2=8K ($8000-$9FFF), 4=16K ($8000-$BFFF) */
static uint8_t      g_emu_running = 0u;
static uint8_t      g_init_err = 0u;
static uint8_t      g_scan_y = 0u;
static uint8_t      g_swap_joy = 0u;    /* 0=Port2(standard), 1=Port1 */
static char         g_prog_name[13];
static uint32_t     g_prog_size = 0ul;
static uint8_t      g_machine_lost = 0u;   /* a failed load destroyed the running machine: no resume */
static uint8_t      g_force_pending = 0u;  /* screen repainted outside the VM: force a redraw until a step carries it */
static uint32_t     g_prog_crc32 = 0ul;

/* PS/2 Set-2 Keyboard -> Authentic C64 8x8 Matrix + Direct ASCII + Arrow Joy */
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_shift = 0u;
static uint8_t      g_kb_ctrl = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_nav_press = 0u;
static uint8_t      g_kb_last_ascii = 0u;
static uint8_t      g_kb_seq = 0u;
static uint8_t      g_kb_mat[8] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static uint8_t      g_kb_joy_held = 0u; /* bit0=U,1=D,2=L,3=R,4=Fire */
static uint16_t     g_prev_joy0 = 0u;

/* FAST16 4-bit ADPCM audio decoder state */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

/* UzeNet Emunet Browser & 2P Netplay State */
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
static uint8_t    g_net_room = 0u;
static uint8_t    g_net_seat = 0u;
static pub_rom_t  g_pub_roms[UC64_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UC64_MAX_ROOMS];
static uint8_t    g_room_count = 0u;
static uint8_t    g_room_sel = 0u;

static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u;
static uint16_t   g_net_send_step = 0u;
static uint8_t    g_net_subframe = 0u;
static uint16_t   g_net_accum_j = 0u;
static uint16_t   g_net_p1_j = 0u;
static uint16_t   g_net_p2_j = 0u;

/* Petit FatFs + SD Program list (index 0 is virtual "<C64 BASIC V2>") */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[UC64_MAX_ROMS][13];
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

static uint8_t cp_flash_open_scratch(void) {
    coproc_cmd_flash_slot_t fs;
    memset(&fs, 0, sizeof(fs));
    fs.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(fs.tag, PSTR("UC64SCR0"), 8u);
    fs.byte_len = UC64_FLASH_SCRATCH_SZ;
    fs.crc32    = 0x00645CA7ul;
    for (uint8_t tries = 0u; tries < 2u; tries++) {
        if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &fs, sizeof(fs), COPROC_RSP_FLASH_SLOT)) return 0u;
        if (g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) return 0u;
        coproc_rsp_flash_slot_t rsp;
        memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
        if (rsp.status == COPROC_FSLOT_ST_MISS) {
            g_flash_base    = rsp.flash_offset;
            g_flash_base_pg = (uint16_t)(g_flash_base >> 12);
            return 1u;
        }
        if (rsp.status == COPROC_FSLOT_ST_HIT) { fs.crc32 ^= 1ul; continue; }
        return 0u;
    }
    return 0u;
}

static uint8_t cp_flash_write_chunk(uint32_t flash_off, const uint8_t *src, uint16_t len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_flash_write_t) + len);
    coproc_cmd_flash_write_t cmd;
    cmd.flash_offset = g_flash_base + flash_off;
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

/* =========================================================================
 * SPI RAM / Petit FatFs Helpers
 * ========================================================================= */
static void spi_restore_fast(void) {
    PORTD |= _BV(PD6);
    SPCR = _BV(SPE) | _BV(MSTR);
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

static FRESULT sd_read_safe(void *buf, UINT cnt, UINT *br) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_read(buf, cnt, br);
    spi_restore_fast();
    SREG = sreg;
    return fr;
}

/* =========================================================================
 * 4bpp SPI RAM Menu & HUD Renderer
 * ========================================================================= */
static void fb_write_row(uint16_t y, const uint8_t *row80) {
    if (y >= COLECO_FB_H) return;
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row80, COLECO_FB_STRIDE);
}

static void fb_fill_rows(uint16_t y0, uint16_t h, uint8_t col) {
    uint8_t pair = (uint8_t)((col << 4) | (col & 0x0Fu));
    memset(g_row_buf, pair, COLECO_FB_STRIDE);
    for (uint16_t y = y0; y < (uint16_t)(y0 + h) && y < COLECO_FB_H; y++) {
        fb_write_row(y, g_row_buf);
    }
}

static void fb_draw_text_row(uint16_t y0, uint8_t x_px, const char *str,
                             uint8_t fg, uint8_t bg, uint8_t is_pgm, uint8_t clear_bg) {
    uint8_t bg_pair = (uint8_t)((bg << 4) | (bg & 0x0Fu));
    for (uint8_t r = 0u; r < 8u; r++) {
        uint16_t y = (uint16_t)(y0 + r);
        if (y >= COLECO_FB_H) break;
        if (clear_bg) memset(g_row_buf, bg_pair, COLECO_FB_STRIDE);
        else UosSpiRead(0u, (uint16_t)(y * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
        uint8_t cx = x_px;
        const char *p = str;
        while (cx < COLECO_FB_W) {
            char ch = is_pgm ? (char)pgm_read_byte(p++) : *p++;
            if (!ch) break;
            if (ch < 32 || ch > 126) ch = ' ';
            uint8_t gi = (uint8_t)(ch - 32);
            for (uint8_t col = 0u; col < 5u; col++) {
                uint8_t px = (uint8_t)(cx + col);
                if (px >= COLECO_FB_W) break;
                uint8_t bits = (r < 7u) ? pgm_read_byte(&hud_font5x7[gi][col]) : 0u;
                uint8_t c = ((bits >> r) & 1u) ? fg : bg;
                if (px & 1u) g_row_buf[px >> 1] = (uint8_t)((g_row_buf[px >> 1] & 0xF0u) | (c & 0x0Fu));
                else         g_row_buf[px >> 1] = (uint8_t)((g_row_buf[px >> 1] & 0x0Fu) | (uint8_t)(c << 4));
            }
            cx = (uint8_t)(cx + 6u);
        }
        fb_write_row(y, g_row_buf);
    }
}

static void fb_draw_hud_bar(void) {
    /* 160x8 bottom strip on rows 200..207: C64 Light Blue (14) bar when running, Dark Blue in menu */
    if (!g_emu_running) {
        fb_fill_rows(COLECO_HUD_Y, COLECO_HUD_H, COL_BLUE);
        fb_draw_text_row(COLECO_HUD_Y, 4u, PSTR("UC64  L/R:TAB  A:LOAD"), COL_WHITE, COL_BLUE, 1u, 0u);
        return;
    }
    /* In C64 palette: 14=Light Blue, 6=Dark Blue, 1=White, 7=Yellow */
    uint8_t bg = 14u;
    uint8_t fg = 6u;
    fb_fill_rows(COLECO_HUD_Y, COLECO_HUD_H, bg);
    char line[27];
    if (g_net_state == NET_PLAYING) {
        strcpy_P(line, PSTR("2P "));
        strncpy(line + 3, g_prog_name, 10);
        line[13] = '\0';
        strcat_P(line, PSTR(" SEL:MENU"));
    } else {
        strncpy(line, g_prog_name, 11);
        line[11] = '\0';
        strcat_P(line, g_swap_joy ? " J1 SEL:MN" : " J2 SEL:MN");
    }
    fb_draw_text_row(COLECO_HUD_Y, 2u, line, fg, bg, 0u, 0u);
}

/* =========================================================================
 * PS/2 Keyboard (Uzebox Port 2 Adapter) -> C64 8x8 Matrix + Direct ASCII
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

static void kb_init(void) {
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

static uint8_t kb_recv_byte(uint8_t *out) {
    if (!g_kb_ps2_present) return 0u;
    ps2_start();
    uint8_t sc = ps2_xfer(0x00u);
    (void)ps2_xfer(0x01u);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    if (sc == 0u || sc == 0xFFu) return 0u;
    *out = sc;
    return 1u;
}

/* Map PS/2 Set-2 scancode -> C64 8x8 matrix (row<<3 | col), or 0xFF if unmapped */
static uint8_t ps2_to_c64_matrix(uint8_t sc, uint8_t ext) {
    if (ext) {
        if (sc == 0x74u) return (0u << 3) | 2u; /* Right -> CRSR R */
        if (sc == 0x72u) return (0u << 3) | 7u; /* Down  -> CRSR D */
        if (sc == 0x6Cu) return (6u << 3) | 3u; /* Home  -> CLR/HOME */
        return 0xFFu;
    }
    switch (sc) {
        case 0x66u: return (0u << 3) | 0u; /* Backspace -> DEL */
        case 0x5Au: return (0u << 3) | 1u; /* Enter -> RETURN */
        case 0x05u: return (0u << 3) | 4u; /* F1 */
        case 0x04u: return (0u << 3) | 5u; /* F3 */
        case 0x03u: return (0u << 3) | 6u; /* F5 */
        case 0x83u: return (0u << 3) | 3u; /* F7 */
        case 0x26u: return (1u << 3) | 0u; /* 3 */
        case 0x1Du: return (1u << 3) | 1u; /* W */
        case 0x1Cu: return (1u << 3) | 2u; /* A */
        case 0x25u: return (1u << 3) | 3u; /* 4 */
        case 0x1Au: return (1u << 3) | 4u; /* Z */
        case 0x1Bu: return (1u << 3) | 5u; /* S */
        case 0x24u: return (1u << 3) | 6u; /* E */
        case 0x12u: return (1u << 3) | 7u; /* LSHIFT */
        case 0x2Eu: return (2u << 3) | 0u; /* 5 */
        case 0x2Du: return (2u << 3) | 1u; /* R */
        case 0x23u: return (2u << 3) | 2u; /* D */
        case 0x36u: return (2u << 3) | 3u; /* 6 */
        case 0x21u: return (2u << 3) | 4u; /* C */
        case 0x2Bu: return (2u << 3) | 5u; /* F */
        case 0x2Cu: return (2u << 3) | 6u; /* T */
        case 0x22u: return (2u << 3) | 7u; /* X */
        case 0x3Du: return (3u << 3) | 0u; /* 7 */
        case 0x35u: return (3u << 3) | 1u; /* Y */
        case 0x34u: return (3u << 3) | 2u; /* G */
        case 0x3Eu: return (3u << 3) | 3u; /* 8 */
        case 0x32u: return (3u << 3) | 4u; /* B */
        case 0x33u: return (3u << 3) | 5u; /* H */
        case 0x3Cu: return (3u << 3) | 6u; /* U */
        case 0x2Au: return (3u << 3) | 7u; /* V */
        case 0x46u: return (4u << 3) | 0u; /* 9 */
        case 0x43u: return (4u << 3) | 1u; /* I */
        case 0x3Bu: return (4u << 3) | 2u; /* J */
        case 0x45u: return (4u << 3) | 3u; /* 0 */
        case 0x3Au: return (4u << 3) | 4u; /* M */
        case 0x42u: return (4u << 3) | 5u; /* K */
        case 0x44u: return (4u << 3) | 6u; /* O */
        case 0x31u: return (4u << 3) | 7u; /* N */
        case 0x4Eu: return (5u << 3) | 3u; /* - */
        case 0x4Du: return (5u << 3) | 1u; /* P */
        case 0x4Bu: return (5u << 3) | 2u; /* L */
        case 0x55u: return (6u << 3) | 5u; /* = */
        case 0x49u: return (5u << 3) | 4u; /* . */
        case 0x4Cu: return (5u << 3) | 5u; /* : / ; */
        case 0x54u: return (5u << 3) | 6u; /* [ -> @ */
        case 0x41u: return (5u << 3) | 7u; /* , */
        case 0x5Bu: return (6u << 3) | 1u; /* ] -> * */
        case 0x52u: return (6u << 3) | 2u; /* ' -> ; */
        case 0x59u: return (6u << 3) | 4u; /* RSHIFT */
        case 0x4Au: return (6u << 3) | 7u; /* / */
        case 0x16u: return (7u << 3) | 0u; /* 1 */
        case 0x0Eu: return (7u << 3) | 1u; /* ` -> <- */
        case 0x14u: return (7u << 3) | 2u; /* CTRL */
        case 0x1Eu: return (7u << 3) | 3u; /* 2 */
        case 0x29u: return (7u << 3) | 4u; /* SPACE */
        case 0x11u: return (7u << 3) | 5u; /* ALT -> C= */
        case 0x15u: return (7u << 3) | 6u; /* Q */
        case 0x0Du: return (7u << 3) | 7u; /* TAB -> RUN/STOP */
        default:    return 0xFFu;
    }
}

static uint8_t ps2_to_ascii(uint8_t sc, uint8_t shift, uint8_t ctrl) {
    if (sc == 0x5Au) return 0x0Du; /* Enter */
    if (sc == 0x66u) return 0x14u; /* Backspace -> C64 DEL */
    if (sc == 0x29u) return ' ';
    uint8_t ch = 0u;
    switch (sc) {
        case 0x1Cu: ch = 'A'; break; case 0x32u: ch = 'B'; break; case 0x21u: ch = 'C'; break;
        case 0x23u: ch = 'D'; break; case 0x24u: ch = 'E'; break; case 0x2Bu: ch = 'F'; break;
        case 0x34u: ch = 'G'; break; case 0x33u: ch = 'H'; break; case 0x43u: ch = 'I'; break;
        case 0x3Bu: ch = 'J'; break; case 0x42u: ch = 'K'; break; case 0x4Bu: ch = 'L'; break;
        case 0x3Au: ch = 'M'; break; case 0x31u: ch = 'N'; break; case 0x44u: ch = 'O'; break;
        case 0x4Du: ch = 'P'; break; case 0x15u: ch = 'Q'; break; case 0x2Du: ch = 'R'; break;
        case 0x1Bu: ch = 'S'; break; case 0x2Cu: ch = 'T'; break; case 0x3Cu: ch = 'U'; break;
        case 0x2Au: ch = 'V'; break; case 0x1Du: ch = 'W'; break; case 0x22u: ch = 'X'; break;
        case 0x35u: ch = 'Y'; break; case 0x1Au: ch = 'Z'; break;
        case 0x45u: ch = shift ? ')' : '0'; break;
        case 0x16u: ch = shift ? '!' : '1'; break;
        case 0x1Eu: ch = shift ? '@' : '2'; break;
        case 0x26u: ch = shift ? '#' : '3'; break;
        case 0x25u: ch = shift ? '$' : '4'; break;
        case 0x2Eu: ch = shift ? '%' : '5'; break;
        case 0x36u: ch = shift ? '^' : '6'; break;
        case 0x3Du: ch = shift ? '&' : '7'; break;
        case 0x3Eu: ch = shift ? '*' : '8'; break;
        case 0x46u: ch = shift ? '(' : '9'; break;
        case 0x4Eu: ch = shift ? '_' : '-'; break;
        case 0x55u: ch = shift ? '+' : '='; break;
        case 0x4Cu: ch = shift ? ':' : ';'; break;
        case 0x52u: ch = shift ? '"' : '\''; break;
        case 0x41u: ch = shift ? '<' : ','; break;
        case 0x49u: ch = shift ? '>' : '.'; break;
        case 0x4Au: ch = shift ? '?' : '/'; break;
        case 0x54u: ch = '['; break;
        case 0x5Bu: ch = ']'; break;
        default: break;
    }
    if (ctrl && ch >= 'A' && ch <= 'Z') return (uint8_t)(ch - 'A' + 1u);
    return ch;
}

static void kb_poll_ps2(void) {
    uint8_t sc = 0u;
    for (uint8_t n = 0u; n < 8u && kb_recv_byte(&sc); n++) {
        if (sc == 0xF0u) { g_kb_is_up = 1u; continue; }
        if (sc == 0xE0u) { g_kb_is_ext = 1u; continue; }
        uint8_t up = g_kb_is_up;
        uint8_t ext = g_kb_is_ext;
        g_kb_is_up = 0u; g_kb_is_ext = 0u;

        if (!ext && (sc == 0x12u || sc == 0x59u)) g_kb_shift = up ? 0u : 1u;
        if (sc == 0x14u) g_kb_ctrl = up ? 0u : 1u;
        if (!up && !ext && (sc == 0x76u || sc == 0x09u)) { g_kb_menu_req = 1u; continue; }

        /* Update real 8x8 C64 CIA1 matrix */
        uint8_t mc = ps2_to_c64_matrix(sc, ext);
        if (mc != 0xFFu) {
            uint8_t r = (uint8_t)(mc >> 3);
            uint8_t bit = (uint8_t)(1u << (mc & 7u));
            if (up) g_kb_mat[r] |= bit;
            else    g_kb_mat[r] &= (uint8_t)~bit;
        }

        /* Arrow keys + Space -> Joystick helper & Menu nav */
        if (ext) {
            uint8_t jbit = 0u;
            if (sc == 0x75u) { jbit = 0x01u; if (!up) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x72u) { jbit = 0x02u; if (!up) g_kb_nav_press |= 0x02u; }
            else if (sc == 0x6Bu) { jbit = 0x04u; if (!up) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x74u) { jbit = 0x08u; if (!up) g_kb_nav_press |= 0x08u; }
            if (jbit) {
                if (up) g_kb_joy_held &= (uint8_t)~jbit;
                else    g_kb_joy_held |= jbit;
            }
            continue;
        }
        if (sc == 0x29u) {
            if (up) g_kb_joy_held &= (uint8_t)~0x10u;
            else    g_kb_joy_held |= 0x10u;
        }
        if (!up) {
            if (sc == 0x5Au) g_kb_nav_press |= 0x10u;
            uint8_t ch = ps2_to_ascii(sc, g_kb_shift, g_kb_ctrl);
            if (ch) {
                g_kb_last_ascii = ch;
                g_kb_seq++;
            }
        }
    }
}

/* =========================================================================
 * Coprocessor Audio Callback (15,734 Hz FAST16 ADPCM4 -> HSync Mixer)
 * ========================================================================= */
static uint8_t adpcm4_decode_nib(uint8_t nib) {
    uint8_t mag = (uint8_t)(nib & 0x07u);
    int16_t step = (int16_t)pgm_read_byte(&k_adpcm4_steps[g_adpcm_state]);
    int16_t delta = (int16_t)((((uint16_t)step * (uint16_t)(mag * 2u + 1u)) + 4u) >> 3); /* match firmware encoder rounding */
    if (delta < 1) delta = 1; else if (delta > 127) delta = 127;
    if (nib & 0x08u) delta = -delta;
    int16_t acc = (int16_t)g_adpcm_accum + delta;
    if (acc < 0) acc = 0; else if (acc > 255) acc = 255;
    g_adpcm_accum = (uint8_t)acc;
    int8_t st = (int8_t)g_adpcm_state + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (st < 0) st = 0; else if (st > 15) st = 15;
    g_adpcm_state = (uint8_t)st;
    return g_adpcm_accum;
}

uint8_t UosCoprocAudioRender(uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_emu_running) {
        return 0u;
    }
    coproc_cmd_apu_render_t ren;
    ren.sample_count = samples;
    ren.out_fmt      = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ren.flags        = 0u;
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) {
        return 0u;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        return 0u;
    }
    const uint8_t *ad = pl + sizeof(coproc_rsp_apu_pcm_t);
    uint16_t nbytes = (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t));
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < nbytes && out < samples; i++) {
        uint8_t b = ad[i];
        dst[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < samples) dst[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < samples) dst[out++] = 128u;
    return 1u;
}

/* =========================================================================
 * Helper: Downsample 4 KiB Real C64 CHAR.ROM (256 x 8x8) -> 2 KiB 4x8 SLOT_FONT
 * ========================================================================= */
static uint8_t pack_char_8to4(uint8_t b) {
    uint8_t o = 0u;
    if (b & 0xC0u) o |= 0x80u;
    if (b & 0x30u) o |= 0x40u;
    if (b & 0x0Cu) o |= 0x20u;
    if (b & 0x03u) o |= 0x10u;
    return o;
}

static uint8_t upload_char_rom_from_spiram_bank1(void) {
    /* CHAR.ROM in SPI RAM Bank 1 @ UC64_SPI_SYS_STAGE: +0..1023 = Upper 0..127 (128*8), +2048..3071 = Lower 0..127 (128*8) */
    for (uint8_t half = 0u; half < 2u; half++) {
        uint16_t src_base = (uint16_t)(UC64_SPI_SYS_STAGE + (half ? 2048u : 0u));
        uint16_t dst_base = half ? 1024u : 0u;
        for (uint16_t off = 0u; off < 1024u; off += 256u) {
            UosSpiRead(1u, (uint16_t)(src_base + off), g_io_buf, 256u);
            for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = pack_char_8to4(g_io_buf[i]);
            if (!cp_arena_upload_chunk(SLOT_FONT, COPROC_BUF_RAW, (uint16_t)(dst_base + off),
                                       C64_FONT_BYTES, g_io_buf, 256u, 0u)) return 0u;
        }
    }
    return 1u;
}

/* =========================================================================
 * Generic Coprocessor Init & Commodore 64 Machine Wiring
 * ========================================================================= */
static uint8_t cp_upload_rom_and_luts(void) {
    /* 1. Allocate SLOT_VM_DATA (16 KiB base C64 RAM + 1 KiB Color RAM + VM state) */
    memset(g_io_buf, 0, 16u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, 0u,
                               C64_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 2. Upload SLOT_VM_CODE (c64_io_vm.c) */
    for (uint16_t off = 0u; off < C64_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (C64_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(C64_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, c64_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   C64_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 3. Upload SLOT_FONT (2 KiB PETSCII 4x8: 128 Upper/Gfx + 128 Lower/Upper) */
    if (g_sd_ok && sd_open_safe("CHAR.ROM") == FR_OK && g_fs.fsize == 4096ul) {
        for (uint16_t off = 0u; off < 4096u; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) break;
            UosSpiWrite(1u, (uint16_t)(UC64_SPI_SYS_STAGE + off), g_io_buf, 256u);
        }
        if (upload_char_rom_from_spiram_bank1()) g_has_char = 1u;
    }
    if (!g_has_char) {
        for (uint16_t off = 0u; off < C64_FONT_BYTES; off += 256u) {
            memcpy_P(g_io_buf, c64_font_4x8 + off, 256u);
            if (!cp_arena_upload_chunk(SLOT_FONT, COPROC_BUF_RAW, off,
                                       C64_FONT_BYTES, g_io_buf, 256u, 0u)) return 0u;
        }
    }

    /* 4. Upload SLOT_LUT_1B (256 B identity 1bpp bitplane LUT) */
    for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = (uint8_t)i;
    if (!cp_arena_upload_chunk(SLOT_LUT_1B, COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;

    /* 5. Allocate optional 28 KiB high RAM ($4000-$9FFF + $C000-$CFFF) on 64K hosts */
    if (g_has_44k) {
        memset(g_io_buf, 0, 16u);
        if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW, 0u,
                                   UC64_RAM_HI_BYTES, g_io_buf, 4u, 0u)) return 0u;
    }

    /* 6. Load real KERNAL.ROM (8K) & BASIC.ROM (8K) from SD if present, else Open KERNAL */
    if (g_sd_ok && sd_open_safe("BASIC.ROM") == FR_OK && g_fs.fsize == 8192ul) {
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) ok = 0u;
            else if (!cp_flash_write_chunk(UC64_FLASH_BASIC + off, g_io_buf, 256u)) ok = 0u;
        }
        if (ok) g_has_basic = 1u;
    }
    if (g_sd_ok && sd_open_safe("KERNAL.ROM") == FR_OK && g_fs.fsize == 8192ul) {
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) ok = 0u;
            else if (!cp_flash_write_chunk(UC64_FLASH_KERNAL + off, g_io_buf, 256u)) ok = 0u;
        }
        if (ok) g_has_kernal = 1u;
    }
    if (!g_has_kernal) {
        for (uint16_t off = 0u; off < C64_OPEN_KERNAL_BYTES; off += 256u) {
            memcpy_P(g_io_buf, c64_open_kernal + off, 256u);
            if (!cp_flash_write_chunk(UC64_FLASH_OPEN_K + off, g_io_buf, 256u)) return 0u;
        }
    }
    return 1u;
}

static uint8_t cp_reset_c64_cpu(uint16_t init_pc, uint8_t keep_ram) {
    /* 1. Configure 6502 16 x 4 KiB CPU_MEM_MAP */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF: 16 KiB base C64 RAM in SLOT_VM_DATA */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(C64_IO_VM_c64_ram + (uint16_t)p * 4096u);
        }
        /* $4000-$9FFF (24K) + $C000-$CFFF (4K) in SLOT_RAM_HI on 64K hosts */
        if (g_has_44k) {
            for (uint8_t p = 0u; p < 6u; p++) {
                mm.r[4u + p].kind     = COPROC_MAP_ARENA_RW;
                mm.r[4u + p].slot_id  = SLOT_RAM_HI;
                mm.r[4u + p].slot_off = (uint16_t)p * 4096u;
            }
            mm.r[12].kind     = COPROC_MAP_ARENA_RW;
            mm.r[12].slot_id  = SLOT_RAM_HI;
            mm.r[12].slot_off = 24576u;
        }
        /* $A000-$BFFF: 8 KiB BASIC.ROM (if loaded) */
        if (g_has_basic) {
            mm.r[10].kind = COPROC_MAP_FLASH_RO; mm.r[10].slot_off = (uint16_t)(g_flash_base_pg + 0u);
            mm.r[11].kind = COPROC_MAP_FLASH_RO; mm.r[11].slot_off = (uint16_t)(g_flash_base_pg + 1u);
        }
        /* Optional Cartridge ROM (.CRT/.BIN): 8K ($8000-$9FFF) or 16K ($8000-$BFFF) */
        for (uint8_t p = 0u; p < g_cart_pages && p < 4u; p++) {
            mm.r[8u + p].kind     = COPROC_MAP_FLASH_RO;
            mm.r[8u + p].slot_off = (uint16_t)(g_flash_base_pg + 5u + p);
        }
        /* $E000-$FFFF: 8 KiB KERNAL.ROM (pages 2..3), or 4 KiB Open KERNAL mirrored */
        if (g_has_kernal) {
            mm.r[14].kind = COPROC_MAP_FLASH_RO; mm.r[14].slot_off = (uint16_t)(g_flash_base_pg + 2u);
            mm.r[15].kind = COPROC_MAP_FLASH_RO; mm.r[15].slot_off = (uint16_t)(g_flash_base_pg + 3u);
        } else {
            mm.r[14].kind = COPROC_MAP_FLASH_RO; mm.r[14].slot_off = (uint16_t)(g_flash_base_pg + 3u);
            mm.r[15].kind = COPROC_MAP_FLASH_RO; mm.r[15].slot_off = (uint16_t)(g_flash_base_pg + 3u);
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 2. Seed host_io[10] keep_ram flag BEFORE VM INIT_TICK */
    {
        uint8_t cfg = (uint8_t)(1u | (g_swap_joy ? 2u : 0u) | (keep_ram ? 4u : 0u));
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                   (uint16_t)(C64_IO_VM_host_io + 10u),
                                   C64_IO_VM_DATA_BYTES, &cfg, 1u, 0u)) return 0u;
    }

    /* 3. Reset generic MOS 6502 core FIRST (0xFFFF reads $FFFC/$FFFD reset vector!) */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = init_pc;
        cc.init_sp  = 0xFDu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* 4. Silence SID APU voices on reset */
    if (g_apu_ready) {
        for (uint8_t v = 0u; v < 3u; v++) {
            coproc_apu_op_gate_t gt = { COPROC_APU_W_GATE, v, COPROC_APU_GATE_OFF, 0u };
            (void)cp_send_cmd(COPROC_CMD_APU_WRITE, &gt, sizeof(gt), COPROC_RSP_ACK);
        }
    }

    /* 5. Install vmcc IO_HOOK_VM on $D000-$DFFF AFTER CPU_CONFIG so INIT_TICK stays armed! */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0xD000u;
        ih.io_hi      = 0xDFFFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = C64_IO_VM_ENTRY_main;
        ih.stack_top  = C64_IO_VM_STACK_TOP;
        ih.mbox_off   = C64_IO_VM_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 6u }; /* C64 Blue */
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    g_scan_y = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}



static uint8_t uc64_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UC64_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_has_44k = (pong.arena_cap >= 57344ul) ? 1u : 0u;


    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);
    (void)cp_flash_open_scratch();

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = COLECO_GAME_H; /* 200 lines: exact uncropped 40x25 C64 display! */
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 3u; /* 3 authentic SID 6581/8580 voices */
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u;
    ac.out_rate   = 15734ul;
    ac.tick_hz    = 240u; /* 4 ms ADSR_EXP envelope resolution */
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha   = 210u;
    ac.hp_alpha   = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
        g_apu_ready = 1u;
    }

    if (!cp_upload_rom_and_luts()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Unified C64 .PRG / .CRT / .BIN Loader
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

static uint16_t rd_be16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | (uint16_t)p[1];
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16);
}

static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)rd_be16(p) << 16) | (uint32_t)rd_be16(p + 2);
}

static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    wr_le16(p, (uint16_t)(v & 0xFFFFu));
    wr_le16(p + 2, (uint16_t)(v >> 16));
}

static uint8_t ends_with_ci(const char *name, const char *ext_p) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, ext_p) == 0) ? 1u : 0u;
}

/* A load failed after the old machine (RAM, cart flash or the staged program in SPI bank 1)
 * was already overwritten: nothing valid is left to resume or to serve to a joiner. */
static void uc64_machine_lost(void) {
    g_emu_running = 0u;
    g_prog_size = 0ul;
    g_prog_crc32 = 0ul;
    g_prog_name[0] = '\0';
    g_machine_lost = 1u;
}

static uint8_t load_basic_only(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;

    g_cart_pages = 0u;
    g_prog_size = 0ul;
    g_prog_crc32 = 0ul;
    uint8_t ok = cp_reset_c64_cpu(0xFFFFu, 0u);
    if (ok) {
        strcpy_P(g_prog_name, PSTR("C64 BASIC"));
        g_emu_running = 1u;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

/* Scan $0801 BASIC header for "SYS <decimal>" token (0x9E) */
static uint16_t detect_basic_sys(const uint8_t *buf, uint16_t len) {
    uint16_t lim = (len > 48u) ? 48u : len;
    for (uint16_t i = 4u; i < lim; i++) {
        if (buf[i] == 0x9Eu) { /* BASIC V2 SYS token */
            i++;
            while (i < lim && buf[i] == ' ') i++;
            uint16_t addr = 0u;
            uint8_t digits = 0u;
            while (i < lim && buf[i] >= '0' && buf[i] <= '9') {
                addr = (uint16_t)(addr * 10u + (uint16_t)(buf[i] - '0'));
                digits++;
                i++;
            }
            if (digits >= 3u && addr >= 0x0200u) return addr;
        }
    }
    return 0u;
}

static uint8_t upload_c64_ram_chunk(uint16_t dst_addr, const uint8_t *src, uint16_t n) {
    while (n > 0u) {
        if (dst_addr < 0x4000u) {
            uint16_t wn = ((uint32_t)dst_addr + n <= 0x4000ul) ? n : (uint16_t)(0x4000u - dst_addr);
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                       (uint16_t)(C64_IO_VM_c64_ram + dst_addr),
                                       C64_IO_VM_DATA_BYTES, src, wn, 0u)) return 0u;
            dst_addr = (uint16_t)(dst_addr + wn);
            src += wn;
            n = (uint16_t)(n - wn);
        } else if (g_has_44k && dst_addr < 0xA000u) {
            uint16_t wn = ((uint32_t)dst_addr + n <= 0xA000ul) ? n : (uint16_t)(0xA000u - dst_addr);
            if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW,
                                       (uint16_t)(dst_addr - 0x4000u),
                                       UC64_RAM_HI_BYTES, src, wn, 0u)) return 0u;
            dst_addr = (uint16_t)(dst_addr + wn);
            src += wn;
            n = (uint16_t)(n - wn);
        } else if (g_has_44k && dst_addr >= 0xC000u && dst_addr < 0xD000u) {
            uint16_t wn = ((uint32_t)dst_addr + n <= 0xD000ul) ? n : (uint16_t)(0xD000u - dst_addr);
            if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW,
                                       (uint16_t)(24576u + (dst_addr - 0xC000u)),
                                       UC64_RAM_HI_BYTES, src, wn, 0u)) return 0u;
            dst_addr = (uint16_t)(dst_addr + wn);
            src += wn;
            n = (uint16_t)(n - wn);
        } else {
            break;
        }
    }
    return 1u;
}

static uint8_t load_program_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 4ul || fsize > UC64_PROG_MAX) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;
    uint8_t clobbered = 0u; /* set once cart flash or C64 RAM has been overwritten */

    /* Check for CCS64/VICE .CRT cartridge ("C64 CARTRIDGE   ") or raw 8K/16K .BIN/.ROM */
    uint8_t hdr[64];
    UosSpiRead(1u, 0u, hdr, 64u);
    if (fsize >= 80ul && memcmp_P(hdr, PSTR("C64 CARTRIDGE   "), 16u) == 0) {
        uint32_t pos = rd_be32(hdr + 16u);
        if (pos < 64ul) pos = 64ul;
        uint8_t pages = 0u;
        while (pos + 16ul <= fsize) {
            uint8_t ch[16];
            UosSpiRead(1u, (uint16_t)pos, ch, 16u);
            if (memcmp_P(ch, PSTR("CHIP"), 4u) != 0) break;
            uint32_t clen = rd_be32(ch + 4u);
            uint16_t load = rd_be16(ch + 12u);
            uint16_t rsz  = rd_be16(ch + 14u);
            if (clen < 16ul || pos + 16ul + rsz > fsize) break;
            if (load == 0x8000u || load == 0xA000u) {
                uint32_t foff = UC64_FLASH_CART + ((load == 0xA000u) ? 8192ul : 0ul);
                uint16_t cap = (rsz > 16384u) ? 16384u : rsz;
                clobbered = 1u;
                for (uint16_t o = 0u; o < cap; o += 256u) {
                    uint16_t n = (cap - o > 256u) ? 256u : (uint16_t)(cap - o);
                    UosSpiRead(1u, (uint16_t)(pos + 16ul + o), g_io_buf, n);
                    if (!cp_flash_write_chunk(foff + o, g_io_buf, n)) goto done;
                }
                uint8_t end_p = (uint8_t)((((load - 0x8000u) + cap) + 4095u) >> 12);
                if (end_p > pages) pages = end_p;
            }
            pos += clen;
        }
        if (pages > 0u) {
            g_cart_pages = pages;
            if (cp_reset_c64_cpu(0xFFFFu, 0u)) {
                strncpy(g_prog_name, fname, 12);
                g_prog_name[12] = '\0';
                g_prog_size = fsize;
                g_prog_crc32 = fcrc;
                g_emu_running = 1u;
                ok = 1u;
            }
        }
        goto done;
    }

    if ((ends_with_ci(fname, PSTR(".BIN")) || ends_with_ci(fname, PSTR(".ROM"))) &&
        (fsize == 8192ul || fsize == 16384ul)) {
        clobbered = 1u;
        for (uint16_t o = 0u; o < (uint16_t)fsize; o += 256u) {
            UosSpiRead(1u, o, g_io_buf, 256u);
            if (!cp_flash_write_chunk(UC64_FLASH_CART + o, g_io_buf, 256u)) goto done;
        }
        g_cart_pages = (uint8_t)(fsize >> 12);
        if (cp_reset_c64_cpu(0xFFFFu, 0u)) {
            strncpy(g_prog_name, fname, 12);
            g_prog_name[12] = '\0';
            g_prog_size = fsize;
            g_prog_crc32 = fcrc;
            g_emu_running = 1u;
            ok = 1u;
        }
        goto done;
    }

    /* Standard C64 .PRG (2-byte little-endian load address + payload) */
    g_cart_pages = 0u;
    uint16_t load_addr = rd_le16(hdr);
    uint32_t pay_len = fsize - 2ul;

    /* Zero base 16 KiB RAM (and 28 KiB high RAM if 44K) */
    clobbered = 1u;
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < 16384u; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                   (uint16_t)(C64_IO_VM_c64_ram + off),
                                   C64_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto done;
    }
    if (g_has_44k) {
        for (uint16_t off = 0u; off < UC64_RAM_HI_BYTES; off += 256u) {
            if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW,
                                       off, UC64_RAM_HI_BYTES, g_io_buf, 256u, 0u)) goto done;
        }
    }

    /* Stream .PRG payload into C64 RAM */
    for (uint32_t off = 0ul; off < pay_len; off += 256ul) {
        uint16_t n = (pay_len - off > 256ul) ? 256u : (uint16_t)(pay_len - off);
        UosSpiRead(1u, (uint16_t)(2ul + off), g_io_buf, n);
        if (!upload_c64_ram_chunk((uint16_t)(load_addr + off), g_io_buf, n)) goto done;
    }

    /* Determine entry point: auto-parse BASIC "SYS xxxx" stub, else load_addr */
    uint16_t exec_addr = load_addr;
    if (load_addr == 0x0801u) {
        uint16_t sys_a = detect_basic_sys(hdr + 2u, (pay_len > 62ul) ? 62u : (uint16_t)pay_len);
        if (sys_a) exec_addr = sys_a;
    }

    if (cp_reset_c64_cpu(exec_addr, 1u)) {
        strncpy(g_prog_name, fname, 12);
        g_prog_name[12] = '\0';
        g_prog_size = fsize;
        g_prog_crc32 = fcrc;
        g_emu_running = 1u;
        ok = 1u;
    }

done:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    if (ok) g_machine_lost = 0u;
    else if (clobbered) uc64_machine_lost();
    return ok;
}

static uint8_t load_program_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    if (sd_open_safe(fname) != FR_OK) return 0u;
    if (g_fs.fsize < 4ul || g_fs.fsize > UC64_PROG_MAX) return 0u;

    UINT br = 0u;
    uint32_t total = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    while (total < UC64_PROG_MAX) {
        if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
        if (total + br > UC64_PROG_MAX) br = (UINT)(UC64_PROG_MAX - total);
        if (total == 0ul) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* staged copy is being replaced */
        UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }
    if (total < 4ul) return 0u;
    return load_program_from_spiram(total, ~crc, fname);
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 4ul || want_size > UC64_PROG_MAX) return 0u;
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
 * SD File Scanner (.PRG / .CRT / .BIN / .ROM)
 * ========================================================================= */
static uint8_t is_c64_prog_name(const char *name) {
    if (strcmp_P(name, PSTR("KERNAL.ROM")) == 0 ||
        strcmp_P(name, PSTR("BASIC.ROM")) == 0 ||
        strcmp_P(name, PSTR("CHAR.ROM")) == 0) return 0u;
    return (ends_with_ci(name, PSTR(".PRG")) || ends_with_ci(name, PSTR(".CRT")) ||
            ends_with_ci(name, PSTR(".BIN")) || ends_with_ci(name, PSTR(".ROM"))) ? 1u : 0u;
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
    while (g_sd_count < UC64_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_c64_prog_name(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "c64")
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

static uint8_t emunet_fetch_sys_to_spiram(const char *rname, uint32_t want_sz) {
    uint8_t nlen = (uint8_t)strlen(rname);
    uint32_t off = 0ul;
    uint8_t retries = 0u;
    while (off < want_sz) {
        uint8_t req[2 + 16 + 6];
        req[0] = EN_C_GET_SYS_ROM;
        req[1] = nlen;
        memcpy(req + 2u, rname, nlen);
        wr_le32(req + 2u + nlen, off);
        wr_le16(req + 6u + nlen, UC64_NET_CHUNK);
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
                    if (srv_sz != want_sz) return 0u;
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 10u);
                        if (n == 0u) return 0u;
                        if (off + n > want_sz) n = (uint16_t)(want_sz - off);
                        UosSpiWrite(1u, (uint16_t)(UC64_SPI_SYS_STAGE + off), d + 10u, n);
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
    return (off == want_sz) ? 1u : 0u;
}

static void emunet_sync_sys_roms(uint8_t sys_cnt) {
    if (sys_cnt == 0u) return;
    if (!g_has_kernal && emunet_fetch_sys_to_spiram("KERNAL.ROM", 8192ul)) {
        WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(UC64_SPI_SYS_STAGE + off), g_io_buf, 256u);
            if (!cp_flash_write_chunk(UC64_FLASH_KERNAL + off, g_io_buf, 256u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_kernal = 2u;
    }
    if (!g_has_basic && emunet_fetch_sys_to_spiram("BASIC.ROM", 8192ul)) {
        WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(UC64_SPI_SYS_STAGE + off), g_io_buf, 256u);
            if (!cp_flash_write_chunk(UC64_FLASH_BASIC + off, g_io_buf, 256u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_basic = 2u;
    }
    if (!g_has_char && emunet_fetch_sys_to_spiram("CHAR.ROM", 4096ul)) {
        WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        if (upload_char_rom_from_spiram_bank1()) g_has_char = 2u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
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

    /* Send HELLO "c64" */
    uint8_t hello[5] = { EN_C_HELLO, 3u, 'c', '6', '4' };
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
    while (g_pub_count < UC64_MAX_PUB) {
        uint8_t page_cnt = 0u;
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u;
        uint8_t total = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    uint8_t cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UC64_MAX_PUB && pos + 21u <= dl; i++) {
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
                uint8_t cnt = d[1];
                uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < UC64_MAX_ROOMS && pos + 22u <= dl; i++) {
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
    return 1u;
}

static uint8_t emunet_download_public_rom(uint8_t list_idx) {
    if (list_idx >= g_pub_count) return 0u;
    pub_rom_t *e = &g_pub_roms[list_idx];
    if (e->size < 4ul || e->size > UC64_PROG_MAX) return 0u;

    fb_draw_text_row(84u, 8u, PSTR("DOWNLOADING C64..."), COL_CYAN, COL_BLACK, 1u, 1u);
    uint32_t off = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < e->size) {
        uint8_t req[8];
        req[0] = EN_C_GET_ROM;
        req[1] = e->idx;
        wr_le32(req + 2u, off);
        wr_le16(req + 6u, UC64_NET_CHUNK);
        (void)emunet_send(req, sizeof(req));

        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_ROM_DATA && d[1] == e->idx) {
                    uint32_t roff = rd_le32(d + 2u);
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 6u);
                        if (n == 0u) return 0u;
                        if (off + n > e->size) n = (uint16_t)(e->size - off);
                        if (off == 0ul) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* staged copy is being replaced */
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
        if (!got && ++retries >= 8u) return 0u;
    }
    if ((~crc) != e->crc32) return 0u; /* corrupt or wrong transfer: don't boot it */
    return load_program_from_spiram(e->size, ~crc, e->name);
}

static void emunet_begin_match(void) {
    memset(g_net_ring, 0, sizeof(g_net_ring));
    g_net_exec_step = 0u;
    g_net_send_step = 0u;
    g_net_subframe  = 0u;
    g_net_accum_j   = 0u;
    g_net_p1_j      = 0u;
    g_net_p2_j      = 0u;
    g_net_state     = NET_PLAYING;

    for (uint8_t s = 0u; s < NET_LEAD_STEPS; s++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }

    uc64_video_set_palette(UC64_PAL_C64);
    fb_fill_rows(0u, COLECO_GAME_H, 6u);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

static uint8_t emunet_host_room(void) {
    if (!g_prog_size || !emunet_connect()) return 0u;
    uint8_t req[21];
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_prog_size);
    wr_le32(req + 5u, g_prog_crc32);
    memset(req + 9u, 0, 12u);
    strncpy((char *)(req + 9u), g_prog_name, 12u);
    (void)emunet_send(req, sizeof(req));

    g_net_room = 0u;
    for (uint8_t f = 0u; f < 120u && !g_net_room; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROOM_JOINED && d[1] == 0u) {
                g_net_room = d[2]; g_ep_room_id = d[2]; g_ep_seat = 0u;
                g_net_seat = d[3];
                break;
            }
        }
    }
    if (!g_net_room) return 0u;

    fb_fill_rows(28u, 152u, COL_BLACK);
    fb_draw_text_row(52u, 8u, PSTR("HOSTING 2P C64 ROOM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(68u, 8u, g_prog_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(88u, 8u, PSTR("WAITING FOR P2..."), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(136u, 8u, PSTR("B/SEL: CANCEL"), COL_LGRAY, COL_BLACK, 1u, 1u);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t j = ReadJoypad(0);
        uint16_t pr = (uint16_t)(j & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j;
        if (pr & (BTN_B | BTN_SELECT)) { emunet_leave_room(); return 0u; }

        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_JOINED) {
                fb_draw_text_row(88u, 8u, PSTR("P2 JOINED! SYNCING.."), COL_GREEN, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 7u) {
                uint32_t off = rd_le32(d + 1u);
                uint16_t want = rd_le16(d + 5u);
                if (want > UC64_NET_CHUNK) want = UC64_NET_CHUNK;
                if (off < g_prog_size) {
                    if (off + want > g_prog_size) want = (uint16_t)(g_prog_size - off);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf + 5u, want);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + want));
                }
            } else if (d[0] == EN_S_MATCH_START) {
                if (!load_program_from_spiram(g_prog_size, g_prog_crc32, g_prog_name)) {
                    emunet_leave_room(); return 0u;
                }
                emunet_begin_match();
                return 1u;
            }
        }
    }
}


/* EmuNet v2 Linked Party Lobby callbacks (shared via ../common/emunet_party.h) */
static uint8_t ep_cb_poll(uint8_t *ev, const uint8_t **data, uint16_t *len) {
    coproc_rsp_umx_io_t r;
    if (!emunet_poll(&r, data, len)) { *ev = 0u; return 0u; }
    *ev = r.ev_type; return 1u;
}
static void ep_cb_draw_text(uint16_t y, uint8_t x, const char *str, uint8_t fg, uint8_t bg, uint8_t is_pgm) {
    fb_draw_text_row(y, x, str, fg, bg, is_pgm, 1u);
}
static uint16_t ep_cb_step_joy(void) {
    WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2(); return ReadJoypad(0);
}
static void ep_cb_refresh_pub(void) { (void)emunet_fetch_roms(); }
static uint8_t ep_cb_pub_cnt(void) { return g_pub_count; }
static uint8_t ep_cb_pub_info(uint8_t idx, char nm[13], uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count) return 0u;
    memcpy(nm, g_pub_roms[idx].name, 13u);
    *sz = g_pub_roms[idx].size; *crc = g_pub_roms[idx].crc32; return 1u;
}
static uint8_t ep_cb_sd_cnt(void) { return g_sd_count; }
static uint8_t ep_cb_sd_name(uint8_t idx, char nm[13]) {
    if (idx >= g_sd_count) return 0u;
    memcpy(nm, g_sd_names[idx], 13u); return 1u;
}
static uint8_t ep_cb_stage_sd(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_sd_count || !load_program_from_sd(g_sd_names[idx]) || !g_prog_size) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_fetch_pub(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count || !emunet_download_public_rom(idx) || !g_prog_size) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_has_spi(uint32_t sz, uint32_t crc) {
    if (sz == 0ul) return 0u;
    if (g_prog_size == sz && g_prog_crc32 == crc) return 1u;
    char mnm[13];
    if (sd_find_matching_rom(sz, crc, mnm) && load_program_from_sd(mnm)) return 1u;
    return 0u;
}
static uint8_t ep_cb_boot_match(uint8_t seat, uint32_t sz, uint32_t crc, const char *nm) {
    if (!load_program_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    g_net_seat = seat; emunet_begin_match();
    return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) {
    g_prog_size = 0ul; g_prog_crc32 = 0ul; /* party transfer overwrites the staged mirror; boot_match reloads from sz/crc */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    emunet_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    65536ul,
    COL_BLACK, COL_BLUE, COL_BLUE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count) return 0u;
    return emunet_party_join(&g_ep_ops, g_rooms[list_pos].id);
}


/* =========================================================================
 * 3-Tab Browser UI ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    fb_fill_rows(0u, COLECO_GAME_H, COL_BLACK);
    fb_fill_rows(0u, 14u, COL_BLUE);
    fb_draw_text_row(3u, 4u, PSTR("UC64 COMMODORE 64"), COL_WHITE, COL_BLUE, 1u, 0u);

    fb_draw_text_row(16u, 4u,   PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY,
                     g_menu_tab == TAB_SD      ? COL_BLUE : COL_BLACK, 1u, 0u);
    fb_draw_text_row(16u, 36u,  PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY,
                     g_menu_tab == TAB_PUBLIC  ? COL_BLUE : COL_BLACK, 1u, 0u);
    fb_draw_text_row(16u, 96u,  PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY,
                     g_menu_tab == TAB_NETPLAY ? COL_BLUE : COL_BLACK, 1u, 0u);

    /* ROM / RAM status strip */
    fb_draw_text_row(26u, 4u,
                     g_has_kernal ? (g_has_44k ? PSTR("REAL KERNAL + 44K RAM") : PSTR("REAL KERNAL + 16K RAM"))
                                  : (g_has_44k ? PSTR("OPEN KERNAL + 44K RAM") : PSTR("OPEN KERNAL + 16K RAM")),
                     g_has_kernal ? COL_GREEN : COL_SKYBLUE, COL_BLACK, 1u, 0u);

    if (g_menu_tab == TAB_SD) {
        uint8_t total = (uint8_t)(1u + g_sd_count);
        uint8_t first = (g_sd_sel >= 11u) ? (uint8_t)(g_sd_sel - 10u) : 0u;
        for (uint8_t i = 0u; i < 11u && (uint8_t)(first + i) < total; i++) {
            uint8_t row = (uint8_t)(first + i);
            uint8_t sel = (row == g_sd_sel) ? 1u : 0u;
            uint16_t y = (uint16_t)(38u + (uint16_t)i * 11u);
            char item[20];
            item[0] = sel ? '>' : ' ';
            if (row == 0u) {
                strcpy_P(item + 1, PSTR("<C64 BASIC V2>"));
            } else {
                strncpy(item + 1, g_sd_names[row - 1u], 12);
                item[13] = '\0';
            }
            fb_draw_text_row(y, 4u, item, sel ? COL_YELLOW : COL_WHITE,
                             sel ? COL_BLUE : COL_BLACK, 0u, 1u);
        }
        fb_draw_text_row(168u, 4u, PSTR("A:RUN  X:HOST2P"), COL_GREEN, COL_BLACK, 1u, 0u);
        fb_draw_text_row(178u, 4u, PSTR("PRG/CRT/BIN + SID6581"), COL_SKYBLUE, COL_BLACK, 1u, 0u);
        fb_draw_text_row(188u, 4u, PSTR("L/R:SWAP JOY1/2"), COL_LGRAY, COL_BLACK, 1u, 0u);
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (g_pub_count == 0u) {
            fb_draw_text_row(64u, 8u, g_net_conn ? PSTR("NO PUBLIC C64 ROMS") : PSTR("HUB OFFLINE"),
                             COL_ORANGE, COL_BLACK, 1u, 0u);
        } else {
            for (uint8_t i = 0u; i < g_pub_count && i < 11u; i++) {
                uint8_t sel = (i == g_pub_sel) ? 1u : 0u;
                uint16_t y = (uint16_t)(38u + (uint16_t)i * 11u);
                char item[18];
                item[0] = sel ? '>' : ' ';
                strncpy(item + 1, g_pub_roms[i].name, 12);
                item[13] = '\0';
                fb_draw_text_row(y, 4u, item, sel ? COL_YELLOW : COL_WHITE,
                                 sel ? COL_BLUE : COL_BLACK, 0u, 1u);
            }
        }
        fb_draw_text_row(168u, 4u, PSTR("A:DL+RUN X:HOST Y:REF"), COL_GREEN, COL_BLACK, 1u, 0u);
        fb_draw_text_row(178u, 4u, PSTR("UZENET EMUNET C64"), COL_CYAN, COL_BLACK, 1u, 0u);
    } else {
        if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_LGRAY, COL_BLACK, 1u, 0u);
            fb_draw_text_row(80u, 8u, PSTR("PRESS X TO HOST!"), COL_YELLOW, COL_BLACK, 1u, 0u);
        } else {
            for (uint8_t i = 0u; i < g_room_count && i < 11u; i++) {
                uint8_t sel = (i == g_room_sel) ? 1u : 0u;
                uint16_t y = (uint16_t)(38u + (uint16_t)i * 11u);
                char item[18];
                item[0] = sel ? '>' : ' ';
                item[1] = '#';
                item[2] = (char)('0' + (g_rooms[i].id % 10u));
                item[3] = ' ';
                strncpy(item + 4, g_rooms[i].name, 12);
                item[16] = '\0';
                fb_draw_text_row(y, 4u, item, sel ? COL_YELLOW : COL_WHITE,
                                 sel ? COL_BLUE : COL_BLACK, 0u, 1u);
            }
        }
        fb_draw_text_row(168u, 4u, PSTR("A:JOIN  X:HOST  Y:REF"), COL_GREEN, COL_BLACK, 1u, 0u);
        fb_draw_text_row(178u, 4u, PSTR("AUTO PRG TRANSFER!"), COL_CYAN, COL_BLACK, 1u, 0u);
    }
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC) {
        draw_browser_ui();
        fb_draw_text_row(84u, 10u, PSTR("CONNECTING EMUNET.."), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_roms();
    } else if (tab == TAB_NETPLAY) {
        draw_browser_ui();
        fb_draw_text_row(84u, 10u, PSTR("FETCHING 2P ROOMS.."), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void run_sd_browser(void) {
    emunet_leave_room();
    uint8_t saved_running = g_emu_running;
    g_emu_running = 0u;
    g_machine_lost = 0u;
    g_force_pending = 1u; /* the browser repaints the screen; whatever runs next must redraw */
    UosAudioService();
    uc64_video_set_palette(UC64_PAL_MENU);
    sd_scan_roms();
    draw_browser_ui();

    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        kb_poll_ps2();
        uint16_t j = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(j & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j;
        uint8_t nav = g_kb_nav_press;
        g_kb_nav_press = 0u;
        g_kb_menu_req = 0u;
        if (nav & 0x01u) pressed |= BTN_UP;
        if (nav & 0x02u) pressed |= BTN_DOWN;
        if (nav & 0x04u) pressed |= BTN_LEFT;
        if (nav & 0x08u) pressed |= BTN_RIGHT;
        if (nav & 0x10u) pressed |= BTN_A;

        if (pressed & (BTN_LEFT | BTN_SL)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u));
            continue;
        }
        if (pressed & (BTN_RIGHT | BTN_SR)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u));
            continue;
        }

        if (g_menu_tab == TAB_SD) {
            uint8_t total = (uint8_t)(1u + g_sd_count);
            if (pressed & BTN_UP) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(total - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if (pressed & BTN_DOWN) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % total);
                draw_browser_ui();
            } else if (pressed & (BTN_A | BTN_START | BTN_X)) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                uint8_t ok = 0u;
                if (g_sd_sel == 0u) {
                    if (host_after) continue;
                    fb_draw_text_row(88u, 10u, PSTR("BOOTING C64 BASIC.."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_basic_only();
                } else {
                    fb_draw_text_row(88u, 10u, PSTR("LOADING C64 PROG..."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_program_from_sd(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    uc64_video_set_palette(UC64_PAL_C64);
                    fb_fill_rows(0u, COLECO_GAME_H, 6u);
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
                    uc64_video_set_palette(UC64_PAL_C64);
                    fb_fill_rows(0u, COLECO_GAME_H, 6u);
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
                if (emunet_party_create(&g_ep_ops)) return;
                browser_enter_tab(TAB_NETPLAY);
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                fb_draw_text_row(120u, 8u, PSTR("JOIN FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && !g_machine_lost) {
            g_emu_running = 1u;
            uc64_video_set_palette(UC64_PAL_C64);
            fb_fill_rows(0u, COLECO_GAME_H, 6u);
            fb_draw_hud_bar();
            uint8_t cfg = (uint8_t)(1u | (g_swap_joy ? 2u : 0u));
            (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                        (uint16_t)(C64_IO_VM_host_io + 10u),
                                        C64_IO_VM_DATA_BYTES, &cfg, 1u, 1u);
            g_scan_y = 0u;
            g_prev_joy0 = ReadJoypad(0);
            return;
        }
    }
}

/* =========================================================================
 * Encode C64 8x8 Keyboard Matrix + Dual Joysticks -> VM host_io[24]
 * ========================================================================= */
static uint8_t snes_to_c64_joy(uint16_t j, uint8_t kb_extra) {
    uint8_t v = 0x1Fu;
    if ((j & BTN_UP)    || (kb_extra & 0x01u)) v &= (uint8_t)~0x01u;
    if ((j & BTN_DOWN)  || (kb_extra & 0x02u)) v &= (uint8_t)~0x02u;
    if ((j & BTN_LEFT)  || (kb_extra & 0x04u)) v &= (uint8_t)~0x04u;
    if ((j & BTN_RIGHT) || (kb_extra & 0x08u)) v &= (uint8_t)~0x08u;
    if ((j & (BTN_A | BTN_B | BTN_X | BTN_Y)) || (kb_extra & 0x10u)) v &= (uint8_t)~0x10u;
    return v;
}

static void encode_c64_host_io(uint16_t j0, uint16_t j1, uint8_t out[24], uint8_t force_redraw) {
    if (g_net_state == NET_PLAYING) {
        for (uint8_t i = 0u; i < 8u; i++) out[i] = 0xFFu;
        out[8]  = snes_to_c64_joy(j0, 0u);
        out[9]  = snes_to_c64_joy(j1, 0u);
        out[11] = 0u;
        out[12] = 0u;
    } else {
        for (uint8_t i = 0u; i < 8u; i++) out[i] = g_kb_mat[i];
        out[8]  = snes_to_c64_joy(j0, g_kb_joy_held);
        out[9]  = snes_to_c64_joy(j1, 0u);
        out[11] = g_kb_last_ascii;
        out[12] = g_kb_seq;
    }
    out[10] = (uint8_t)((force_redraw ? 1u : 0u) | (g_swap_joy ? 2u : 0u));
    for (uint8_t i = 13u; i < 24u; i++) out[i] = 0u;
}

/* =========================================================================
 * GPU DIRTY_RLE Band Blitter (160x200 active C64 display -> 60 FPS!)
 * ========================================================================= */
static void c64_pull_video_strips(void) {
    uint16_t scanned = 0u;
    uint16_t y = g_scan_y;
    for (uint8_t sent = 0u; sent < 24u && scanned < COLECO_GAME_H; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (y >= COLECO_GAME_H) y = 0u;
        uint16_t want = (uint16_t)(COLECO_GAME_H - y);
        if (want > 64u) want = 64u;
        if (want > (uint16_t)(COLECO_GAME_H - scanned)) want = (uint16_t)(COLECO_GAME_H - scanned);

        coproc_cmd_fb_read_lines_t req;
        req.start_line = y;
        req.line_count = want;
        req.pack_mode  = COPROC_FB_PACK_DIRTY_RLE;
        req.reserved   = COPROC_FB_READ_CAP256(1u);
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;

        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        uint16_t mbytes = (uint16_t)((want + 7u) >> 3);
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + mbytes);
        if (plen < pos) {
            y = (uint16_t)(y + want);
            scanned = (uint16_t)(scanned + want);
            continue;
        }
        coproc_rsp_fb_lines_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = rsp.line_count;
        if (lc > want) lc = want;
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
            fb_write_row((uint16_t)(y + i), g_row_buf);
        }
        if (lc == 0u) lc = 1u;
        y = (uint16_t)(y + lc);
        if (y >= COLECO_GAME_H) y = 0u;
        scanned = (uint16_t)(scanned + lc);
    }
    g_scan_y = (uint8_t)y;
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
    fb_fill_rows(0u, COLECO_FB_H, COL_BLUE);
    fb_fill_rows(4u, 2u, COL_RED);
    fb_fill_rows(6u, 2u, COL_ORANGE);
    fb_fill_rows(8u, 2u, COL_YELLOW);
    fb_fill_rows(10u, 2u, COL_GREEN);
    fb_fill_rows(12u, 2u, COL_SKYBLUE);
    fb_draw_text_row(24u, 8u, PSTR("UC64 COMMODORE 64"), COL_WHITE, COL_BLUE, 1u, 1u);
    fb_draw_text_row(42u, 8u, PSTR("6510+VIC-II+SID6581"), COL_SKYBLUE, COL_BLUE, 1u, 1u);
    fb_draw_text_row(60u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLUE, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(76u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLUE, 1u, 1u);

    if (!uc64_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(96u, 8u, err, COL_RED, COL_BLUE, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    /* Main 60 Hz pipelined emulation loop */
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
            if (g_net_state == NET_PLAYING) {
                uc64_video_set_palette(UC64_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { uc64_video_set_palette(UC64_PAL_C64); fb_fill_rows(0u, 192u, COL_BLACK); fb_draw_hud_bar(); g_force_pending = 1u; continue; }
                if (act == EP_PAUSE_LOBBY) {
                    g_net_state = NET_OFF;
                    if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                    continue;
                }
            }
            run_sd_browser();
            continue;
        }

        uint8_t force_redraw = g_force_pending;
        if (pressed0 & (BTN_SL | BTN_SR)) {
            g_swap_joy ^= 1u;
            fb_draw_hud_bar();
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
                        if (d[0] == EP_S_LOBBY_RETURN) {
                            g_net_state = NET_OFF; uc64_video_set_palette(UC64_PAL_MENU);
                            if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                            goto next_frame;
                        }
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
                    WaitVsync(1u); UosAudioService(); ReadControllers();
                    uint16_t cj = ReadJoypad(0);
                    if ((cj & BTN_SELECT) && !(g_prev_joy0 & BTN_SELECT)) {
                        g_prev_joy0 = cj; run_sd_browser(); goto next_frame;
                    }
                    g_prev_joy0 = cj;
                    if (++resend_cnt >= 15u) {
                        resend_cnt = 0u;
                        uint8_t rp[5]; rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step);
                        wr_le16(rp + 3u, g_net_accum_j);
                        (void)emunet_send(rp, sizeof(rp));
                    }
                    if (++wait_frames >= 600u) {
                        emunet_leave_room(); run_sd_browser(); goto next_frame;
                    }
                }
                g_net_p1_j = g_net_ring[slot].p1;
                g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u;
                g_net_exec_step++;
                uint8_t pkt[5]; pkt[0] = EN_C_INPUT;
                wr_le16(pkt + 1u, g_net_send_step++);
                wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt));
                g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j;
            j1 = g_net_p2_j;
        }

        /* 1. Upload C64 8x8 keyboard matrix + Port 2/Port 1 joysticks (NO_ACK) */
        uint8_t hio[24];
        encode_c64_host_io(j0, j1, hio, force_redraw);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, C64_IO_VM_host_io,
                                    C64_IO_VM_DATA_BYTES, hio, 24u, 1u);

        c64_pull_video_strips();

        /* 2. Fire pipelined NO_ACK generic 6502 + C64 VIC-II/SID/CIA VM step (17,045 cyc = 1.023 MHz!) */
        coproc_cmd_cpu_step_t cs;
        cs.cycle_budget = UC64_FRAME_CYC;
        cs.out_offset   = 0u;
        cs.out_bytes    = 0u;
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK,
                                &cs, sizeof(cs), 0u);
        if (force_redraw) g_force_pending = 0u; /* a step has now carried it to the VM */
    next_frame:;
    }
}
