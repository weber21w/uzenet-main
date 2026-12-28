/*
 * UGB — Game Boy (DMG-01) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (100% generic coprocessor primitives — ZERO Game Boy firmware hardcoding!):
 *   - Sharp SM83 @ 4.194304 MHz (70,224 T-states/frame @ 59.73 Hz) via COPROC_CPU_Z80 + COPROC_CPU_CFG_SM83
 *   - Native 2bpp BG + Window + 40 OAM Sprites via COPROC_CMD_FB_TILE_BLIT (pixel-exact 1:1 160x144 LCD!)
 *   - Mid-frame LYC=LY STAT raster splits, VBlank/STAT/Timer/Serial/Joypad IRQs, instant OAM DMA ($FF46)
 *   - 4-channel DMG APU (Pulse 1+Sweep, Pulse 2, Wave/Tri, 15/7-bit LFSR Noise) -> 4 generic APU voices
 *   - Hardware MBC1/MBC3/MBC5 ROM bank switching via COPROC_CMD_CPU_BANK_MAP (32 KiB..512 KiB ROMs in Flash!)
 *   - 6 live-switchable Game Boy LCD palettes (L/R): DMG, Pocket, SGB Amber, Ice, Crimson, Mint
 *   - 3-tab Browser ([SD] / [PUBLIC] / [NET2P]) on UzeNet platform "gb" with Host->Client ROM transfer
 *     and REAL 2P Virtual Game Boy Link Cable ($FF01/$FF02 + Serial IRQ $0058)!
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
#include "gb_io_vm_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match gb_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_CART_RAM         2u  /* Optional 8 KiB External Cart SRAM ($A000-$BFFF) */
#define SLOT_SNAP             3u  /* Wave 2 STATE_SNAP quick-save/load slot */

#define UGB_NET_FILE_MAX      65536ul  /* Max ROM size cached in SPI-RAM Bank 1 / emunet */
#define UGB_SD_FILE_MAX       524288ul /* Up to 512 KiB .GB ROMs streamed to coprocessor Flash */
#define UGB_FLASH_ROM         0x00000ul

#define UGB_LCD_Y0            24u  /* 160x144 Game Boy LCD centered inside 160x192 (24 top + 144 + 24 bot) */
#define UGB_LCD_H             144u
#define UGB_LCD_STRIPS        48u  /* 48 strips x 3 rows = full single-band 160x144 4bpp LCD! */
#define UGB_FRAME_CYC         70224ul /* Exact 4.194304 MHz / 59.73 Hz */

/* Browser Menu UI palette indices (UGB_PAL_MENU) */
#define COL_BLACK     0u
#define COL_DGRAY     1u
#define COL_LGRAY     2u
#define COL_WHITE     3u
#define COL_DOLIVE    4u
#define COL_YELLOW    5u
#define COL_MOLIVE    6u
#define COL_RED       7u
#define COL_MAGENTA   8u
#define COL_BMAG      9u
#define COL_NAVY     10u
#define COL_BZGRAY   11u
#define COL_LOLIVE   12u
#define COL_DGREEN   13u
#define COL_GREEN    14u
#define COL_SLATE    15u

/* In-game static DMG-01 bezel palette indices (indices 4..15 in UGB_PAL_DMG..MNT) */
#define BZ_BLACK      4u
#define BZ_DGRAY      5u
#define BZ_LGRAY      6u
#define BZ_MAGENTA    7u
#define BZ_NAVY       8u
#define BZ_LED        9u
#define BZ_SILVER    10u
#define BZ_YELLOW    11u
#define BZ_WHITE     12u
#define BZ_OLIVE     13u
#define BZ_GREEN     14u
#define BZ_SHADOW    15u

#define UGB_RX_CAP      640u
#define UGB_MAX_ROMS    16u
#define UGB_MAX_PUB     8u
#define UGB_MAX_ROOMS   6u
#define UGB_NET_CHUNK   192u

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
#define EN_C_ROM_ACK        0x26u
#define EN_C_SPECTATE_ROOM  0x2Cu
#define EN_C_INPUT          0x30u

#define EN_S_HELLO_OK        0x81u
#define EN_S_ROM_LIST        0x90u
#define EN_S_ROM_DATA        0x91u
#define EN_S_ROOM_LIST       0xA0u
#define EN_S_ROOM_JOINED     0xA1u
#define EN_S_PEER_JOINED     0xA2u
#define EN_S_PEER_LEFT       0xA3u
#define EN_S_ROM_REQ         0xA4u
#define EN_S_ROM_CHUNK       0xA5u
#define EN_S_MATCH_START     0xA6u
#define EN_S_SPECTATE_JOINED 0xADu
#define EN_S_STEP_INPUTS     0xB0u

#define TAB_SD         0u
#define TAB_PUBLIC     1u
#define TAB_NETPLAY    2u

#define NET_OFF        0u
#define NET_PLAYING    1u
#define NET_SPECTATING 2u

#define NET_LEAD_STEPS  2u
#define NET_RING_SIZE   8u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1UGB00001";

static const uint8_t k_nintendo_sig[8] PROGMEM = {
    0xCEu, 0xEDu, 0x66u, 0x66u, 0xCCu, 0x0Du, 0x00u, 0x0Bu
};

static const char k_pal_names[6][4] PROGMEM = {
    "DMG", "PKT", "SGB", "ICE", "RED", "MNT"
};

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[UGB_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_snap_saved = 0u;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_arena_60k = 1u;
static uint8_t      g_use_cart_ram = 0u;
static uint8_t      g_is_megaduck = 0u; /* 0=Game Boy DMG-01, 1=Mega Duck / Cougar Boy */
static uint8_t      g_cart_mbc = 0u;    /* 0=ROM-only, 1=MBC1/3, 2=MBC5, 3=MD2($0001), 4=MD1($B000) */
static uint8_t      g_cart_banks = 2u; /* 16 KiB banks (2..32) */
static uint16_t     g_flash_page_base = 0u; /* 4 KiB flash page base from COPROC_CMD_FLASH_SLOT */
static uint8_t      g_emu_running = 0u;
static uint8_t      g_cart_live = 0u; /* coproc machine state intact (browser clears g_emu_running) */
static uint8_t      g_init_err = 0u;
static uint8_t      g_gb_pal = UGB_PAL_DMG;
static uint8_t      g_dirty_strips[6]; /* 48 bits for 3-line LCD strips 0..47 */
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];
static uint32_t     g_cart_size = 0ul;
static uint32_t     g_cart_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;

/* Live Game Boy Link Cable state */
static uint8_t      g_gb_sb_tx = 0u;
static uint8_t      g_gb_sc = 0u;
static uint8_t      g_link_rx = 0xFFu;
static uint8_t      g_link_tog = 0u;

