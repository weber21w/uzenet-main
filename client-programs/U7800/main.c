/*
 * U7800 — Atari 7800 ProSystem Emulator for Uzebox + UzeNet Coprocessor
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO 7800 firmware hardcoding):
 *   - SALLY 6502C @ 1.789773 MHz (COPROC_CPU_6502, 29,780 cycles/frame)
 *   - Zero-overhead 4 KiB 7800 System RAM ($1800-$27FF + $0040-$00FF / $0140-$01FF via SET_ADDR_MAP)
 *   - Native 1:1 160x192 MARIA GPU (160A 4-color, 160B 12-color 4bpp, Indirect Character Mode via
 *     CHBASE, 320A 1bpp, Holey DMA H8/H16, Kangaroo mode, real mid-frame DLI -> 6502 NMI!)
 *   - Authentic 128-color Atari NTSC palette -> dynamic 25->16 deduplication via FB meta row 192
 *   - Dual-channel TIA ($0015-$001A) + 4-channel POKEY ($4000 / $0450) -> 4 native APU voices
 *   - .A78 v1-v4 & raw .BIN/.ROM loader: 16K/32K/48K linear + 64K/128K SuperGame bankswitching
 *   - Built-in Open 7800 Splash + 3-Tab [SD] / [PUBLIC] / [NET2P] Browser (platform "a7800")
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stdint.h>
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <petitfatfs/diskio.h>

#include "videoMode2600/a2600_display.h"
#include "videoMode2600/videoMode2600.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/un_pa7.h"
#include "../common/emunet_party.h"
#include "a7800_io_vm_gen.h"
#include "a7800_os_gen.h"

static const uint8_t font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;

/* Embedded ROM identity for UzeNet / web emulator auto-configuration */
const char g_uzromid_banner[] PROGMEM __attribute__((used)) = "UZROMID1U7800001";

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern volatile unsigned char uos_spi_video_request;
extern volatile unsigned char uos_spi_video_active;

#define U7800_FRAME_CYC        29780ul
#define U7800_RX_CAP           512u
#define U7800_FB_READ_LINES    193u /* 0..191 active 1:1 MARIA + row 192 palette/status meta */

/* Coprocessor Arena slots:
 *   30 KiB arena: VM_DATA = ~4.9K + 16K GFX (~21.3K) + VM_CODE (~5.8K) = ~27.1K < 30,720 B!
 *   64 KiB arena: VM_DATA = ~4.9K + 48K FULL ROM (~54.0K) + VM_CODE (~5.8K) = ~59.8K < 65,536 B! */
#define SLOT_VM_DATA           0u
#define SLOT_VM_CODE           1u
#define A7800_ROM_GFX_OFF      ((uint16_t)((A7800_IO_VM_DATA_BYTES + 3u) & ~3u))

/* ESP8266 Flash cache map (dynamically reserved via COPROC_CMD_FLASH_SLOT) */
#define U7800_FLASH_SCRATCH_SZ 135168ul /* 4 KiB Open Splash + 128 KiB Cart ROM */
#define U7800_NET_ROM_MAX      65536ul
static uint32_t g_flash_open_off = 0x000000ul;
static uint32_t g_flash_rom_off  = 0x010000ul;
static uint16_t g_flash_open_pg  = 0u;
static uint16_t g_flash_rom_pg   = 16u;

/* Browser Menu UI palette indices (U7800_PAL_MENU) */
#define COL_BLACK              0u
#define COL_DGRAY              1u
#define COL_LGRAY              2u
#define COL_WHITE              3u
#define COL_BROWN              4u
#define COL_YELLOW             5u
#define COL_ORANGE             6u
#define COL_RED                7u
#define COL_PINK               8u
#define COL_PURPLE             9u
#define COL_BLUE               10u
#define COL_LBLUE              11u
#define COL_CYAN               12u
#define COL_DGREEN             13u
#define COL_GREEN              14u
#define COL_OLIVE              15u

#define TAB_SD                 0u
#define TAB_PUBLIC             1u
#define TAB_NETPLAY            2u

#define SD_MAX_FILES           20u
#define PUB_MAX_ROMS           16u
#define NET_MAX_ROOMS          8u

#define EMUNET_IP_0            54u
#define EMUNET_IP_1            91u
#define EMUNET_IP_2            103u
#define EMUNET_IP_3            195u
#define EMUNET_PORT            8448u
#define EMUNET_SID             0x55454D55ul
#define UMX_SVC_EMUNET         0x09u

#define EN_C_HELLO             0x01u
#define EN_C_LIST_ROMS         0x10u
#define EN_C_GET_ROM           0x11u
#define EN_C_LIST_ROOMS        0x20u
#define EN_C_CREATE_ROOM       0x21u
#define EN_C_JOIN_ROOM         0x22u
#define EN_C_LEAVE_ROOM        0x23u
#define EN_C_ROM_STATUS        0x24u
#define EN_C_ROM_CHUNK         0x25u
#define EN_C_ROM_ACK           0x26u
#define EN_C_INPUT             0x30u

#define EN_S_HELLO_OK          0x81u
#define EN_S_ROM_LIST          0x90u
#define EN_S_ROM_DATA          0x91u
#define EN_S_ROOM_LIST         0xA0u
#define EN_S_ROOM_JOINED       0xA1u
#define EN_S_PEER_JOINED       0xA2u
#define EN_S_PEER_LEFT         0xA3u
#define EN_S_ROM_REQ           0xA4u
#define EN_S_ROM_CHUNK         0xA5u
#define EN_S_MATCH_START       0xA6u
#define EN_S_STEP_INPUTS       0xB0u

#define NET_OFFLINE            0u
#define NET_LOBBY              1u
#define NET_PLAYING            2u
#define NET_STEP_FRAMES        2u
#define NET_RING_SIZE          8u

