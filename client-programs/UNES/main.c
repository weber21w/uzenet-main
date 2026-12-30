/*
 * UNES — Nintendo Entertainment System (NES / Famicom) Emulator for Uzebox + UzeNet Coprocessor
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO NES firmware hardcoding):
 *   - MOS 6502 / Ricoh 2A03 @ 1.789773 MHz (COPROC_CPU_6502, 29,780 cycles/frame)
 *   - 2 KiB internal Work RAM ($0000-$07FF) + 8 KiB Cart PRG-RAM ($6000-$7FFF)
 *   - iNES v1 .NES loader: Mapper 0 (NROM-128/256), Mapper 2 (UxROM up to 256 KiB via hardware
 *     bank rules), Mapper 3 (CNROM), Mapper 7 (AxROM up to 256 KiB), H/V/1-Screen mirroring
 *   - Ricoh 2C02 PPU: 256x200 (Y=16..215) -> 160x200 4bpp in 25 x 8-line strips, real mid-frame
 *     Sprite-0 Hit, 8x8 & 8x16 sprites, OAM DMA ($4014), dynamic 64->16 palette via FB row 200
 *   - Ricoh 2A03 4-Ch APU: Pulse 1/2 (4 duties), Triangle, 15-bit LFSR Noise via FAST16 ADPCM
 *   - Built-in Open NES Test Cart + 3-Tab [SD] / [PUBLIC] / [NET2P] Browser (platform "nes")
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
#include "nes_io_vm_gen.h"
#include "nes_os_gen.h"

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
const char g_uzromid_banner[] PROGMEM __attribute__((used)) = "UZROMID1UNES0001";

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern volatile unsigned char uos_spi_video_request;
extern volatile unsigned char uos_spi_video_active;

#define UNES_FRAME_CYC        29780ul
#define UNES_RX_CAP           512u
#define UNES_FB_READ_LINES    201u /* 0..199 active + row 200 dynamic palette/status meta */

/* Coprocessor Arena slots (total = 13,592 + 7,208 + 8,192 = 28,992 B < 30,720 B!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_SRAM             2u
#define UNES_SRAM_BYTES       8192u

/* ESP8266 Flash cache map (dynamically reserved via COPROC_CMD_FLASH_SLOT) */
#define UNES_FLASH_SCRATCH_SZ 266240ul /* 4 KiB Open Cart + 256 KiB PRG-ROM */
#define UNES_NET_ROM_MAX      65536ul
static uint32_t g_flash_open_off = 0x000000ul;
static uint32_t g_flash_prg_off  = 0x010000ul;
static uint16_t g_flash_open_pg  = 0u;
static uint16_t g_flash_prg_pg   = 16u;

/* Browser Menu UI palette indices (UNES_PAL_MENU) */
#define COL_BLACK             0u
#define COL_DGRAY             1u
#define COL_LGRAY             2u
#define COL_WHITE             3u
#define COL_BROWN             4u
#define COL_YELLOW            5u
#define COL_ORANGE            6u
#define COL_RED               7u
#define COL_PINK              8u
#define COL_PURPLE            9u
#define COL_BLUE              10u
#define COL_LBLUE             11u
#define COL_CYAN              12u
#define COL_DGREEN            13u
#define COL_GREEN             14u
#define COL_OLIVE             15u

#define TAB_SD                0u
#define TAB_PUBLIC            1u
#define TAB_NETPLAY           2u

#define SD_MAX_FILES          20u
#define PUB_MAX_ROMS          16u
#define NET_MAX_ROOMS         8u

#define EMUNET_IP_0           54u
#define EMUNET_IP_1           91u
#define EMUNET_IP_2           103u
#define EMUNET_IP_3           195u
#define EMUNET_PORT           8448u
#define EMUNET_SID            0x55454D55ul
#define UMX_SVC_EMUNET        0x09u

#define EN_C_HELLO            0x01u
#define EN_C_LIST_ROMS        0x10u
#define EN_C_GET_ROM          0x11u
#define EN_C_LIST_ROOMS       0x20u
#define EN_C_CREATE_ROOM      0x21u
#define EN_C_JOIN_ROOM        0x22u
#define EN_C_LEAVE_ROOM       0x23u
#define EN_C_ROM_STATUS       0x24u
#define EN_C_ROM_CHUNK        0x25u
#define EN_C_ROM_ACK          0x26u
#define EN_C_INPUT            0x30u

#define EN_S_HELLO_OK         0x81u
#define EN_S_ROM_LIST         0x90u
#define EN_S_ROM_DATA         0x91u
#define EN_S_ROOM_LIST        0xA0u
#define EN_S_ROOM_JOINED      0xA1u
#define EN_S_PEER_JOINED      0xA2u
#define EN_S_PEER_LEFT        0xA3u
#define EN_S_ROM_REQ          0xA4u
#define EN_S_ROM_CHUNK        0xA5u
#define EN_S_MATCH_START      0xA6u
#define EN_S_STEP_INPUTS      0xB0u