/* PS/2 Keyboard -> Game Boy Joypad + Menu */
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_pal_req = 0u;
static uint8_t      g_kb_nav_press = 0u;
static uint8_t      g_kb_gb_held = 0u; /* Active-high GB bits: Rt/Lt/Up/Dn/A/B/Sel/St */

/* Menu + UzeNet Public Catalog + 2P Virtual Link Cable State */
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
static pub_rom_t  g_pub_roms[UGB_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[UGB_MAX_ROOMS];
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

/* Petit FatFs + SD ROM list */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[UGB_MAX_ROMS][13];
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
    cp_wait_uart_safe((uint8_t)(!expect_rsp && (op == COPROC_CMD_FB_TILE_BLIT || op == COPROC_CMD_CPU_IRQ)));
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
    if (!no_ack) { while (UCSR0A & _BV(RXC0)) (void)UDR0; }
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

/* =========================================================================
 * PS/2 Set-2 Keyboard -> Game Boy Joypad + Palette + Menu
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
    g_kb_gb_held = 0u;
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

        if (!ext && (sc == 0x07u || sc == 0x0Du || sc == 0x76u)) { /* F12 / Tab / ESC -> Menu */
            if (down) { g_kb_menu_req = 1u; g_kb_nav_press |= 0x20u; }
            continue;
        }
        if (!ext && sc == 0x4Du) { /* P -> Cycle GB LCD palette */
            if (down) g_kb_pal_req = 1u;
            continue;
        }
        if (down) {
            if (ext && sc == 0x75u)  g_kb_nav_press |= 0x01u;
            if (ext && sc == 0x72u)  g_kb_nav_press |= 0x02u;
            if (ext && sc == 0x6Bu)  g_kb_nav_press |= 0x04u;
            if (ext && sc == 0x74u)  g_kb_nav_press |= 0x08u;
            if (!ext && sc == 0x5Au) g_kb_nav_press |= 0x10u;
        }
        uint8_t mask = 0u;
        if (ext) {
            if (sc == 0x74u) mask = 0x01u; /* Right */
            else if (sc == 0x6Bu) mask = 0x02u; /* Left */
            else if (sc == 0x75u) mask = 0x04u; /* Up */
            else if (sc == 0x72u) mask = 0x08u; /* Down */
        } else {
            if (sc == 0x1Au || sc == 0x29u) mask = 0x10u; /* Z / Space -> A */
            else if (sc == 0x22u) mask = 0x20u;           /* X -> B */
            else if (sc == 0x66u || sc == 0x12u) mask = 0x40u; /* BS / Shift -> Select */
            else if (sc == 0x5Au) mask = 0x80u;           /* Enter -> Start */
        }
        if (mask) {
            if (down) g_kb_gb_held |= mask;
            else      g_kb_gb_held &= (uint8_t)~mask;
        }
    }
}

/* =========================================================================
 * 16-Color 4bpp SPI-RAM Drawing Helpers + Static DMG-01 Bezel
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

/* Draw authentic DMG-01 Game Boy Bezel at rows 0..23 & 168..191 (drawn ONCE in SPI RAM!) */
static void fb_draw_gb_bezel(void) {
    /* Top bezel (y=0..23): shell grey rim -> dark DMG bezel -> Magenta/Navy stripes + Red Battery LED */
    fb_fill_rows(0u, 2u, BZ_LGRAY);
    fb_fill_rows(2u, 20u, BZ_DGRAY);
    fb_fill_rows(22u, 2u, BZ_BLACK);

    /* Magenta & Navy horizontal accent bars flanking "DOT MATRIX SOUND" */
    for (uint8_t y = 5u; y <= 10u; y++) {
        uint8_t pair = (uint8_t)((BZ_DGRAY << 4) | BZ_DGRAY);
        memset(g_row_buf, pair, COLECO_FB_STRIDE);
        uint8_t scol = (y <= 6u) ? BZ_MAGENTA : ((y >= 9u) ? BZ_NAVY : BZ_DGRAY);
        if (scol != BZ_DGRAY) {
            for (uint8_t x = 4u; x < 34u; x++)   row_set_px(g_row_buf, x, scol);
            for (uint8_t x = 128u; x < 156u; x++) row_set_px(g_row_buf, x, scol);
        }
        fb_write_row(y, g_row_buf);
    }
    /* Crisp single-height label + glowing red BATTERY LED */
    {
        static const char k_top[] PROGMEM = "DOT MATRIX";
        uint8_t pair = (uint8_t)((BZ_DGRAY << 4) | BZ_DGRAY);
        for (uint8_t fy = 0u; fy < 7u; fy++) {
            memset(g_row_buf, pair, COLECO_FB_STRIDE);
            /* Red glowing BATTERY LED on left (x=8..11, fy=2..5) */
            if (fy >= 2u && fy <= 5u) {
                for (uint8_t x = 8u; x <= 11u; x++) {
                    row_set_px(g_row_buf, x, (fy == 3u && x == 9u) ? BZ_YELLOW : BZ_LED);
                }
            }
            uint8_t cx = 50u;
            for (uint8_t ci = 0u; ci < 10u; ci++) {
                uint8_t ch = pgm_read_byte(&k_top[ci]);
                if (ch >= 32u && ch <= 126u) {
                    uint8_t gi = (uint8_t)(ch - 32u);
                    for (uint8_t gx = 0u; gx < 5u; gx++) {
                        uint8_t cb = pgm_read_byte(&hud_font5x7[gi][gx]);
                        if ((cb >> fy) & 1u) row_set_px(g_row_buf, (uint8_t)(cx + gx), BZ_SILVER);
                    }
                }
                cx = (uint8_t)(cx + 6u);
            }
            fb_write_row((uint16_t)(12u + fy), g_row_buf);
        }
    }

    /* Bottom bezel (y=168..191) */
    fb_fill_rows(168u, 2u, BZ_BLACK);
    fb_fill_rows(170u, 20u, BZ_DGRAY);
    fb_fill_rows(190u, 2u, BZ_LGRAY);
    fb_draw_text_row(173u, 14u, PSTR("GAME BOY  DMG-01"), BZ_SILVER, BZ_DGRAY, 1u, 1u);
}

