/*
 * UG850 — Sharp PC-G850V / PC-G850VS / PC-G850S Native 8 MHz Z80 Pocket Computer Emulator
 *         for Uzebox + UzeNet Coprocessor
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Native Zilog Z80 @ 8.0 MHz (COPROC_CPU_Z80, 133,333 T-states/frame @ 60 Hz)
 *   - Authentic 144x48 Sharp SED1560-compatible STN LCD @ x=8..151, y=8..55
 *   - Built-in Clean-Room 4 KiB Open Z80 Pocket OS:
 *       * RUN:   16-Bit Scientific Calculator
 *       * MON:   Live Z80 Machine-Code Hex Memory Monitor (Up/Down/NXT scroll!)
 *       * GRAPH: 144x48 Native Z80 Curve Plotter
 *       * Optional Real Sharp G850V.ROM support via SD or EmuNet sys/!
 *   - 3 Bundled Native Z80 .G85 Arcade Games (SHMUP850, TETRS850, PONG850 [NET2P])
 *   - Interactive Sharp PC-G850V Virtual Keypad + Full PS/2 Keyboard + Game Pad Mode
 *   - 3-Tab [SD] / [PUBLIC] / [NET2P] Party Lobby v2 (platform "g850")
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
#include "g850_io_vm_gen.h"
#include "g850_os_gen.h"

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

const char g_uzromid_banner[] PROGMEM __attribute__((used)) = "UZROMID1UG850001";

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern volatile unsigned char uos_spi_video_request;
extern volatile unsigned char uos_spi_video_active;

#define UG850_FRAME_CYC       133333ul /* Native Z80 @ 8.0 MHz / 60 Hz */
#define UG850_RX_CAP          640u
#define UG850_LCD_Y0          8u
#define UG850_LCD_LINES       48u      /* Authentic 144x48 Sharp LCD! */

#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_RAM              2u
#define UG850_RAM_BYTES       16384u
#define UG850_FLASH_OS        0x000000ul
#define UG850_FLASH_SCRATCH_SZ 65536ul  /* 64 KiB: Open OS or real PC-G850 ROM */
static uint32_t g_flash_base    = 0ul;
static uint16_t g_flash_base_pg = 0u;
#define UG850_NET_ROM_MAX     16000ul

#define MODEL_G850V           0u
#define MODEL_G850VS          1u
#define MODEL_G850S           2u
#define MODEL_COUNT           3u

/* Palette indices for UG850_PAL_CALC */
#define CC_BLACK              0u
#define CC_BODY               1u
#define CC_DARKKEY            2u
#define CC_WHITE              3u
#define CC_SILVER             4u
#define CC_YELLOW             5u
#define CC_ORANGE             6u
#define CC_RED                7u
#define CC_BLUE               8u
#define CC_BEZEL              9u
#define CC_CYAN               10u
#define CC_GREEN              11u
#define CC_LCD0               12u

/* Palette indices for UG850_PAL_MENU */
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

/* Sharp PC-G850V Interactive 5x6 Keypad (scan codes 1..26 -> Sharp 7x8 matrix!) */
typedef struct {
    char    lbl[5];
    uint8_t scode; /* 1..56 -> grp=(code-1)/8, bit=(code-1)%8 */
    uint8_t bg;
    uint8_t fg;
} g850_vkey_t;

static const g850_vkey_t k_vkeys[30] PROGMEM = {
    /* Row 0: Sharp PC-G850V Mode Bar */
    { "RUN",   1u, CC_BLUE,    CC_WHITE },
    { "MON",   2u, CC_GREEN,   CC_BLACK },
    { "GRP",   3u, CC_ORANGE,  CC_BLACK },
    { "NXT",   4u, CC_BLUE,    CC_WHITE },
    { "CLR",   5u, CC_RED,     CC_WHITE },
    /* Row 1: Address / Monitor Nav */
    { "UP",   25u, CC_DARKKEY, CC_WHITE },
    { "DN",   26u, CC_DARKKEY, CC_WHITE },
    { "ASM",   2u, CC_GREEN,   CC_BLACK },
    { "CURV",  4u, CC_ORANGE,  CC_BLACK },
    { "BRK",   5u, CC_RED,     CC_WHITE },
    /* Row 2: 7 8 9 / * */
    { "7",    17u, CC_SILVER,  CC_BLACK },
    { "8",    18u, CC_SILVER,  CC_BLACK },
    { "9",    19u, CC_SILVER,  CC_BLACK },
    { "/",    23u, CC_BLUE,    CC_WHITE },
    { "*",    22u, CC_BLUE,    CC_WHITE },
    /* Row 3: 4 5 6 - + */
    { "4",    14u, CC_SILVER,  CC_BLACK },
    { "5",    15u, CC_SILVER,  CC_BLACK },
    { "6",    16u, CC_SILVER,  CC_BLACK },
    { "-",    21u, CC_BLUE,    CC_WHITE },
    { "+",    20u, CC_BLUE,    CC_WHITE },
    /* Row 4: 1 2 3 0 ENT */
    { "1",    11u, CC_SILVER,  CC_BLACK },
    { "2",    12u, CC_SILVER,  CC_BLACK },
    { "3",    13u, CC_SILVER,  CC_BLACK },
    { "0",    10u, CC_SILVER,  CC_BLACK },
    { "ENT",  24u, CC_YELLOW,  CC_BLACK },
    /* Row 5: Quick Macros */
    { "CALC",  1u, CC_DARKKEY, CC_WHITE },
    { "HEX",   2u, CC_DARKKEY, CC_WHITE },
    { "PLOT",  3u, CC_DARKKEY, CC_WHITE },
    { "+16",   4u, CC_DARKKEY, CC_WHITE },
    { "RET",  24u, CC_BLUE,    CC_WHITE },
};

static const char k_model_names[MODEL_COUNT][8] PROGMEM = {
    "PCG850V", "G850VS ", "PCG850S"
};