#define NET_OFFLINE           0u
#define NET_LOBBY             1u
#define NET_PLAYING           2u
#define NET_STEP_FRAMES       2u
#define NET_RING_SIZE         8u

/* Shared buffers */
static uint8_t  g_rx_buf[UNES_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t  g_row_buf[COLECO_FB_STRIDE];
static uint8_t  g_io_buf[256];
static uint8_t  g_seq = 0u;

/* Emulator state */
static uint8_t  g_cp_ready = 0u;
static uint8_t  g_apu_ready = 0u;
static uint8_t  g_emu_running = 0u;
static uint8_t  g_force_redraw_pending = 0u; /* CPU steps that must still carry host_in[4] force */
static uint8_t  g_init_err = 0u;
static uint8_t  g_scan_y = 0u;
static uint16_t g_prev_joy0 = 0u;
static uint8_t  g_has_cart = 0u;
static uint8_t  g_mapper = 0u;
static uint8_t  g_prg_16k = 1u;
static uint8_t  g_mirror = 0u;    /* 0=H, 1=V, 2=1-Screen */
static uint8_t  g_chr_rw = 0u;    /* 1 if CHR-RAM */
static uint8_t  g_cart_in_spiram = 0u;
static uint32_t g_prog_size = 0ul;
static uint32_t g_prog_crc32 = 0ul;
static char     g_prog_name[13] = "NES TEST";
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

/* PS/2 keyboard state (NES bit order: 0=A, 1=B, 2=Sel, 3=Start, 4=U, 5=D, 6=L, 7=R) */
static uint8_t  g_kb_ext = 0u, g_kb_brk = 0u;
static uint8_t  g_kb_nes = 0u;
static uint8_t  g_kb_nav_press = 0u;
static uint8_t  g_kb_menu_req = 0u;

static void kb_init(void) {
    g_kb_ext = 0u; g_kb_brk = 0u; g_kb_nes = 0u; g_kb_nav_press = 0u; g_kb_menu_req = 0u;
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
        uint8_t mask = 0u;
        if (ext) {
            if (sc == 0x75u)      { mask = 0x10u; if (!brk) g_kb_nav_press |= 0x01u; } /* Up */
            else if (sc == 0x72u) { mask = 0x20u; if (!brk) g_kb_nav_press |= 0x02u; } /* Down */
            else if (sc == 0x6Bu) { mask = 0x40u; if (!brk) g_kb_nav_press |= 0x04u; } /* Left */
            else if (sc == 0x74u) { mask = 0x80u; if (!brk) g_kb_nav_press |= 0x08u; } /* Right */
        } else {
            if (sc == 0x0Du || sc == 0x07u || sc == 0x76u) { if (!brk) g_kb_menu_req = 1u; continue; }
            if (sc == 0x1Du)      { mask = 0x10u; if (!brk) g_kb_nav_press |= 0x01u; } /* W */
            else if (sc == 0x1Bu) { mask = 0x20u; if (!brk) g_kb_nav_press |= 0x02u; } /* S */
            else if (sc == 0x1Cu) { mask = 0x40u; if (!brk) g_kb_nav_press |= 0x04u; } /* A */
            else if (sc == 0x23u) { mask = 0x80u; if (!brk) g_kb_nav_press |= 0x08u; } /* D */
            else if (sc == 0x22u || sc == 0x29u) { mask = 0x01u; if (!brk) g_kb_nav_press |= 0x10u; } /* X/Space = NES A */
            else if (sc == 0x1Au || sc == 0x12u) { mask = 0x02u; } /* Z/LShift = NES B */
            else if (sc == 0x59u || sc == 0x66u) { mask = 0x04u; } /* RShift/Bksp = NES Select */
            else if (sc == 0x5Au) { mask = 0x08u; if (!brk) g_kb_nav_press |= 0x10u; } /* Enter = NES Start */
        }
        if (mask) {
            if (brk) g_kb_nes &= (uint8_t)~mask;
            else     g_kb_nes |= mask;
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
        strcpy_P(line, PSTR("NES "));
        strncpy(line + 4, g_prog_name, 12); line[16] = '\0';
        strcat_P(line, PSTR(" SEL:MNU"));
    }
    fb_draw_text_row(COLECO_HUD_Y + 1u, 2u, line, g_hud_fg, 0u, 0u, 1u);
}

/* =========================================================================
 * UART / Coprocessor Framing Layer
 * ========================================================================= */
static __attribute__((unused)) void cp_uart_9600(void)  { UCSR0A = _BV(U2X0); UBRR0H = 1u; UBRR0L = 115u; UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); UCSR0B = _BV(RXEN0) | _BV(TXEN0); }
static __attribute__((unused)) void cp_uart_115200(void){ UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 30u;  UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); UCSR0B = _BV(RXEN0) | _BV(TXEN0); }
static __attribute__((unused)) void cp_uart_1789k(void) { UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 1u;   UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); UCSR0B = _BV(RXEN0) | _BV(TXEN0); }
static void cp_put(void *u, uint8_t b) { (void)u; while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b; }
static __attribute__((unused)) void cp_tx_drain(void) { while (!(UCSR0A & _BV(TXC0))) {} UCSR0A |= _BV(TXC0); }
static __attribute__((unused)) void cp_puts_P(const char *s) { char c; while ((c = (char)pgm_read_byte(s++)) != 0) cp_put(0, (uint8_t)c); }

