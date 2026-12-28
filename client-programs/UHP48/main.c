/*
 * UHP-48 — HP-48G / 48GX / 48SX RPN Graphing Calculator + CHIP-8 / Super-CHIP Emulator
 *          for Uzebox + UzeNet Coprocessor
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Authentic 131x64 4-Shade Grayscale HP-48 LCD @ x=14..145, y=6..69
 *   - Open HP-48G / 48GX / 48SX RPN OS:
 *       * 4-Level Q16.16 RPN Stack (4:, 3:, 2:, 1:), SIN/COS/SQRT/PI/SWAP/DROP/CHS
 *       * 2D Function Plotter (5 curves + interactive trace crosshair)
 *       * HEX / BIN Programmer Base Mode
 *   - 100% Real CHIP-8 & Super-CHIP (SCHIP 128x64) Binary Engine:
 *       * Runs real .CH8 & .SC8 games (00CN/00FB/00FC/00FD/00FE/00FF, DXY0 16x16, FX30)
 *       * 60 Hz delay & sound timers driving APU square buzzer
 *   - 5x6 Interactive HP-48GX Virtual Keypad + Full PS/2 Hex/RPN Keyboard + Game Pad Mode
 *   - 3-Tab [SD] / [PUBLIC] / [NET2P] Party Lobby v2 (platform "hp48")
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
#include "hp48_vm_gen.h"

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

const char g_uzromid_banner[] PROGMEM __attribute__((used)) = "UZROMID1UHP48001";

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern volatile unsigned char uos_spi_video_request;
extern volatile unsigned char uos_spi_video_active;

#define UHP48_RX_CAP          640u
#define UHP48_LCD_Y0          6u
#define UHP48_LCD_LINES       64u

/* Strict 30 KiB Coprocessor Arena slots (10,282 + 6,892 + 475 = 17,649 B < 30,720 B!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_FONT             2u
#define UHP48_NET_ROM_MAX     3584ul /* Max .CH8 / .SC8 ROM (0x200..0xFFF) */

#define MODEL_48GX            0u
#define MODEL_48G             1u
#define MODEL_48SX            2u
#define MODEL_COUNT           3u

/* Palette indices for UHP48_PAL_CALC */
#define CC_BLACK              0u
#define CC_BODY               1u
#define CC_DARKKEY            2u
#define CC_WHITE              3u
#define CC_NUMKEY             4u
#define CC_PURPLE             5u
#define CC_ORANGE             6u
#define CC_RED                7u
#define CC_TEAL               8u
#define CC_BEZEL              9u
#define CC_CYAN               10u
#define CC_GREEN              11u
#define CC_LCD0               12u

/* Palette indices for UHP48_PAL_MENU */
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
#define EN_C_LEAVE_ROOM       0x23u
#define EN_C_INPUT            0x30u

#define EN_S_HELLO_OK         0x81u
#define EN_S_ROM_LIST         0x90u
#define EN_S_ROM_DATA         0x91u
#define EN_S_ROOM_LIST        0xA0u
#define EN_S_PEER_LEFT        0xA3u
#define EN_S_STEP_INPUTS      0xB0u

#define NET_OFFLINE           0u
#define NET_LOBBY             1u
#define NET_PLAYING           2u
#define NET_STEP_FRAMES       2u
#define NET_RING_SIZE         8u

/* Interactive 5x6 HP-48GX Virtual Keypad (maps to hp48_vm.c rpn_key & CHIP-8 hex key!) */
typedef struct {
    char    lbl[5];
    uint8_t rpn_code;
    uint8_t ch8_hex; /* 0..15 or 0xFF */
    uint8_t bg;
    uint8_t fg;
} hp_vkey_t;

static const hp_vkey_t k_vkeys[30] PROGMEM = {
    /* Row 0: HP-48GX Soft-Keys */
    { "RPN",  30u, 0x01u, CC_TEAL,    CC_BLACK },
    { "PLT",  31u, 0x02u, CC_TEAL,    CC_BLACK },
    { "HEX",  32u, 0x03u, CC_TEAL,    CC_BLACK },
    { "NXT",  34u, 0x0Cu, CC_TEAL,    CC_BLACK },
    { "CLR",  35u, 0xFFu, CC_DARKKEY, CC_WHITE },
    /* Row 1: Scientific / Purple-Teal Accents */
    { "SIN",  23u, 0x04u, CC_PURPLE,  CC_WHITE },
    { "COS",  24u, 0x05u, CC_PURPLE,  CC_WHITE },
    { "SQR",  22u, 0x06u, CC_PURPLE,  CC_WHITE },
    { "X^2",  21u, 0x0Du, CC_DARKKEY, CC_WHITE },
    { "1/X",  20u, 0xFFu, CC_DARKKEY, CC_WHITE },
    /* Row 2: 7 8 9 / PI */
    { "7",     8u, 0x07u, CC_NUMKEY,  CC_BLACK },
    { "8",     9u, 0x08u, CC_NUMKEY,  CC_BLACK },
    { "9",    10u, 0x09u, CC_NUMKEY,  CC_BLACK },
    { "/",    18u, 0x0Eu, CC_DARKKEY, CC_WHITE },
    { "PI",   25u, 0xFFu, CC_PURPLE,  CC_WHITE },
    /* Row 3: 4 5 6 * SWP */
    { "4",     5u, 0x04u, CC_NUMKEY,  CC_BLACK },
    { "5",     6u, 0x05u, CC_NUMKEY,  CC_BLACK },
    { "6",     7u, 0x06u, CC_NUMKEY,  CC_BLACK },
    { "*",    17u, 0x0Fu, CC_DARKKEY, CC_WHITE },
    { "SWP",  19u, 0x0Au, CC_TEAL,    CC_BLACK },
    /* Row 4: 1 2 3 - DRP */
    { "1",     2u, 0x01u, CC_NUMKEY,  CC_BLACK },
    { "2",     3u, 0x02u, CC_NUMKEY,  CC_BLACK },
    { "3",     4u, 0x03u, CC_NUMKEY,  CC_BLACK },
    { "-",    16u, 0x0Bu, CC_DARKKEY, CC_WHITE },
    { "DRP",  14u, 0x00u, CC_DARKKEY, CC_WHITE },
    /* Row 5: 0 . CHS + ENT */
    { "0",     1u, 0x00u, CC_NUMKEY,  CC_BLACK },
    { ".",    11u, 0xFFu, CC_NUMKEY,  CC_BLACK },
    { "CHS",  12u, 0xFFu, CC_NUMKEY,  CC_BLACK },
    { "+",    15u, 0xFFu, CC_DARKKEY, CC_WHITE },
    { "ENT",  13u, 0x05u, CC_TEAL,    CC_BLACK },
};