/* Shared buffers */
static uint8_t  g_rx_buf[U7800_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t  g_row_buf[COLECO_FB_STRIDE];
static uint8_t  g_io_buf[256];
static uint8_t  g_seq = 0u;

/* Emulator state */
static uint8_t  g_cp_ready = 0u;
static uint8_t  g_apu_ready = 0u;
static uint8_t  g_emu_running = 0u;
static uint8_t  g_emu_lost = 0u; /* a load failed after overwriting cart flash: nothing to resume */
static uint8_t  g_init_err = 0u;
static uint8_t  g_scan_y = 0u;
static uint16_t g_prev_joy0 = 0u;
static uint8_t  g_has_cart = 0u;
static uint32_t g_rom_bytes = 0ul;
static uint8_t  g_is_supergame = 0u;
static uint8_t  g_pokey_4000 = 0u;
static uint8_t  g_rom_at_4000 = 0u;
static uint32_t g_arena_cap = 30720ul;
static uint16_t g_rom_gfx_cap = 16384u;
static uint16_t g_vm_data_total = (uint16_t)(A7800_ROM_GFX_OFF + 16384u);
static uint8_t  g_gfx_hi_base = 0xC0u;
static uint8_t  g_gfx_size_hi = 0x40u;
static uint8_t  g_cart_in_spiram = 0u;
static uint32_t g_prog_size = 0ul;
static uint32_t g_prog_crc32 = 0ul;
static char     g_prog_name[13] = "OPEN 7800";
static uint8_t  g_last_pal_gen = 0xFFu;
static uint8_t  g_live_pal[16];
static uint8_t  g_hud_fg = 1u;
static uint8_t  g_in_browser = 0u;

/* SD state */
static FATFS    g_fs;
static uint8_t  g_sd_ok = 0u;
static uint8_t  g_sd_count = 0u;
static uint8_t  g_sd_sel = 0u;
static char     g_sd_names[SD_MAX_FILES][13];

/* EmuNet state */
static uint8_t  g_menu_tab = TAB_SD;
static uint8_t  g_net_conn = 0u;
static uint8_t  g_net_state = NET_OFFLINE;
static uint8_t  g_net_role = 0u;
static uint8_t  g_pub_count = 0u, g_pub_sel = 0u;
static char     g_pub_names[PUB_MAX_ROMS][13];
static uint32_t g_pub_sizes[PUB_MAX_ROMS];
static uint32_t g_pub_crcs[PUB_MAX_ROMS];
static uint8_t  g_room_count = 0u, g_room_sel = 0u;
static uint8_t  g_room_ids[NET_MAX_ROOMS];
static char     g_room_names[NET_MAX_ROOMS][13];
static uint32_t g_room_sizes[NET_MAX_ROOMS];
static uint32_t g_room_crcs[NET_MAX_ROOMS];

typedef struct { uint16_t step; uint16_t p1; uint16_t p2; uint8_t valid; } net_step_t;
static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t g_net_exec_step = 0u, g_net_send_step = 0u;
static uint16_t g_net_p1_j = 0u, g_net_p2_j = 0u, g_net_accum_j = 0u;
static uint8_t  g_net_subframe = 0u;

/* PS/2 keyboard state -> SNES-equivalent bitmask */
static uint8_t  g_kb_ext = 0u, g_kb_brk = 0u;
static uint16_t g_kb_joy = 0u;
static uint8_t  g_kb_nav_press = 0u;
static uint8_t  g_kb_menu_req = 0u;

static void kb_init(void) {
    g_kb_ext = 0u; g_kb_brk = 0u; g_kb_joy = 0u; g_kb_nav_press = 0u; g_kb_menu_req = 0u;
}
static uint8_t kb_read_byte(void) {
    uint8_t b = 0u;
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t d = 0u; d < 12u; d++) __asm__ volatile("nop");
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for (uint8_t d = 0u; d < 8u; d++) __asm__ volatile("nop");
    for (uint8_t i = 0u; i < 8u; i++) {
        b <<= 1;
        if (JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) b |= 1u;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        for (uint8_t d = 0u; d < 8u; d++) __asm__ volatile("nop");
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for (uint8_t d = 0u; d < 8u; d++) __asm__ volatile("nop");
    }
    return b;
}
static void kb_poll_ps2(void) {
    for (uint8_t n = 0u; n < 8u; n++) {
        uint8_t sc = kb_read_byte();
        if (sc == 0x00u || sc == 0xFFu) break;
        if (sc == 0xE0u) { g_kb_ext = 1u; continue; }
        if (sc == 0xF0u) { g_kb_brk = 1u; continue; }
        uint8_t ext = g_kb_ext, brk = g_kb_brk;
        g_kb_ext = 0u; g_kb_brk = 0u;
        uint16_t mask = 0u;
        if (ext) {
            if (sc == 0x75u)      { mask = BTN_UP;    if (!brk) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x72u) { mask = BTN_DOWN;  if (!brk) g_kb_nav_press |= 0x02u; }
            else if (sc == 0x6Bu) { mask = BTN_LEFT;  if (!brk) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x74u) { mask = BTN_RIGHT; if (!brk) g_kb_nav_press |= 0x08u; }
        } else {
            if (sc == 0x0Du || sc == 0x07u || sc == 0x76u) { if (!brk) g_kb_menu_req = 1u; continue; }
            if (sc == 0x1Du)      { mask = BTN_UP;    if (!brk) g_kb_nav_press |= 0x01u; } /* W */
            else if (sc == 0x1Bu) { mask = BTN_DOWN;  if (!brk) g_kb_nav_press |= 0x02u; } /* S */
            else if (sc == 0x1Cu) { mask = BTN_LEFT;  if (!brk) g_kb_nav_press |= 0x04u; } /* A */
            else if (sc == 0x23u) { mask = BTN_RIGHT; if (!brk) g_kb_nav_press |= 0x08u; } /* D */
            else if (sc == 0x22u || sc == 0x29u) { mask = BTN_A; if (!brk) g_kb_nav_press |= 0x10u; } /* X/Space = Btn1 */
            else if (sc == 0x1Au || sc == 0x12u) { mask = BTN_B; } /* Z/LShift = Btn2 */
            else if (sc == 0x5Au) { mask = BTN_START; if (!brk) g_kb_nav_press |= 0x10u; } /* Enter = Pause */
            else if (sc == 0x66u) { mask = BTN_SL; } /* Bksp = Console Select */
            else if (sc == 0x2Du) { mask = BTN_SR; } /* R = Console Reset */
        }
        if (mask) {
            if (brk) g_kb_joy &= (uint16_t)~mask;
            else     g_kb_joy |= mask;
        }
    }
}

/* =========================================================================
 * SPI-RAM 160x208 4bpp Packed Framebuffer Drawing Helpers
 * ========================================================================= */
static void spi_restore_fast(void) { SPCR = _BV(SPE) | _BV(MSTR); SPSR = _BV(SPI2X); }
static void fb_write_row(uint16_t y, const uint8_t *row) {
    if (y >= COLECO_FB_H) return;
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row, COLECO_FB_STRIDE);
}
static void fb_fill_rows(uint16_t y0, uint16_t h, uint8_t col) {
    uint8_t pair = (uint8_t)((col << 4) | (col & 0x0Fu));
    memset(g_row_buf, pair, COLECO_FB_STRIDE);
    for (uint16_t i = 0u; i < h && (uint16_t)(y0 + i) < COLECO_FB_H; i++)
        fb_write_row((uint16_t)(y0 + i), g_row_buf);
}
static void fb_put_px(uint8_t *row, uint8_t x, uint8_t col) {
    if (x >= COLECO_FB_W) return;
    if (x & 1u) row[x >> 1] = (uint8_t)((row[x >> 1] & 0xF0u) | (col & 0x0Fu));
    else        row[x >> 1] = (uint8_t)((row[x >> 1] & 0x0Fu) | ((col & 0x0Fu) << 4));
}
static void fb_draw_text_row(uint16_t y0, uint8_t x0, const char *s, uint8_t fg, uint8_t bg, uint8_t pgm, uint8_t clear_bg) {
    uint8_t bgp = (uint8_t)((bg << 4) | (bg & 0x0Fu));
    for (uint8_t gy = 0u; gy < 7u; gy++) {
        uint16_t yy = (uint16_t)(y0 + gy);
        if (yy >= COLECO_FB_H) break;
        if (clear_bg) memset(g_row_buf, bgp, COLECO_FB_STRIDE);
        else UosSpiRead(0u, (uint16_t)(yy * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
        uint8_t cx = x0;
        for (uint8_t i = 0u; i < 26u; i++) {
            char ch = pgm ? (char)pgm_read_byte(s + i) : s[i];
            if (!ch) break;
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
            if (ch < 32 || ch > 126) ch = ' ';
            uint8_t gi = (uint8_t)(ch - 32);
            for (uint8_t col = 0u; col < 5u; col++) {
                uint8_t bits = pgm_read_byte(&font5x7[gi][col]);
                fb_put_px(g_row_buf, (uint8_t)(cx + col), (bits & (uint8_t)(1u << gy)) ? fg : bg);
            }
            fb_put_px(g_row_buf, (uint8_t)(cx + 5u), bg);
            cx = (uint8_t)(cx + 6u);
            if (cx >= (uint8_t)(COLECO_FB_W - 5u)) break;
        }
        fb_write_row(yy, g_row_buf);
    }
}
static uint8_t pick_bright_pal_idx(const uint8_t pal[16]) {
    uint8_t best = 1u, best_l = 0u;
    for (uint8_t i = 1u; i < 16u; i++) {
        uint8_t c = pal[i];
        uint8_t l = (uint8_t)((c & 7u) + ((c >> 3) & 7u) + (((c >> 6) & 3u) << 1));
        if (l > best_l) { best_l = l; best = i; }
    }
    return best;
}
static void fb_draw_hud_bar(void) {
    fb_fill_rows(COLECO_HUD_Y, COLECO_HUD_H, 0u);
    char line[27];
    if (g_net_state == NET_PLAYING) {
        strcpy_P(line, PSTR("2P "));
        line[3] = (g_net_role == 0u) ? 'H' : 'C'; line[4] = ' ';
        strncpy(line + 5, g_prog_name, 12); line[17] = '\0';
        strcat_P(line, PSTR(" SEL:MNU"));
    } else {
        strcpy_P(line, PSTR("7800 "));
        strncpy(line + 5, g_prog_name, 12); line[17] = '\0';
        strcat_P(line, PSTR(" SEL:MNU"));
    }
    fb_draw_text_row(COLECO_HUD_Y + 4u, 2u, line, g_hud_fg, 0u, 0u, 1u);
}

/* =========================================================================
 * UART / Coprocessor Framing Layer
 * ========================================================================= */
static void cp_put(void *u, uint8_t b) { (void)u; while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b; }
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
static uint8_t cp_send_cmd_flags(uint8_t op, uint8_t extra_flags, const void *pl, uint16_t len, uint8_t expect_rsp) {
    uint8_t seq = cp_next_seq();
    cp_wait_uart_safe((uint8_t)(op == COPROC_CMD_CPU_STEP && !expect_rsp));
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_tx_frame(op, seq, (uint8_t)(COPROC_FLAG_NO_CRC | extra_flags), pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}
static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    return cp_send_cmd_flags(op, 0u, pl, len, expect_rsp);
}
static uint8_t cp_arena_upload_chunk(uint8_t slot, uint8_t buf_type, uint16_t off,
                                     uint16_t total, const uint8_t *src, uint16_t len, uint8_t no_ack) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + len);
    coproc_cmd_arena_load_t al = { slot, buf_type, off, total };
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
    coproc_cmd_flash_write_t fw = { flash_off, len, 0u };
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
static uint8_t cp_arena_upload_pgm(uint8_t slot, uint8_t buf_type, uint16_t dst_off, uint16_t total, const uint8_t *src_p, uint16_t len) {
    for (uint16_t off = 0u; off < len; off += 256u) {
        uint16_t n = (len - off > 256u) ? 256u : (uint16_t)(len - off);
        for (uint16_t i = 0u; i < n; i++) g_io_buf[i] = pgm_read_byte(src_p + off + i);
        if (!cp_arena_upload_chunk(slot, buf_type, (uint16_t)(dst_off + off), total, g_io_buf, n, 0u)) return 0u;
    }
    return 1u;
}

/* =========================================================================
 * UNOS Buffered HSync Audio Callback (15,734 Hz FAST16 ADPCM4 -> HSync Mixer)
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
    if (!g_cp_ready || !g_apu_ready || !g_emu_running || g_in_browser) return 0u;
    coproc_cmd_apu_render_t ren = { samples, COPROC_APU_OUT_MONO_ADPCM4_FAST16, 0u };
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) return 0u;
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
 * Coprocessor Init + Open 7800 Splash + SALLY 6502C / SuperGame Mapper Setup
 * ========================================================================= */
static uint8_t sd_mount_safe(void) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static void cp_flash_open_scratch(void) {
    coproc_cmd_flash_slot_t fs;
    memset(&fs, 0, sizeof(fs));
    fs.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(fs.tag, PSTR("U780SCR0"), 8u);
    fs.byte_len = U7800_FLASH_SCRATCH_SZ;
    fs.crc32    = 0x78005CA7ul;
    for (uint8_t tries = 0u; tries < 2u; tries++) {
        if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &fs, sizeof(fs), COPROC_RSP_FLASH_SLOT)) return;
        if (g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) return;
        coproc_rsp_flash_slot_t rsp;
        memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
        if (rsp.status == COPROC_FSLOT_ST_MISS) {
            g_flash_open_off = rsp.flash_offset;
            g_flash_rom_off  = rsp.flash_offset + 4096ul;
            g_flash_open_pg  = (uint16_t)(g_flash_open_off >> 12);
            g_flash_rom_pg   = (uint16_t)(g_flash_rom_off >> 12);
            return;
        }
        if (rsp.status == COPROC_FSLOT_ST_HIT) { fs.crc32 ^= 1ul; continue; }
        return;
    }
}