static __attribute__((unused)) uint8_t cp_wait_substr_P(const char *needle_p, uint32_t spins) {
    uint8_t nlen = (uint8_t)strlen_P(needle_p), matched = 0u;
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (b == pgm_read_byte(needle_p + matched)) { if (++matched == nlen) return 1u; }
            else matched = (b == pgm_read_byte(needle_p)) ? 1u : 0u;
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
 * Coprocessor Init + Open NES Test Cart + 6502 Mapper Setup (NROM/UxROM/AxROM)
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
    memcpy_P(fs.tag, PSTR("UNESSCR0"), 8u);
    fs.byte_len = UNES_FLASH_SCRATCH_SZ;
    fs.crc32    = 0x4E455301ul;
    for (uint8_t tries = 0u; tries < 2u; tries++) {
        if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &fs, sizeof(fs), COPROC_RSP_FLASH_SLOT)) return;
        if (g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) return;
        coproc_rsp_flash_slot_t rsp;
        memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
        if (rsp.status == COPROC_FSLOT_ST_MISS) {
            g_flash_open_off = rsp.flash_offset;
            g_flash_prg_off  = rsp.flash_offset + 4096ul;
            g_flash_open_pg  = (uint16_t)(g_flash_open_off >> 12);
            g_flash_prg_pg   = (uint16_t)(g_flash_prg_off >> 12);
            return;
        }
        if (rsp.status == COPROC_FSLOT_ST_HIT) { fs.crc32 ^= 1ul; continue; }
        return;
    }
}

static uint8_t cp_upload_vm_and_open_cart(void) {
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < NES_IO_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (NES_IO_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(NES_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, off, NES_IO_VM_DATA_BYTES, g_io_buf, n, 0u)) return 0u;
    }
    if (!cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW, NES_IO_VM_DATA_INIT_OFF, NES_IO_VM_DATA_BYTES,
                             nes_io_vm_data_init, NES_IO_VM_DATA_INIT_LEN)) return 0u;
    if (!cp_arena_upload_pgm(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u, NES_IO_VM_CODE_BYTES,
                             nes_io_vm_code, NES_IO_VM_CODE_BYTES)) return 0u;
    for (uint16_t off = 0u; off < UNES_SRAM_BYTES; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_SRAM, COPROC_BUF_RAW, off, UNES_SRAM_BYTES, g_io_buf, 256u, 0u)) return 0u;
    }
    /* Reserve writable flash cache span (required by FLASH_SLOT-enforced firmware) */
    cp_flash_open_scratch();
    /* Upload built-in 4 KiB Open NES Test Cart to reserved flash open page */
    for (uint16_t o = 0u; o < NES_OPEN_PRG_SIZE; o += 256u) {
        for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = pgm_read_byte(nes_open_prg + o + i);
        if (!cp_flash_write_chunk(g_flash_open_off + o, g_io_buf, 256u)) return 0u;
    }
    return 1u;
}

static uint16_t banks_to_mask(uint8_t banks) {
    uint16_t m = 1u;
    while (m < (uint16_t)banks && m < 32u) m <<= 1;
    return (uint16_t)(m - 1u);
}