static void fb_draw_hud_bar(void) {
    uint8_t c_line, c_bg, c_tag, c_txt, c_act;
    if (!g_emu_running) {
        c_line = COL_MAGENTA; c_bg = COL_NAVY; c_tag = COL_YELLOW; c_txt = COL_WHITE; c_act = COL_LOLIVE;
    } else {
        c_line = BZ_MAGENTA; c_bg = BZ_SHADOW; c_tag = BZ_YELLOW; c_txt = BZ_WHITE; c_act = BZ_GREEN;
    }
    fb_fill_rows(192u, 1u, c_line);
    fb_fill_rows(193u, 15u, c_bg);
    char line[27];
    memset(line, ' ', 26);
    line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        memcpy_P(line + 0, g_net_seat ? PSTR("LK2 ") : PSTR("LK1 "), 4);
    } else if (g_net_state == NET_SPECTATING) {
        memcpy_P(line + 0, PSTR("SPC "), 4);
    } else {
        memcpy_P(line + 0, &k_pal_names[g_gb_pal % UGB_PAL_COUNT][0], 3);
        line[3] = ' ';
    }
    if (g_emu_running && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[4 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 4, PSTR("SM83 READY"), 10);
    }
    if (g_hud_toast == 1u)      memcpy_P(line + 16, PSTR("   SAVED! "), 10);
    else if (g_hud_toast == 2u) memcpy_P(line + 16, PSTR("   LOADED "), 10);
    else                        memcpy_P(line + 16, g_emu_running ? PSTR("L:PAL X:MN") : PSTR(" A:GO L/R "), 10);

    uint8_t pair_bg = (uint8_t)((c_bg << 4) | c_bg);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? c_tag : (ci >= 16u ? c_act : c_txt);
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
 * Generic Coprocessor Init & Game Boy SM83 Machine Wiring
 * ========================================================================= */
static uint8_t cp_setup_fb_and_vm(uint8_t need_cart_ram) {
    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) return 0u;

    /* 1. Configure FULL SINGLE-BAND 160x144 4bpp packed internal FB (11,520 B <= 16,384 B cap!) */
    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = UGB_LCD_H;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    g_use_cart_ram = (g_arena_60k && need_cart_ram) ? 1u : 0u;
    if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) return 0u;

    /* 2. Configure 4-channel DMG APU */
    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u;
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 235u;
    ac.out_rate   = 15734ul;
    ac.synth_rate = 15734ul;
    ac.tick_hz    = 60u;
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha   = 215u;
    ac.hp_alpha   = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
        g_apu_ready = 1u;
    }

    /* 3. Allocate SLOT_VM_DATA (8K VRAM + 8K WRAM + 4K Page15 + VM state = 21,144 B) */
    memset(g_io_buf, 0, 8u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, 0u,
                               GB_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 4. Upload SLOT_VM_CODE (gb_io_vm.c) */
    for (uint16_t off = 0u; off < GB_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (GB_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(GB_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, gb_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   GB_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 5. Optional 8 KiB Cart SRAM ($A000-$BFFF) */
    if (g_use_cart_ram) {
        memset(g_io_buf, 0, 4u);
        if (!cp_arena_upload_chunk(SLOT_CART_RAM, COPROC_BUF_RAW, 0u, 8192u, g_io_buf, 4u, 0u)) {
            g_use_cart_ram = 0u;
        }
    }
    return 1u;
}

static void ugb_drain_async(void);

static uint8_t cp_reset_ugb_cpu(void) {
    /* 1. Configure SM83 16 x 4 KiB CPU_MEM_MAP */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF (ROM Bank 0) */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[p].kind     = COPROC_MAP_FLASH_RO;
            mm.r[p].slot_off = (uint16_t)(g_flash_page_base + p);
        }
        /* $4000-$7FFF (Switchable ROM Bank 1..N; slot_off=base when bank_rules active!) */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[4u + p].kind     = COPROC_MAP_FLASH_RO;
            mm.r[4u + p].slot_off = g_cart_mbc ? g_flash_page_base : (uint16_t)(g_flash_page_base + 4u + p);
        }
        /* $8000-$9FFF (8 KiB VRAM) */
        mm.r[8].kind  = COPROC_MAP_ARENA_RW; mm.r[8].slot_id  = SLOT_VM_DATA; mm.r[8].slot_off  = GB_IO_VM_gb_vram;
        mm.r[9].kind  = COPROC_MAP_ARENA_RW; mm.r[9].slot_id  = SLOT_VM_DATA; mm.r[9].slot_off  = GB_IO_VM_gb_vram + 0x1000u;
        /* $A000-$BFFF (Optional 8 KiB External Cart SRAM) */
        if (g_use_cart_ram) {
            mm.r[10].kind = COPROC_MAP_ARENA_RW; mm.r[10].slot_id = SLOT_CART_RAM; mm.r[10].slot_off = 0u;
            mm.r[11].kind = COPROC_MAP_ARENA_RW; mm.r[11].slot_id = SLOT_CART_RAM; mm.r[11].slot_off = 0x1000u;
        }
        /* $C000-$DFFF (8 KiB WRAM) + $E000-$EFFF (Echo mirror) */
        mm.r[12].kind = COPROC_MAP_ARENA_RW; mm.r[12].slot_id = SLOT_VM_DATA; mm.r[12].slot_off = GB_IO_VM_gb_wram;
        mm.r[13].kind = COPROC_MAP_ARENA_RW; mm.r[13].slot_id = SLOT_VM_DATA; mm.r[13].slot_off = GB_IO_VM_gb_wram + 0x1000u;
        mm.r[14].kind = COPROC_MAP_ARENA_RW; mm.r[14].slot_id = SLOT_VM_DATA; mm.r[14].slot_off = GB_IO_VM_gb_wram;
        /* $F000-$FFFF (OAM + HRAM + IE) */
        mm.r[15].kind = COPROC_MAP_ARENA_RW; mm.r[15].slot_id = SLOT_VM_DATA; mm.r[15].slot_off = GB_IO_VM_gb_hi;
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 2. Configure declarative hardware MBC1/MBC3/MBC5 or Mega Duck MD1/MD2 bank mapper */
    {
        struct { coproc_cmd_cpu_bank_map_t h; coproc_bank_rule_t r; } bm;
        memset(&bm, 0, sizeof(bm));
        if (g_cart_mbc == 4u && g_cart_banks > 2u) {
            /* Mega Duck MD1 ($B000 switches full 32 KiB $0000-$7FFF) */
            bm.h.rule_count = 1u;
            bm.r.wr_lo      = 0xB000u;
            bm.r.wr_hi      = 0xB000u;
            bm.r.win_lo     = 0x0000u;
            bm.r.win_pages  = 8u; /* 32 KiB ROM bank */
            bm.r.bank_mask  = (uint16_t)((g_cart_banks >> 1) - 1u);
            bm.r.bank_base  = 0u;
            bm.r.val_shift  = 0u;
            bm.r.flags      = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR;
            bm.r.cur_bank   = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else if (g_cart_mbc == 3u && g_cart_banks > 2u) {
            /* Mega Duck MD2 ($0001 switches upper 16 KiB $4000-$7FFF) */
            bm.h.rule_count = 1u;
            bm.r.wr_lo      = 0x0001u;
            bm.r.wr_hi      = 0x0001u;
            bm.r.win_lo     = 0x4000u;
            bm.r.win_pages  = 4u; /* 16 KiB ROM bank */
            bm.r.bank_mask  = (uint16_t)(g_cart_banks - 1u);
            bm.r.bank_base  = 0u;
            bm.r.val_shift  = 0u;
            bm.r.flags      = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR | COPROC_BANK_FLAG_ZERO_IS_1;
            bm.r.cur_bank   = 1u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else if (g_cart_mbc && g_cart_banks > 2u) {
            bm.h.rule_count = 1u;
            bm.r.wr_lo      = 0x2000u;
            bm.r.wr_hi      = (g_cart_mbc == 2u) ? 0x2FFFu : 0x3FFFu;
            bm.r.win_lo     = 0x4000u;
            bm.r.win_pages  = 4u; /* 16 KiB ROM bank */
            bm.r.bank_mask  = (uint16_t)(g_cart_banks - 1u);
            bm.r.bank_base  = 0u;
            bm.r.val_shift  = 0u;
            bm.r.flags      = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR |
                              ((g_cart_mbc == 1u) ? COPROC_BANK_FLAG_ZERO_IS_1 : 0u);
            bm.r.cur_bank   = 1u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else {
            bm.h.rule_count = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm.h, sizeof(bm.h), COPROC_RSP_ACK)) return 0u;
        }
    }

    /* 3. Reset SM83 CPU core (Game Boy boots $0100; Mega Duck boots $0000!) */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_Z80;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = g_is_megaduck ? 0x0000u : 0x0100u;
        cc.init_sp  = 0xFFFEu;
        cc.flags    = COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* Pre-set Mega Duck mode bit in host_io[2] BEFORE KIND_INIT runs! */
    {
        uint8_t hio[4] = { 0xFFu, 0xFFu, g_is_megaduck ? 0x08u : 0x00u, 0u };
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, GB_IO_VM_host_io,
                                   GB_IO_VM_DATA_BYTES, hio, 4u, 0u)) return 0u;
    }

    /* 4. Install Game Boy I/O VM hook on $FF00-$FF7F (HRAM & IE run at native zero-overhead speed!) */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0xFF00u;
        ih.io_hi      = 0xFF7Fu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = GB_IO_VM_ENTRY_main;
        ih.stack_top  = GB_IO_VM_STACK_TOP;
        ih.mbox_off   = GB_IO_VM_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_async_inflight = 0u;
    g_snap_saved = 0u;
    g_gb_sb_tx = 0u;
    g_gb_sc = 0u;
    g_link_rx = 0xFFu;
    g_link_tog = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    return 1u;
}