static uint8_t  g_rx_buf[UG850_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t  g_row_buf[COLECO_FB_STRIDE];
static uint8_t  g_io_buf[256];
static uint8_t  g_seq = 0u;

static uint8_t  g_cp_ready = 0u;
static uint8_t  g_apu_ready = 0u;
static uint8_t  g_emu_running = 0u;
static uint8_t  g_machine_lost = 0u; /* a failed load tore down the old machine: no resume */
static uint8_t  g_force_pending = 0u; /* sticky host_in[7] bit0 force-redraw until a CPU_STEP carries it */
static uint8_t  g_init_err = 0u;
static uint8_t  g_scan_y = 0u;
static uint16_t g_prev_joy0 = 0u;
static uint8_t  g_calc_model = MODEL_G850V;
static uint8_t  g_keypad_mode = 1u;
static uint8_t  g_vk_col = 1u, g_vk_row = 0u; /* Highlight MON */
static uint8_t  g_vk_pressed = 0u;
static uint8_t  g_vk_dirty = 1u;
static uint8_t  g_real_rom = 0u;
static uint16_t g_rom_pages = 8u;
static uint8_t  g_prog_in_spiram = 0u;
static uint32_t g_prog_size = 0ul;
static uint32_t g_prog_crc32 = 0ul;
static char     g_prog_name[13] = "PC-G850V OS";
static uint8_t  g_in_browser = 0u;

static FATFS    g_fs;
static uint8_t  g_sd_ok = 0u;
static uint8_t  g_sd_count = 0u;
static uint8_t  g_sd_sel = 0u;
static char     g_sd_names[SD_MAX_FILES][13];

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

static uint8_t  g_kb_ext = 0u, g_kb_brk = 0u;
static uint8_t  g_kb_mat[7];
static uint8_t  g_kb_p1 = 0xFFu;
static uint8_t  g_kb_nav_press = 0u;
static uint8_t  g_kb_menu_req = 0u;

static void kb_init(void) {
    g_kb_ext = 0u; g_kb_brk = 0u; memset(g_kb_mat, 0, sizeof(g_kb_mat));
    g_kb_p1 = 0xFFu; g_kb_nav_press = 0u; g_kb_menu_req = 0u;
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

        uint8_t code = 0u, p1b = 0xFFu;
        if (ext) {
            if (sc == 0x72u)      { code = 26u; p1b = 0u; if (!brk) g_kb_nav_press |= 0x02u; }
            else if (sc == 0x6Bu) { p1b = 1u; if (!brk) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x74u) { p1b = 2u; if (!brk) g_kb_nav_press |= 0x08u; }
            else if (sc == 0x75u) { code = 25u; p1b = 3u; if (!brk) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x5Au) { code = 24u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x4Au) { code = 23u; }
        } else {
            if (sc == 0x0Du || sc == 0x07u) { if (!brk) g_kb_menu_req = 1u; continue; }
            if (sc == 0x5Au)      { code = 24u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x76u) { code = 5u; }
            else if (sc == 0x05u) { code = 1u; } /* F1 RUN */
            else if (sc == 0x06u) { code = 2u; } /* F2 MON */
            else if (sc == 0x04u) { code = 3u; } /* F3 GRP */
            else if (sc == 0x0Cu) { code = 4u; } /* F4 NXT */
            else if (sc == 0x45u || sc == 0x70u) { code = 10u; }
            else if (sc == 0x16u || sc == 0x69u) { code = 11u; }
            else if (sc == 0x1Eu || sc == 0x72u) { code = 12u; }
            else if (sc == 0x26u || sc == 0x7Au) { code = 13u; }
            else if (sc == 0x25u || sc == 0x6Bu) { code = 14u; }
            else if (sc == 0x2Eu || sc == 0x73u) { code = 15u; }
            else if (sc == 0x36u || sc == 0x74u) { code = 16u; }
            else if (sc == 0x3Du || sc == 0x6Cu) { code = 17u; }
            else if (sc == 0x3Eu || sc == 0x75u) { code = 18u; }
            else if (sc == 0x46u || sc == 0x7Du) { code = 19u; }
            else if (sc == 0x55u || sc == 0x79u) { code = 20u; }
            else if (sc == 0x4Eu || sc == 0x7Bu) { code = 21u; }
            else if (sc == 0x7Cu)                { code = 22u; }
            else if (sc == 0x4Au)                { code = 23u; }
            else if (sc == 0x1Au || sc == 0x29u) { p1b = 4u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x22u)                { p1b = 5u; }
            else if (sc == 0x1Du)                { p1b = 3u; if (!brk) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x1Bu)                { p1b = 0u; if (!brk) g_kb_nav_press |= 0x02u; }
            else if (sc == 0x1Cu)                { p1b = 1u; if (!brk) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x23u)                { p1b = 2u; if (!brk) g_kb_nav_press |= 0x08u; }
        }
        if (code >= 1u && code <= 56u) {
            uint8_t g = (uint8_t)((code - 1u) >> 3), b = (uint8_t)((code - 1u) & 7u);
            if (brk) g_kb_mat[g] &= (uint8_t)~(1u << b);
            else     g_kb_mat[g] |= (uint8_t)(1u << b);
        }
        if (p1b < 8u) {
            if (brk) g_kb_p1 |= (uint8_t)(1u << p1b);
            else     g_kb_p1 &= (uint8_t)~(1u << p1b);
        }
    }
}

/* SPI-RAM 160x208 4bpp helpers */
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