static uint8_t cp_reset_nes_cpu(uint8_t use_cart) {
    /* Clear internal 2 KiB RAM + 8 KiB Cart SRAM */
    memset(g_io_buf, 0, 256u);
    for (uint16_t o = 0u; o < 2048u; o += 256u) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(NES_IO_VM_nes_ram + o),
                                   NES_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) return 0u;
    }
    for (uint16_t o = 0u; o < UNES_SRAM_BYTES; o += 256u) {
        if (!cp_arena_upload_chunk(SLOT_SRAM, COPROC_BUF_RAW, o, UNES_SRAM_BYTES, g_io_buf, 256u, 0u)) return 0u;
    }

    /* Seed host_in (mirroring + CHR-RAM flag) BEFORE INIT_TICK */
    uint8_t hi[16];
    memset(hi, 0, sizeof(hi));
    hi[2] = g_mirror; hi[3] = g_chr_rw; hi[4] = 1u;
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, NES_IO_VM_host_in,
                               NES_IO_VM_DATA_BYTES, hi, 16u, 0u)) return 0u;

    /* 16 x 4 KiB sparse memory map */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_UNMAPPED; mm.r[p].fill_byte = 0x00u; }

        /* $0000-$07FF: 2 KiB internal 6502 RAM */
        mm.r[0].kind = COPROC_MAP_ARENA_RW; mm.r[0].slot_id = SLOT_VM_DATA;
        mm.r[0].slot_off = NES_IO_VM_nes_ram; mm.r[0].limit_bytes = 2048u;

        /* $6000-$7FFF: 8 KiB Cart PRG-RAM */
        mm.r[6].kind = COPROC_MAP_ARENA_RW; mm.r[6].slot_id = SLOT_SRAM; mm.r[6].slot_off = 0u;
        mm.r[7].kind = COPROC_MAP_ARENA_RW; mm.r[7].slot_id = SLOT_SRAM; mm.r[7].slot_off = 4096u;

        /* $8000-$FFFF: PRG-ROM in ESP8266 Flash */
        if (!use_cart) {
            for (uint8_t p = 8u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = g_flash_open_pg; }
        } else if (g_mapper == 2u && g_prg_16k >= 2u) {
            /* Mapper 2 (UxROM): $8000-$BFFF switchable via bank rule 0, $C000-$FFFF fixed last bank */
            uint16_t last_pg = (uint16_t)(g_flash_prg_pg + ((uint16_t)(g_prg_16k - 1u) << 2));
            for (uint8_t p = 8u; p < 12u; p++)  { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = 0u; }
            for (uint8_t p = 12u; p < 16u; p++) { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = (uint16_t)(last_pg + (p - 12u)); }
        } else if (g_mapper == 7u && g_prg_16k >= 2u) {
            /* Mapper 7 (AxROM): $8000-$FFFF switchable 32 KiB bank via bank rule 0 */
            for (uint8_t p = 8u; p < 16u; p++)  { mm.r[p].kind = COPROC_MAP_FLASH_RO; mm.r[p].slot_off = 0u; }
        } else {
            /* Mapper 0 (NROM-128 / NROM-256) & Mapper 3 (CNROM) */
            for (uint8_t p = 8u; p < 12u; p++) {
                mm.r[p].kind = COPROC_MAP_FLASH_RO;
                mm.r[p].slot_off = (uint16_t)(g_flash_prg_pg + (p - 8u));
            }
            for (uint8_t p = 12u; p < 16u; p++) {
                mm.r[p].kind = COPROC_MAP_FLASH_RO;
                mm.r[p].slot_off = (uint16_t)(g_flash_prg_pg + ((g_prg_16k >= 2u) ? (p - 8u) : (p - 12u)));
            }
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* Hardware bankswitching rules for Mapper 2 (UxROM) & Mapper 7 (AxROM) */
    {
        struct { coproc_cmd_cpu_bank_map_t hdr; coproc_bank_rule_t r; } bm;
        memset(&bm, 0, sizeof(bm));
        if (use_cart && g_mapper == 2u && g_prg_16k >= 2u) {
            bm.hdr.rule_count = 1u;
            bm.r.wr_lo = 0x8000u; bm.r.wr_hi = 0xFFFFu;
            bm.r.win_lo = 0x8000u; bm.r.win_pages = 4u;
            bm.r.bank_mask = banks_to_mask(g_prg_16k);
            bm.r.bank_base = g_flash_prg_pg;
            bm.r.flags = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR;
            bm.r.cur_bank = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else if (use_cart && g_mapper == 7u && g_prg_16k >= 2u) {
            uint8_t b32 = (uint8_t)(g_prg_16k >> 1);
            if (b32 == 0u) b32 = 1u;
            bm.hdr.rule_count = 1u;
            bm.r.wr_lo = 0x8000u; bm.r.wr_hi = 0xFFFFu;
            bm.r.win_lo = 0x8000u; bm.r.win_pages = 8u;
            bm.r.bank_mask = banks_to_mask(b32);
            bm.r.bank_base = g_flash_prg_pg;
            bm.r.flags = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR;
            bm.r.cur_bank = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else {
            bm.hdr.rule_count = 0u;
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm.hdr, sizeof(bm.hdr), COPROC_RSP_ACK)) return 0u;
        }
    }

    /* Reset 6502 core (init_pc = 0xFFFF loads authentic reset vector from $FFFC/$FFFD!) */
    {
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_6502, SLOT_VM_DATA, 0xFFFFu, 0xFDu, COPROC_CPU_CFG_RESET };
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* Silence all 4 APU voices */
    if (g_apu_ready) {
        for (uint8_t v = 0u; v < 4u; v++) {
            coproc_apu_op_gate_t gt = { COPROC_APU_W_GATE, v, COPROC_APU_GATE_OFF, 0u };
            (void)cp_send_cmd(COPROC_CMD_APU_WRITE, &gt, sizeof(gt), COPROC_RSP_ACK);
        }
    }

    /* Install IO_HOOK_VM on $2000-$401F (2C02 PPU + 2A03 APU + OAM DMA + Joypads) */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x2000u;
        ih.io_hi      = 0x401Fu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.mbox_off   = NES_IO_VM_io_mbox;
        ih.entry_pc   = NES_IO_VM_ENTRY_main;
        ih.stack_top  = NES_IO_VM_STACK_TOP;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    g_adpcm_state = 0u; g_adpcm_accum = 0x80u;
    g_scan_y = 0u; g_last_pal_gen = 0xFFu;
    return 1u;
}