static uint8_t ugb_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UGB_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 32u, 60u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        g_video_off = 0u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_arena_60k = (pong.arena_cap >= 61440ul) ? 1u : 0u;

    if (!cp_setup_fb_and_vm(0u)) {
        g_init_err = 5u;
        g_video_off = 0u;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }

    /* Probe Wave 2 firmware (FRAME_SYNC + STATE_SNAP); falls back cleanly to Wave 1 */
    {
        coproc_cmd_frame_sync_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.strip_lines = 4u;
        fs.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        fs.max_bytes   = 64u;
        g_has_wave2 = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC) ? 1u : 0u;
    }

    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;
}

/* =========================================================================
 * Bitwise CRC32 + Game Boy Cartridge Header Parser & Loader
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

static uint8_t is_md_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".MD")) == 0  || strcmp_P(dot, PSTR(".MD1")) == 0 ||
            strcmp_P(dot, PSTR(".MD2")) == 0 || strcmp_P(dot, PSTR(".DUCK")) == 0 ||
            strcmp_P(dot, PSTR(".BIN")) == 0) ? 1u : 0u;
}

static void parse_gb_header(const uint8_t hdr3[3], const uint8_t logo8[8],
                            const char *fname, uint32_t fsize, uint8_t *need_ram) {
    uint8_t logo_ok = 1u;
    for (uint8_t i = 0u; i < 8u; i++) {
        if (logo8[i] != pgm_read_byte(&k_nintendo_sig[i])) { logo_ok = 0u; break; }
    }
    uint8_t md_ext = is_md_ext(fname);
    g_is_megaduck = (md_ext || !logo_ok) ? 1u : 0u;

    uint8_t file_banks = (uint8_t)(fsize >> 14);
    if (file_banks < 2u) file_banks = 2u;

    if (g_is_megaduck) {
        g_cart_banks = file_banks;
        const char *dot = strrchr(fname, '.');
        if (file_banks <= 2u) g_cart_mbc = 0u;
        else if (dot && strcmp_P(dot, PSTR(".MD1")) == 0) g_cart_mbc = 4u;
        else g_cart_mbc = 3u;
        *need_ram = 0u;
        return;
    }

    uint8_t ctype = hdr3[0]; /* $0147 */
    uint8_t rsize = hdr3[1]; /* $0148 */
    uint8_t ramsz = hdr3[2]; /* $0149 */
    uint8_t banks = (rsize <= 4u) ? (uint8_t)(2u << rsize) : 32u;
    if (banks > file_banks) banks = file_banks;
    g_cart_banks = banks;

    if (ctype == 0x00u || banks <= 2u) {
        g_cart_mbc = 0u; /* ROM-only */
    } else if (ctype >= 0x19u && ctype <= 0x1Eu) {
        g_cart_mbc = 2u; /* MBC5 */
    } else {
        g_cart_mbc = 1u; /* MBC1 / MBC3 */
    }
    *need_ram = (ramsz >= 2u && (ctype == 0x02u || ctype == 0x03u || ctype == 0x10u ||
                                 ctype == 0x12u || ctype == 0x13u || ctype == 0x1Au || ctype == 0x1Bu)) ? 1u : 0u;
}

static void make_fslot_tag(uint8_t tag[8], const char *fname) {
    tag[0] = 'U'; tag[1] = 'G'; tag[2] = 'B';
    for (uint8_t i = 0u; i < 5u; i++) {
        char c = (fname && fname[i]) ? fname[i] : '0';
        tag[3u + i] = (uint8_t)c;
    }
}

static uint8_t cp_flash_slot_open(const char *fname, uint32_t fsize, uint32_t fcrc,
                                  uint32_t *out_fbase, uint8_t *out_hit, uint8_t *out_use_fslot) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op       = COPROC_FSLOT_OP_OPEN;
    make_fslot_tag(req.tag, fname);
    req.byte_len = fsize;
    req.crc32    = fcrc;
    if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT)) {
        /* Legacy pre-FLASH_SLOT firmware fallback */
        *out_fbase     = UGB_FLASH_ROM;
        *out_hit       = 0u;
        *out_use_fslot = 0u;
        return 1u;
    }
    if (g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) return 0u;
    coproc_rsp_flash_slot_t rsp;
    memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
    if (rsp.status != COPROC_FSLOT_ST_HIT && rsp.status != COPROC_FSLOT_ST_MISS) return 0u;
    *out_fbase     = rsp.flash_offset;
    *out_hit       = (rsp.status == COPROC_FSLOT_ST_HIT) ? 1u : 0u;
    *out_use_fslot = 1u;
    return 1u;
}