static const char k_model_names[MODEL_COUNT][8] PROGMEM = {
    "HP-48GX", "HP-48G ", "HP-48SX"
};

/* Shared buffers */
static uint8_t  g_rx_buf[UHP48_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t  g_row_buf[COLECO_FB_STRIDE];
static uint8_t  g_io_buf[256];
static uint8_t  g_seq = 0u;

/* Emulator state */
static uint8_t  g_cp_ready = 0u;
static uint8_t  g_apu_ready = 0u;
static uint8_t  g_emu_running = 0u;
static uint8_t  g_init_err = 0u;
static uint8_t  g_scan_y = 0u;
static uint8_t  g_vm_need_reset_pc = 1u;
static uint8_t  g_pending_cmd_flags = 1u;
static uint16_t g_prev_joy0 = 0u;
static uint8_t  g_calc_model = MODEL_48GX;
static uint8_t  g_keypad_mode = 1u;
static uint8_t  g_ch8_mode = 0u;
static uint8_t  g_vk_col = 0u, g_vk_row = 2u;
static uint8_t  g_vk_pressed = 0u;
static uint8_t  g_vk_dirty = 1u;
static uint8_t  g_prog_in_spiram = 0u;
static uint32_t g_prog_size = 0ul;
static uint32_t g_prog_crc32 = 0ul;
static char     g_prog_name[13] = "HP-48GX RPN";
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

/* PS/2 Keyboard -> HP-48 RPN keys + CHIP-8 16-key Hex Pad + Menu nav */
static uint8_t  g_kb_ext = 0u, g_kb_brk = 0u;
static uint16_t g_kb_ch8_mask = 0u;
static uint8_t  g_kb_rpn_key = 0u;
static uint8_t  g_kb_nav_press = 0u;
static uint8_t  g_kb_menu_req = 0u;

/* =========================================================================
 * PS/2 Keyboard Polling (Direct HP-48 RPN + Authentic CHIP-8 1234/QWER/ASDF/ZXCV!)
 * ========================================================================= */
static void kb_init(void) {
    g_kb_ext = 0u; g_kb_brk = 0u; g_kb_ch8_mask = 0u; g_kb_rpn_key = 0u;
    g_kb_nav_press = 0u; g_kb_menu_req = 0u;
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

        uint8_t hex = 0xFFu, rk = 0u;
        if (ext) {
            if (sc == 0x75u)      { hex = 0x02u; if (!brk) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x72u) { hex = 0x08u; if (!brk) g_kb_nav_press |= 0x02u; }
            else if (sc == 0x6Bu) { hex = 0x04u; if (!brk) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x74u) { hex = 0x06u; if (!brk) g_kb_nav_press |= 0x08u; }
            else if (sc == 0x5Au) { rk = 13u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x4Au) { rk = 18u; }
        } else {
            if (sc == 0x0Du || sc == 0x07u) { if (!brk) g_kb_menu_req = 1u; continue; }
            if (sc == 0x5Au)      { rk = 13u; if (!brk) g_kb_nav_press |= 0x10u; } /* Enter */
            else if (sc == 0x76u) { rk = 26u; } /* Esc -> CLR */
            else if (sc == 0x66u) { rk = 14u; } /* Bksp -> DROP */
            else if (sc == 0x05u) { rk = 30u; } /* F1 -> RPN */
            else if (sc == 0x06u) { rk = 31u; } /* F2 -> PLOT */
            else if (sc == 0x04u) { rk = 32u; } /* F3 -> HEX */
            else if (sc == 0x0Cu) { rk = 34u; } /* F4 -> NXT */
            else if (sc == 0x45u || sc == 0x70u) { rk = 1u; hex = 0x00u; }
            else if (sc == 0x16u || sc == 0x69u) { rk = 2u; hex = 0x01u; }
            else if (sc == 0x1Eu || sc == 0x72u) { rk = 3u; hex = 0x02u; }
            else if (sc == 0x26u || sc == 0x7Au) { rk = 4u; hex = 0x03u; }
            else if (sc == 0x25u || sc == 0x6Bu) { rk = 5u; hex = 0x0Cu; }
            else if (sc == 0x2Eu || sc == 0x73u) { rk = 6u; }
            else if (sc == 0x36u || sc == 0x74u) { rk = 7u; }
            else if (sc == 0x3Du || sc == 0x6Cu) { rk = 8u; }
            else if (sc == 0x3Eu || sc == 0x75u) { rk = 9u; }
            else if (sc == 0x46u || sc == 0x7Du) { rk = 10u; }
            else if (sc == 0x49u || sc == 0x71u) { rk = 11u; }
            else if (sc == 0x55u || sc == 0x79u) { rk = 15u; }
            else if (sc == 0x4Eu || sc == 0x7Bu) { rk = 16u; }
            else if (sc == 0x7Cu)                { rk = 17u; }
            else if (sc == 0x4Au)                { rk = 18u; }
            /* Standard COSMAC/HP-48 CHIP-8 1234 / QWER / ASDF / ZXCV matrix */
            else if (sc == 0x15u) { hex = 0x04u; } /* Q */
            else if (sc == 0x1Du) { hex = 0x05u; if (!brk) g_kb_nav_press |= 0x01u; } /* W */
            else if (sc == 0x24u) { hex = 0x06u; } /* E */
            else if (sc == 0x2Du) { hex = 0x0Du; } /* R */
            else if (sc == 0x1Cu) { hex = 0x07u; if (!brk) g_kb_nav_press |= 0x04u; } /* A */
            else if (sc == 0x1Bu) { hex = 0x08u; rk = 23u; if (!brk) g_kb_nav_press |= 0x02u; } /* S */
            else if (sc == 0x23u) { hex = 0x09u; if (!brk) g_kb_nav_press |= 0x08u; } /* D */
            else if (sc == 0x2Bu) { hex = 0x0Eu; } /* F */
            else if (sc == 0x1Au) { hex = 0x0Au; if (!brk) g_kb_nav_press |= 0x10u; } /* Z */
            else if (sc == 0x22u) { hex = 0x00u; } /* X */
            else if (sc == 0x21u) { hex = 0x0Bu; rk = 24u; } /* C */
            else if (sc == 0x2Au) { hex = 0x0Fu; } /* V */
            else if (sc == 0x29u) { hex = 0x05u; if (!brk) g_kb_nav_press |= 0x10u; } /* Space */
        }
        if (hex < 16u) {
            if (brk) g_kb_ch8_mask &= (uint16_t)~(1u << hex);
            else     g_kb_ch8_mask |= (uint16_t)(1u << hex);
        }
        if (rk) {
            if (brk) { if (g_kb_rpn_key == rk) g_kb_rpn_key = 0u; }
            else     { g_kb_rpn_key = rk; }
        }
    }
}