static uint8_t unes_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UNES_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }


    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width = 160u; fc.height = UNES_FB_READ_LINES; /* 200 active + row 200 palette meta */
    fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u; /* Pulse 1, Pulse 2, Triangle, 15-bit LFSR Noise */
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u;
    ac.out_rate   = 15734ul;
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha   = 210u;
    ac.hp_alpha   = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;

    if (!cp_upload_vm_and_open_cart()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Unified iNES v1 .NES Loader (Up to 256 KiB PRG!)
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
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) { wr_le16(p, (uint16_t)(v & 0xFFFFu)); wr_le16(p + 2, (uint16_t)(v >> 16)); }
static uint8_t ends_with_ci(const char *name, const char *ext_p) {
    const char *dot = strrchr(name, '.');
    return (dot && strcmp_P(dot, ext_p) == 0) ? 1u : 0u;
}

static uint8_t boot_open_test_cart(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    g_has_cart = 0u; g_cart_in_spiram = 0u; g_prog_size = 0ul; g_prog_crc32 = 0ul;
    g_mapper = 0u; g_prg_16k = 1u; g_mirror = 0u; g_chr_rw = 0u;
    uint8_t ok = cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW, NES_IO_VM_chr_mem,
                                     NES_IO_VM_DATA_BYTES, nes_open_chr, NES_OPEN_CHR_SIZE);
    if (ok) ok = cp_reset_nes_cpu(0u);
    if (ok) { strcpy_P(g_prog_name, PSTR("NES TEST")); g_emu_running = 1u; }
    else g_emu_running = 0u; /* CHR/CPU already torn down */
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t parse_ines_header(const uint8_t hdr[16], uint8_t *out_prg, uint8_t *out_chr,
                                 uint8_t *out_map, uint8_t *out_mir, uint16_t *out_skip) {
    if (hdr[0] != 'N' || hdr[1] != 'E' || hdr[2] != 'S' || hdr[3] != 0x1Au) return 0u;
    uint8_t prg = hdr[4], chr = hdr[5];
    if (prg == 0u || prg > 16u) return 0u;
    uint8_t f6 = hdr[6], f7 = hdr[7];
    uint8_t mapper = (uint8_t)(((f6 >> 4) & 0x0Fu) | ((f7 & 0x0Cu) == 0u ? (f7 & 0xF0u) : 0u));
    *out_prg  = prg;
    *out_chr  = chr;
    *out_map  = mapper;
    *out_mir  = (mapper == 7u) ? 2u : ((f6 & 1u) ? 1u : 0u);
    *out_skip = (f6 & 4u) ? 528u : 16u; /* Skip 512-byte trainer if present */
    return 1u;
}

static uint8_t load_nes_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 16400ul || fsize > UNES_NET_ROM_MAX) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t hdr[16], prg = 0u, chr = 0u, map = 0u, mir = 0u, ok = 0u, touched = 0u;
    uint16_t skip = 16u;
    UosSpiRead(1u, 0u, hdr, 16u);
    if (!parse_ines_header(hdr, &prg, &chr, &map, &mir, &skip)) goto done;

    uint32_t prg_bytes = (uint32_t)prg << 14;
    if ((uint32_t)skip + prg_bytes > fsize) goto done;
    touched = 1u; /* from here on the running cart's PRG flash / CHR are overwritten */
    for (uint32_t o = 0ul; o < prg_bytes; o += 256ul) {
        UosSpiRead(1u, (uint16_t)(skip + o), g_io_buf, 256u);
        if (!cp_flash_write_chunk(g_flash_prg_off + o, g_io_buf, 256u)) goto done;
    }
    if (chr > 0u && (uint32_t)skip + prg_bytes + 8192ul <= fsize) {
        for (uint16_t o = 0u; o < 8192u; o += 256u) {
            UosSpiRead(1u, (uint16_t)(skip + prg_bytes + o), g_io_buf, 256u);
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(NES_IO_VM_chr_mem + o),
                                       NES_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto done;
        }
        g_chr_rw = 0u;
    } else {
        memset(g_io_buf, 0, 256u);
        for (uint16_t o = 0u; o < 8192u; o += 256u) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(NES_IO_VM_chr_mem + o),
                                       NES_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto done;
        }
        g_chr_rw = 1u;
    }
    g_prg_16k = prg; g_mapper = map; g_mirror = mir;
    g_has_cart = 1u; g_cart_in_spiram = 1u;
    if (cp_reset_nes_cpu(1u)) {
        strncpy(g_prog_name, fname, 12); g_prog_name[12] = '\0';
        g_prog_size = fsize; g_prog_crc32 = fcrc; g_emu_running = 1u; ok = 1u;
    }