static uint8_t cp_flash_slot_commit(const char *fname, uint32_t fsize, uint32_t fcrc) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op       = COPROC_FSLOT_OP_COMMIT;
    make_fslot_tag(req.tag, fname);
    req.byte_len = fsize;
    req.crc32    = fcrc;
    if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT)) return 0u;
    if (g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) return 0u;
    coproc_rsp_flash_slot_t rsp;
    memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
    return (rsp.status == COPROC_FSLOT_ST_COMMITTED || rsp.status == COPROC_FSLOT_ST_HIT) ? 1u : 0u;
}

static uint8_t load_rom_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 32768ul || fsize > UGB_NET_FILE_MAX) return 0u;
    ugb_drain_async();
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;

    uint8_t hdr3[3], logo8[8];
    UosSpiRead(1u, 0x0104u, logo8, 8u);
    UosSpiRead(1u, 0x0147u, hdr3, 3u);
    uint8_t need_ram = 0u;
    parse_gb_header(hdr3, logo8, fname, fsize, &need_ram);

    /* ARENA_RESET below destroys the running machine: until this load succeeds there is
     * nothing to resume or host */
    g_cart_live = 0u; g_emu_running = 0u; g_cart_size = 0ul; g_cart_crc32 = 0ul;
    if (!cp_setup_fb_and_vm(need_ram)) goto done;

    uint32_t fbase = UGB_FLASH_ROM;
    uint8_t fhit = 0u, use_fslot = 0u;
    if (!cp_flash_slot_open(fname, fsize, fcrc, &fbase, &fhit, &use_fslot)) goto done;
    if (!fhit) {
        for (uint32_t off = 0ul; off < fsize; off += 256ul) {
            uint16_t n = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
            UosSpiRead(1u, (uint16_t)off, g_io_buf, n);
            if (!cp_flash_write_chunk(fbase + off, g_io_buf, n)) goto done;
        }
        if (use_fslot && !cp_flash_slot_commit(fname, fsize, fcrc)) goto done;
    }
    g_flash_page_base = (uint16_t)(fbase >> 12);

    if (cp_reset_ugb_cpu()) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size  = fsize;
        g_cart_crc32 = fcrc;
        g_emu_running = 1u; g_cart_live = 1u;
        ok = 1u;
    }

done:
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_rom_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    ugb_drain_async();
    if (sd_open_safe(fname) != FR_OK) return 0u;
    uint32_t fsize = g_fs.fsize;
    if (fsize < 32768ul || fsize > UGB_SD_FILE_MAX) return 0u;

    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;

    /* Pass 1: Read SD to compute exact CRC32, extract header ($0104..$010B, $0147..$0149), and cache <=64 KiB in SPI-RAM */
    uint8_t hdr3[3] = { 0u, 0u, 0u };
    uint8_t logo8[8] = { 0u };
    uint32_t total = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    UINT br = 0u;
    g_cart_size = 0ul; g_cart_crc32 = 0ul; /* SPI mirror is being replaced: can't host/join the old ROM */
    while (total < fsize) {
        if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
        if (total + br > fsize) br = (UINT)(fsize - total);
        if (total == 256ul && br >= 0x4Au) {
            memcpy(logo8, g_io_buf + 0x04u, 8u);
            hdr3[0] = g_io_buf[0x47u];
            hdr3[1] = g_io_buf[0x48u];
            hdr3[2] = g_io_buf[0x49u];
        }
        if (total + br <= UGB_NET_FILE_MAX) {
            UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
        }
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        total += br;
    }
    if (total < 32768ul) goto done;
    uint32_t fcrc = ~crc;
    uint8_t need_ram = 0u;
    parse_gb_header(hdr3, logo8, fname, total, &need_ram);

    /* ARENA_RESET below destroys the running machine: until this load succeeds there is
     * nothing to resume or host */
    g_cart_live = 0u; g_emu_running = 0u; g_cart_size = 0ul; g_cart_crc32 = 0ul;
    if (!cp_setup_fb_and_vm(need_ram)) goto done;

    /* Open firmware-managed wear-leveled flash cache slot (HIT = 0 flash writes!) */
    uint32_t fbase = UGB_FLASH_ROM;
    uint8_t fhit = 0u, use_fslot = 0u;
    if (!cp_flash_slot_open(fname, total, fcrc, &fbase, &fhit, &use_fslot)) goto done;
    if (!fhit) {
        if (total <= UGB_NET_FILE_MAX) {
            for (uint32_t off = 0ul; off < total; off += 256ul) {
                uint16_t n = (total - off > 256ul) ? 256u : (uint16_t)(total - off);
                UosSpiRead(1u, (uint16_t)off, g_io_buf, n);
                if (!cp_flash_write_chunk(fbase + off, g_io_buf, n)) goto done;
            }
        } else {
            if (sd_open_safe(fname) != FR_OK) goto done;
            uint32_t off = 0ul;
            while (off < total) {
                if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) goto done;
                if (off + br > total) br = (UINT)(total - off);
                if (!cp_flash_write_chunk(fbase + off, g_io_buf, (uint16_t)br)) goto done;
                off += br;
            }
        }
        if (use_fslot && !cp_flash_slot_commit(fname, total, fcrc)) goto done;
    }
    g_flash_page_base = (uint16_t)(fbase >> 12);

    if (cp_reset_ugb_cpu()) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size  = total;
        g_cart_crc32 = fcrc;
        g_emu_running = 1u; g_cart_live = 1u;
        ok = 1u;
    }

done:
    g_video_off = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 32768ul || want_size > UGB_NET_FILE_MAX) return 0u;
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
 * Strict Game Boy SD Scanner (verifies .GB/.GBC + Nintendo Logo at $0104!)
 * ========================================================================= */
static uint8_t is_gb_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".GB")) == 0 || strcmp_P(dot, PSTR(".GBC")) == 0 || is_md_ext(name)) ? 1u : 0u;
}

static uint8_t has_gb_logo_header(const char *fname) {
    if (sd_open_safe(fname) != FR_OK) return 0u;
    if (g_fs.fsize < 32768ul || g_fs.fsize > UGB_SD_FILE_MAX) return 0u;
    UINT br = 0u;
    if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) return 0u;
    if (sd_read_safe(g_io_buf, 12u, &br) != FR_OK || br != 12u) return 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
        if (g_io_buf[4u + i] != pgm_read_byte(&k_nintendo_sig[i])) return 0u;
    }
    return 1u;
}