static uint8_t cp_upload_vm_and_open_rom(void) {
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < A7800_ROM_GFX_OFF; off += 256u) {
        uint16_t n = (A7800_ROM_GFX_OFF - off > 256u) ? 256u : (uint16_t)(A7800_ROM_GFX_OFF - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, off, g_vm_data_total, g_io_buf, n, 0u)) return 0u;
    }
    if (!cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW, A7800_IO_VM_DATA_INIT_OFF, g_vm_data_total,
                             a7800_io_vm_data_init, A7800_IO_VM_DATA_INIT_LEN)) return 0u;
    if (!cp_arena_upload_pgm(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u, A7800_IO_VM_CODE_BYTES,
                             a7800_io_vm_code, A7800_IO_VM_CODE_BYTES)) return 0u;
    /* Reserve writable flash cache span (required by FLASH_SLOT-enforced firmware) */
    cp_flash_open_scratch();
    /* Upload built-in 4 KiB Open 7800 Boot Splash to reserved flash open page */
    for (uint16_t o = 0u; o < A7800_OPEN_ROM_SIZE; o += 256u) {
        for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = pgm_read_byte(a7800_open_rom + o + i);
        if (!cp_flash_write_chunk(g_flash_open_off + o, g_io_buf, 256u)) return 0u;
    }
    return 1u;
}

static uint16_t banks_to_mask(uint8_t banks) {
    uint16_t m = 1u;
    while (m < (uint16_t)banks && m < 16u) m <<= 1;
    return (uint16_t)(m - 1u);
}

static uint8_t cp_reset_a7800_cpu(uint8_t use_cart) {
    /* Clear 4 KiB 7800 System RAM */
    memset(g_io_buf, 0, 256u);
    for (uint16_t o = 0u; o < 4096u; o += 256u) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(A7800_IO_VM_ram_4k + o),
                                   g_vm_data_total, g_io_buf, 256u, 0u)) return 0u;
    }

    /* Seed host_in (idle RIOT ports + dynamic MARIA GFX window) BEFORE INIT_TICK */
    uint8_t hi[16];
    memset(hi, 0, sizeof(hi));
    hi[0] = 0xFFu; hi[1] = 0xFFu; hi[4] = (uint8_t)(1u | (g_pokey_4000 ? 2u : 0u));
    hi[5] = g_gfx_hi_base; hi[6] = g_gfx_size_hi;
    hi[7] = (uint8_t)(A7800_ROM_GFX_OFF & 0xFFu); hi[8] = (uint8_t)(A7800_ROM_GFX_OFF >> 8);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, A7800_IO_VM_host_in,
                               g_vm_data_total, hi, 16u, 0u)) return 0u;

    /* 16 x 4 KiB sparse memory map */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_UNMAPPED; mm.r[p].fill_byte = 0x00u; }

        /* Page 2 ($2000-$2FFF): full 4 KiB 7800 RAM ($2000-$27FF -> [0..2047], $1800-$1FFF -> $2800-$2FFF -> [2048..4095]) */
        mm.r[2].kind = COPROC_MAP_ARENA_RW; mm.r[2].slot_id = SLOT_VM_DATA;
        mm.r[2].slot_off = A7800_IO_VM_ram_4k; mm.r[2].limit_bytes = 0u;

        if (!use_cart) {
            /* Built-in 4 KiB Open 7800 Splash mirrored at $F000-$FFFF (and $C000-$EFFF) */
            for (uint8_t p = 12u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = g_flash_open_pg; }
        } else {
            uint8_t banks16 = (uint8_t)(g_rom_bytes >> 14);
            if (banks16 == 0u) banks16 = 1u;
            if (g_is_supergame && banks16 >= 2u) {
                /* SuperGame: $8000-$BFFF switchable (bank rule 0), $C000-$FFFF fixed last bank */
                uint16_t last_pg = (uint16_t)(g_flash_rom_pg + ((uint16_t)(banks16 - 1u) << 2));
                if (!g_pokey_4000) {
                    /* $4000-$7FFF fixed Bank 6 (when ROM@4000 bit set & >=7 banks) or Bank 0 */
                    uint8_t b4 = (g_rom_at_4000 && banks16 >= 7u) ? 6u : 0u;
                    uint16_t pg4 = (uint16_t)(g_flash_rom_pg + ((uint16_t)b4 << 2));
                    for (uint8_t p = 4u; p < 8u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = (uint16_t)(pg4 + (p - 4u)); }
                }
                for (uint8_t p = 8u; p < 12u; p++)  { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = 0u; }
                for (uint8_t p = 12u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = (uint16_t)(last_pg + (p - 12u)); }
            } else if (g_rom_bytes >= 49152ul) {
                /* Linear 48 KiB ($4000-$FFFF) */
                for (uint8_t p = 4u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = (uint16_t)(g_flash_rom_pg + (p - 4u)); }
            } else if (g_rom_bytes >= 32768ul) {
                /* Linear 32 KiB ($8000-$FFFF) */
                for (uint8_t p = 8u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = (uint16_t)(g_flash_rom_pg + (p - 8u)); }
            } else {
                /* Linear 16 KiB ($C000-$FFFF, mirrored at $8000-$BFFF) */
                for (uint8_t p = 8u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = (uint16_t)(g_flash_rom_pg + (p & 3u)); }
            }
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* Hardware address canonicalization rules (ZERO VM overhead for ZP, Stack, and 4 KiB RAM!) */
    {
        struct { coproc_cmd_cpu_ctl_t h; coproc_addr_map_rule_t r[5]; } am;
        memset(&am, 0, sizeof(am));
        am.h.op = COPROC_CPU_CTL_SET_ADDR_MAP;
        am.h.arg0 = (use_cart && g_pokey_4000) ? 5u : 4u;
        /* Rule 0: $0000-$003F & $0100-$013F (TIA+MARIA) -> $0400-$043F */
        am.r[0].mask = 0xFEC0u; am.r[0].match = 0x0000u; am.r[0].keep_mask = 0x003Fu; am.r[0].base = 0x0400u;
        /* Rule 1: $0040-$00FF ZP & $0140-$01FF Stack -> $2040-$21FF (native 4 KiB RAM!) */
        am.r[1].mask = 0xFE00u; am.r[1].match = 0x0000u; am.r[1].keep_mask = 0x01FFu; am.r[1].base = 0x2000u;
        /* Rule 2: $0280-$029F (6532 RIOT) -> $0480-$049F */
        am.r[2].mask = 0xFFE0u; am.r[2].match = 0x0280u; am.r[2].keep_mask = 0x001Fu; am.r[2].base = 0x0480u;
        /* Rule 3: $1800-$1FFF (lower 2 KiB RAM) -> $2800-$2FFF (ram_4k[2048..4095]) */
        am.r[3].mask = 0xF800u; am.r[3].match = 0x1800u; am.r[3].keep_mask = 0x07FFu; am.r[3].base = 0x2800u;
        /* Rule 4: Optional POKEY @ $4000-$400F -> $0450-$045F */
        am.r[4].mask = 0xFFF0u; am.r[4].match = 0x4000u; am.r[4].keep_mask = 0x000Fu; am.r[4].base = 0x0450u;
        uint16_t sz = (uint16_t)(sizeof(am.h) + (uint16_t)am.h.arg0 * sizeof(coproc_addr_map_rule_t));
        if (!cp_send_cmd(COPROC_CMD_CPU_CTL, &am, sz, COPROC_RSP_ACK)) return 0u;
    }

    /* Hardware SuperGame bankswitching rule ($8000-$BFFF write selects 16 KiB bank) */
    {
        struct { coproc_cmd_cpu_bank_map_t hdr; coproc_bank_rule_t r; } bm;
        memset(&bm, 0, sizeof(bm));
        uint8_t banks16 = (uint8_t)(g_rom_bytes >> 14);
        if (use_cart && g_is_supergame && banks16 >= 2u) {
            bm.hdr.rule_count = 1u;
            bm.r.wr_lo = 0x8000u; bm.r.wr_hi = 0xBFFFu;
            bm.r.win_lo = 0x8000u; bm.r.win_pages = 4u;
            bm.r.bank_mask = banks_to_mask(banks16);
            bm.r.bank_base = g_flash_rom_pg;
            bm.r.flags = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR;
            bm.r.cur_bank = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else {
            bm.hdr.rule_count = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm.hdr, sizeof(bm.hdr), COPROC_RSP_ACK)) return 0u;
        }
    }

    /* Reset SALLY 6502C (init_pc = 0xFFFF loads authentic reset vector from $FFFC/$FFFD!) */
    {
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_6502, SLOT_VM_DATA, 0xFFFFu, 0xFFu, COPROC_CPU_CFG_RESET };
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* Silence all 4 APU voices */
    if (g_apu_ready) {
        for (uint8_t v = 0u; v < 4u; v++) {
            coproc_apu_op_gate_t gt = { COPROC_APU_W_GATE, v, COPROC_APU_GATE_OFF, 0u };
            (void)cp_send_cmd(COPROC_CMD_APU_WRITE, &gt, sizeof(gt), COPROC_RSP_ACK);
        }
    }

    /* Install IO_HOOK_VM ONLY on canonicalized I/O space $0400-$049F (TIA + MARIA + POKEY + RIOT) */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x0400u;
        ih.io_hi      = 0x049Fu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.mbox_off   = A7800_IO_VM_io_mbox;
        ih.entry_pc   = A7800_IO_VM_ENTRY_main;
        ih.stack_top  = A7800_IO_VM_STACK_TOP;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    g_adpcm_state = 0u; g_adpcm_accum = 0x80u;
    g_scan_y = 0u; g_last_pal_gen = 0xFFu;
    return 1u;
}