/* =========================================================================
 * SPI-RAM 160x208 4bpp Packed Framebuffer Helpers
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
static void fb_fill_rect(uint8_t x0, uint16_t y0, uint8_t w, uint8_t h, uint8_t col) {
    for (uint8_t dy = 0u; dy < h; dy++) {
        uint16_t yy = (uint16_t)(y0 + dy);
        if (yy >= COLECO_FB_H) break;
        UosSpiRead(0u, (uint16_t)(yy * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
        for (uint8_t dx = 0u; dx < w; dx++) fb_put_px(g_row_buf, (uint8_t)(x0 + dx), col);
        fb_write_row(yy, g_row_buf);
    }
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

/* =========================================================================
 * Authentic HP-48GX Faceplate (131x64 LCD + 5x6 Teal/Purple RPN Keypad)
 * ========================================================================= */
static void calc_draw_faceplate(void) {
    fb_fill_rows(0u, COLECO_FB_H, CC_BODY);
    fb_fill_rect(12u, 4u, 136u, 68u, CC_BEZEL);
    fb_fill_rect(14u, 6u, 132u, 64u, CC_LCD0);
    fb_fill_rows(73u, 1u, CC_TEAL);
    g_vk_dirty = 1u;
}

static void calc_draw_keypad(void) {
    fb_fill_rows(74u, 110u, CC_BODY);
    for (uint8_t r = 0u; r < 6u; r++) {
        uint16_t ky = (uint16_t)(76u + (uint16_t)r * 18u);
        for (uint8_t c = 0u; c < 5u; c++) {
            uint8_t idx = (uint8_t)(r * 5u + c);
            uint8_t kx = (uint8_t)(4u + c * 31u);
            uint8_t bg = pgm_read_byte(&k_vkeys[idx].bg);
            uint8_t fg = pgm_read_byte(&k_vkeys[idx].fg);
            uint8_t sel = (g_keypad_mode && c == g_vk_col && r == g_vk_row) ? 1u : 0u;
            uint8_t bdr = sel ? (g_vk_pressed ? CC_WHITE : CC_ORANGE) : CC_BLACK;
            uint8_t fill = (sel && g_vk_pressed) ? CC_ORANGE : bg;

            fb_fill_rect(kx, ky, 29u, 15u, bdr);
            fb_fill_rect((uint8_t)(kx + 1u), (uint16_t)(ky + 1u), 27u, 13u, fill);

            char lbl[5];
            for (uint8_t i = 0u; i < 5u; i++) lbl[i] = (char)pgm_read_byte(&k_vkeys[idx].lbl[i]);
            uint8_t len = (uint8_t)strlen(lbl);
            uint8_t tx = (uint8_t)(kx + 2u + ((4u - len) * 3u));
            fb_draw_text_row((uint16_t)(ky + 4u), tx, lbl, fg, fill, 0u, 0u);
        }
    }

    fb_fill_rows(184u, 24u, CC_BLACK);
    char st[27], mname[8];
    strcpy_P(mname, k_model_names[g_calc_model]);
    st[0] = '[';
    memcpy(st + 1, g_ch8_mode ? "CH-8" : (g_keypad_mode ? "KEYP" : "PLOT"), 4);
    st[5] = ']'; st[6] = ' ';
    memcpy(st + 7, mname, 7);
    memcpy(st + 14, " SL:MD ST:MN", 12);
    st[26] = 0;
    fb_draw_text_row(185u, 2u, st, g_ch8_mode ? CC_GREEN : CC_CYAN, CC_BLACK, 0u, 0u);
    g_vk_dirty = 0u;
}

/* =========================================================================
 * Coprocessor UART Transport (Pure Binary — Zero Legacy AT+COPROC Fallback)
 * ========================================================================= */
static uint8_t cp_next_seq(void) { g_seq++; if (!g_seq) g_seq = 1u; return g_seq; }
static void cp_put(void *ctx, uint8_t b) { (void)ctx; while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b; }