static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    char cand[UGB_MAX_ROMS][13];
    uint8_t ncand = 0u;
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
    while (ncand < UGB_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_gb_ext(fno.fname)) {
            strncpy(cand[ncand], fno.fname, 12);
            cand[ncand][12] = '\0';
            ncand++;
        }
    }
    /* Verify Nintendo boot logo for .GB/.GBC; accept .BIN/.MD/.DUCK (Mega Duck) directly! */
    for (uint8_t i = 0u; i < ncand; i++) {
        if (is_md_ext(cand[i]) || has_gb_logo_header(cand[i])) {
            memcpy(g_sd_names[g_sd_count], cand[i], 13u);
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "gb")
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

    /* Send HELLO "gb" */
    uint8_t hello[4] = { EN_C_HELLO, 2u, 'g', 'b' };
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
    while (g_pub_count < UGB_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u;
        uint8_t total = 0u;
        uint8_t page_cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    uint8_t cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < UGB_MAX_PUB && pos + 21u <= dl; i++) {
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
    uint8_t req[2] = { EN_C_LIST_ROOMS, 1u };
    (void)emunet_send(req, sizeof(req));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 2u && d[0] == EN_S_ROOM_LIST) {
                uint8_t cnt = d[1];
                uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < UGB_MAX_ROOMS && pos + 22u <= dl; i++) {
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
    fb_draw_text_row(y, 16u, msg, COL_LOLIVE, COL_BLACK, 0u, 1u);
}

static uint8_t emunet_download_public_rom(uint8_t list_pos) {
    if (list_pos >= g_pub_count || !emunet_connect()) return 0u;
    const pub_rom_t *rom = &g_pub_roms[list_pos];
    if (rom->size < 32768ul || rom->size > UGB_NET_FILE_MAX) return 0u;

    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    g_cart_size = 0ul; g_cart_crc32 = 0ul; /* SPI mirror is being replaced: can't host/join the old ROM */
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > UGB_NET_CHUNK) ? UGB_NET_CHUNK : (uint16_t)(rom->size - off);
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
    return load_rom_from_spiram(rom->size, rom->crc32, rom->name);
}

static void enter_game_display(void) {
    ugb_video_set_palette(g_gb_pal);
    fb_draw_gb_bezel();
    fb_fill_rows(UGB_LCD_Y0, UGB_LCD_H, 0u);
    fb_draw_hud_bar();
    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_prev_joy0 = ReadJoypad(0);
}

static uint8_t net_begin_match(uint8_t seat) {
    g_net_seat = seat;
    g_net_state = (seat == 0xFFu) ? NET_SPECTATING : NET_PLAYING;
    g_net_exec_step = 0u;
    g_net_send_step = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    if (!cp_reset_ugb_cpu()) {
        g_emu_running = 0u; g_cart_live = 0u; /* CPU/VM state half-reset: never run or resume it */
        emunet_leave_room();
        return 0u;
    }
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
    enter_game_display();
    return 1u;
}