static uint8_t u7800_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, U7800_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 30u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_arena_cap = pong.arena_cap;

    g_rom_gfx_cap   = (g_arena_cap >= 61440ul) ? 49152u : 16384u;
    g_vm_data_total = (uint16_t)(A7800_ROM_GFX_OFF + g_rom_gfx_cap);

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width = 160u; fc.height = U7800_FB_READ_LINES; /* 192 active 1:1 MARIA + row 192 palette meta */
    fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u; /* 2x TIA + 4x POKEY multiplexed onto 4 native APU voices */
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u;
    ac.out_rate   = 15734ul;
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha   = 210u;
    ac.hp_alpha   = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;

    if (!cp_upload_vm_and_open_rom()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Unified .A78 v1-v4 / Raw .BIN Loader (Up to 128 KiB!)
 * ========================================================================= */
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint32_t)(*p++);
        for (uint8_t b = 0u; b < 8u; b++)
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
    }
    return crc;
}
static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd_le32(const uint8_t *p) { return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16); }
static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) { wr_le16(p, (uint16_t)(v & 0xFFFFu)); wr_le16(p + 2, (uint16_t)(v >> 16)); }
static uint8_t ends_with_ci(const char *name, const char *ext_p) {
    const char *dot = strrchr(name, '.');
    return (dot && strcmp_P(dot, ext_p) == 0) ? 1u : 0u;
}

static void a7800_mark_lost(void) {
    g_emu_running = 0u; g_emu_lost = 1u; g_has_cart = 0u;
    g_prog_size = 0ul; g_prog_crc32 = 0ul; g_prog_name[0] = '\0';
}

static uint8_t boot_open_splash(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    g_has_cart = 0u; g_cart_in_spiram = 0u; g_prog_size = 0ul; g_prog_crc32 = 0ul;
    g_rom_bytes = A7800_OPEN_ROM_SIZE; g_is_supergame = 0u; g_pokey_4000 = 0u;
    g_rom_at_4000 = 0u; g_gfx_hi_base = 0xC0u; g_gfx_size_hi = 0x40u;
    /* Mirror 4 KiB Open 7800 ROM into top of rom_gfx ($F000-$FFFF = offset 0x3000) */
    uint8_t ok = cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW,
                                     (uint16_t)(A7800_ROM_GFX_OFF + 0x3000u),
                                     g_vm_data_total, a7800_open_rom, A7800_OPEN_ROM_SIZE);
    if (ok) ok = cp_reset_a7800_cpu(0u);
    if (ok) { strcpy_P(g_prog_name, PSTR("OPEN 7800")); g_emu_running = 1u; g_emu_lost = 0u; }
    else a7800_mark_lost();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t parse_a78_meta(const uint8_t hdr[128], uint32_t fsize,
                              uint16_t *out_skip, uint32_t *out_rom_len,
                              uint8_t *out_sg, uint8_t *out_pk4, uint8_t *out_r4) {
    if (fsize >= 128ul + 4096ul && memcmp_P(hdr + 1, PSTR("ATARI7800"), 9u) == 0) {
        uint32_t rlen = rd_be32(hdr + 49);
        uint32_t avail = fsize - 128ul;
        if (rlen == 0ul || rlen > avail) rlen = avail;
        if (rlen > 131072ul) rlen = 131072ul;
        uint16_t ctype = ((uint16_t)hdr[53] << 8) | (uint16_t)hdr[54];
        *out_skip    = 128u;
        *out_rom_len = rlen;
        *out_pk4     = (ctype & 0x0001u) ? 1u : 0u;
        *out_sg      = ((ctype & 0x0002u) || rlen > 49152ul) ? 1u : 0u;
        *out_r4      = (ctype & 0x0008u) ? 1u : 0u;
        return 1u;
    }
    if (fsize < 4096ul || fsize > 131072ul) return 0u;
    *out_skip    = 0u;
    *out_rom_len = fsize;
    *out_pk4     = 0u;
    *out_sg      = (fsize > 49152ul) ? 1u : 0u;
    *out_r4      = 0u;
    return 1u;
}

static void compute_gfx_window(uint32_t rlen, uint8_t sg,
                               uint32_t *out_src, uint32_t *out_len,
                               uint8_t *out_base_hi, uint8_t *out_size_hi) {
    if (g_rom_gfx_cap >= 49152u) {
        /* 64 KiB arena: mirror FULL 16K/32K/48K ROM into MARIA! */
        if (!sg && rlen >= 49152ul) {
            *out_src = 0ul; *out_len = 49152ul; *out_base_hi = 0x40u; *out_size_hi = 0xC0u;
        } else if (!sg && rlen >= 32768ul) {
            *out_src = 0ul; *out_len = 32768ul; *out_base_hi = 0x80u; *out_size_hi = 0x80u;
        } else if (rlen > 49152ul) {
            *out_src = rlen - 49152ul; *out_len = 49152ul; *out_base_hi = 0x40u; *out_size_hi = 0xC0u;
        } else {
            *out_src = 0ul; *out_len = rlen; *out_base_hi = 0xC0u; *out_size_hi = 0x40u;
        }
    } else {
        /* Strict 30 KiB arena: 16 KiB MARIA window ($8000-$BFFF for 48K linear carts, else top 16K $C000-$FFFF) */
        if (!sg && rlen == 49152ul) {
            *out_src = 16384ul; *out_len = 16384ul; *out_base_hi = 0x80u; *out_size_hi = 0x40u;
        } else {
            *out_src = (rlen > 16384ul) ? (rlen - 16384ul) : 0ul;
            *out_len = (rlen > 16384ul) ? 16384ul : rlen;
            *out_base_hi = 0xC0u; *out_size_hi = 0x40u;
        }
    }
}