/* Sharp PC-G850V Faceplate (144x48 Wide LCD + 5x6 Pocket Computer Keypad) */
static void calc_draw_faceplate(void) {
    fb_fill_rows(0u, COLECO_FB_H, CC_BODY);
    fb_fill_rect(6u, 6u, 148u, 52u, CC_BEZEL);
    fb_fill_rect(8u, 8u, 144u, 48u, CC_LCD0);
    fb_draw_text_row(61u, 10u, PSTR("SHARP PC-G850V  Z80"), CC_SILVER, CC_BODY, 1u, 0u);
    fb_fill_rows(70u, 1u, CC_GREEN);
    g_vk_dirty = 1u;
}
static void calc_draw_keypad(void) {
    fb_fill_rows(72u, 112u, CC_BODY);
    for (uint8_t r = 0u; r < 6u; r++) {
        uint16_t ky = (uint16_t)(74u + (uint16_t)r * 18u);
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
    char st[27], mname[8]; strcpy_P(mname, k_model_names[g_calc_model]);
    st[0] = '['; memcpy(st + 1, g_keypad_mode ? "KEYP" : "GAME", 4);
    st[5] = ']'; st[6] = ' '; memcpy(st + 7, mname, 7); memcpy(st + 14, " SL:MD ST:MN", 12); st[26] = 0;
    fb_draw_text_row(185u, 2u, st, g_keypad_mode ? CC_CYAN : CC_GREEN, CC_BLACK, 0u, 0u);
    g_vk_dirty = 0u;
}

/* Pure Binary Coprocessor Transport */
static uint8_t cp_next_seq(void) { g_seq++; if (!g_seq) g_seq = 1u; return g_seq; }
static void cp_put(void *ctx, uint8_t b) { (void)ctx; while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b; }
static uint8_t cp_uart_safe_now(uint8_t need_rx_only) {
    if (uos_spi_video_active) return 0u;
    if (!need_rx_only && sync_phase == 0u) return 0u;
    return 1u;
}
static void cp_wait_uart_safe(uint8_t need_rx_only) {
    uint16_t g = 0u; while (!cp_uart_safe_now(need_rx_only) && ++g < 6000u) {}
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
static uint8_t cp_flash_open_scratch(void) {
    coproc_cmd_flash_slot_t fs;
    memset(&fs, 0, sizeof(fs));
    fs.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(fs.tag, PSTR("UG850SR0"), 8u);
    fs.byte_len = UG850_FLASH_SCRATCH_SZ;
    fs.crc32    = 0x08505CA7ul;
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
    coproc_cmd_flash_write_t fw = { g_flash_base + flash_off, len, 0u };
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
static uint8_t cp_arena_upload_pgm(uint8_t slot, uint8_t buf_type, uint16_t dst_off, uint16_t total,
                                   const uint8_t *src_p, uint16_t len) {
    for (uint16_t off = 0u; off < len; off += 256u) {
        uint16_t n = (len - off > 256u) ? 256u : (uint16_t)(len - off);
        for (uint16_t i = 0u; i < n; i++) g_io_buf[i] = pgm_read_byte(src_p + off + i);
        if (!cp_arena_upload_chunk(slot, buf_type, (uint16_t)(dst_off + off), total, g_io_buf, n, 0u)) return 0u;
    }
    return 1u;
}

/* Buffered HSync Audio */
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

static uint8_t sd_mount_safe(void) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_sd_ok = (fr == FR_OK) ? 1u : 0u; return g_sd_ok;
}

static uint8_t cp_upload_open_os_flash(void) {
    for (uint16_t o = 0u; o < G850_OPEN_OS_SIZE; o += 256u) {
        for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = pgm_read_byte(g850_open_os + o + i);
        if (!cp_flash_write_chunk(UG850_FLASH_OS + o, g_io_buf, 256u)) return 0u;
    }
    g_real_rom = 0u; g_rom_pages = 1u;
    return 1u;
}

static uint8_t cp_upload_vm_and_os(void) {
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < G850_IO_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (G850_IO_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(G850_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, off, G850_IO_VM_DATA_BYTES, g_io_buf, n, 0u)) return 0u;
    }
    if (!cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW, G850_IO_VM_DATA_INIT_OFF, G850_IO_VM_DATA_BYTES,
                             g850_io_vm_data_init, G850_IO_VM_DATA_INIT_LEN)) return 0u;
    if (!cp_arena_upload_pgm(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u, G850_IO_VM_CODE_BYTES,
                             g850_io_vm_code, G850_IO_VM_CODE_BYTES)) return 0u;
    for (uint16_t off = 0u; off < UG850_RAM_BYTES; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, off, UG850_RAM_BYTES, g_io_buf, 256u, 0u)) return 0u;
    }
    return cp_upload_open_os_flash();
}

static void restore_live_faceplate(void) {
    g_force_pending = 1u; /* AVR faceplate was repainted: VM must resend every LCD strip */
    ug850_video_set_palette(UG850_PAL_CALC);
    calc_draw_faceplate();
    calc_draw_keypad();
}

static uint8_t cp_stage_spiram_program_to_ram(void) {
    if (!g_prog_in_spiram || g_prog_size < 4ul) return 0u;
    UosSpiRead(1u, 0u, g_io_buf, 4u);
    uint16_t dst_off = 0x00FEu;
    uint16_t rlen = (g_prog_size > 15800ul) ? 15800u : (uint16_t)g_prog_size;
    if (g_io_buf[0] != 'G' || g_io_buf[1] != '8') {
        static const uint8_t mg[2] = { 'G', '8' };
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, 0x00FEu, UG850_RAM_BYTES, mg, 2u, 0u)) return 0u;
        dst_off = 0x0100u;
    }
    for (uint16_t o = 0u; o < rlen; o += 256u) {
        uint16_t n = (rlen - o > 256u) ? 256u : (uint16_t)(rlen - o);
        UosSpiRead(1u, o, g_io_buf, n);
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, (uint16_t)(dst_off + o),
                                   UG850_RAM_BYTES, g_io_buf, n, 0u)) return 0u;
    }
    return 1u;
}