done:
    if (!ok && touched) { /* old machine destroyed: never resume or host it */
        g_emu_running = 0u; g_has_cart = 0u; g_cart_in_spiram = 0u; g_prog_size = 0ul; g_prog_crc32 = 0ul;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_nes_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t ok = 0u, touched = 0u;
    FRESULT fr = pf_open(fname); spi_restore_fast();
    if (fr != FR_OK) goto done;
    uint32_t fsize = g_fs.fsize;
    if (fsize < 16400ul || fsize > 300000ul) goto done;

    uint8_t hdr[16], prg = 0u, chr = 0u, map = 0u, mir = 0u;
    uint16_t skip = 16u;
    UINT br = 0u;
    fr = pf_read(hdr, 16u, &br); spi_restore_fast();
    if (fr != FR_OK || br != 16u || !parse_ines_header(hdr, &prg, &chr, &map, &mir, &skip)) goto done;

    uint8_t save_spi = (fsize <= UNES_NET_ROM_MAX) ? 1u : 0u;
    uint32_t crc = crc32_update(0xFFFFFFFFul, hdr, 16u);
    if (save_spi) { g_cart_in_spiram = 0u; UosSpiWrite(1u, 0u, hdr, 16u); } /* staged mirror replaced */
    if (skip > 16u) {
        for (uint16_t o = 16u; o < skip; o += 256u) {
            fr = pf_read(g_io_buf, 256u, &br); spi_restore_fast();
            if (fr != FR_OK || br != 256u) goto done;
            crc = crc32_update(crc, g_io_buf, 256u);
            if (save_spi) UosSpiWrite(1u, o, g_io_buf, 256u);
        }
    }

    uint32_t prg_bytes = (uint32_t)prg << 14;
    touched = 1u; /* from here on the running cart's PRG flash / CHR are overwritten */
    for (uint32_t o = 0ul; o < prg_bytes; o += 256ul) {
        fr = pf_read(g_io_buf, 256u, &br); spi_restore_fast();
        if (fr != FR_OK || br != 256u) goto done;
        crc = crc32_update(crc, g_io_buf, 256u);
        if (save_spi) UosSpiWrite(1u, (uint16_t)(skip + o), g_io_buf, 256u);
        if (!cp_flash_write_chunk(g_flash_prg_off + o, g_io_buf, 256u)) goto done;
    }

    if (chr > 0u) {
        for (uint16_t o = 0u; o < 8192u; o += 256u) {
            fr = pf_read(g_io_buf, 256u, &br); spi_restore_fast();
            if (fr != FR_OK || br != 256u) goto done;
            crc = crc32_update(crc, g_io_buf, 256u);
            if (save_spi) UosSpiWrite(1u, (uint16_t)(skip + prg_bytes + o), g_io_buf, 256u);
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(NES_IO_VM_chr_mem + o),
                                       NES_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto done;
        }
        g_chr_rw = 0u;
    } else {
        memset(g_io_buf, 0, 256u);
        for (uint16_t o = 0u; o < 8192u; o += 256u) {
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(NES_IO_VM_chr_mem + o),
                                       NES_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto done;
        }
        g_chr_rw = 1u;
    }

    g_prg_16k = prg; g_mapper = map; g_mirror = mir;
    g_has_cart = 1u; g_cart_in_spiram = save_spi;
    if (cp_reset_nes_cpu(1u)) {
        strncpy(g_prog_name, fname, 12); g_prog_name[12] = '\0';
        g_prog_size = fsize; g_prog_crc32 = crc ^ 0xFFFFFFFFul; g_emu_running = 1u; ok = 1u;
    }
done:
    if (!ok && touched) { /* old machine destroyed: never resume or host it */
        g_emu_running = 0u; g_has_cart = 0u; g_cart_in_spiram = 0u; g_prog_size = 0ul; g_prog_crc32 = 0ul;
    }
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
            if (ends_with_ci(fno.fname, PSTR(".NES"))) {
                strncpy(g_sd_names[g_sd_count], fno.fname, 12);
                g_sd_names[g_sd_count][12] = '\0';
                g_sd_count++;
            }
        }
    }
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

/* =========================================================================
 * EmuNet Protocol Client (UMX Stream 0, Platform "nes")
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
    uint8_t hello[5] = { EN_C_HELLO, 3u, 'n', 'e', 's' };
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
    if (sz < 16400ul || sz > UNES_NET_ROM_MAX) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t req[8]; req[0] = EN_C_GET_ROM; req[1] = idx;
    fb_draw_text_row(136u, 8u, PSTR("DOWNLOADING ROM...  "), COL_CYAN, COL_BLACK, 1u, 1u);
    while (off < sz) {
        wr_le32(req + 2u, off); wr_le16(req + 6u, 192u);
        if (!emunet_send(req, sizeof(req))) return 0u;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_DATA, 180u, &d, &dl) || dl < 6u || d[1] != idx ||
            rd_le32(d + 2u) != off) return 0u; /* reply must be the chunk we asked for */
        uint16_t clen = (uint16_t)(dl - 6u); if (clen == 0u) break;
        if ((uint32_t)clen > sz - off) clen = (uint16_t)(sz - off);
        crc = crc32_update(crc, d + 6u, clen);
        g_cart_in_spiram = 0u; /* staged mirror is being replaced */
        UosSpiWrite(1u, (uint16_t)off, d + 6u, clen);
        off += clen;
    }
    if (off != sz) return 0u;
    if (g_pub_crcs[idx] != 0ul && (crc ^ 0xFFFFFFFFul) != g_pub_crcs[idx]) return 0u; /* catalog CRC */
    return load_nes_from_spiram(sz, crc ^ 0xFFFFFFFFul, g_pub_names[idx]);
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
    if (idx >= g_sd_count || !load_nes_from_sd(g_sd_names[idx]) || !g_cart_in_spiram) return 0u;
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
    if (!load_nes_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    g_net_role = seat; g_net_state = NET_PLAYING; net_reset_lockstep();
    g_in_browser = 0u; restore_live_palette_and_hud();
    g_prev_joy0 = ReadJoypad(0); return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) { g_cart_in_spiram = 0u; UosSpiWrite(1u, off, src, len); }