static uint8_t load_a78_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 4096ul || fsize > U7800_NET_ROM_MAX) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t hdr[128], sg = 0u, pk4 = 0u, r4 = 0u, ok = 0u, touched = 0u;
    uint16_t skip = 0u; uint32_t rlen = 0ul;
    UosSpiRead(1u, 0u, hdr, (fsize >= 128ul) ? 128u : (uint16_t)fsize);
    if (!parse_a78_meta(hdr, fsize, &skip, &rlen, &sg, &pk4, &r4)) goto done;
    touched = 1u; /* cart flash + MARIA gfx copy get overwritten from here on */

    uint32_t gfx_src = 0ul, gfx_len = 16384ul;
    uint8_t gbase = 0xC0u, gsize = 0x40u;
    compute_gfx_window(rlen, sg, &gfx_src, &gfx_len, &gbase, &gsize);
    for (uint32_t o = 0ul; o < rlen; o += 256ul) {
        uint16_t n = (rlen - o > 256ul) ? 256u : (uint16_t)(rlen - o);
        UosSpiRead(1u, (uint16_t)(skip + o), g_io_buf, n);
        if (n < 256u) memset(g_io_buf + n, 0, (uint16_t)(256u - n));
        if (!cp_flash_write_chunk(g_flash_rom_off + o, g_io_buf, 256u)) goto done;
        if (o >= gfx_src && (o - gfx_src) < gfx_len) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                       (uint16_t)(A7800_ROM_GFX_OFF + (uint16_t)(o - gfx_src)),
                                       g_vm_data_total, g_io_buf, 256u, 0u)) goto done;
        }
    }
    g_rom_bytes = rlen; g_is_supergame = sg; g_pokey_4000 = pk4; g_rom_at_4000 = r4;
    g_gfx_hi_base = gbase; g_gfx_size_hi = gsize; g_has_cart = 1u; g_cart_in_spiram = 1u;
    if (cp_reset_a7800_cpu(1u)) {
        strncpy(g_prog_name, fname, 12); g_prog_name[12] = '\0';
        g_prog_size = fsize; g_prog_crc32 = fcrc; g_emu_running = 1u; g_emu_lost = 0u; ok = 1u;
    }
done:
    if (!ok && touched) a7800_mark_lost();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_a78_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t ok = 0u, touched = 0u;
    FRESULT fr = pf_open(fname); spi_restore_fast();
    if (fr != FR_OK) goto done;
    uint32_t fsize = g_fs.fsize;
    if (fsize < 4096ul || fsize > 131200ul) goto done;

    uint8_t hdr[128], sg = 0u, pk4 = 0u, r4 = 0u;
    uint16_t skip = 0u; uint32_t rlen = 0ul;
    UINT br = 0u;
    fr = pf_read(hdr, 128u, &br); spi_restore_fast();
    if (fr != FR_OK || br != 128u || !parse_a78_meta(hdr, fsize, &skip, &rlen, &sg, &pk4, &r4)) goto done;

    uint8_t save_spi = (fsize <= U7800_NET_ROM_MAX) ? 1u : 0u;
    touched = 1u; /* SPI mirror, cart flash and MARIA gfx copy get overwritten from here on */
    uint32_t crc = crc32_update(0xFFFFFFFFul, hdr, 128u);
    if (save_spi) UosSpiWrite(1u, 0u, hdr, 128u);

    uint32_t gfx_src = 0ul, gfx_len = 16384ul;
    uint8_t gbase = 0xC0u, gsize = 0x40u;
    compute_gfx_window(rlen, sg, &gfx_src, &gfx_len, &gbase, &gsize);
    uint32_t written = 0ul;
    if (skip == 0u) {
        /* Raw .BIN/.ROM: first 128 bytes are already ROM bytes 0..127! */
        memcpy(g_io_buf, hdr, 128u);
        fr = pf_read(g_io_buf + 128u, 128u, &br); spi_restore_fast();
        if (fr != FR_OK || br != 128u) goto done;
        crc = crc32_update(crc, g_io_buf + 128u, 128u);
        if (save_spi) UosSpiWrite(1u, 128u, g_io_buf + 128u, 128u);
        if (!cp_flash_write_chunk(g_flash_rom_off, g_io_buf, 256u)) goto done;
        if (gfx_src == 0ul) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, A7800_ROM_GFX_OFF,
                                       g_vm_data_total, g_io_buf, 256u, 0u)) goto done;
        }
        written = 256ul;
    }

    for (uint32_t o = written; o < rlen; o += 256ul) {
        uint16_t want = (rlen - o > 256ul) ? 256u : (uint16_t)(rlen - o);
        fr = pf_read(g_io_buf, want, &br); spi_restore_fast();
        if (fr != FR_OK || br != want) goto done;
        crc = crc32_update(crc, g_io_buf, want);
        if (save_spi) UosSpiWrite(1u, (uint16_t)(skip + o), g_io_buf, want);
        if (want < 256u) memset(g_io_buf + want, 0, (uint16_t)(256u - want));
        if (!cp_flash_write_chunk(g_flash_rom_off + o, g_io_buf, 256u)) goto done;
        if (o >= gfx_src && (o - gfx_src) < gfx_len) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                       (uint16_t)(A7800_ROM_GFX_OFF + (uint16_t)(o - gfx_src)),
                                       g_vm_data_total, g_io_buf, 256u, 0u)) goto done;
        }
    }

    g_rom_bytes = rlen; g_is_supergame = sg; g_pokey_4000 = pk4; g_rom_at_4000 = r4;
    g_gfx_hi_base = gbase; g_gfx_size_hi = gsize; g_has_cart = 1u; g_cart_in_spiram = save_spi;
    if (cp_reset_a7800_cpu(1u)) {
        strncpy(g_prog_name, fname, 12); g_prog_name[12] = '\0';
        g_prog_size = fsize; g_prog_crc32 = crc ^ 0xFFFFFFFFul; g_emu_running = 1u; g_emu_lost = 0u; ok = 1u;
    }
done:
    if (!ok && touched) a7800_mark_lost();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (g_sd_count < SD_MAX_FILES) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (ends_with_ci(fno.fname, PSTR(".A78")) ||
                ends_with_ci(fno.fname, PSTR(".BIN")) ||
                ends_with_ci(fno.fname, PSTR(".ROM"))) {
                strncpy(g_sd_names[g_sd_count], fno.fname, 12);
                g_sd_names[g_sd_count][12] = '\0';
                g_sd_count++;
            }
        }
    }
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

/* =========================================================================
 * EmuNet Protocol Client (UMX Stream 0, Platform "a7800")
 * ========================================================================= */