static uint8_t cp_reset_g850_cpu(uint8_t load_prog) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;

    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < UG850_RAM_BYTES; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, off, UG850_RAM_BYTES, g_io_buf, 256u, 0u)) goto fail;
    }
    for (uint16_t off = 0u; off < 4096u; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(G850_IO_VM_g850_vram_page + off),
                                   G850_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto fail;
    }
    if (load_prog && g_prog_in_spiram) {
        if (!cp_stage_spiram_program_to_ram()) goto fail;
    }

    uint8_t hi[16]; memset(hi, 0, sizeof(hi));
    hi[7] = (uint8_t)(1u | (g_real_rom ? 4u : 0u));
    hi[8] = 0xFFu; hi[9] = 0xFFu; hi[10] = g_calc_model;
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, G850_IO_VM_host_in,
                               G850_IO_VM_DATA_BYTES, hi, 16u, 0u)) goto fail;

    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 8u; p++) {
            mm.r[p].kind = COPROC_MAP_FLASH_RO;
            mm.r[p].slot_off = (uint16_t)(g_flash_base_pg + (p % g_rom_pages));
        }
        for (uint8_t p = 8u; p < 12u; p++) {
            mm.r[p].kind = COPROC_MAP_ARENA_RW; mm.r[p].slot_id = SLOT_RAM; mm.r[p].slot_off = (uint16_t)((p - 8u) * 4096u);
        }
        for (uint8_t p = 12u; p < 15u; p++) {
            mm.r[p].kind = COPROC_MAP_ARENA_RW; mm.r[p].slot_id = SLOT_RAM; mm.r[p].slot_off = (uint16_t)((p - 12u) * 4096u);
        }
        mm.r[15].kind = COPROC_MAP_ARENA_RW; mm.r[15].slot_id = SLOT_VM_DATA; mm.r[15].slot_off = G850_IO_VM_g850_vram_page;
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) goto fail;
    }

    {
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_Z80, SLOT_RAM, 0x0000u, 0xBFE0u, COPROC_CPU_CFG_RESET };
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) goto fail;
    }

    {
        coproc_cmd_cpu_io_hook_t ih; memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_Z80_IO | COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x0000u; ih.io_hi = 0x00FFu;
        ih.code_slot  = SLOT_VM_CODE; ih.data_slot = SLOT_VM_DATA;
        ih.mbox_off   = G850_IO_VM_io_mbox; ih.entry_pc = G850_IO_VM_ENTRY_main;
        ih.stack_top  = G850_IO_VM_STACK_TOP; ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) goto fail;
    }

    g_adpcm_state = 0u; g_adpcm_accum = 0x80u;
    g_keypad_mode = load_prog ? 0u : 1u;
    g_scan_y = 0u; g_emu_running = 1u; g_machine_lost = 0u; g_force_pending = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 1u;
fail:
    /* RAM was wiped first: the old machine is gone, so it must not be resumed or hosted */
    g_emu_running = 0u; g_machine_lost = 1u;
    g_prog_in_spiram = 0u; g_prog_size = 0ul; g_prog_crc32 = 0ul;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

static void cp_remap_real_rom_bank(uint8_t bank_val) {
    if (!g_real_rom || g_rom_pages <= 8u) return;
    uint16_t max_banks = (uint16_t)(g_rom_pages >> 2);
    if (max_banks == 0u) max_banks = 1u;
    uint16_t b = (uint16_t)((bank_val & 0x3Fu) % max_banks);
    struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[4]; } mm;
    memset(&mm, 0, sizeof(mm));
    mm.h.enabled = 1u; mm.h.first_page = 4u; mm.h.page_count = 4u;
    for (uint8_t i = 0u; i < 4u; i++) {
        mm.r[i].kind = COPROC_MAP_FLASH_RO;
        mm.r[i].slot_off = (uint16_t)(g_flash_base_pg + b * 4u + i);
    }
    (void)cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK);
}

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

static uint8_t is_g850_ext(const char *fn) {
    const char *d = strrchr(fn, '.');
    if (!d) return 0u;
    if (strcmp_P(d, PSTR(".G85")) == 0 || strcmp_P(d, PSTR(".BIN")) == 0 ||
        strcmp_P(d, PSTR(".ROM")) == 0) return 1u;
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
            if (!is_g850_ext(fno.fname)) continue;
            strncpy(g_sd_names[g_sd_count], fno.fname, 12u); g_sd_names[g_sd_count][12] = 0;
            g_sd_count++;
        }
    }
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

static uint8_t load_prog_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 4ul || fsize > UG850_NET_ROM_MAX) return 0u;
    if (g_real_rom && !cp_upload_open_os_flash()) { g_emu_running = 0u; g_machine_lost = 1u; return 0u; } /* OS flash half-written */
    g_prog_size = fsize; g_prog_crc32 = fcrc; g_prog_in_spiram = 1u;
    strncpy(g_prog_name, fname, 12u); g_prog_name[12] = 0;
    return cp_reset_g850_cpu(1u);
}

static uint8_t sd_load_file(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_open(fname); spi_restore_fast();
    if (fr != FR_OK) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
    uint32_t fsz = g_fs.fsize;
    if (fsz < 4ul) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }

    /* Optional real Sharp G850V.ROM (>= 32 KiB) -> stream directly into Flash! */
    const char *dot = strrchr(fname, '.');
    if (dot && strcmp_P(dot, PSTR(".ROM")) == 0 && fsz >= 32768ul) {
        uint32_t lim = (fsz > 262144ul) ? 262144ul : fsz, done = 0ul;
        while (done < lim) {
            UINT br = 0u; fr = pf_read(g_io_buf, 256u, &br); spi_restore_fast();
            if (fr != FR_OK || br == 0u) break;
            if (!cp_flash_write_chunk(UG850_FLASH_OS + done, g_io_buf, (uint16_t)br)) {
                /* the OS flash the running machine executes is half-written */
                g_emu_running = 0u; g_machine_lost = 1u;
                SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u;
            }
            done += br;
        }
        g_real_rom = 1u; g_rom_pages = (uint16_t)((done + 4095ul) >> 12);
        if (g_rom_pages < 8u) g_rom_pages = 8u;
        g_prog_in_spiram = 0u; g_prog_size = done; g_prog_crc32 = 0ul;
        strncpy(g_prog_name, fname, 12u); g_prog_name[12] = 0;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return cp_reset_g850_cpu(0u);
    }

    if (fsz > UG850_NET_ROM_MAX) fsz = UG850_NET_ROM_MAX;
    uint32_t done = 0ul, crc = 0xFFFFFFFFul;
    while (done < fsz) {
        UINT br = 0u; uint16_t want = (fsz - done > 256ul) ? 256u : (uint16_t)(fsz - done);
        fr = pf_read(g_io_buf, want, &br); spi_restore_fast();
        if (fr != FR_OK || br == 0u) break;
        g_prog_in_spiram = 0u; /* staged mirror is being overwritten */
        UosSpiWrite(1u, (uint16_t)done, g_io_buf, (uint16_t)br);
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        done += br;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return load_prog_from_spiram(done, crc ^ 0xFFFFFFFFul, fname);
}