static uint8_t emunet_host_room(void) {
    if (!g_cart_size || g_cart_size > UGB_NET_FILE_MAX || !emunet_connect()) return 0u;
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING LINK ROOM.."), COL_YELLOW, COL_BLACK, 1u, 1u);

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
    strcpy_P(line, PSTR("LINK ROOM #00"));
    line[11] = (char)('0' + ((g_net_room / 10u) % 10u));
    line[12] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(54u, 8u, line, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_cart_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(92u, 8u, PSTR("WAITING FOR LINK P2"), COL_LOLIVE, COL_BLACK, 1u, 1u);
    fb_draw_text_row(130u, 8u, PSTR("B:CANCEL"), COL_LGRAY, COL_BLACK, 1u, 1u);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_JOINED) {
                fb_draw_text_row(92u, 8u, PSTR("P2 LINKED! SYNC..."), COL_YELLOW, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t off = rd_le32(d + 1u);
                if (off < g_cart_size) {
                    uint16_t n = (g_cart_size - off > UGB_NET_CHUNK) ? UGB_NET_CHUNK : (uint16_t)(g_cart_size - off);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf + 5u, n);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + n));
                    fb_draw_text_row(92u, 8u, PSTR("SENDING ROM TO P2"), COL_YELLOW, COL_BLACK, 1u, 1u);
                    draw_progress_bar(110u, off + n, g_cart_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                return net_begin_match(d[1]);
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
                     spectate ? PSTR("SPECTATING LINK...") : PSTR("JOINING LINK ROOM.."),
                     COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[2] = { spectate ? EN_C_SPECTATE_ROOM : EN_C_JOIN_ROOM, rid };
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
            if (spectate && rsp.ev_type == 0x03u && dl >= 25u && d[0] == EN_S_SPECTATE_JOINED) {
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
    if (!joined || rsize < 32768ul || rsize > UGB_NET_FILE_MAX) return 0u;

    uint8_t have_rom = 0u;
    if (g_cart_size == rsize && g_cart_crc32 == rcrc) {
        have_rom = 1u;
    } else {
        char match_name[13];
        if (sd_find_matching_rom(rsize, rcrc, match_name)) {
            fb_draw_text_row(78u, 8u, PSTR("MATCH ON SD! LOAD.."), COL_GREEN, COL_BLACK, 1u, 1u);
            have_rom = load_rom_from_sd(match_name);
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
        return net_begin_match(0xFFu);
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
        g_cart_size = 0ul; g_cart_crc32 = 0ul; /* SPI mirror is being replaced: can't host/join the old ROM */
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
        if ((~crc) != rcrc || !load_rom_from_spiram(rsize, rcrc, rname)) {
            emunet_leave_room();
            return 0u;
        }
    }

    uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u };
    (void)emunet_send(rdy, 2u);
    fb_draw_text_row(116u, 8u, PSTR("LINK READY! START.."), COL_GREEN, COL_BLACK, 1u, 1u);
    for (uint8_t f = 0u; f < 180u; f++) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 6u && d[0] == EN_S_MATCH_START) {
                return net_begin_match(d[1]);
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
 * 3-Tab Browser UI ([SD] / [PUBLIC] / [NET2P]) — Classic DMG-01 Theme
 * ========================================================================= */
static void draw_browser_ui(void) {
    fb_fill_rows(0u,  4u, COL_BZGRAY);
    fb_fill_rows(4u,  2u, COL_MAGENTA);
    fb_fill_rows(6u,  2u, COL_NAVY);
    fb_fill_rows(8u,  2u, COL_BZGRAY);
    fb_fill_rows(10u, 18u, COL_DOLIVE);
    fb_draw_text_row(12u, 6u, PSTR("UGB  GAME BOY DMG"), COL_LOLIVE, COL_DOLIVE, 1u, 1u);
    fb_fill_rows(28u, 1u, COL_MAGENTA);
    fb_fill_rows(29u, 16u, COL_SLATE);

    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[SD]   ") : PSTR(" SD    "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[LINK2P]") : PSTR(" LINK2P "), 8);
    fb_draw_text_row(30u, 2u, tabs, COL_LOLIVE, COL_SLATE, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_MOLIVE);

    fb_fill_rows(46u, 114u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        if (g_sd_count == 0u) {
            fb_draw_text_row(66u, 8u, PSTR("NO .GB ROMS ON SD"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(86u, 8u, PSTR("PRESS R FOR PUBLIC"), COL_LOLIVE, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_sd_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_sd_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_DOLIVE : COL_BLACK;
                char line[18];
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_sd_names[idx], 12);
                line[14] = '\0';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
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
                uint8_t bg = sel ? COL_DOLIVE : COL_BLACK;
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
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN LINK ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST LINK CABLE"), COL_GREEN, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_LOLIVE, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (row == g_room_sel);
                uint8_t fg = sel ? COL_YELLOW : (g_rooms[row].started ? COL_LOLIVE : COL_WHITE);
                uint8_t bg = sel ? COL_DOLIVE : COL_BLACK;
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

    fb_fill_rows(158u, 1u, COL_MAGENTA);
    fb_fill_rows(159u, 33u, COL_SLATE);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(161u, 4u, PSTR("A:JOIN/LIVE X:HOST Y:RF"), COL_GREEN, COL_SLATE, 1u, 1u);
    } else {
        fb_draw_text_row(161u, 4u, PSTR("A:PLAY X:LINK L/R:TB"), COL_GREEN, COL_SLATE, 1u, 1u);
    }
    fb_draw_text_row(177u, 4u, PSTR("SM83 1:1 160x144 LCD"), COL_LGRAY, COL_SLATE, 1u, 1u);
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC || tab == TAB_NETPLAY) {
        fb_fill_rows(46u, 112u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("CONNECTING UZENET.."), COL_LOLIVE, COL_BLACK, 1u, 1u);
        if (tab == TAB_PUBLIC) (void)emunet_fetch_roms();
        else                   (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void run_sd_browser(void) {
    ugb_drain_async();
    ugb_video_set_palette(UGB_PAL_MENU);
    uint8_t saved_running = g_emu_running;
    if (g_net_state != NET_OFF) {
        emunet_leave_room();
    }
    g_emu_running = 0u;
    g_hud_toast = 0u;
    g_hud_toast_tmr = 0u;
    sd_scan_roms();
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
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
            if ((pressed & BTN_UP) && g_sd_count > 0u) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_sd_count > 0u) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count);
                draw_browser_ui();
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_sd_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(46u, 112u, COL_BLACK);
                fb_draw_text_row(84u, 10u, PSTR("LOADING GB CART..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                if (load_rom_from_sd(g_sd_names[g_sd_sel])) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    enter_game_display();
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
                    enter_game_display();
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
                if (!g_cart_size && g_sd_count > 0u) (void)load_rom_from_sd(g_sd_names[0]);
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

        if ((pressed & BTN_B) && saved_running && g_cart_live) { /* failed loads clear g_cart_live */
            g_emu_running = 1u;
            enter_game_display();
            return;
        }
    }
}

/* =========================================================================
 * Encode SNES Joypad + PS/2 -> Active-Low Game Boy Joypad ($FF00)
 * ========================================================================= */
static uint8_t encode_gb_joy(uint16_t j) {
    uint8_t hi = g_kb_gb_held;
    if (j & BTN_RIGHT)       hi |= 0x01u;
    if (j & BTN_LEFT)        hi |= 0x02u;
    if (j & BTN_UP)          hi |= 0x04u;
    if (j & BTN_DOWN)        hi |= 0x08u;
    if (j & (BTN_A | BTN_Y)) hi |= 0x10u;
    if (j & BTN_B)           hi |= 0x20u;
    if (j & BTN_SELECT)      hi |= 0x40u;
    if (j & BTN_START)       hi |= 0x80u;
    return (uint8_t)(~hi);
}

/* =========================================================================
 * Wave 1+2 Pipelined VBlank Frame Sync, Single-Band 160x144 Blit & Snapshots
 * ========================================================================= */
static void ugb_merge_cpu_status(const uint8_t *pl, uint16_t plen) {
    if (plen >= sizeof(coproc_rsp_cpu_result_t) + 16u) {
        const uint8_t *st = pl + sizeof(coproc_rsp_cpu_result_t);
        g_gb_sb_tx = st[1];
        g_gb_sc    = st[2];
    }
}

static void ugb_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    if (cp_send_cmd(COPROC_CMD_ASYNC_POLL, 0, 0u, COPROC_RSP_CPU_RESULT)) {
        ugb_merge_cpu_status(ucp_avr_rx_payload(&g_rx), g_rx.hdr.length);
    }
}

static void ugb_decode_batch_strips(const uint8_t *pl, uint16_t plen,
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
            if (y0 + i < UGB_LCD_H) {
                fb_write_row((uint16_t)(UGB_LCD_Y0 + y0 + i), g_row_buf);
            }
        }
        pos = next_pos;
    }
}

static void ugb_fire_next_frame(uint8_t gb_joy) {
    uint8_t hio[4];
    hio[0] = gb_joy;
    hio[1] = g_link_rx;
    hio[2] = (uint8_t)((g_net_state != NET_OFF ? 1u : 0u) | g_link_tog | (g_is_megaduck ? 0x08u : 0u));
    hio[3] = 0u;

    /* TX-only: upload 4-byte joypad/link state (NO_ACK) + launch 4.19 MHz SM83 CPU_STEP under DEFER_RSP! */
    (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, GB_IO_VM_host_io,
                                GB_IO_VM_DATA_BYTES, hio, 4u, 1u);

    coproc_cmd_cpu_step_t cs = { UGB_FRAME_CYC, GB_IO_VM_gb_status, 16u };
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, seq,
                     (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP),
                     &cs, sizeof(cs), cp_put, 0);
    g_async_inflight = 1u;
}

static void ugb_vblank_exchange(uint8_t gb_joy) {
    uint8_t has_force = (uint8_t)(g_dirty_strips[0] | g_dirty_strips[1] | g_dirty_strips[2] |
                                  g_dirty_strips[3] | g_dirty_strips[4] | g_dirty_strips[5]);

    if (g_has_wave2) {
        volatile uint8_t *abank = UosAudioBeginExternalFill();
        coproc_cmd_frame_sync_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.audio_samples = UOS_AUDIO_BANK_SAMPLES;
        fs.audio_fmt     = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        fs.strip_lines   = 3u;
        fs.pack_mode     = COPROC_FB_PACK_DIRTY_RLE;
        fs.start_strip   = g_scan_strip;
        fs.max_bytes     = 312u;
        fs.flags         = has_force ? 0u : COPROC_FSYNC_AUTO_DIRTY;
        if (g_async_inflight) fs.flags |= COPROC_FSYNC_INCLUDE_ASYNC;
        if (abank && g_apu_ready) fs.flags |= COPROC_FSYNC_INCLUDE_AUDIO;
        if (has_force) memcpy(fs.dirty_mask, g_dirty_strips, 6u);

        uint8_t got_sync = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC);
        uint16_t plen = got_sync ? g_rx.hdr.length : 0u;

        /* Launch next SM83 frame immediately so ESP8266 executes while AVR decodes ADPCM4 + RLE! */
        if (got_sync) g_async_inflight = 0u;
        ugb_fire_next_frame(gb_joy);

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)sizeof(rsp);
            if (rsp.async_ready && off + rsp.async_bytes <= plen &&
                rsp.async_op == COPROC_RSP_CPU_RESULT) {
                ugb_merge_cpu_status(pl + off, rsp.async_bytes);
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
            g_scan_strip = (rsp.next_strip >= UGB_LCD_STRIPS) ? 0u : rsp.next_strip;
            if (rsp.strips_sent > 0u && off < plen) {
                ugb_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                        rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback: ASYNC_POLL + APU_RENDER + FB_READ_DIRTY_BATCH + DEFER_RSP */
    ugb_drain_async();
    UosAudioService();
    uint8_t got_b = 0u;
    if (cp_uart_safe_now(0u)) {
        coproc_cmd_fb_read_dirty_batch_t br;
        memset(&br, 0, sizeof(br));
        br.strip_lines = 3u;
        br.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        br.max_bytes   = 320u;
        br.start_strip = g_scan_strip;
        br.flags       = has_force ? 0u : COPROC_FB_BATCH_AUTO_DIRTY;
        if (has_force) memcpy(br.dirty_mask, g_dirty_strips, 6u);
        got_b = cp_send_cmd(COPROC_CMD_FB_READ_DIRTY_BATCH, &br, sizeof(br), COPROC_RSP_FB_BATCH);
    }
    uint16_t bplen = got_b ? g_rx.hdr.length : 0u;
    ugb_fire_next_frame(gb_joy);
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= UGB_LCD_STRIPS) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            ugb_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                    rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void ugb_quick_snap(uint8_t is_load) {
    if (!g_has_wave2 || g_net_state != NET_OFF) return;
    if (is_load && !g_snap_saved) return;
    ugb_drain_async();
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_SLOT : COPROC_SNAP_OP_SAVE_SLOT;
    sn.dst_slot  = SLOT_SNAP;
    sn.slot_mask = (uint16_t)((1u << SLOT_VM_DATA) | (g_use_cart_ram ? (1u << SLOT_CART_RAM) : 0u));
    sn.max_bytes = g_use_cart_ram ? 16384u : 22528u;
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) {
                    g_snap_saved = 1u;
                } else {
                    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
                    g_dirty_strips[4] = 0x0Fu;
                    g_scan_strip = 0u;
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
    fb_fill_rows(0u, COLECO_FB_H, COL_SLATE);
    fb_fill_rows(4u, 2u, COL_MAGENTA);
    fb_fill_rows(6u, 2u, COL_NAVY);
    fb_draw_text_row(18u, 8u, PSTR("UGB GAME BOY+DUCK"), COL_LOLIVE, COL_SLATE, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("SM83 1:1 160x144"), COL_WHITE, COL_SLATE, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_SLATE, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_SLATE, 1u, 1u);

    if (!ugb_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(90u, 8u, err, COL_RED, COL_SLATE, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    /* Main 60 Hz Game Boy emulation loop (4.19 MHz SM83 + Single-Band 160x144 + Link Cable 2P!) */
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

        /* X button or F12/Tab/ESC opens ROM Browser */
        if ((pressed0 & BTN_X) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            run_sd_browser();
            continue;
        }

        /* SELECT + L = Quick-Save, SELECT + R = Quick-Load (Wave 2 STATE_SNAP) */
        if ((j0 & BTN_SELECT) && (pressed0 & (BTN_SL | BTN_SR))) {
            ugb_quick_snap((pressed0 & BTN_SR) ? 1u : 0u);
        } else if ((pressed0 & (BTN_SL | BTN_SR)) || g_kb_pal_req) {
            /* L / R (or P key) cycles 6 authentic Game Boy LCD palettes live! */
            if (pressed0 & BTN_SL) {
                g_gb_pal = (g_gb_pal == 0u) ? (uint8_t)(UGB_PAL_COUNT - 1u) : (uint8_t)(g_gb_pal - 1u);
            } else {
                g_gb_pal = (uint8_t)((g_gb_pal + 1u) % UGB_PAL_COUNT);
            }
            g_kb_pal_req = 0u;
            ugb_video_set_palette(g_gb_pal);
            fb_draw_hud_bar();
        }

        /* Real Game Boy Virtual Link Cable ($FF01/$FF02) lockstep exchange + Spectator over UzeNet! */
        if (g_net_state != NET_OFF) {
            uint8_t slot = (uint8_t)(g_net_exec_step & (NET_RING_SIZE - 1u));
            uint16_t wait_frames = 0u;
            uint8_t resend_cnt = 0u;
            uint16_t my_link = (uint16_t)(((g_gb_sc & 0x80u) ? 0x8000u : 0u) | (uint16_t)g_gb_sb_tx);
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
                if ((cj & BTN_X) && !(g_prev_joy0 & BTN_X)) {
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
                    wr_le16(rp + 3u, my_link);
                    (void)emunet_send(rp, sizeof(rp));
                }
                if (++wait_frames >= 600u) {
                    emunet_leave_room();
                    run_sd_browser();
                    goto next_frame;
                }
            }
            uint16_t p1w = g_net_ring[slot].p1;
            uint16_t p2w = g_net_ring[slot].p2;
            g_net_ring[slot].valid = 0u;
            g_net_exec_step++;

            if ((p1w & 0x8000u) && (p2w & 0x8000u)) {
                g_link_rx = (uint8_t)((g_net_seat == 0u ? p2w : p1w) & 0xFFu);
                g_link_tog ^= 2u;
            }

            if (g_net_state == NET_PLAYING) {
                uint8_t pkt[5];
                pkt[0] = EN_C_INPUT;
                wr_le16(pkt + 1u, g_net_send_step++);
                wr_le16(pkt + 3u, my_link);
                (void)emunet_send(pkt, sizeof(pkt));
            }
        }

        /* Wave 1+2 pipelined VBlank exchange (FRAME_SYNC + DEFER_RSP SM83 + Single-Band 160x144!) */
        ugb_vblank_exchange((g_net_state == NET_SPECTATING) ? 0xFFu : encode_gb_joy(j0));
    next_frame:;
    }
}