static uint8_t emunet_send(const uint8_t *data, uint16_t len) {
    uint8_t buf[sizeof(coproc_cmd_umx_io_t) + 216u];
    if (len > 216u) return 0u;
    coproc_cmd_umx_io_t hdr = { COPROC_UMX_OP_SEND, 0u, 0u, 0u };
    memcpy(buf, &hdr, sizeof(hdr));
    if (len) memcpy(buf + sizeof(hdr), data, len);
    return cp_send_cmd(COPROC_CMD_UMX_IO, buf, (uint16_t)(sizeof(hdr) + len), COPROC_RSP_UMX_IO);
}
static uint8_t emunet_poll(coproc_rsp_umx_io_t *out_hdr, const uint8_t **out_data, uint16_t *out_len) {
    coproc_cmd_umx_io_t req = { COPROC_UMX_OP_POLL, 0u, 0u, 0u };
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, &req, sizeof(req), COPROC_RSP_UMX_IO)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    if (g_rx.hdr.length < sizeof(coproc_rsp_umx_io_t)) return 0u;
    memcpy(out_hdr, pl, sizeof(coproc_rsp_umx_io_t));
    *out_data = pl + sizeof(coproc_rsp_umx_io_t);
    *out_len  = (uint16_t)(g_rx.hdr.length - sizeof(coproc_rsp_umx_io_t));
    return 1u;
}
static uint8_t emunet_wait_msg(uint8_t expect_type, uint16_t timeout_frames, const uint8_t **out_data, uint16_t *out_len) {
    for (uint16_t f = 0u; f < timeout_frames; f++) {
        for (uint8_t p = 0u; p < 6u; p++) {
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 1u) {
                if (expect_type == 0u || d[0] == expect_type) { *out_data = d; *out_len = dl; return 1u; }
            }
        }
        WaitVsync(1u); UosAudioService();
    }
    return 0u;
}
static uint8_t emunet_connect(void) {
    if (g_net_conn) return 1u;
    coproc_umx_start_t st;
    st.session_id = EMUNET_SID;
    st.port       = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1;
    st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);
    uint8_t sbuf[sizeof(coproc_cmd_umx_io_t) + sizeof(coproc_umx_start_t)];
    coproc_cmd_umx_io_t shdr = { COPROC_UMX_OP_START, 0u, 0u, 0u };
    memcpy(sbuf, &shdr, sizeof(shdr));
    memcpy(sbuf + sizeof(shdr), &st, sizeof(st));
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, sbuf, (uint16_t)sizeof(sbuf), COPROC_RSP_UMX_IO)) return 0u;
    uint8_t connected = 0u;
    if (g_rx.hdr.length >= sizeof(coproc_rsp_umx_io_t)) {
        coproc_rsp_umx_io_t r0; memcpy(&r0, ucp_avr_rx_payload(&g_rx), sizeof(r0));
        connected = r0.connected;
    }
    for (uint8_t w = 0u; w < 150u && !connected; w++) {
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.connected) connected = 1u;
        WaitVsync(1u); UosAudioService();
    }
    if (!connected) return 0u;
    coproc_cmd_umx_io_t open_req = { COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0u };
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, &open_req, sizeof(open_req), COPROC_RSP_UMX_IO)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t w = 0u; w < 90u && !opened; w++) {
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && (rsp.ev_type == 0x82u || rsp.ev_type == 0x01u)) opened = 1u;
        WaitVsync(1u); UosAudioService();
    }
    if (!opened) return 0u;
    uint8_t hello[7] = { EN_C_HELLO, 5u, 'a', '7', '8', '0', '0' };
    if (!emunet_send(hello, sizeof(hello))) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_HELLO_OK, 180u, &d, &dl)) return 0u;
    g_net_conn = 1u; g_net_state = NET_LOBBY;
    return 1u;
}
static uint8_t emunet_fetch_public_list(void) {
    g_pub_count = 0u;
    if (!emunet_connect()) return 0u;
    uint8_t start = 0u;
    while (g_pub_count < PUB_MAX_ROMS) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        if (!emunet_send(req, sizeof(req))) break;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_LIST, 120u, &d, &dl) || dl < 4u) break;
        uint8_t total = d[1], cnt = d[3];
        uint16_t pos = 4u;
        for (uint8_t i = 0u; i < cnt && g_pub_count < PUB_MAX_ROMS && (uint16_t)(pos + 21u) <= dl; i++) {
            g_pub_sizes[g_pub_count] = rd_le32(d + pos + 1u);
            g_pub_crcs[g_pub_count]  = rd_le32(d + pos + 5u);
            memcpy(g_pub_names[g_pub_count], d + pos + 9u, 12u);
            g_pub_names[g_pub_count][12] = '\0';
            pos = (uint16_t)(pos + 21u); g_pub_count++;
        }
        start = (uint8_t)(start + cnt);
        if (cnt == 0u || start >= total) break;
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u;
    return 1u;
}
static uint8_t emunet_download_public_rom(uint8_t idx) {
    if (idx >= g_pub_count) return 0u;
    uint32_t sz = g_pub_sizes[idx];
    if (sz < 4096ul || sz > U7800_NET_ROM_MAX) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t req[8]; req[0] = EN_C_GET_ROM; req[1] = idx;
    fb_draw_text_row(136u, 8u, PSTR("DOWNLOADING ROM...  "), COL_CYAN, COL_BLACK, 1u, 1u);
    while (off < sz) {
        wr_le32(req + 2u, off); wr_le16(req + 6u, 192u);
        if (!emunet_send(req, sizeof(req))) return 0u;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_DATA, 180u, &d, &dl) || dl < 6u || d[1] != idx) return 0u;
        if (rd_le32(d + 2u) != off) return 0u; /* reply must be for the offset we asked for */
        uint16_t clen = (uint16_t)(dl - 6u); if (clen == 0u) break;
        if (off + clen > sz) clen = (uint16_t)(sz - off);
        crc = crc32_update(crc, d + 6u, clen);
        if (off == 0ul) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* SPI mirror overwritten */
        UosSpiWrite(1u, (uint16_t)off, d + 6u, clen);
        off += clen;
    }
    if (off != sz || (crc ^ 0xFFFFFFFFul) != g_pub_crcs[idx]) return 0u; /* catalog CRC */
    return load_a78_from_spiram(sz, crc ^ 0xFFFFFFFFul, g_pub_names[idx]);
}
static uint8_t emunet_fetch_rooms(void) {
    g_room_count = 0u;
    if (!emunet_connect()) return 0u;
    uint8_t req[1] = { EN_C_LIST_ROOMS };
    if (!emunet_send(req, 1u)) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_ROOM_LIST, 180u, &d, &dl) || dl < 2u) return 0u;
    uint8_t cnt = d[1]; if (cnt > NET_MAX_ROOMS) cnt = NET_MAX_ROOMS;
    uint16_t pos = 2u;
    for (uint8_t i = 0u; i < cnt && (uint16_t)(pos + 22u) <= dl; i++) {
        g_room_ids[i]   = d[pos];
        g_room_sizes[i] = rd_le32(d + pos + 2u);
        g_room_crcs[i]  = rd_le32(d + pos + 6u);
        memcpy(g_room_names[i], d + pos + 10u, 12u); g_room_names[i][12] = '\0';
        pos = (uint16_t)(pos + 22u); g_room_count++;
    }
    if (g_room_sel >= g_room_count) g_room_sel = 0u;
    return 1u;
}
static void emunet_leave_room(void) {
    if (g_net_conn) { uint8_t req[1] = { EN_C_LEAVE_ROOM }; (void)emunet_send(req, 1u); }
    g_net_state = g_net_conn ? NET_LOBBY : NET_OFFLINE;
}
static void net_reset_lockstep(void) {
    memset(g_net_ring, 0, sizeof(g_net_ring));
    g_net_exec_step = 0u; g_net_send_step = 0u;
    g_net_p1_j = 0u; g_net_p2_j = 0u; g_net_accum_j = 0u; g_net_subframe = 0u;
    for (uint8_t i = 0u; i < 2u; i++) {
        uint8_t pkt[5]; pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
}
static void restore_live_palette_and_hud(void);

static uint8_t ep_cb_send(const void *data, uint16_t len) { return emunet_send((const uint8_t *)data, len); }
static uint8_t ep_cb_poll(uint8_t *ev, const uint8_t **data, uint16_t *len) {
    coproc_rsp_umx_io_t r;
    if (!emunet_poll(&r, data, len)) { *ev = 0u; return 0u; }
    *ev = r.ev_type; return 1u;
}
static void ep_cb_draw_text(uint16_t y, uint8_t x, const char *s, uint8_t fg, uint8_t bg, uint8_t is_pgm) {
    fb_draw_text_row(y, x, s, fg, bg, is_pgm, 1u);
}
static uint16_t ep_cb_step_joy(void) {
    WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2(); return ReadJoypad(0);
}
static void ep_cb_refresh_pub(void) { (void)emunet_fetch_public_list(); }
static uint8_t ep_cb_pub_cnt(void) { return g_pub_count; }
static uint8_t ep_cb_pub_info(uint8_t idx, char nm[13], uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count) return 0u;
    memcpy(nm, g_pub_names[idx], 13u); *sz = g_pub_sizes[idx]; *crc = g_pub_crcs[idx]; return 1u;
}
static uint8_t ep_cb_sd_cnt(void) { return g_sd_count; }
static uint8_t ep_cb_sd_name(uint8_t idx, char nm[13]) {
    if (idx >= g_sd_count) return 0u;
    memcpy(nm, g_sd_names[idx], 13u); return 1u;
}
static uint8_t ep_cb_stage_sd(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_sd_count || !load_a78_from_sd(g_sd_names[idx]) || !g_cart_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_fetch_pub(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (!emunet_download_public_rom(idx) || !g_cart_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_has_spi(uint32_t sz, uint32_t crc) {
    return (g_cart_in_spiram && g_prog_size == sz && g_prog_crc32 == crc) ? 1u : 0u;
}
static uint8_t ep_cb_boot_match(uint8_t seat, uint32_t sz, uint32_t crc, const char *nm) {
    if (!load_a78_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    g_net_role = seat; g_net_state = NET_PLAYING; net_reset_lockstep();
    g_in_browser = 0u; restore_live_palette_and_hud();
    g_prev_joy0 = ReadJoypad(0); return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) {
    if (off == 0u) { g_prog_size = 0ul; g_prog_crc32 = 0ul; } /* host ROM replaces the SPI mirror */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    ep_cb_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    U7800_NET_ROM_MAX,
    COL_BLACK, COL_ORANGE, COL_ORANGE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

static uint8_t emunet_host_room(void) {
    if (!g_cart_in_spiram || !g_prog_size || g_prog_size > U7800_NET_ROM_MAX) return 0u;
    if (!emunet_connect()) return 0u;
    uint8_t req[21]; memset(req, 0, sizeof(req));
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_prog_size); wr_le32(req + 5u, g_prog_crc32);
    for (uint8_t i = 0u; i < 12u && g_prog_name[i]; i++) req[9u + i] = (uint8_t)g_prog_name[i];
    if (!emunet_send(req, sizeof(req))) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_ROOM_JOINED, 180u, &d, &dl) || dl < 4u || d[1] != 0u) return 0u;
    g_ep_room_id = d[2]; g_ep_seat = 0u;
    g_net_role = 0u;
    fb_draw_text_row(136u, 8u, PSTR("WAITING FOR P2...   "), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(146u, 8u, PSTR("B/SEL: CANCEL ROOM  "), COL_LGRAY, COL_BLACK, 1u, 1u);
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t j = ReadJoypad(0), pr = (uint16_t)(j & (uint16_t)~g_prev_joy0); g_prev_joy0 = j;
        if (pr & (BTN_B | BTN_SELECT)) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 1u) {
            if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t roff = rd_le32(d + 1u);
                if (roff < g_prog_size) {
                    uint16_t rlen = (g_prog_size - roff > 192ul) ? 192u : (uint16_t)(g_prog_size - roff);
                    uint8_t pkt[5u + 192u]; pkt[0] = EN_C_ROM_CHUNK; wr_le32(pkt + 1u, roff);
                    UosSpiRead(1u, (uint16_t)roff, pkt + 5u, rlen);
                    (void)emunet_send(pkt, (uint16_t)(5u + rlen));
                }
            } else if (d[0] == EN_S_MATCH_START) {
                return ep_cb_boot_match(0u, g_prog_size, g_prog_crc32, g_prog_name);
            }
        }
    }
}
static uint8_t emunet_join_room(uint8_t idx) {
    if (idx >= g_room_count) return 0u;
    return emunet_party_join(&g_ep_ops, g_room_ids[idx]);
}