static const emunet_party_ops_t g_ep_ops = {
    ep_cb_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    UNES_NET_ROM_MAX,
    COL_BLACK, COL_RED, COL_RED, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

static uint8_t emunet_host_room(void) {
    if (!g_cart_in_spiram || !g_prog_size || g_prog_size > UNES_NET_ROM_MAX) return 0u;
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
 * 3-Tab NES Browser UI
 * ========================================================================= */
static void draw_browser_ui(void) {
    unes_video_set_palette(UNES_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 15u, COL_RED);
    fb_draw_text_row(4u, 2u, PSTR("UNES NINTENDO NES"), COL_WHITE, COL_RED, 1u, 0u);

    fb_fill_rows(16u, 11u, COL_DGRAY);
    fb_draw_text_row(18u, 2u,  PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(18u, 36u, PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(18u, 96u, PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);

    char line[27];
    if (g_menu_tab == TAB_SD) {
        fb_draw_text_row(30u, 2u, PSTR("MAPPERS: NROM UXROM AXROM"), COL_CYAN, COL_BLACK, 1u, 1u);
        uint8_t total = (uint8_t)(1u + g_sd_count);
        uint8_t start = (g_sd_sel >= 11u) ? (uint8_t)(g_sd_sel - 10u) : 0u;
        for (uint8_t row = 0u; row < 12u; row++) {
            uint8_t idx = (uint8_t)(start + row);
            if (idx >= total) break;
            uint8_t sel = (idx == g_sd_sel);
            uint16_t yy = (uint16_t)(42u + row * 10u);
            if (sel) fb_fill_rows(yy - 1u, 9u, COL_RED);
            line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u) strcpy_P(line + 2, PSTR("[BOOT NES TEST CART]"));
            else { strncpy(line + 2, g_sd_names[idx - 1u], 12); line[14] = '\0'; }
            fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_RED : COL_BLACK, 0u, 0u);
        }
        fb_draw_text_row(172u, 2u, PSTR("A:LOAD  X:HOST 2P"),        COL_GREEN, COL_BLACK, 1u, 1u);
        fb_draw_text_row(184u, 2u, PSTR("L/R:TABS  B/SEL:RESUME"),   COL_LGRAY, COL_BLACK, 1u, 1u);
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(60u, 10u, PSTR("EMUNET NOT CONNECTED"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(74u, 10u, PSTR("Y: RETRY CONNECTION"),  COL_LGRAY, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(60u, 10u, PSTR("NO PUBLIC NES ROMS"),   COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(74u, 10u, PSTR("Y: REFRESH LIST"),      COL_LGRAY, COL_BLACK, 1u, 1u);
        } else {
            uint8_t start = (g_pub_sel >= 11u) ? (uint8_t)(g_pub_sel - 10u) : 0u;
            for (uint8_t row = 0u; row < 12u; row++) {
                uint8_t idx = (uint8_t)(start + row);
                if (idx >= g_pub_count) break;
                uint8_t sel = (idx == g_pub_sel);
                uint16_t yy = (uint16_t)(34u + row * 10u);
                if (sel) fb_fill_rows(yy - 1u, 9u, COL_RED);
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_pub_names[idx], 12); line[14] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_RED : COL_BLACK, 0u, 0u);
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
                if (sel) fb_fill_rows(yy - 1u, 9u, COL_RED);
                line[0] = sel ? '>' : ' '; line[1] = '#';
                line[2] = (char)('0' + (g_room_ids[row] % 10u)); line[3] = ' ';
                strncpy(line + 4, g_room_names[row], 12); line[16] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_RED : COL_BLACK, 0u, 0u);
            }
        }
        fb_draw_text_row(172u, 2u, PSTR("A:JOIN X:PARTY Y:REFRESH"), COL_GREEN, COL_BLACK, 1u, 1u);
        fb_draw_text_row(184u, 2u, PSTR("L/R:TABS  B/SEL:RESUME"),    COL_LGRAY, COL_BLACK, 1u, 1u);
    }
    fb_draw_text_row(196u, 2u, PSTR("A/X:A B/Y:B L/R:SEL ST:ST"), COL_CYAN, COL_BLACK, 1u, 1u);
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
static void restore_live_palette_and_hud(void) {
    g_force_redraw_pending = 2u; /* AVR rows are blanked below: VM must repaint every strip */
    if (g_last_pal_gen != 0xFFu) unes_video_set_custom_palette(g_live_pal);
    else                         unes_video_set_palette(UNES_PAL_DEFAULT);
    fb_fill_rows(0u, COLECO_GAME_H, 0u);
    fb_draw_hud_bar();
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
                    fb_draw_text_row(136u, 8u, PSTR("BOOTING NES TEST... "), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = boot_open_test_cart();
                } else {
                    fb_draw_text_row(136u, 8u, PSTR("LOADING .NES ROM... "), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = load_nes_from_sd(g_sd_names[g_sd_sel - 1u]);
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

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && g_emu_running) { /* failed loads clear g_emu_running */
            g_emu_running = 1u; g_in_browser = 0u;
            restore_live_palette_and_hud(); /* sets g_force_redraw_pending */
            g_scan_y = 0u; g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

/* =========================================================================
 * Encode SNES Pads + PS/2 -> NES $4016/$4017 + Atomic Palette Row 200 Sync
 * ========================================================================= */
static uint8_t snes_to_nes(uint16_t j, uint8_t kb_extra) {
    uint8_t v = kb_extra;
    if (j & (BTN_A | BTN_X)) v |= 0x01u; /* NES A */
    if (j & (BTN_B | BTN_Y)) v |= 0x02u; /* NES B */
    if (j & (BTN_SL | BTN_SR)) v |= 0x04u; /* NES Select (L/R so SNES Select opens menu) */
    if (j & BTN_START)       v |= 0x08u; /* NES Start */
    if (j & BTN_UP)          v |= 0x10u; /* NES Up */
    if (j & BTN_DOWN)        v |= 0x20u; /* NES Down */
    if (j & BTN_LEFT)        v |= 0x40u; /* NES Left */
    if (j & BTN_RIGHT)       v |= 0x80u; /* NES Right */
    return v;
}

static void nes_apply_meta_row(const uint8_t *row) {
    uint8_t pgen = row[1];
    if (pgen != g_last_pal_gen) {
        g_last_pal_gen = pgen;
        memcpy(g_live_pal, row + 16u, 16u);
        unes_video_set_custom_palette(g_live_pal);
        uint8_t nfg = pick_bright_pal_idx(g_live_pal);
        if (nfg != g_hud_fg) { g_hud_fg = nfg; fb_draw_hud_bar(); }
    }
}

static void nes_pull_video_strips(void) {
    uint16_t scanned = 0u, y = g_scan_y;
    for (uint8_t sent = 0u; sent < 24u && scanned < UNES_FB_READ_LINES; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (y >= UNES_FB_READ_LINES) y = 0u;
        uint16_t want = (uint16_t)(UNES_FB_READ_LINES - y);
        if (want > 64u) want = 64u;
        if (want > (uint16_t)(UNES_FB_READ_LINES - scanned)) want = (uint16_t)(UNES_FB_READ_LINES - scanned);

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
            if (dy == COLECO_GAME_H) nes_apply_meta_row(g_row_buf);
            else                     fb_write_row(dy, g_row_buf);
        }
        if (lc == 0u) lc = 1u;
        y = (uint16_t)(y + lc); if (y >= UNES_FB_READ_LINES) y = 0u;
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
    fb_fill_rows(0u, 18u, COL_RED);
    fb_draw_text_row(5u, 8u,  PSTR("UNES NINTENDO NES"),  COL_WHITE, COL_RED, 1u, 0u);
    fb_draw_text_row(30u, 8u, PSTR("6502 + 2C02 + 2A03"), COL_CYAN,  COL_BLACK, 1u, 1u);
    fb_draw_text_row(44u, 8u, PSTR("NROM / UXROM / AXROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(64u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(80u, 8u, g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLACK, 1u, 1u);

    if (!unes_coproc_init()) {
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
                unes_video_set_palette(UNES_PAL_MENU);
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
                            g_net_state = NET_LOBBY; g_in_browser = 1u; unes_video_set_palette(UNES_PAL_MENU);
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
        }

        uint8_t hi[16];
        memset(hi, 0, sizeof(hi));
        hi[0] = snes_to_nes(j0, (g_net_state == NET_PLAYING) ? 0u : g_kb_nes);
        hi[1] = snes_to_nes(j1, 0u);
        hi[2] = g_mirror;
        hi[3] = g_chr_rw;
        hi[4] = g_force_redraw_pending ? 1u : 0u;
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, NES_IO_VM_host_in,
                                    NES_IO_VM_DATA_BYTES, hi, 16u, 1u);

        nes_pull_video_strips();

        coproc_cmd_cpu_step_t cs = { UNES_FRAME_CYC, 0u, 0u };
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK, &cs, sizeof(cs), 0u);
        if (g_force_redraw_pending) g_force_redraw_pending--;
    next_frame:;
    }
}