static uint8_t cp_uart_safe_now(uint8_t need_rx_only) {
    if (uos_spi_video_active) return 0u;
    if (!need_rx_only && sync_phase == 0u) return 0u;
    return 1u;
}
static void cp_wait_uart_safe(uint8_t need_rx_only) {
    uint16_t g = 0u;
    while (!cp_uart_safe_now(need_rx_only) && ++g < 6000u) {}
}
static uint8_t cp_wait_rsp(uint8_t expect_op, uint8_t seq) {
    ucp_avr_rx_reset(&g_rx);
    uint32_t to = 250000ul;
    while (to--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (ucp_avr_rx_feed(&g_rx, b)) {
                if (g_rx.hdr.opcode == expect_op && (seq == 0u || g_rx.hdr.seq == seq)) return 1u;
                if (g_rx.hdr.opcode == COPROC_RSP_ERROR) return 0u;
                ucp_avr_rx_reset(&g_rx);
            }
        }
    }
    return 0u;
}
static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_op) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, op, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(len & 0xFFu), (uint8_t)(len >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *p = (const uint8_t *)pl;
    for (uint16_t i = 0u; i < len; i++) cp_put(0, p[i]);
    if (expect_op == 0u) return 1u;
    return cp_wait_rsp(expect_op, seq);
}
static uint8_t cp_arena_upload_chunk(uint8_t slot, uint8_t buf_type, uint16_t offset,
                                     uint16_t total, const uint8_t *src, uint16_t len, uint8_t no_ack) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + len);
    coproc_cmd_arena_load_t al = { slot, buf_type, offset, total };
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
static uint8_t cp_arena_upload_pgm(uint8_t slot, uint8_t buf_type, uint16_t dst_off, uint16_t total,
                                   const uint8_t *src_p, uint16_t len) {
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
 * SD Mount, VM Upload & .CH8 / .SC8 Staging
 * ========================================================================= */
static uint8_t sd_mount_safe(void) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static uint8_t cp_upload_vm_and_font(void) {
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < HP48_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (HP48_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(HP48_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, off, HP48_VM_DATA_BYTES, g_io_buf, n, 0u)) return 0u;
    }
    if (!cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW, HP48_VM_DATA_INIT_OFF, HP48_VM_DATA_BYTES,
                             hp48_vm_data_init, HP48_VM_DATA_INIT_LEN)) return 0u;
    if (!cp_arena_upload_pgm(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u, HP48_VM_CODE_BYTES,
                             hp48_vm_code, HP48_VM_CODE_BYTES)) return 0u;
    if (!cp_arena_upload_pgm(SLOT_FONT, COPROC_BUF_RAW, 0u, (uint16_t)sizeof(font5x7),
                             (const uint8_t *)font5x7, (uint16_t)sizeof(font5x7))) return 0u;

    coproc_cmd_vm_config_t vc = { SLOT_VM_CODE, SLOT_VM_DATA, HP48_VM_ENTRY_main, HP48_VM_STACK_TOP, 0u };
    if (!cp_send_cmd(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc), COPROC_RSP_ACK)) return 0u;
    g_vm_need_reset_pc = 1u;
    return 1u;
}

static void restore_live_faceplate(void) {
    uhp48_video_set_palette(UHP48_PAL_CALC);
    calc_draw_faceplate();
    calc_draw_keypad();
}

static uint8_t cp_boot_mode(uint8_t boot_ch8) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;

    if (boot_ch8 && g_prog_in_spiram && g_prog_size > 0ul) {
        uint16_t rlen = (g_prog_size > UHP48_NET_ROM_MAX) ? (uint16_t)UHP48_NET_ROM_MAX : (uint16_t)g_prog_size;
        memset(g_io_buf, 0, 256u);
        for (uint16_t o = 0u; o < UHP48_NET_ROM_MAX; o += 256u) {
            uint16_t n = (UHP48_NET_ROM_MAX - o > 256u) ? 256u : (uint16_t)(UHP48_NET_ROM_MAX - o);
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(HP48_VM_ch8_mem + 0x200u + o),
                                       HP48_VM_DATA_BYTES, g_io_buf, n, 0u)) goto fail;
        }
        for (uint16_t o = 0u; o < rlen; o += 256u) {
            uint16_t n = (rlen - o > 256u) ? 256u : (uint16_t)(rlen - o);
            UosSpiRead(1u, o, g_io_buf, n);
            if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(HP48_VM_ch8_mem + 0x200u + o),
                                       HP48_VM_DATA_BYTES, g_io_buf, n, 0u)) goto fail;
        }
    }

    g_adpcm_state = 0u; g_adpcm_accum = 0x80u;
    g_ch8_mode = boot_ch8;
    g_keypad_mode = boot_ch8 ? 0u : 1u;
    g_pending_cmd_flags = boot_ch8 ? (2u | 4u) : (1u | 4u);
    g_scan_y = 0u;
    g_emu_running = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 1u;

fail:
    g_emu_running = 0u; /* CHIP-8 memory was partly rewritten: the old program can't be resumed */
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + SD Scanner & Loader (.CH8 / .SC8 / .C8 / .BIN)
 * ========================================================================= */
static uint32_t crc32_update(uint32_t crc, const uint8_t *buf, uint16_t len) {
    for (uint16_t i = 0u; i < len; i++) {
        crc ^= (uint32_t)buf[i];
        for (uint8_t b = 0u; b < 8u; b++)
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
    }
    return crc;
}
static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd_le32(const uint8_t *p) { return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16); }
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) { wr_le16(p, (uint16_t)(v & 0xFFFFu)); wr_le16(p + 2, (uint16_t)(v >> 16)); }

static uint8_t is_hp48_ext(const char *fn) {
    const char *d = strrchr(fn, '.');
    if (!d) return 0u;
    if (strcmp_P(d, PSTR(".CH8")) == 0 || strcmp_P(d, PSTR(".SC8")) == 0 ||
        strcmp_P(d, PSTR(".C8")) == 0  || strcmp_P(d, PSTR(".BIN")) == 0) return 1u;
    return 0u;
}

static void sd_scan_files(void) {
    g_sd_count = 0u; g_sd_sel = 0u;
    if (!g_sd_ok) return;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (g_sd_count < SD_MAX_FILES) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == 0) break;
            if (fno.fattrib & AM_DIR) continue;
            if (!is_hp48_ext(fno.fname)) continue;
            strncpy(g_sd_names[g_sd_count], fno.fname, 12u);
            g_sd_names[g_sd_count][12] = 0;
            g_sd_count++;
        }
    }
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

static uint8_t load_prog_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 4ul || fsize > UHP48_NET_ROM_MAX) return 0u;
    g_prog_size = fsize; g_prog_crc32 = fcrc; g_prog_in_spiram = 1u;
    strncpy(g_prog_name, fname, 12u); g_prog_name[12] = 0;
    return cp_boot_mode(1u);
}