/* EmuNet Client (Platform "g850" + Party Lobby v2) */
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
    coproc_umx_start_t st; st.session_id = EMUNET_SID; st.port = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1; st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);
    uint8_t sbuf[sizeof(coproc_cmd_umx_io_t) + sizeof(coproc_umx_start_t)];
    coproc_cmd_umx_io_t shdr = { COPROC_UMX_OP_START, 0u, 0u, 0u };
    memcpy(sbuf, &shdr, sizeof(shdr)); memcpy(sbuf + sizeof(shdr), &st, sizeof(st));
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, sbuf, (uint16_t)sizeof(sbuf), COPROC_RSP_UMX_IO)) return 0u;
    uint8_t connected = 0u;
    if (g_rx.hdr.length >= sizeof(coproc_rsp_umx_io_t)) {
        coproc_rsp_umx_io_t r0; memcpy(&r0, ucp_avr_rx_payload(&g_rx), sizeof(r0)); connected = r0.connected;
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
    uint8_t hello[6] = { EN_C_HELLO, 4u, 'g', '8', '5', '0' };
    if (!emunet_send(hello, sizeof(hello))) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_HELLO_OK, 180u, &d, &dl)) return 0u;
    g_net_conn = 1u; g_net_state = NET_LOBBY; return 1u;
}
static uint8_t emunet_fetch_public_list(void) {
    g_pub_count = 0u; if (!emunet_connect()) return 0u;
    uint8_t start = 0u;
    while (g_pub_count < PUB_MAX_ROMS) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start }; if (!emunet_send(req, sizeof(req))) break;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_LIST, 120u, &d, &dl) || dl < 4u) break;
        uint8_t total = d[1], cnt = d[3]; uint16_t pos = 4u;
        for (uint8_t i = 0u; i < cnt && g_pub_count < PUB_MAX_ROMS && (uint16_t)(pos + 21u) <= dl; i++) {
            g_pub_sizes[g_pub_count] = rd_le32(d + pos + 1u); g_pub_crcs[g_pub_count] = rd_le32(d + pos + 5u);
            memcpy(g_pub_names[g_pub_count], d + pos + 9u, 12u); g_pub_names[g_pub_count][12] = '\0';
            pos = (uint16_t)(pos + 21u); g_pub_count++;
        }
        start = (uint8_t)(start + cnt); if (cnt == 0u || start >= total) break;
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u; return 1u;
}
static uint8_t emunet_download_public_rom(uint8_t idx) {
    if (idx >= g_pub_count) return 0u;
    uint32_t sz = g_pub_sizes[idx]; if (sz < 4ul || sz > UG850_NET_ROM_MAX) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul; uint8_t req[8]; req[0] = EN_C_GET_ROM; req[1] = idx;
    fb_draw_text_row(136u, 8u, PSTR("DOWNLOADING .G85... "), COL_CYAN, COL_BLACK, 1u, 1u);
    while (off < sz) {
        wr_le32(req + 2u, off); wr_le16(req + 6u, 192u);
        if (!emunet_send(req, sizeof(req))) return 0u;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_DATA, 180u, &d, &dl) || dl < 6u || d[1] != idx) return 0u;
        if (rd_le32(d + 2u) != off) return 0u; /* reply must answer the requested offset */
        uint16_t clen = (uint16_t)(dl - 6u); if (clen == 0u) break;
        if (off + clen > sz) clen = (uint16_t)(sz - off);
        g_prog_in_spiram = 0u; /* staged mirror is being overwritten */
        crc = crc32_update(crc, d + 6u, clen); UosSpiWrite(1u, (uint16_t)off, d + 6u, clen); off += clen;
    }
    if (off != sz) return 0u;
    if ((crc ^ 0xFFFFFFFFul) != g_pub_crcs[idx]) return 0u; /* must match the catalog CRC */
    return load_prog_from_spiram(sz, crc ^ 0xFFFFFFFFul, g_pub_names[idx]);
}
static uint8_t emunet_fetch_rooms(void) {
    g_room_count = 0u; if (!emunet_connect()) return 0u;
    uint8_t req[1] = { EN_C_LIST_ROOMS }; if (!emunet_send(req, 1u)) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_ROOM_LIST, 180u, &d, &dl) || dl < 2u) return 0u;
    uint8_t cnt = d[1]; if (cnt > NET_MAX_ROOMS) cnt = NET_MAX_ROOMS; uint16_t pos = 2u;
    for (uint8_t i = 0u; i < cnt && (uint16_t)(pos + 22u) <= dl; i++) {
        g_room_ids[i] = d[pos]; g_room_sizes[i] = rd_le32(d + pos + 2u); g_room_crcs[i] = rd_le32(d + pos + 6u);
        memcpy(g_room_names[i], d + pos + 10u, 12u); g_room_names[i][12] = '\0'; pos = (uint16_t)(pos + 22u); g_room_count++;
    }
    if (g_room_sel >= g_room_count) g_room_sel = 0u; return 1u;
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