/* =========================================================================
 * 3-Tab Atari 7800 Browser UI
 * ========================================================================= */
static void draw_browser_ui(void) {
    u7800_video_set_palette(U7800_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 15u, COL_ORANGE);
    fb_draw_text_row(4u, 2u, PSTR("U7800 ATARI PROSYSTEM"), COL_WHITE, COL_ORANGE, 1u, 0u);

    fb_fill_rows(16u, 11u, COL_DGRAY);
    fb_draw_text_row(18u, 2u,  PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(18u, 36u, PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(18u, 96u, PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);

    char line[27];
    if (g_menu_tab == TAB_SD) {
        fb_draw_text_row(30u, 2u, PSTR("1:1 160X192 MARIA+POKEY"), COL_CYAN, COL_BLACK, 1u, 1u);
        uint8_t total = (uint8_t)(1u + g_sd_count);
        uint8_t start = (g_sd_sel >= 11u) ? (uint8_t)(g_sd_sel - 10u) : 0u;
        for (uint8_t row = 0u; row < 12u; row++) {
            uint8_t idx = (uint8_t)(start + row);
            if (idx >= total) break;
            uint8_t sel = (idx == g_sd_sel);
            uint16_t yy = (uint16_t)(42u + row * 10u);
            if (sel) fb_fill_rows(yy - 1u, 9u, COL_ORANGE);
            line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u) strcpy_P(line + 2, PSTR("[BOOT OPEN 7800 DEMO]"));
            else { strncpy(line + 2, g_sd_names[idx - 1u], 12); line[14] = '\0'; }
            fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_ORANGE : COL_BLACK, 0u, 0u);
        }
        fb_draw_text_row(172u, 2u, PSTR("A:LOAD  X:HOST 2P"),        COL_GREEN, COL_BLACK, 1u, 1u);
        fb_draw_text_row(184u, 2u, PSTR("L/R:TABS  B/SEL:RESUME"),   COL_LGRAY, COL_BLACK, 1u, 1u);
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(60u, 10u, PSTR("EMUNET NOT CONNECTED"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(74u, 10u, PSTR("Y: RETRY CONNECTION"),  COL_LGRAY, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(60u, 10u, PSTR("NO PUBLIC 7800 ROMS"),  COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(74u, 10u, PSTR("Y: REFRESH LIST"),      COL_LGRAY, COL_BLACK, 1u, 1u);
        } else {
            uint8_t start = (g_pub_sel >= 11u) ? (uint8_t)(g_pub_sel - 10u) : 0u;
            for (uint8_t row = 0u; row < 12u; row++) {
                uint8_t idx = (uint8_t)(start + row);
                if (idx >= g_pub_count) break;
                uint8_t sel = (idx == g_pub_sel);
                uint16_t yy = (uint16_t)(34u + row * 10u);
                if (sel) fb_fill_rows(yy - 1u, 9u, COL_ORANGE);
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_pub_names[idx], 12); line[14] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_ORANGE : COL_BLACK, 0u, 0u);
            }
        }
        fb_draw_text_row(172u, 2u, PSTR("A:PLAY  X:HOST 2P  Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
        fb_draw_text_row(184u, 2u, PSTR("L/R:TABS  B/SEL:RESUME"),    COL_LGRAY, COL_BLACK, 1u, 1u);
    } else {
        if (!g_net_conn) {
            fb_draw_text_row(60u, 10u, PSTR("EMUNET NOT CONNECTED"), COL_RED, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(54u, 10u, PSTR("NO OPEN 2P ROOMS"),      COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(68u, 10u, PSTR("PRESS X TO HOST ROOM"),  COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 10u; row++) {
                uint8_t sel = (row == g_room_sel);
                uint16_t yy = (uint16_t)(34u + row * 10u);
                if (sel) fb_fill_rows(yy - 1u, 9u, COL_ORANGE);
                line[0] = sel ? '>' : ' '; line[1] = '#';
                line[2] = (char)('0' + (g_room_ids[row] % 10u)); line[3] = ' ';
                strncpy(line + 4, g_room_names[row], 12); line[16] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_ORANGE : COL_BLACK, 0u, 0u);
            }
        }
        fb_draw_text_row(172u, 2u, PSTR("A:JOIN X:PARTY Y:REFRESH"), COL_GREEN, COL_BLACK, 1u, 1u);
        fb_draw_text_row(184u, 2u, PSTR("L/R:TABS  B/SEL:RESUME"),    COL_LGRAY, COL_BLACK, 1u, 1u);
    }
    fb_draw_text_row(196u, 2u, PSTR("A:B1 B:B2 L:SEL R:RST ST:P"), COL_CYAN, COL_BLACK, 1u, 1u);
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab; draw_browser_ui();
    if (tab == TAB_PUBLIC) {
        fb_draw_text_row(48u, 10u, PSTR("CONNECTING EMUNET..."), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_public_list(); draw_browser_ui();
    } else if (tab == TAB_NETPLAY) {
        fb_draw_text_row(48u, 10u, PSTR("FETCHING ROOMS...   "), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_rooms(); draw_browser_ui();
    }
}
static uint8_t g_force_redraw = 0u;
static void restore_live_palette_and_hud(void) {
    if (g_last_pal_gen != 0xFFu) u7800_video_set_custom_palette(g_live_pal);
    else                         u7800_video_set_palette(U7800_PAL_DEFAULT);
    fb_fill_rows(0u, COLECO_GAME_H, 0u);
    fb_draw_hud_bar();
    g_force_redraw = 2u;
}

static void run_sd_browser(void) {
    uint8_t saved_running = g_emu_running;
    g_in_browser = 1u;
    if (g_net_state == NET_PLAYING) emunet_leave_room();
    sd_scan_roms();
    draw_browser_ui();

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
        uint16_t j = ReadJoypad(0), pressed = (uint16_t)(j & (uint16_t)~g_prev_joy0); g_prev_joy0 = j;
        uint8_t nav = g_kb_nav_press; g_kb_nav_press = 0u; g_kb_menu_req = 0u;
        if (nav & 0x01u) pressed |= BTN_UP;   if (nav & 0x02u) pressed |= BTN_DOWN;
        if (nav & 0x04u) pressed |= BTN_LEFT; if (nav & 0x08u) pressed |= BTN_RIGHT;
        if (nav & 0x10u) pressed |= BTN_A;

        if (pressed & (BTN_LEFT | BTN_SL))  { browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u)); continue; }
        if (pressed & (BTN_RIGHT | BTN_SR)) { browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u)); continue; }

        if (g_menu_tab == TAB_SD) {
            uint8_t total = (uint8_t)(1u + g_sd_count);
            if (pressed & BTN_UP) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(total - 1u) : (uint8_t)(g_sd_sel - 1u); draw_browser_ui();
            } else if (pressed & BTN_DOWN) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % total); draw_browser_ui();
            } else if (pressed & (BTN_A | BTN_START | BTN_X)) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u, ok = 0u;
                if (g_sd_sel == 0u) {
                    if (host_after) continue;
                    fb_draw_text_row(136u, 8u, PSTR("BOOTING OPEN 7800..."), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = boot_open_splash();
                } else {
                    fb_draw_text_row(136u, 8u, PSTR("LOADING .A78 ROM... "), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_a78_from_sd(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) {
                    if (host_after) { if (emunet_host_room()) { g_in_browser = 0u; return; } draw_browser_ui(); continue; }
                    g_in_browser = 0u; restore_live_palette_and_hud();
                    g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(148u, 8u, PSTR("LOAD FAILED!        "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if ((pressed & BTN_UP) && g_pub_count > 0u) { g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u); draw_browser_ui(); }
            else if ((pressed & BTN_DOWN) && g_pub_count > 0u) { g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count); draw_browser_ui(); }
            else if (pressed & BTN_Y) { g_net_conn = 0u; browser_enter_tab(TAB_PUBLIC); }
            else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_pub_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                if (emunet_download_public_rom(g_pub_sel)) {
                    if (host_after) { if (emunet_host_room()) { g_in_browser = 0u; return; } draw_browser_ui(); continue; }
                    g_in_browser = 0u; restore_live_palette_and_hud();
                    g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(148u, 8u, PSTR("DOWNLOAD FAILED!    "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            }
        } else {
            if ((pressed & BTN_UP) && g_room_count > 0u) { g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u); draw_browser_ui(); }
            else if ((pressed & BTN_DOWN) && g_room_count > 0u) { g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count); draw_browser_ui(); }
            else if (pressed & BTN_Y) browser_enter_tab(TAB_NETPLAY);
            else if (pressed & BTN_X) {
                if (emunet_party_create(&g_ep_ops)) { g_in_browser = 0u; return; }
                browser_enter_tab(TAB_NETPLAY);
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) { g_in_browser = 0u; return; }
                fb_draw_text_row(148u, 8u, PSTR("JOIN FAILED!        "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && !g_emu_lost) {
            g_emu_running = 1u; g_in_browser = 0u;
            restore_live_palette_and_hud();
            uint8_t cfg = (uint8_t)(1u | (g_pokey_4000 ? 2u : 0u));
            (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(A7800_IO_VM_host_in + 4u),
                                        g_vm_data_total, &cfg, 1u, 1u);
            g_scan_y = 0u; g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

/* =========================================================================
 * Encode SNES Pads + PS/2 -> 7800 RIOT/TIA + Atomic Palette Row 192 Sync
 * ========================================================================= */
static void encode_a7800_inputs(uint16_t j0, uint16_t j1, uint8_t hi[16]) {
    uint8_t swcha = 0xFFu, swchb = 0xFFu, b1 = 0u, b2 = 0u;
    if (j0 & BTN_UP)    swcha &= (uint8_t)~0x10u;
    if (j0 & BTN_DOWN)  swcha &= (uint8_t)~0x20u;
    if (j0 & BTN_LEFT)  swcha &= (uint8_t)~0x40u;
    if (j0 & BTN_RIGHT) swcha &= (uint8_t)~0x80u;
    if (j1 & BTN_UP)    swcha &= (uint8_t)~0x01u;
    if (j1 & BTN_DOWN)  swcha &= (uint8_t)~0x02u;
    if (j1 & BTN_LEFT)  swcha &= (uint8_t)~0x04u;
    if (j1 & BTN_RIGHT) swcha &= (uint8_t)~0x08u;

    if (j0 & BTN_SR)    swchb &= (uint8_t)~0x01u; /* Console Reset */
    if (j0 & BTN_SL)    swchb &= (uint8_t)~0x02u; /* Console Select */
    if (j0 & BTN_START) swchb &= (uint8_t)~0x08u; /* Console Pause */

    if (j0 & (BTN_A | BTN_X)) b1 |= 0x01u; /* P1 Right / Fire 1 */
    if (j0 & (BTN_B | BTN_Y)) b1 |= 0x02u; /* P1 Left  / Fire 2 */
    if (j1 & (BTN_A | BTN_X)) b2 |= 0x01u; /* P2 Right / Fire 1 */
    if (j1 & (BTN_B | BTN_Y)) b2 |= 0x02u; /* P2 Left  / Fire 2 */

    memset(hi, 0, 16u);
    hi[0] = swcha; hi[1] = swchb; hi[2] = b1; hi[3] = b2;
    hi[4] = (uint8_t)((g_pokey_4000 ? 2u : 0u) | (g_force_redraw ? 1u : 0u));
    if (g_force_redraw) g_force_redraw--;
    hi[5] = g_gfx_hi_base; hi[6] = g_gfx_size_hi;
    hi[7] = (uint8_t)(A7800_ROM_GFX_OFF & 0xFFu); hi[8] = (uint8_t)(A7800_ROM_GFX_OFF >> 8);
}

static void a7800_apply_meta_row(const uint8_t *row) {
    uint8_t pgen = row[1];
    if (pgen != g_last_pal_gen) {
        g_last_pal_gen = pgen;
        memcpy(g_live_pal, row + 16u, 16u);
        u7800_video_set_custom_palette(g_live_pal);
        uint8_t nfg = pick_bright_pal_idx(g_live_pal);
        if (nfg != g_hud_fg) { g_hud_fg = nfg; fb_draw_hud_bar(); }
    }
}

static void a7800_pull_video_strips(void) {
    uint16_t scanned = 0u, y = g_scan_y;
    for (uint8_t sent = 0u; sent < 24u && scanned < U7800_FB_READ_LINES; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (y >= U7800_FB_READ_LINES) y = 0u;
        uint16_t want = (uint16_t)(U7800_FB_READ_LINES - y);
        if (want > 64u) want = 64u;
        if (want > (uint16_t)(U7800_FB_READ_LINES - scanned)) want = (uint16_t)(U7800_FB_READ_LINES - scanned);

        coproc_cmd_fb_read_lines_t req = { y, want, COPROC_FB_PACK_DIRTY_RLE, COPROC_FB_READ_CAP256(1u) };
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length, mbytes = (uint16_t)((want + 7u) >> 3);
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + mbytes);
        if (plen < pos) { y = (uint16_t)(y + want); scanned = (uint16_t)(scanned + want); continue; }
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = (rsp.line_count > want) ? want : rsp.line_count;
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
            uint16_t dy = (uint16_t)(y + i);
            if (dy == COLECO_GAME_H) a7800_apply_meta_row(g_row_buf);
            else                     fb_write_row(dy, g_row_buf);
        }
        if (lc == 0u) lc = 1u;
        y = (uint16_t)(y + lc); if (y >= U7800_FB_READ_LINES) y = 0u;
        scanned = (uint16_t)(scanned + lc);
    }
    g_scan_y = (uint8_t)y;
}

int main(void) {
    DDRC = 0xFFu; PORTC = 0x00u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    spi_restore_fast(); SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);

    UosSpiInit(); InitializeVideoMode(); UosAudioInit(); kb_init();

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 18u, COL_ORANGE);
    fb_draw_text_row(5u, 4u,  PSTR("U7800 ATARI PROSYSTEM"), COL_WHITE, COL_ORANGE, 1u, 0u);
    fb_draw_text_row(30u, 8u, PSTR("6502C + MARIA + POKEY"), COL_CYAN,  COL_BLACK, 1u, 1u);
    fb_draw_text_row(44u, 8u, PSTR("1:1 160X192 SUPERGAME"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(64u, 8u, PSTR("MOUNTING SD CARD..."),   COL_LGRAY, COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(80u, 8u, g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLACK, 1u, 1u);

    if (!u7800_coproc_init()) {
        char err[24]; strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u)); err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(100u, 8u, err, COL_RED, COL_BLACK, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0), j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0); g_prev_joy0 = j0;

        if ((pressed0 & BTN_SELECT) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            if (g_net_state == NET_PLAYING) {
                u7800_video_set_palette(U7800_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { restore_live_palette_and_hud(); continue; }
                if (act == EP_PAUSE_LOBBY) {
                    g_net_state = NET_LOBBY; g_in_browser = 1u;
                    if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                    continue;
                }
            }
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
                        if (d[0] == EP_S_LOBBY_RETURN) {
                            g_net_state = NET_LOBBY; g_in_browser = 1u; u7800_video_set_palette(U7800_PAL_MENU);
                            if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                            goto next_frame;
                        }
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
                        resend_cnt = 0u; uint8_t rp[5]; rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step); wr_le16(rp + 3u, g_net_accum_j);
                        (void)emunet_send(rp, sizeof(rp));
                    }
                    if (++wait_frames >= 600u) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
                }
                g_net_p1_j = g_net_ring[slot].p1; g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u; g_net_exec_step++;
                uint8_t pkt[5]; pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt)); g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j; j1 = g_net_p2_j;
        } else {
            j0 |= g_kb_joy;
        }

        uint8_t hi[16];
        encode_a7800_inputs(j0, j1, hi);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, A7800_IO_VM_host_in,
                                    g_vm_data_total, hi, 16u, 1u);

        a7800_pull_video_strips();

        coproc_cmd_cpu_step_t cs = { U7800_FRAME_CYC, 0u, 0u };
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK, &cs, sizeof(cs), 0u);
    next_frame:;
    }
}