static uint8_t sd_load_file(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_open(fname); spi_restore_fast();
    if (fr != FR_OK) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
    uint32_t fsz = g_fs.fsize;
    if (fsz < 4ul) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
    if (fsz > UHP48_NET_ROM_MAX) fsz = UHP48_NET_ROM_MAX;

    uint32_t done = 0ul, crc = 0xFFFFFFFFul;
    g_prog_in_spiram = 0u; /* SPI bank 1 no longer holds the loaded program */
    while (done < fsz) {
        UINT br = 0u;
        uint16_t want = (fsz - done > 256ul) ? 256u : (uint16_t)(fsz - done);
        fr = pf_read(g_io_buf, want, &br); spi_restore_fast();
        if (fr != FR_OK || br == 0u) { /* short read: never boot a truncated program */
            SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u;
        }
        UosSpiWrite(1u, (uint16_t)done, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        done += br;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return load_prog_from_spiram(done, crc ^ 0xFFFFFFFFul, fname);
}

/* =========================================================================
 * EmuNet Protocol Client (UMX Stream 0, Platform "hp48" + Party Lobby v2!)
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
    st.session_id = EMUNET_SID; st.port = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1; st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);
    uint8_t sbuf[sizeof(coproc_cmd_umx_io_t) + sizeof(coproc_umx_start_t)];
    coproc_cmd_umx_io_t shdr = { COPROC_UMX_OP_START, 0u, 0u, 0u };
    memcpy(sbuf, &shdr, sizeof(shdr)); memcpy(sbuf + sizeof(shdr), &st, sizeof(st));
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
    uint8_t hello[6] = { EN_C_HELLO, 4u, 'h', 'p', '4', '8' };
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
            memcpy(g_pub_names[g_pub_count], d + pos + 9u, 12u); g_pub_names[g_pub_count][12] = '\0';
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
    if (sz < 4ul || sz > UHP48_NET_ROM_MAX) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t req[8]; req[0] = EN_C_GET_ROM; req[1] = idx;
    fb_draw_text_row(136u, 8u, PSTR("DOWNLOADING .CH8... "), COL_CYAN, COL_BLACK, 1u, 1u);
    g_prog_in_spiram = 0u; /* SPI bank 1 no longer holds the loaded program */
    while (off < sz) {
        wr_le32(req + 2u, off); wr_le16(req + 6u, 192u);
        if (!emunet_send(req, sizeof(req))) return 0u;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_DATA, 180u, &d, &dl) || dl < 6u || d[1] != idx) return 0u;
        if (rd_le32(d + 2u) != off) return 0u;
        uint16_t clen = (uint16_t)(dl - 6u); if (clen == 0u) break;
        if ((uint32_t)clen > sz - off) clen = (uint16_t)(sz - off);
        crc = crc32_update(crc, d + 6u, clen);
        UosSpiWrite(1u, (uint16_t)off, d + 6u, clen);
        off += clen;
    }
    if (off != sz) return 0u;
    crc ^= 0xFFFFFFFFul;
    if (g_pub_crcs[idx] != 0ul && crc != g_pub_crcs[idx]) return 0u;
    return load_prog_from_spiram(sz, crc, g_pub_names[idx]);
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