static uint8_t ep_cb_send(const void *data, uint16_t len) { return emunet_send((const uint8_t *)data, len); }
static uint8_t ep_cb_poll(uint8_t *ev, const uint8_t **data, uint16_t *len) {
    coproc_rsp_umx_io_t r; if (!emunet_poll(&r, data, len)) { *ev = 0u; return 0u; } *ev = r.ev_type; return 1u;
}
static void ep_cb_draw_text(uint16_t y, uint8_t x, const char *s, uint8_t fg, uint8_t bg, uint8_t is_pgm) {
    fb_draw_text_row(y, x, s, fg, bg, is_pgm, 1u);
}
static uint16_t ep_cb_step_joy(void) {
    WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
    uint16_t j = ReadJoypad(0);
    if (g_kb_nav_press & 0x01u) j |= BTN_UP; if (g_kb_nav_press & 0x02u) j |= BTN_DOWN;
    if (g_kb_nav_press & 0x04u) j |= BTN_LEFT; if (g_kb_nav_press & 0x08u) j |= BTN_RIGHT;
    if (g_kb_nav_press & 0x10u) j |= BTN_A; g_kb_nav_press = 0u; return j;
}
static void ep_cb_refresh_pub(void) { (void)emunet_fetch_public_list(); }
static uint8_t ep_cb_pub_cnt(void) { return g_pub_count; }
static uint8_t ep_cb_pub_info(uint8_t idx, char nm[13], uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count) return 0u; memcpy(nm, g_pub_names[idx], 13u); *sz = g_pub_sizes[idx]; *crc = g_pub_crcs[idx]; return 1u;
}
static uint8_t ep_cb_sd_cnt(void) { return g_sd_count; }
static uint8_t ep_cb_sd_name(uint8_t idx, char nm[13]) { if (idx >= g_sd_count) return 0u; memcpy(nm, g_sd_names[idx], 13u); return 1u; }
static uint8_t ep_cb_stage_sd(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_sd_count || !sd_load_file(g_sd_names[idx]) || !g_prog_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_fetch_pub(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (!emunet_download_public_rom(idx) || !g_prog_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_has_spi(uint32_t sz, uint32_t crc) { return (g_prog_in_spiram && g_prog_size == sz && g_prog_crc32 == crc) ? 1u : 0u; }
static uint8_t ep_cb_boot_match(uint8_t seat, uint32_t sz, uint32_t crc, const char *nm) {
    if (!load_prog_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    g_net_role = seat; g_net_state = NET_PLAYING; net_reset_lockstep();
    g_in_browser = 0u; restore_live_faceplate(); g_prev_joy0 = ReadJoypad(0); return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) {
    g_prog_in_spiram = 0u; /* staged mirror is being overwritten by a peer transfer */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    ep_cb_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    UG850_NET_ROM_MAX,
    COL_BLACK, COL_BLUE, COL_BLUE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

/* 3-Tab Browser */
static void draw_browser_ui(void) {
    ug850_video_set_palette(UG850_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 14u, COL_BLUE);
    char hdr[27], mname[8]; strcpy_P(mname, k_model_names[g_calc_model]);
    memcpy(hdr, "UG850  ", 7); memcpy(hdr + 7, mname, 7); memcpy(hdr + 14, " Z80", 5); hdr[18] = 0;
    fb_draw_text_row(4u, 4u, hdr, COL_YELLOW, COL_BLUE, 0u, 0u);

    fb_fill_rows(15u, 11u, COL_DGRAY);
    fb_draw_text_row(17u, 4u,   PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(17u, 40u,  PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(17u, 102u, PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);

    if (g_menu_tab == TAB_SD) {
        uint8_t s0 = (g_sd_sel == 0u);
        fb_draw_text_row(30u, 4u, PSTR("> PC-G850V Z80 OS / MON"), s0 ? COL_YELLOW : COL_CYAN,
                         s0 ? COL_DGREEN : COL_BLACK, 1u, 1u);
        if (!g_sd_ok) fb_draw_text_row(46u, 4u, PSTR("NO SD CARD DETECTED"), COL_RED, COL_BLACK, 1u, 0u);
        else if (g_sd_count == 0u) fb_draw_text_row(46u, 4u, PSTR("NO .G85 / .ROM FILES"), COL_LGRAY, COL_BLACK, 1u, 0u);
        else {
            uint8_t top = (g_sd_sel > 12u) ? (uint8_t)(g_sd_sel - 12u) : 0u;
            for (uint8_t r = 0u; r < 12u && (uint8_t)(top + r) < g_sd_count; r++) {
                uint8_t idx = (uint8_t)(top + r), sel = (g_sd_sel == (uint8_t)(idx + 1u));
                fb_draw_text_row((uint16_t)(40u + r * 10u), 8u, g_sd_names[idx],
                                 sel ? COL_YELLOW : COL_WHITE, sel ? COL_DGREEN : COL_BLACK, 0u, 1u);
            }
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (g_pub_count == 0u) fb_draw_text_row(46u, 4u, g_net_conn ? PSTR("NO PUBLIC .G85 GAMES") : PSTR("OFFLINE (Y:RETRY)"), COL_LGRAY, COL_BLACK, 1u, 0u);
        else {
            uint8_t top = (g_pub_sel > 12u) ? (uint8_t)(g_pub_sel - 12u) : 0u;
            for (uint8_t r = 0u; r < 13u && (uint8_t)(top + r) < g_pub_count; r++) {
                uint8_t idx = (uint8_t)(top + r), sel = (g_pub_sel == idx);
                fb_draw_text_row((uint16_t)(30u + r * 10u), 8u, g_pub_names[idx],
                                 sel ? COL_YELLOW : COL_WHITE, sel ? COL_DGREEN : COL_BLACK, 0u, 1u);
            }
        }
    } else {
        fb_draw_text_row(30u, 4u, PSTR("X: HOST OPEN PARTY ROOM"), COL_GREEN, COL_BLACK, 1u, 1u);
        if (g_room_count == 0u) fb_draw_text_row(46u, 4u, PSTR("NO OPEN ROOMS (Y:REFR)"), COL_LGRAY, COL_BLACK, 1u, 0u);
        else {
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
    g_menu_tab = tab; draw_browser_ui();
    if (tab == TAB_PUBLIC && g_pub_count == 0u) {
        fb_draw_text_row(136u, 8u, PSTR("FETCHING PUBLIC...  "), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_public_list(); draw_browser_ui();
    } else if (tab == TAB_NETPLAY) {
        fb_draw_text_row(136u, 8u, PSTR("FETCHING ROOMS...   "), COL_CYAN, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_rooms(); draw_browser_ui();
    }
}

static void run_browser(void) {
    uint8_t saved_running = g_emu_running; g_in_browser = 1u;
    if (g_net_state == NET_PLAYING) emunet_leave_room();
    browser_enter_tab(g_menu_tab); g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        uint16_t j = ep_cb_step_joy();
        uint16_t pr = (uint16_t)(j & (uint16_t)~g_prev_joy0); g_prev_joy0 = j;
        if (pr & (BTN_SL | BTN_LEFT))  { browser_enter_tab((g_menu_tab == 0u) ? 2u : (uint8_t)(g_menu_tab - 1u)); continue; }
        if (pr & (BTN_SR | BTN_RIGHT)) { browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u)); continue; }

        if (g_menu_tab == TAB_SD) {
            if (pr & BTN_X) { g_calc_model = (uint8_t)((g_calc_model + 1u) % MODEL_COUNT); draw_browser_ui(); }
            else if ((pr & BTN_UP) && g_sd_sel > 0u) { g_sd_sel--; draw_browser_ui(); }
            else if ((pr & BTN_DOWN) && g_sd_sel < g_sd_count) { g_sd_sel++; draw_browser_ui(); }
            else if (pr & BTN_Y) { (void)sd_mount_safe(); sd_scan_files(); draw_browser_ui(); }
            else if (pr & BTN_A) {
                uint8_t ok = 0u;
                if (g_sd_sel == 0u) {
                    if (g_real_rom) (void)cp_upload_open_os_flash();
                    g_prog_in_spiram = 0u; g_prog_size = 0ul; strcpy_P(g_prog_name, PSTR("PC-G850V OS"));
                    ok = cp_reset_g850_cpu(0u);
                } else {
                    fb_draw_text_row(136u, 8u, PSTR("LOADING Z80 PROG... "), COL_CYAN, COL_BLACK, 1u, 1u);
                    ok = sd_load_file(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) { g_in_browser = 0u; restore_live_faceplate(); g_prev_joy0 = ReadJoypad(0); return; }
                fb_draw_text_row(148u, 8u, PSTR("LOAD FAILED!        "), COL_RED, COL_BLACK, 1u, 1u); WaitVsync(40u); draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if (pr & BTN_X) { g_calc_model = (uint8_t)((g_calc_model + 1u) % MODEL_COUNT); draw_browser_ui(); }
            else if ((pr & BTN_UP) && g_pub_count > 0u) { g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u); draw_browser_ui(); }
            else if ((pr & BTN_DOWN) && g_pub_count > 0u) { g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count); draw_browser_ui(); }
            else if (pr & BTN_Y) { g_net_conn = 0u; g_pub_count = 0u; browser_enter_tab(TAB_PUBLIC); }
            else if ((pr & BTN_A) && g_pub_count > 0u) {
                if (emunet_download_public_rom(g_pub_sel)) { g_in_browser = 0u; restore_live_faceplate(); g_prev_joy0 = ReadJoypad(0); return; }
                fb_draw_text_row(148u, 8u, PSTR("DOWNLOAD FAILED!    "), COL_RED, COL_BLACK, 1u, 1u); WaitVsync(40u); draw_browser_ui();
            }
        } else {
            if ((pr & BTN_UP) && g_room_count > 0u) { g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u); draw_browser_ui(); }
            else if ((pr & BTN_DOWN) && g_room_count > 0u) { g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count); draw_browser_ui(); }
            else if (pr & BTN_Y) browser_enter_tab(TAB_NETPLAY);
            else if (pr & BTN_X) { if (emunet_party_create(&g_ep_ops)) { g_in_browser = 0u; return; } browser_enter_tab(TAB_NETPLAY); }
            else if ((pr & BTN_A) && g_room_count > 0u) {
                if (emunet_party_join(&g_ep_ops, g_room_ids[g_room_sel])) { g_in_browser = 0u; return; }
                fb_draw_text_row(148u, 8u, PSTR("JOIN FAILED!        "), COL_RED, COL_BLACK, 1u, 1u); WaitVsync(40u); browser_enter_tab(TAB_NETPLAY);
            }
        }
        if ((pr & (BTN_B | BTN_START)) && saved_running && !g_machine_lost) {
            g_emu_running = 1u; g_in_browser = 0u; restore_live_faceplate();
            uint8_t f = (uint8_t)(1u | (g_real_rom ? 4u : 0u));
            (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(G850_IO_VM_host_in + 7u),
                                        G850_IO_VM_DATA_BYTES, &f, 1u, 1u);
            g_scan_y = 0u; g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

static void mat_set(uint8_t hi[16], uint8_t code) {
    if (code >= 1u && code <= 56u) {
        hi[(code - 1u) >> 3] |= (uint8_t)(1u << ((code - 1u) & 7u));
    }
}

static void build_host_in(uint16_t p1_j, uint16_t p2_j, uint8_t p2_en, uint8_t hi[16]) {
    memset(hi, 0, 16u);
    if (g_net_state != NET_PLAYING) memcpy(hi, g_kb_mat, 7u);
    uint8_t p1 = (g_net_state == NET_PLAYING) ? 0xFFu : g_kb_p1;

    if (g_keypad_mode) {
        uint8_t idx = (uint8_t)(g_vk_row * 5u + g_vk_col);
        uint8_t pressed = (p1_j & (BTN_A | BTN_B)) ? 1u : 0u;
        if (pressed != g_vk_pressed) { g_vk_pressed = pressed; g_vk_dirty = 1u; }
        if (pressed) mat_set(hi, pgm_read_byte(&k_vkeys[idx].scode));
        if (p1_j & BTN_Y)  mat_set(hi, 24u); /* ENT */
        if (p1_j & BTN_X)  mat_set(hi, 2u);  /* MON */
        if (p1_j & BTN_SL) mat_set(hi, 1u);  /* RUN */
        if (p1_j & BTN_SR) mat_set(hi, 3u);  /* GRP */
    } else {
        if (p1_j & BTN_DOWN)  p1 &= (uint8_t)~(1u << 0);
        if (p1_j & BTN_LEFT)  p1 &= (uint8_t)~(1u << 1);
        if (p1_j & BTN_RIGHT) p1 &= (uint8_t)~(1u << 2);
        if (p1_j & BTN_UP)    p1 &= (uint8_t)~(1u << 3);
        if (p1_j & BTN_A)     p1 &= (uint8_t)~(1u << 4);
        if (p1_j & BTN_B)     p1 &= (uint8_t)~(1u << 5);
        if (p1_j & BTN_X)     p1 &= (uint8_t)~(1u << 6);
        if (p1_j & BTN_Y)     p1 &= (uint8_t)~(1u << 7);
    }

    hi[7] = (uint8_t)((g_real_rom ? 4u : 0u) | (g_force_pending ? 1u : 0u));
    g_force_pending = 0u; /* the upload below is followed by this frame's CPU_STEP */
    hi[8] = p1;
    if (p2_en) {
        uint8_t p2 = 0x7Fu;
        if (p2_j & BTN_DOWN)  p2 &= (uint8_t)~(1u << 0);
        if (p2_j & BTN_LEFT)  p2 &= (uint8_t)~(1u << 1);
        if (p2_j & BTN_RIGHT) p2 &= (uint8_t)~(1u << 2);
        if (p2_j & BTN_UP)    p2 &= (uint8_t)~(1u << 3);
        if (p2_j & BTN_A)     p2 &= (uint8_t)~(1u << 4);
        if (p2_j & BTN_B)     p2 &= (uint8_t)~(1u << 5);
        hi[9] = p2;
    } else {
        hi[9] = 0xFFu;
    }
    hi[10] = g_calc_model;
}

static void g850_pull_lcd_strips(void) {
    uint16_t scanned = 0u, off_y = g_scan_y;
    for (uint8_t sent = 0u; sent < 16u && scanned < UG850_LCD_LINES; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (off_y >= UG850_LCD_LINES) off_y = 0u;
        uint16_t want = (uint16_t)(UG850_LCD_LINES - off_y);
        if (want > 32u) want = 32u;
        if (want > (uint16_t)(UG850_LCD_LINES - scanned)) want = (uint16_t)(UG850_LCD_LINES - scanned);
        coproc_cmd_fb_read_lines_t req = {
            (uint16_t)(UG850_LCD_Y0 + off_y), want,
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
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu); if (pos >= plen) break;
                    uint8_t v = pl[pos++]; while (run-- && out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && pos < plen) { uint8_t v = pl[pos++]; if (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v; }
                }
            }
            while (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = 0u;
            uint16_t dy = (uint16_t)(UG850_LCD_Y0 + off_y + i);
            /* Write ONLY active 144px LCD glass (x = 8..151 -> bytes 4..75) */
            UosSpiWrite(0u, (uint16_t)(dy * COLECO_FB_STRIDE + 4u), g_row_buf + 4u, 72u);
        }
        if (lc == 0u) lc = 1u;
        off_y = (uint16_t)(off_y + lc); if (off_y >= UG850_LCD_LINES) off_y = 0u;
        scanned = (uint16_t)(scanned + lc);
    }
    g_scan_y = (uint8_t)off_y;
}

static uint8_t ug850_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UG850_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) { g_init_err = br; SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);
    (void)cp_flash_open_scratch();

    coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
    fc.width = COLECO_FB_W; fc.height = COLECO_GAME_H;
    fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u; ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u; ac.out_rate = 15734ul;
    ac.flags = COPROC_APU_FLAG_SOFT_CLIP; ac.filt_mode = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha = 210u; ac.hp_alpha = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;

    if (!cp_upload_vm_and_os()) { g_init_err = 6u; goto fail; }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u; return 1u;
fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u;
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

    ug850_video_set_palette(UG850_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLUE);
    fb_draw_text_row(30u, 14u, PSTR("UG850 SHARP PC-G850V"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_draw_text_row(46u, 8u,  PSTR("NATIVE 8MHZ Z80 + MON"), COL_CYAN, COL_BLUE, 1u, 1u);
    fb_draw_text_row(64u, 14u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLUE, 1u, 1u);

    (void)sd_mount_safe(); sd_scan_files();
    fb_draw_text_row(80u, 14u, g_sd_ok ? PSTR("SD OK! INIT Z80 8M..") : PSTR("NO SD! INIT Z80 8M.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLUE, 1u, 1u);

    if (!ug850_coproc_init()) {
        char err[24]; strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u)); err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(100u, 14u, err, COL_RED, COL_BLUE, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    cp_reset_g850_cpu(0u); restore_live_faceplate(); g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0), j1 = ReadJoypad(1);
        uint16_t e0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0); g_prev_joy0 = j0;

        if ((e0 & BTN_START) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            if (g_net_state == NET_PLAYING) {
                ug850_video_set_palette(UG850_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { restore_live_faceplate(); continue; }
                if (act == EP_PAUSE_LOBBY) { g_net_state = NET_LOBBY; g_in_browser = 1u; if (!emunet_party_resume(&g_ep_ops)) run_browser(); continue; }
            }
            run_browser(); continue;
        }
        if (e0 & BTN_SELECT) { g_keypad_mode ^= 1u; g_vk_pressed = 0u; g_vk_dirty = 1u; }
        if (g_keypad_mode) {
            if (e0 & BTN_LEFT)  { g_vk_col = (g_vk_col == 0u) ? 4u : (uint8_t)(g_vk_col - 1u); g_vk_dirty = 1u; }
            if (e0 & BTN_RIGHT) { g_vk_col = (uint8_t)((g_vk_col + 1u) % 5u); g_vk_dirty = 1u; }
            if (e0 & BTN_UP)    { g_vk_row = (g_vk_row == 0u) ? 5u : (uint8_t)(g_vk_row - 1u); g_vk_dirty = 1u; }
            if (e0 & BTN_DOWN)  { g_vk_row = (uint8_t)((g_vk_row + 1u) % 6u); g_vk_dirty = 1u; }
        }

        uint16_t p1_j = j0, p2_j = j1; uint8_t p2_en = (j1 != 0u) ? 1u : 0u;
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
                            g_net_state = NET_LOBBY; g_in_browser = 1u; ug850_video_set_palette(UG850_PAL_MENU);
                            if (!emunet_party_resume(&g_ep_ops)) run_browser(); goto next_frame;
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
                uint8_t pkt[5]; pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt)); g_net_accum_j = 0u;
            }
            g_net_subframe = (uint8_t)((g_net_subframe + 1u) % NET_STEP_FRAMES);
            p1_j = g_net_p1_j; p2_j = g_net_p2_j; p2_en = 1u;
        }

        uint8_t hi[16];
        build_host_in(p1_j, p2_j, p2_en, hi);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, G850_IO_VM_host_in,
                                    G850_IO_VM_DATA_BYTES, hi, 16u, 1u);

        uint32_t rem = UG850_FRAME_CYC;
        for (uint8_t guard = 0u; guard < 4u && rem > 0ul; guard++) {
            coproc_cmd_cpu_step_t st = { rem, 0u, 0u };
            if (!cp_send_cmd(COPROC_CMD_CPU_STEP, &st, sizeof(st), COPROC_RSP_CPU_RESULT)) break;
            if (g_rx.hdr.length >= sizeof(coproc_rsp_cpu_result_t)) {
                coproc_rsp_cpu_result_t cr; memcpy(&cr, ucp_avr_rx_payload(&g_rx), sizeof(cr));
                if (cr.status == COPROC_CPU_STATUS_IO_TRAP) {
                    cp_remap_real_rom_bank((uint8_t)(cr.fault_page >> 8));
                    if (cr.cycles_run < rem) rem -= cr.cycles_run; else rem = 0ul;
                    continue;
                }
            }
            break;
        }

        g850_pull_lcd_strips();
        if (g_vk_dirty) calc_draw_keypad();
next_frame:;
    }
    return 0;
}