/* Party Lobby v2 Callbacks */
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
    WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
    uint16_t j = ReadJoypad(0);
    if (g_kb_nav_press & 0x01u) j |= BTN_UP;
    if (g_kb_nav_press & 0x02u) j |= BTN_DOWN;
    if (g_kb_nav_press & 0x04u) j |= BTN_LEFT;
    if (g_kb_nav_press & 0x08u) j |= BTN_RIGHT;
    if (g_kb_nav_press & 0x10u) j |= BTN_A;
    g_kb_nav_press = 0u;
    return j;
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
    if (idx >= g_sd_count || !sd_load_file(g_sd_names[idx]) || !g_prog_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_fetch_pub(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (!emunet_download_public_rom(idx) || !g_prog_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_has_spi(uint32_t sz, uint32_t crc) {
    return (g_prog_in_spiram && g_prog_size == sz && g_prog_crc32 == crc) ? 1u : 0u;
}
static uint8_t ep_cb_boot_match(uint8_t seat, uint32_t sz, uint32_t crc, const char *nm) {
    if (!load_prog_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    g_net_role = seat; g_net_state = NET_PLAYING; net_reset_lockstep();
    g_in_browser = 0u; restore_live_faceplate();
    g_prev_joy0 = ReadJoypad(0); return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) {
    g_prog_in_spiram = 0u; /* party ROM transfer overwrites the staged program; boot_match re-validates */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    ep_cb_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    UHP48_NET_ROM_MAX,
    COL_BLACK, COL_BLUE, COL_BLUE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

/* =========================================================================
 * 3-Tab Browser UI ([SD] / [PUBLIC] / [NET2P] + HP-48GX/G/SX Switcher)
 * ========================================================================= */
static void draw_browser_ui(void) {
    uhp48_video_set_palette(UHP48_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 14u, COL_BLUE);
    char hdr[27], mname[8];
    strcpy_P(mname, k_model_names[g_calc_model]);
    memcpy(hdr, "UHP-48  ", 8);
    memcpy(hdr + 8, mname, 7);
    memcpy(hdr + 15, " CH8", 5);
    hdr[20] = 0;
    fb_draw_text_row(4u, 4u, hdr, COL_YELLOW, COL_BLUE, 0u, 0u);

    fb_fill_rows(15u, 11u, COL_DGRAY);
    fb_draw_text_row(17u, 4u,   PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(17u, 40u,  PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(17u, 102u, PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);

    if (g_menu_tab == TAB_SD) {
        uint8_t s0 = (g_sd_sel == 0u);
        fb_draw_text_row(30u, 4u, PSTR("> HP-48 RPN / PLOT / HEX"), s0 ? COL_YELLOW : COL_CYAN,
                         s0 ? COL_DGREEN : COL_BLACK, 1u, 1u);
        if (!g_sd_ok) {
            fb_draw_text_row(46u, 4u, PSTR("NO SD CARD DETECTED"), COL_RED, COL_BLACK, 1u, 0u);
        } else if (g_sd_count == 0u) {
            fb_draw_text_row(46u, 4u, PSTR("NO .CH8 / .SC8 FILES"), COL_LGRAY, COL_BLACK, 1u, 0u);
        } else {
            uint8_t top = (g_sd_sel > 12u) ? (uint8_t)(g_sd_sel - 12u) : 0u;
            for (uint8_t r = 0u; r < 12u && (uint8_t)(top + r) < g_sd_count; r++) {
                uint8_t idx = (uint8_t)(top + r);
                uint8_t sel = (g_sd_sel == (uint8_t)(idx + 1u));
                fb_draw_text_row((uint16_t)(40u + r * 10u), 8u, g_sd_names[idx],
                                 sel ? COL_YELLOW : COL_WHITE, sel ? COL_DGREEN : COL_BLACK, 0u, 1u);
            }
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (g_pub_count == 0u) {
            fb_draw_text_row(46u, 4u, g_net_conn ? PSTR("NO PUBLIC .CH8 GAMES") : PSTR("OFFLINE (Y:RETRY)"),
                             COL_LGRAY, COL_BLACK, 1u, 0u);
        } else {
            uint8_t top = (g_pub_sel > 12u) ? (uint8_t)(g_pub_sel - 12u) : 0u;
            for (uint8_t r = 0u; r < 13u && (uint8_t)(top + r) < g_pub_count; r++) {
                uint8_t idx = (uint8_t)(top + r);
                uint8_t sel = (g_pub_sel == idx);
                fb_draw_text_row((uint16_t)(30u + r * 10u), 8u, g_pub_names[idx],
                                 sel ? COL_YELLOW : COL_WHITE, sel ? COL_DGREEN : COL_BLACK, 0u, 1u);
            }
        }
    } else {
        fb_draw_text_row(30u, 4u, PSTR("X: HOST OPEN PARTY ROOM"), COL_GREEN, COL_BLACK, 1u, 1u);
        if (g_room_count == 0u) {
            fb_draw_text_row(46u, 4u, PSTR("NO OPEN ROOMS (Y:REFR)"), COL_LGRAY, COL_BLACK, 1u, 0u);
        } else {
            for (uint8_t i = 0u; i < g_room_count && i < 12u; i++) {
                uint8_t sel = (g_room_sel == i);
                fb_draw_text_row((uint16_t)(42u + i * 10u), 8u,
                                 g_room_names[i][0] ? g_room_names[i] : "OPEN PARTY",
                                 sel ? COL_YELLOW : COL_WHITE, sel ? COL_DGREEN : COL_BLACK, 0u, 1u);
            }
        }
    }

    fb_fill_rows(172u, 20u, COL_DGRAY);
    fb_draw_text_row(174u, 4u, PSTR("L/R:TAB  X:MODEL/PARTY"), COL_CYAN, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(183u, 4u, PSTR("A:LAUNCH  B/ST:RESUME"), COL_WHITE, COL_DGRAY, 1u, 0u);
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    draw_browser_ui();
    if (tab == TAB_PUBLIC && g_pub_count == 0u) {
        fb_draw_text_row(136u, 8u, PSTR("FETCHING PUBLIC...  "), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_public_list();
        draw_browser_ui();
    } else if (tab == TAB_NETPLAY) {
        fb_draw_text_row(136u, 8u, PSTR("FETCHING ROOMS...   "), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_rooms();
        draw_browser_ui();
    }
}

static void run_browser(void) {
    uint8_t saved_running = g_emu_running;
    g_in_browser = 1u;
    if (g_net_state == NET_PLAYING) emunet_leave_room();
    browser_enter_tab(g_menu_tab);
    g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        uint16_t j = ep_cb_step_joy();
        uint16_t pr = (uint16_t)(j & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j;

        if (pr & (BTN_SL | BTN_LEFT))  { browser_enter_tab((g_menu_tab == 0u) ? 2u : (uint8_t)(g_menu_tab - 1u)); continue; }
        if (pr & (BTN_SR | BTN_RIGHT)) { browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u)); continue; }

        if (g_menu_tab == TAB_SD) {
            if (pr & BTN_X) {
                g_calc_model = (uint8_t)((g_calc_model + 1u) % MODEL_COUNT);
                draw_browser_ui();
            } else if ((pr & BTN_UP) && g_sd_sel > 0u) {
                g_sd_sel--; draw_browser_ui();
            } else if ((pr & BTN_DOWN) && g_sd_sel < g_sd_count) {
                g_sd_sel++; draw_browser_ui();
            } else if (pr & BTN_Y) {
                (void)sd_mount_safe(); sd_scan_files(); draw_browser_ui();
            } else if (pr & BTN_A) {
                uint8_t ok = 0u;
                if (g_sd_sel == 0u) {
                    g_prog_in_spiram = 0u; g_prog_size = 0ul;
                    strcpy_P(g_prog_name, PSTR("HP-48GX RPN"));
                    ok = cp_boot_mode(0u);
                } else {
                    fb_draw_text_row(136u, 8u, PSTR("LOADING .CH8/.SC8.. "), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = sd_load_file(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) { g_in_browser = 0u; restore_live_faceplate(); g_prev_joy0 = ReadJoypad(0); return; }
                fb_draw_text_row(148u, 8u, PSTR("LOAD FAILED!        "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(40u); draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if (pr & BTN_X) {
                g_calc_model = (uint8_t)((g_calc_model + 1u) % MODEL_COUNT);
                draw_browser_ui();
            } else if ((pr & BTN_UP) && g_pub_count > 0u) {
                g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u);
                draw_browser_ui();
            } else if ((pr & BTN_DOWN) && g_pub_count > 0u) {
                g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count);
                draw_browser_ui();
            } else if (pr & BTN_Y) {
                g_net_conn = 0u; g_pub_count = 0u; browser_enter_tab(TAB_PUBLIC);
            } else if ((pr & BTN_A) && g_pub_count > 0u) {
                if (emunet_download_public_rom(g_pub_sel)) {
                    g_in_browser = 0u; restore_live_faceplate(); g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(148u, 8u, PSTR("DOWNLOAD FAILED!    "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(40u); draw_browser_ui();
            }
        } else {
            if ((pr & BTN_UP) && g_room_count > 0u) {
                g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u);
                draw_browser_ui();
            } else if ((pr & BTN_DOWN) && g_room_count > 0u) {
                g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count);
                draw_browser_ui();
            } else if (pr & BTN_Y) {
                browser_enter_tab(TAB_NETPLAY);
            } else if (pr & BTN_X) {
                if (emunet_party_create(&g_ep_ops)) { g_in_browser = 0u; return; }
                browser_enter_tab(TAB_NETPLAY);
            } else if ((pr & BTN_A) && g_room_count > 0u) {
                if (emunet_party_join(&g_ep_ops, g_room_ids[g_room_sel])) { g_in_browser = 0u; return; }
                fb_draw_text_row(148u, 8u, PSTR("JOIN FAILED!        "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(40u); browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pr & (BTN_B | BTN_START)) && saved_running && g_emu_running) {
            g_emu_running = 1u; g_in_browser = 0u;
            restore_live_faceplate();
            g_pending_cmd_flags |= 4u;
            g_scan_y = 0u; g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

/* =========================================================================
 * Input Encoding, 64-Line Dirty-RLE LCD Pump & Coproc Boot
 * ========================================================================= */
static void build_host_in(uint16_t p1_j, uint16_t p2_j, uint8_t p2_en, uint8_t hi[16]) {
    memset(hi, 0, 16u);
    hi[0] = g_pending_cmd_flags;
    g_pending_cmd_flags = 0u;
    hi[1] = g_calc_model;

    uint16_t ch8k = (g_net_state == NET_PLAYING) ? 0u : g_kb_ch8_mask;
    uint8_t rk = (g_net_state == NET_PLAYING) ? 0u : g_kb_rpn_key;
    uint8_t p1 = 0xFFu;

    if (g_keypad_mode) {
        uint8_t idx = (uint8_t)(g_vk_row * 5u + g_vk_col);
        uint8_t pressed = (p1_j & (BTN_A | BTN_B)) ? 1u : 0u;
        if (pressed != g_vk_pressed) { g_vk_pressed = pressed; g_vk_dirty = 1u; }
        if (pressed) {
            rk = pgm_read_byte(&k_vkeys[idx].rpn_code);
            uint8_t hx = pgm_read_byte(&k_vkeys[idx].ch8_hex);
            if (hx < 16u) ch8k |= (uint16_t)(1u << hx);
        }
        if (p1_j & BTN_Y)  rk = 13u; /* ENTER */
        if (p1_j & BTN_X)  rk = 31u; /* PLOT */
        if (p1_j & BTN_SL) rk = 30u; /* RPN */
        if (p1_j & BTN_SR) rk = 32u; /* HEX */
    } else {
        if (p1_j & BTN_DOWN)  { p1 &= (uint8_t)~(1u << 0); ch8k |= (1u << 8); }
        if (p1_j & BTN_LEFT)  { p1 &= (uint8_t)~(1u << 1); ch8k |= (1u << 4); }
        if (p1_j & BTN_RIGHT) { p1 &= (uint8_t)~(1u << 2); ch8k |= (1u << 6); }
        if (p1_j & BTN_UP)    { p1 &= (uint8_t)~(1u << 3); ch8k |= (1u << 2); }
        if (p1_j & BTN_A)     { p1 &= (uint8_t)~(1u << 4); ch8k |= (1u << 5); }
        if (p1_j & BTN_B)     { p1 &= (uint8_t)~(1u << 5); ch8k |= (1u << 0); }
        if (p1_j & BTN_X)     { p1 &= (uint8_t)~(1u << 6); ch8k |= (1u << 1); }
        if (p1_j & BTN_Y)     { p1 &= (uint8_t)~(1u << 7); ch8k |= (1u << 3); }
    }

    if (p2_en) {
        uint8_t p2 = 0x7Fu;
        if (p2_j & BTN_DOWN)  { p2 &= (uint8_t)~(1u << 0); ch8k |= (1u << 0xD); }
        if (p2_j & BTN_LEFT)  { p2 &= (uint8_t)~(1u << 1); ch8k |= (1u << 0x7); }
        if (p2_j & BTN_RIGHT) { p2 &= (uint8_t)~(1u << 2); ch8k |= (1u << 0x9); }
        if (p2_j & BTN_UP)    { p2 &= (uint8_t)~(1u << 3); ch8k |= (1u << 0xC); }
        if (p2_j & BTN_A)     { p2 &= (uint8_t)~(1u << 4); ch8k |= (1u << 0xE); }
        if (p2_j & BTN_B)     { p2 &= (uint8_t)~(1u << 5); ch8k |= (1u << 0xF); }
        hi[6] = p2;
    } else {
        hi[6] = 0xFFu;
    }

    hi[2] = (uint8_t)(ch8k & 0xFFu);
    hi[3] = (uint8_t)(ch8k >> 8);
    hi[4] = rk;
    hi[5] = p1;
    hi[7] = 20u; /* 20 CHIP-8 ops/frame = 1,200 Hz */
}

static void hp48_pull_lcd_strips(void) {
    uint16_t scanned = 0u, off_y = g_scan_y;
    for (uint8_t sent = 0u; sent < 16u && scanned < UHP48_LCD_LINES; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (off_y >= UHP48_LCD_LINES) off_y = 0u;
        uint16_t want = (uint16_t)(UHP48_LCD_LINES - off_y);
        if (want > 32u) want = 32u;
        if (want > (uint16_t)(UHP48_LCD_LINES - scanned)) want = (uint16_t)(UHP48_LCD_LINES - scanned);

        coproc_cmd_fb_read_lines_t req = {
            (uint16_t)(UHP48_LCD_Y0 + off_y), want,
            COPROC_FB_PACK_DIRTY_RLE, COPROC_FB_READ_CAP256(1u)
        };
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length, mbytes = (uint16_t)((want + 7u) >> 3);
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + mbytes);
        if (plen < pos) { off_y = (uint16_t)(off_y + want); scanned = (uint16_t)(scanned + want); continue; }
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
            uint16_t dy = (uint16_t)(UHP48_LCD_Y0 + off_y + i);
            /* Write ONLY active 132px LCD glass bytes (x = 14..145 -> bytes 7..72) */
            UosSpiWrite(0u, (uint16_t)(dy * COLECO_FB_STRIDE + 7u), g_row_buf + 7u, 66u);
        }
        if (lc == 0u) lc = 1u;
        off_y = (uint16_t)(off_y + lc); if (off_y >= UHP48_LCD_LINES) off_y = 0u;
        scanned = (uint16_t)(scanned + lc);
    }
    g_scan_y = (uint8_t)off_y;
}

static uint8_t uhp48_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UHP48_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br; SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u;
    }

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width = COLECO_FB_W; fc.height = COLECO_GAME_H;
    fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u;
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u;
    ac.out_rate   = 15734ul;
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    ac.filt_mode  = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha   = 210u;
    ac.hp_alpha   = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;

    if (!cp_upload_vm_and_font()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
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

    uhp48_video_set_palette(UHP48_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLUE);
    fb_draw_text_row(30u, 14u, PSTR("UHP-48 RPN + CHIP-8"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_draw_text_row(46u, 8u,  PSTR("HP-48GX / 48G / SCHIP"), COL_CYAN, COL_BLUE, 1u, 1u);
    fb_draw_text_row(64u, 14u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLUE, 1u, 1u);

    (void)sd_mount_safe();
    sd_scan_files();
    fb_draw_text_row(80u, 14u, g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLUE, 1u, 1u);

    if (!uhp48_coproc_init()) {
        char err[24]; strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u)); err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(100u, 14u, err, COL_RED, COL_BLUE, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    cp_boot_mode(0u);
    restore_live_faceplate();
    g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0), j1 = ReadJoypad(1);
        uint16_t e0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if ((e0 & BTN_START) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            if (g_net_state == NET_PLAYING) {
                uhp48_video_set_palette(UHP48_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { restore_live_faceplate(); g_pending_cmd_flags |= 4u; continue; }
                if (act == EP_PAUSE_LOBBY) {
                    g_net_state = NET_LOBBY; g_in_browser = 1u;
                    if (!emunet_party_resume(&g_ep_ops)) run_browser();
                    continue;
                }
            }
            run_browser();
            continue;
        }

        if (e0 & BTN_SELECT) {
            g_keypad_mode ^= 1u;
            g_vk_pressed = 0u;
            g_vk_dirty = 1u;
        }

        if (g_keypad_mode) {
            if (e0 & BTN_LEFT)  { g_vk_col = (g_vk_col == 0u) ? 4u : (uint8_t)(g_vk_col - 1u); g_vk_dirty = 1u; }
            if (e0 & BTN_RIGHT) { g_vk_col = (uint8_t)((g_vk_col + 1u) % 5u); g_vk_dirty = 1u; }
            if (e0 & BTN_UP)    { g_vk_row = (g_vk_row == 0u) ? 5u : (uint8_t)(g_vk_row - 1u); g_vk_dirty = 1u; }
            if (e0 & BTN_DOWN)  { g_vk_row = (uint8_t)((g_vk_row + 1u) % 6u); g_vk_dirty = 1u; }
        }

        uint16_t p1_j = j0, p2_j = j1;
        uint8_t p2_en = (j1 != 0u) ? 1u : 0u;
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
                            g_net_state = NET_LOBBY; g_in_browser = 1u; uhp48_video_set_palette(UHP48_PAL_MENU);
                            if (!emunet_party_resume(&g_ep_ops)) run_browser();
                            goto next_frame;
                        }
                        if (d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); run_browser(); goto next_frame; }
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
                    if ((cj & BTN_START) && !(g_prev_joy0 & BTN_START)) { g_prev_joy0 = cj; run_browser(); goto next_frame; }
                    g_prev_joy0 = cj;
                    if (++resend_cnt >= 15u) {
                        resend_cnt = 0u; uint8_t rp[5]; rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step); wr_le16(rp + 3u, g_net_accum_j);
                        (void)emunet_send(rp, sizeof(rp));
                    }
                    if (++wait_frames >= 600u) { emunet_leave_room(); run_browser(); goto next_frame; }
                }
                g_net_p1_j = g_net_ring[slot].p1; g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u; g_net_exec_step++;
                uint8_t pkt[5]; pkt[0] = EN_C_INPUT;
                wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt)); g_net_accum_j = 0u;
            }
            g_net_subframe = (uint8_t)((g_net_subframe + 1u) % NET_STEP_FRAMES);
            p1_j = g_net_p1_j; p2_j = g_net_p2_j; p2_en = 1u;
        }

        /* Single zero-round-trip COPROC_CMD_VM_STEP with inline 16B host_in! */
        uint8_t vbuf[sizeof(coproc_cmd_vm_step_t) + 16u];
        coproc_cmd_vm_step_t vst;
        memset(&vst, 0, sizeof(vst));
        vst.fuel_limit = 65535u;
        vst.in_offset  = HP48_VM_host_in;
        vst.in_bytes   = 16u;
        vst.out_offset = HP48_VM_host_status;
        vst.out_bytes  = 4u;
        vst.reset_pc   = g_vm_need_reset_pc;
        g_vm_need_reset_pc = 0u;
        memcpy(vbuf, &vst, sizeof(vst));
        build_host_in(p1_j, p2_j, p2_en, vbuf + sizeof(vst));
        if (cp_send_cmd(COPROC_CMD_VM_STEP, vbuf, (uint16_t)sizeof(vbuf), COPROC_RSP_VM_RESULT)) {
            if (g_rx.hdr.length >= sizeof(coproc_rsp_vm_result_t) + 1u) {
                uint8_t new_ch8 = ucp_avr_rx_payload(&g_rx)[sizeof(coproc_rsp_vm_result_t)];
                if (new_ch8 != g_ch8_mode) { g_ch8_mode = new_ch8; g_vk_dirty = 1u; }
            }
        }

        hp48_pull_lcd_strips();
        if (g_vk_dirty) calc_draw_keypad();
next_frame:;
    }
    return 0;
}
