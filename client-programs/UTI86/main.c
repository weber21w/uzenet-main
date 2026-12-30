/*
 * UTI-86 — Multi-Model TI Z80 Graphing Calculator Emulator for Uzebox + UzeNet Coprocessor
 *
 * Supports ALL 8 classic Z80 TI graphing calculators on generic UzeNet Coprocessor primitives:
 *   - TI-86       (128x64 memory-mapped LCD @ $FC00, .86P @ $D748, optional TI86.ROM)
 *   - TI-85       (128x64 memory-mapped LCD @ $FC00, .85S ZShell, optional TI85.ROM)
 *   - TI-83 Plus  (96x64 T6A04 LCD @ $10/$11, .8XP Ion/MirageOS @ $9D95, optional TI83PLUS.ROM)
 *   - TI-84 Plus  (96x64 T6A04 LCD + Port $20 speed, .8XP @ $9D95, optional TI84PLUS.ROM)
 *   - TI-83       (96x64 T6A04 LCD, .83P @ $9327, optional TI83.ROM)
 *   - TI-82       (96x64 T6A04 LCD, .82P, optional TI82.ROM)
 *   - TI-73       (96x64 T6A04 LCD, .73P @ $9D95, optional TI73.ROM)
 *   - TI-81       (96x64 T6A04 LCD, optional 32K TI81.ROM)
 *
 * Features:
 *   - Zilog Z80 @ 6.0 MHz (100,000 T-states/frame @ 60 Hz; ~120 Hz Timer IRQ)
 *   - Smooth 4-shade passive-matrix olive LCD + interactive 5x6 virtual TI keypad
 *   - Cycle-accurate 6 MHz 1-bit Link Port audio (COPROC_APU_W_PIN_EDGE + FAST16 ADPCM)
 *   - Built-in Clean-Room Multi-TI Open OS (Calculator + 4-Curve Grapher + BCALL/Ion/TI-86 stubs)
 *   - Dual Control Modes: [KEYP] (virtual keypad + full PS/2 KB) & [GAME] (D-Pad/2nd/Alpha/Clear)
 *   - 3-Tab [SD] / [PUBLIC] / [NET2P] Party Lobby v2 (platform "ti86")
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
#include "ti86_io_vm_gen.h"
#include "ti86_os_gen.h"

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
const char g_uzromid_banner[] PROGMEM __attribute__((used)) = "UZROMID1UTI86001";

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern volatile unsigned char uos_spi_video_request;
extern volatile unsigned char uos_spi_video_active;

#define UTI86_FRAME_CYC       100000ul /* Z80 @ 6.0 MHz / 60 Hz */
#define UTI86_RX_CAP          640u
#define UTI86_LCD_Y0          6u
#define UTI86_LCD_LINES       64u      /* Only 64 LCD scanlines pulled via DIRTY_RLE! */

/* Coprocessor Arena slots (4720 + 7304 + 16384 = 28,408 B < 30,720 B strict ESP8266 limit!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_RAM              2u
#define UTI86_RAM_BYTES       16384u

/* ESP8266 Flash cache map */
#define UTI86_FLASH_OS        0x000000ul /* Open OS (4K @ 0, stubs @ 16K..24K) or real TI ROM */
#define UTI86_FLASH_SCRATCH_SZ 262144ul  /* 256 KiB: Open OS or real TI-81/73/82/83/85/86 ROM */
static uint32_t g_flash_base    = 0ul;
static uint16_t g_flash_base_pg = 0u;
#define UTI86_NET_ROM_MAX     16384ul    /* Max .86P/.85S/.8XP/.83P/.82P program size */

/* Calculator Models (matching ti86_io_vm.c!) */
#define MODEL_TI86            0u
#define MODEL_TI85            1u
#define MODEL_TI83P           2u
#define MODEL_TI84P           3u
#define MODEL_TI83            4u
#define MODEL_TI82            5u
#define MODEL_TI73            6u
#define MODEL_TI81            7u
#define MODEL_COUNT           8u

/* Palette indices for UTI86_PAL_CALC */
#define CC_BLACK              0u
#define CC_BODY               1u
#define CC_DARKKEY            2u
#define CC_WHITE              3u
#define CC_NUMKEY             4u
#define CC_YELLOW             5u
#define CC_ORANGE             6u
#define CC_RED                7u
#define CC_BLUE               8u
#define CC_BEZEL              9u
#define CC_CYAN               10u
#define CC_GREEN              11u
#define CC_LCD0               12u

/* Palette indices for UTI86_PAL_MENU */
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
#define EN_C_GET_SYS_ROM      0x12u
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
#define EN_S_SYS_ROM_DATA     0x92u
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

/* Interactive 5x6 Virtual TI Keypad Table (30 keys -> authentic Port $01 group & bit!) */
typedef struct {
    char    lbl[5];
    uint8_t grp;
    uint8_t bit;
    uint8_t bg;
    uint8_t fg;
} ti_vkey_t;

static const ti_vkey_t k_vkeys[30] PROGMEM = {
    /* Row 0: Graph/Function row */
    { "Y=",   6u, 4u, CC_DARKKEY, CC_WHITE },
    { "WIND", 6u, 3u, CC_DARKKEY, CC_WHITE },
    { "ZOOM", 6u, 2u, CC_DARKKEY, CC_WHITE },
    { "TRAC", 6u, 1u, CC_DARKKEY, CC_WHITE },
    { "GRPH", 6u, 0u, CC_DARKKEY, CC_WHITE },
    /* Row 1: Modifiers & Edit */
    { "2ND",  6u, 5u, CC_YELLOW,  CC_BLACK },
    { "ALPH", 5u, 7u, CC_GREEN,   CC_BLACK },
    { "MODE", 6u, 6u, CC_DARKKEY, CC_WHITE },
    { "DEL",  6u, 7u, CC_DARKKEY, CC_WHITE },
    { "CLR",  1u, 6u, CC_DARKKEY, CC_WHITE },
    /* Row 2: 7 8 9 / X^2 */
    { "7",    4u, 3u, CC_NUMKEY,  CC_BLACK },
    { "8",    3u, 3u, CC_NUMKEY,  CC_BLACK },
    { "9",    2u, 3u, CC_NUMKEY,  CC_BLACK },
    { "/",    1u, 4u, CC_BLUE,    CC_WHITE },
    { "X^2",  5u, 4u, CC_DARKKEY, CC_WHITE },
    /* Row 3: 4 5 6 * ( */
    { "4",    4u, 2u, CC_NUMKEY,  CC_BLACK },
    { "5",    3u, 2u, CC_NUMKEY,  CC_BLACK },
    { "6",    2u, 2u, CC_NUMKEY,  CC_BLACK },
    { "*",    1u, 3u, CC_BLUE,    CC_WHITE },
    { "(",    3u, 4u, CC_DARKKEY, CC_WHITE },
    /* Row 4: 1 2 3 - ) */
    { "1",    4u, 1u, CC_NUMKEY,  CC_BLACK },
    { "2",    3u, 1u, CC_NUMKEY,  CC_BLACK },
    { "3",    2u, 1u, CC_NUMKEY,  CC_BLACK },
    { "-",    1u, 2u, CC_BLUE,    CC_WHITE },
    { ")",    2u, 4u, CC_DARKKEY, CC_WHITE },
    /* Row 5: 0 . (-) + ENT */
    { "0",    4u, 0u, CC_NUMKEY,  CC_BLACK },
    { ".",    3u, 0u, CC_NUMKEY,  CC_BLACK },
    { "(-)",  2u, 0u, CC_NUMKEY,  CC_BLACK },
    { "+",    1u, 1u, CC_BLUE,    CC_WHITE },
    { "ENT",  1u, 0u, CC_BLUE,    CC_WHITE },
};

static const char k_model_names[MODEL_COUNT][7] PROGMEM = {
    "TI-86 ", "TI-85 ", "TI-83+", "TI-84+", "TI-83 ", "TI-82 ", "TI-73 ", "TI-81 "
};

/* Shared buffers */
static uint8_t  g_rx_buf[UTI86_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t  g_row_buf[COLECO_FB_STRIDE];
static uint8_t  g_io_buf[256];
static uint8_t  g_seq = 0u;

/* Emulator state */
static uint8_t  g_cp_ready = 0u;
static uint8_t  g_apu_ready = 0u;
static uint8_t  g_emu_running = 0u;
static uint8_t  g_machine_lost = 0u; /* a failed load tore down the old machine: no resume */
static uint8_t  g_force_pending = 0u; /* sticky host_in[7] bit0 force-redraw until a CPU_STEP carries it */
static uint8_t  g_init_err = 0u;
static uint8_t  g_scan_y = 0u;
static uint16_t g_prev_joy0 = 0u;
static uint8_t  g_calc_model = MODEL_TI86;
static uint8_t  g_keypad_mode = 1u; /* 1=Virtual Keypad cursor, 0=Game Pad mode */
static uint8_t  g_vk_col = 0u, g_vk_row = 2u;
static uint8_t  g_vk_pressed = 0u;
static uint8_t  g_vk_dirty = 1u;
static uint8_t  g_has_prog = 0u;
static uint8_t  g_real_rom = 0u;
static uint16_t g_rom_pages = 8u;
static uint8_t  g_prog_in_spiram = 0u;
static uint32_t g_prog_size = 0ul;
static uint32_t g_prog_crc32 = 0ul;
static char     g_prog_name[13] = "OPEN OS";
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

/* PS/2 Keyboard -> TI 7x8 Key Matrix + Menu nav */
static uint8_t  g_kb_ext = 0u, g_kb_brk = 0u;
static uint8_t  g_kb_ti[7];
static uint8_t  g_kb_nav_press = 0u;
static uint8_t  g_kb_menu_req = 0u;

/* =========================================================================
 * PS/2 Keyboard Polling (Full Direct TI Calculator Matrix Mapping!)
 * ========================================================================= */
static void kb_init(void) {
    g_kb_ext = 0u; g_kb_brk = 0u;
    memset(g_kb_ti, 0xFF, sizeof(g_kb_ti));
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

        uint8_t grp = 0xFFu, bit = 0u;
        if (ext) {
            if (sc == 0x72u)      { grp = 0u; bit = 0u; if (!brk) g_kb_nav_press |= 0x02u; }
            else if (sc == 0x6Bu) { grp = 0u; bit = 1u; if (!brk) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x74u) { grp = 0u; bit = 2u; if (!brk) g_kb_nav_press |= 0x08u; }
            else if (sc == 0x75u) { grp = 0u; bit = 3u; if (!brk) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x5Au) { grp = 1u; bit = 0u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x4Au) { grp = 1u; bit = 4u; }
        } else {
            if (sc == 0x0Du || sc == 0x07u) { if (!brk) g_kb_menu_req = 1u; continue; }
            if (sc == 0x5Au)      { grp = 1u; bit = 0u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x76u) { grp = 1u; bit = 6u; } /* Esc -> CLEAR */
            else if (sc == 0x66u) { grp = 6u; bit = 7u; } /* Backspace -> DEL */
            else if (sc == 0x45u || sc == 0x70u) { grp = 4u; bit = 0u; }
            else if (sc == 0x16u || sc == 0x69u) { grp = 4u; bit = 1u; }
            else if (sc == 0x1Eu || sc == 0x72u) { grp = 3u; bit = 1u; }
            else if (sc == 0x26u || sc == 0x7Au) { grp = 2u; bit = 1u; }
            else if (sc == 0x25u || sc == 0x6Bu) { grp = 4u; bit = 2u; }
            else if (sc == 0x2Eu || sc == 0x73u) { grp = 3u; bit = 2u; }
            else if (sc == 0x36u || sc == 0x74u) { grp = 2u; bit = 2u; }
            else if (sc == 0x3Du || sc == 0x6Cu) { grp = 4u; bit = 3u; }
            else if (sc == 0x3Eu || sc == 0x75u) { grp = 3u; bit = 3u; }
            else if (sc == 0x46u || sc == 0x7Du) { grp = 2u; bit = 3u; }
            else if (sc == 0x55u || sc == 0x79u) { grp = 1u; bit = 1u; }
            else if (sc == 0x4Eu || sc == 0x7Bu) { grp = 1u; bit = 2u; }
            else if (sc == 0x7Cu)                { grp = 1u; bit = 3u; }
            else if (sc == 0x4Au)                { grp = 1u; bit = 4u; }
            else if (sc == 0x49u || sc == 0x71u) { grp = 3u; bit = 0u; }
            else if (sc == 0x34u)                { grp = 6u; bit = 0u; } /* G -> GRAPH */
            else if (sc == 0x35u)                { grp = 6u; bit = 4u; } /* Y -> Y= */
            else if (sc == 0x1Au || sc == 0x29u) { grp = 6u; bit = 5u; if (!brk) g_kb_nav_press |= 0x10u; }
            else if (sc == 0x22u)                { grp = 5u; bit = 7u; } /* X -> ALPHA */
            else if (sc == 0x1Bu)                { grp = 5u; bit = 4u; } /* S -> X^2 */
            else if (sc == 0x3Au)                { grp = 6u; bit = 6u; } /* M -> MODE */
            else if (sc == 0x1Du)                { grp = 0u; bit = 3u; if (!brk) g_kb_nav_press |= 0x01u; }
            else if (sc == 0x1Cu)                { grp = 0u; bit = 1u; if (!brk) g_kb_nav_press |= 0x04u; }
            else if (sc == 0x23u)                { grp = 0u; bit = 2u; if (!brk) g_kb_nav_press |= 0x08u; }
        }
        if (grp < 7u) {
            if (brk) g_kb_ti[grp] |= (uint8_t)(1u << bit);
            else     g_kb_ti[grp] &= (uint8_t)~(1u << bit);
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
 * Authentic TI Calculator Faceplate & Interactive 5x6 Virtual Keypad
 * ========================================================================= */
static void calc_draw_faceplate(void) {
    uint8_t wide128 = (g_calc_model <= MODEL_TI85) ? 1u : 0u;
    uint8_t bx0 = wide128 ? 14u : 30u;
    uint8_t bw  = wide128 ? 132u : 100u;

    fb_fill_rows(0u, COLECO_FB_H, CC_BODY);
    fb_fill_rect(bx0, 4u, bw, 68u, CC_BEZEL);
    fb_fill_rect((uint8_t)(bx0 + 2u), 6u, (uint8_t)(bw - 4u), 64u, CC_LCD0);
    fb_fill_rows(73u, 1u, CC_BLACK);
    g_vk_dirty = 1u;
}

static void calc_draw_keypad(void) {
    fb_fill_rows(74u, 118u, CC_BODY);
    for (uint8_t r = 0u; r < 6u; r++) {
        uint16_t ky = (uint16_t)(76u + (uint16_t)r * 18u);
        for (uint8_t c = 0u; c < 5u; c++) {
            uint8_t idx = (uint8_t)(r * 5u + c);
            uint8_t kx = (uint8_t)(4u + c * 31u);
            uint8_t bg = pgm_read_byte(&k_vkeys[idx].bg);
            uint8_t fg = pgm_read_byte(&k_vkeys[idx].fg);
            uint8_t sel = (g_keypad_mode && c == g_vk_col && r == g_vk_row) ? 1u : 0u;
            uint8_t bdr = sel ? (g_vk_pressed ? CC_WHITE : CC_ORANGE) : CC_BLACK;

            fb_fill_rect(kx, ky, 29u, 15u, bdr);
            fb_fill_rect((uint8_t)(kx + 1u), (uint16_t)(ky + 1u), 27u, 13u,
                         (sel && g_vk_pressed) ? CC_ORANGE : bg);

            char lbl[5];
            for (uint8_t i = 0u; i < 5u; i++) lbl[i] = (char)pgm_read_byte(&k_vkeys[idx].lbl[i]);
            uint8_t len = (uint8_t)strlen(lbl);
            uint8_t tx = (uint8_t)(kx + 2u + ((4u - len) * 3u));
            fb_draw_text_row((uint16_t)(ky + 4u), tx, lbl, fg,
                             (sel && g_vk_pressed) ? CC_ORANGE : bg, 0u, 0u);
        }
    }

    fb_fill_rows(184u, 24u, CC_BLACK);
    char st[27];
    char mname[7];
    strcpy_P(mname, k_model_names[g_calc_model]);
    st[0] = '[';
    memcpy(st + 1, g_keypad_mode ? "KEYP" : "GAME", 4);
    st[5] = ']'; st[6] = ' ';
    memcpy(st + 7, mname, 6);
    memcpy(st + 13, " SL:MD ST:MN", 13);
    st[26] = 0;
    fb_draw_text_row(185u, 2u, st, g_keypad_mode ? CC_CYAN : CC_YELLOW, CC_BLACK, 0u, 0u);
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

static uint8_t cp_flash_open_scratch(void) {
    coproc_cmd_flash_slot_t fs;
    memset(&fs, 0, sizeof(fs));
    fs.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(fs.tag, PSTR("UTI86SR0"), 8u);
    fs.byte_len = UTI86_FLASH_SCRATCH_SZ;
    fs.crc32    = 0x00865CA7ul;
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
 * SD Mount + Open Multi-TI OS & Dynamic $4000-$5FFF ROM Call Stub Upload
 * ========================================================================= */
static uint8_t sd_mount_safe(void) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static uint8_t cp_upload_open_os_flash(void) {
    /* Page 0 ($0000-$0FFF): 4 KiB Clean-Room Multi-TI Open OS */
    for (uint16_t o = 0u; o < TI86_OPEN_OS_SIZE; o += 256u) {
        for (uint16_t i = 0u; i < 256u; i++) g_io_buf[i] = pgm_read_byte(ti86_open_os + o + i);
        if (!cp_flash_write_chunk(UTI86_FLASH_OS + o, g_io_buf, 256u)) return 0u;
    }
    /* Pages 4..5 ($4000-$5FFF): Synthesize TI-86 & TI-83 ROM call jump stubs on the fly! */
    for (uint16_t pg_off = 0x4000u; pg_off < 0x6000u; pg_off += 256u) {
        memset(g_io_buf, 0xC9, 256u);
        for (uint8_t s = 0u; s < TI86_ROM_STUB_COUNT; s++) {
            uint16_t ra = pgm_read_word(&ti86_rom_stubs[s].rom_addr);
            uint16_t tg = pgm_read_word(&ti86_rom_stubs[s].os_target);
            uint8_t jp[3] = { 0xC3u, (uint8_t)(tg & 0xFFu), (uint8_t)(tg >> 8) };
            for (uint8_t k = 0u; k < 3u; k++) {
                uint16_t a = (uint16_t)(ra + k);
                if (a >= pg_off && a < (uint16_t)(pg_off + 256u)) {
                    g_io_buf[a - pg_off] = jp[k];
                }
            }
        }
        if (!cp_flash_write_chunk(UTI86_FLASH_OS + pg_off, g_io_buf, 256u)) return 0u;
    }
    g_real_rom = 0u;
    g_rom_pages = 8u;
    return 1u;
}

static uint8_t cp_upload_vm_and_os(void) {
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < TI86_IO_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (TI86_IO_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(TI86_IO_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, off, TI86_IO_VM_DATA_BYTES, g_io_buf, n, 0u)) return 0u;
    }
    if (!cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_RAW, TI86_IO_VM_DATA_INIT_OFF, TI86_IO_VM_DATA_BYTES,
                             ti86_io_vm_data_init, TI86_IO_VM_DATA_INIT_LEN)) return 0u;
    if (!cp_arena_upload_pgm(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u, TI86_IO_VM_CODE_BYTES,
                             ti86_io_vm_code, TI86_IO_VM_CODE_BYTES)) return 0u;
    for (uint16_t off = 0u; off < UTI86_RAM_BYTES; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, off, UTI86_RAM_BYTES, g_io_buf, 256u, 0u)) return 0u;
    }
    return cp_upload_open_os_flash();
}

/* =========================================================================
 * Multi-TI Program Parser (.86P / .85S / .8XP / .83P / .82P / .ROM)
 * ========================================================================= */
static uint8_t model_from_filename(const char *name) {
    const char *dot = strrchr(name, '.');
    if (dot) {
        if (dot[1] == '8' && dot[2] == '6') return MODEL_TI86;
        if (dot[1] == '8' && dot[2] == '5') return MODEL_TI85;
        if (dot[1] == '8' && (dot[2] == 'X' || dot[2] == 'x')) {
            return (g_calc_model == MODEL_TI84P) ? MODEL_TI84P : MODEL_TI83P;
        }
        if (dot[1] == '8' && dot[2] == '3') return MODEL_TI83;
        if (dot[1] == '8' && dot[2] == '2') return MODEL_TI82;
        if (dot[1] == '7' && dot[2] == '3') return MODEL_TI73;
    }
    if (strstr(name, "86")) return MODEL_TI86;
    if (strstr(name, "85")) return MODEL_TI85;
    if (strstr(name, "84")) return MODEL_TI84P;
    if (strstr(name, "82")) return MODEL_TI82;
    if (strstr(name, "73")) return MODEL_TI73;
    if (strstr(name, "81")) return MODEL_TI81;
    if (strstr(name, "83P") || strstr(name, "83+")) return MODEL_TI83P;
    if (strstr(name, "83")) return MODEL_TI83;
    return g_calc_model;
}

static uint8_t cp_stage_spiram_program_to_ram(void) {
    if (!g_prog_in_spiram || g_prog_size < 16ul) return 0u;
    UosSpiRead(1u, 0u, g_io_buf, 80u);
    uint16_t src_off = 0u, dst_ram = 0x1D93u, blen = (uint16_t)g_prog_size;
    uint8_t prepend[2] = { 0u, 0u };
    uint8_t has_prepend = 0u;

    if (memcmp(g_io_buf, "**TI86**", 8) == 0 && g_prog_size > 75ul) {
        g_calc_model = MODEL_TI86;
        blen = (uint16_t)(g_io_buf[71] | ((uint16_t)g_io_buf[72] << 8));
        src_off = 73u;
        dst_ram = 0x1746u; /* $D746 (0x8E 0x28 + code @ $D748) */
    } else if (memcmp(g_io_buf, "**TI85**", 8) == 0 && g_prog_size > 75ul) {
        g_calc_model = MODEL_TI85;
        blen = (uint16_t)(g_io_buf[71] | ((uint16_t)g_io_buf[72] << 8));
        src_off = 73u;
        dst_ram = 0x1748u;
        prepend[0] = 0x8Eu; prepend[1] = 0x28u; has_prepend = 1u;
    } else if (memcmp(g_io_buf, "**TI83F*", 8) == 0 && g_prog_size > 76ul) {
        if (g_calc_model != MODEL_TI84P) g_calc_model = MODEL_TI83P;
        blen = (uint16_t)(g_io_buf[72] | ((uint16_t)g_io_buf[73] << 8));
        src_off = 74u;
        dst_ram = 0x1D93u; /* $9D93 (0xBB 0x6D + code @ $9D95) */
    } else if (memcmp(g_io_buf, "**TI83**", 8) == 0 && g_prog_size > 74ul) {
        g_calc_model = MODEL_TI83;
        blen = (uint16_t)(g_io_buf[70] | ((uint16_t)g_io_buf[71] << 8));
        src_off = 72u;
        dst_ram = 0x1325u;
        if (g_io_buf[72] != 0xBBu) {
            prepend[0] = 0xBBu; prepend[1] = 0x6Du; has_prepend = 1u;
            dst_ram = 0x1327u;
        }
    } else if (memcmp(g_io_buf, "**TI82**", 8) == 0 && g_prog_size > 74ul) {
        g_calc_model = MODEL_TI82;
        blen = (uint16_t)(g_io_buf[70] | ((uint16_t)g_io_buf[71] << 8));
        src_off = 72u;
        dst_ram = 0x1D95u;
        prepend[0] = 0xBBu; prepend[1] = 0x6Du; has_prepend = 1u;
    } else if (memcmp(g_io_buf, "**TI73**", 8) == 0 && g_prog_size > 76ul) {
        g_calc_model = MODEL_TI73;
        blen = (uint16_t)(g_io_buf[72] | ((uint16_t)g_io_buf[73] << 8));
        src_off = 74u;
        dst_ram = 0x1D93u;
        if (g_io_buf[74] != 0xBBu) {
            prepend[0] = 0xBBu; prepend[1] = 0x6Du; has_prepend = 1u;
            dst_ram = 0x1D95u;
        }
    }

    if ((uint32_t)src_off + blen > g_prog_size) blen = (uint16_t)(g_prog_size - src_off);
    if (dst_ram + blen > UTI86_RAM_BYTES) blen = (uint16_t)(UTI86_RAM_BYTES - dst_ram);

    if (has_prepend) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, (uint16_t)(dst_ram - 2u),
                                   UTI86_RAM_BYTES, prepend, 2u, 0u)) return 0u;
    }
    for (uint16_t o = 0u; o < blen; o += 256u) {
        uint16_t n = (blen - o > 256u) ? 256u : (uint16_t)(blen - o);
        UosSpiRead(1u, (uint16_t)(src_off + o), g_io_buf, n);
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, (uint16_t)(dst_ram + o),
                                   UTI86_RAM_BYTES, g_io_buf, n, 0u)) return 0u;
    }
    return 1u;
}

/* =========================================================================
 * Z80 Memory Map + Multi-TI Reset
 * ========================================================================= */
static void restore_live_faceplate(void) {
    g_force_pending = 1u; /* AVR faceplate was repainted: VM must resend every LCD strip */
    uti86_video_set_palette(UTI86_PAL_CALC);
    calc_draw_faceplate();
    calc_draw_keypad();
}

static uint8_t cp_reset_ti_cpu(uint8_t load_prog) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;

    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < UTI86_RAM_BYTES; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_RAM, COPROC_BUF_RAW, off, UTI86_RAM_BYTES, g_io_buf, 256u, 0u)) goto fail;
    }
    for (uint16_t off = 0u; off < 4096u; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(TI86_IO_VM_ti86_vram_page + off),
                                   TI86_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto fail;
    }

    if (load_prog && g_prog_in_spiram) {
        if (!cp_stage_spiram_program_to_ram()) goto fail;
    }

    uint8_t hi[16];
    memset(hi, 0, sizeof(hi));
    for (uint8_t i = 0u; i < 7u; i++) hi[i] = 0xFFu;
    hi[7] = (uint8_t)(1u | (g_real_rom ? 4u : 0u));
    hi[8] = 0xFFu;
    hi[9] = g_calc_model;
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, TI86_IO_VM_host_in,
                               TI86_IO_VM_DATA_BYTES, hi, 16u, 0u)) goto fail;

    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 8u; p++) {
            mm.r[p].kind = COPROC_MAP_FLASH_RO;
            mm.r[p].slot_off = (uint16_t)(g_flash_base_pg + (p % g_rom_pages));
        }
        for (uint8_t p = 8u; p < 12u; p++) {
            mm.r[p].kind = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id = SLOT_RAM;
            mm.r[p].slot_off = (uint16_t)((p - 8u) * 4096u);
        }
        for (uint8_t p = 12u; p < 15u; p++) {
            mm.r[p].kind = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id = SLOT_RAM;
            mm.r[p].slot_off = (uint16_t)((p - 12u) * 4096u);
        }
        mm.r[15].kind = COPROC_MAP_ARENA_RW;
        mm.r[15].slot_id = SLOT_VM_DATA;
        mm.r[15].slot_off = TI86_IO_VM_ti86_vram_page;
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) goto fail;
    }

    {
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_Z80, SLOT_RAM, 0x0000u, 0xBFE0u, COPROC_CPU_CFG_RESET };
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) goto fail;
    }

    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_Z80_IO | COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = 0x0000u;
        ih.io_hi      = 0x00FFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.mbox_off   = TI86_IO_VM_io_mbox;
        ih.entry_pc   = TI86_IO_VM_ENTRY_main;
        ih.stack_top  = TI86_IO_VM_STACK_TOP;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) goto fail;
    }

    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    g_has_prog = load_prog;
    g_keypad_mode = load_prog ? 0u : 1u;
    g_scan_y = 0u;
    g_emu_running = 1u;
    g_machine_lost = 0u;
    g_force_pending = 1u;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 1u;

fail:
    /* RAM was wiped first: the old machine is gone, so it must not be resumed or hosted */
    g_emu_running = 0u;
    g_machine_lost = 1u;
    g_prog_in_spiram = 0u; g_prog_size = 0ul; g_prog_crc32 = 0ul;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

static void cp_remap_real_rom_bank(uint8_t which, uint8_t bank_val) {
    if (!g_real_rom || g_rom_pages <= 8u) return;
    uint16_t max_banks = (uint16_t)(g_rom_pages >> 2);
    if (max_banks == 0u) max_banks = 1u;
    uint8_t first_pg = (which == 0u) ? 4u : 8u;
    uint8_t is_ram = 0u;
    uint16_t page_num = (uint16_t)(bank_val & 0x3Fu);

    if (g_calc_model <= MODEL_TI85) {
        if (bank_val & 0x40u) is_ram = 1u;
    } else if (g_calc_model == MODEL_TI83P || g_calc_model == MODEL_TI84P || g_calc_model == MODEL_TI73) {
        if (bank_val & 0x80u) is_ram = 1u;
    } else if (g_calc_model == MODEL_TI83) {
        if (bank_val & 0x80u) is_ram = 1u;
        page_num = (uint16_t)(bank_val & 0x0Fu);
    } else if (g_calc_model == MODEL_TI81) {
        page_num = (uint16_t)(bank_val & 1u);
    }

    struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[4]; } mm;
    memset(&mm, 0, sizeof(mm));
    mm.h.enabled = 1u; mm.h.first_page = first_pg; mm.h.page_count = 4u;
    for (uint8_t i = 0u; i < 4u; i++) {
        if (is_ram) {
            mm.r[i].kind = COPROC_MAP_ARENA_RW;
            mm.r[i].slot_id = SLOT_RAM;
            mm.r[i].slot_off = (uint16_t)(i * 4096u);
        } else {
            uint16_t b = (uint16_t)(page_num % max_banks);
            mm.r[i].kind = COPROC_MAP_FLASH_RO;
            mm.r[i].slot_off = (uint16_t)(g_flash_base_pg + b * 4u + i);
        }
    }
    (void)cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK);
}

/* =========================================================================
 * Bitwise CRC32 + SD Scanner & Loader (.86P / .85S / .8XP / .83P / .82P / .ROM)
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

static uint8_t is_ti_ext(const char *fn) {
    const char *d = strrchr(fn, '.');
    if (!d) return 0u;
    if (d[1] == '8' && (d[2] == '6' || d[2] == '5' || d[2] == 'X' || d[2] == '3' || d[2] == '2')) return 1u;
    if (d[1] == '7' && d[2] == '3') return 1u;
    if (strcmp_P(d, PSTR(".ROM")) == 0 || strcmp_P(d, PSTR(".BIN")) == 0) return 1u;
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
            if (!is_ti_ext(fno.fname)) continue;
            strncpy(g_sd_names[g_sd_count], fno.fname, 12u);
            g_sd_names[g_sd_count][12] = 0;
            g_sd_count++;
        }
    }
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

static uint8_t load_prog_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 16ul || fsize > UTI86_NET_ROM_MAX) return 0u;
    if (g_real_rom && !cp_upload_open_os_flash()) { g_emu_running = 0u; g_machine_lost = 1u; return 0u; } /* OS flash half-written */
    g_prog_size = fsize;
    g_prog_crc32 = fcrc;
    g_prog_in_spiram = 1u;
    g_calc_model = model_from_filename(fname);
    strncpy(g_prog_name, fname, 12u); g_prog_name[12] = 0;
    return cp_reset_ti_cpu(1u);
}

static uint8_t sd_load_file(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_open(fname); spi_restore_fast();
    if (fr != FR_OK) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
    uint32_t fsz = g_fs.fsize;
    if (fsz < 16ul) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }

    /* Real TI system ROM (.ROM / .BIN >= 32 KiB) -> stream directly into Flash! */
    const char *dot = strrchr(fname, '.');
    if (dot && (strcmp_P(dot, PSTR(".ROM")) == 0 || strcmp_P(dot, PSTR(".BIN")) == 0) && fsz >= 32768ul) {
        g_calc_model = model_from_filename(fname);
        uint32_t lim = (fsz > 524288ul) ? 524288ul : fsz;
        uint32_t done = 0ul;
        while (done < lim) {
            UINT br = 0u;
            fr = pf_read(g_io_buf, 256u, &br); spi_restore_fast();
            if (fr != FR_OK || br == 0u) break;
            if (!cp_flash_write_chunk(UTI86_FLASH_OS + done, g_io_buf, (uint16_t)br)) {
                /* the OS flash the running machine executes is half-written */
                g_emu_running = 0u; g_machine_lost = 1u;
                SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
                return 0u;
            }
            done += br;
        }
        g_real_rom = 1u;
        g_rom_pages = (uint16_t)((done + 4095ul) >> 12);
        if (g_rom_pages < 8u) g_rom_pages = 8u;
        g_prog_in_spiram = 0u; g_prog_size = done; g_prog_crc32 = 0ul;
        strncpy(g_prog_name, fname, 12u); g_prog_name[12] = 0;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return cp_reset_ti_cpu(0u);
    }

    /* TI user program (.86P / .85S / .8XP / .83P / .82P) -> SPI-RAM bank 1 */
    if (fsz > UTI86_NET_ROM_MAX) fsz = UTI86_NET_ROM_MAX;
    uint32_t done = 0ul, crc = 0xFFFFFFFFul;
    while (done < fsz) {
        UINT br = 0u;
        uint16_t want = (fsz - done > 256ul) ? 256u : (uint16_t)(fsz - done);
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

/* =========================================================================
 * EmuNet Protocol Client (UMX Stream 0, Platform "ti86" + Party Lobby v2!)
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
    uint8_t hello[6] = { EN_C_HELLO, 4u, 't', 'i', '8', '6' };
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
    if (sz < 16ul || sz > UTI86_NET_ROM_MAX) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t req[8]; req[0] = EN_C_GET_ROM; req[1] = idx;
    fb_draw_text_row(136u, 8u, PSTR("DOWNLOADING PROG... "), COL_CYAN, COL_BLACK, 1u, 1u);
    while (off < sz) {
        wr_le32(req + 2u, off); wr_le16(req + 6u, 192u);
        if (!emunet_send(req, sizeof(req))) return 0u;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_DATA, 180u, &d, &dl) || dl < 6u || d[1] != idx) return 0u;
        if (rd_le32(d + 2u) != off) return 0u; /* reply must answer the requested offset */
        uint16_t clen = (uint16_t)(dl - 6u); if (clen == 0u) break;
        if (off + clen > sz) clen = (uint16_t)(sz - off);
        crc = crc32_update(crc, d + 6u, clen);
        g_prog_in_spiram = 0u; /* staged mirror is being overwritten */
        UosSpiWrite(1u, (uint16_t)off, d + 6u, clen);
        off += clen;
    }
    if (off != sz) return 0u;
    if ((crc ^ 0xFFFFFFFFul) != g_pub_crcs[idx]) return 0u; /* must match the catalog CRC */
    return load_prog_from_spiram(sz, crc ^ 0xFFFFFFFFul, g_pub_names[idx]);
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

/* Party Lobby v2 Callbacks (common/emunet_party.h) */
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
    g_prog_in_spiram = 0u; /* staged mirror is being overwritten by a peer transfer */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    ep_cb_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    UTI86_NET_ROM_MAX,
    COL_BLACK, COL_BLUE, COL_BLUE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

/* =========================================================================
 * 3-Tab Multi-TI Browser UI ([SD] / [PUBLIC] / [NET2P] + Model Switcher)
 * ========================================================================= */
static void draw_browser_ui(void) {
    uti86_video_set_palette(UTI86_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 14u, COL_BLUE);
    char hdr[27], mname[7];
    strcpy_P(mname, k_model_names[g_calc_model]);
    memcpy(hdr, "UTI-86  MODEL:", 14);
    memcpy(hdr + 14, mname, 6);
    hdr[20] = 0;
    fb_draw_text_row(4u, 4u, hdr, COL_YELLOW, COL_BLUE, 0u, 0u);

    fb_fill_rows(15u, 11u, COL_DGRAY);
    fb_draw_text_row(17u, 4u,   PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(17u, 40u,  PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(17u, 102u, PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);

    if (g_menu_tab == TAB_SD) {
        uint8_t s0 = (g_sd_sel == 0u);
        fb_draw_text_row(30u, 4u, PSTR("> OPEN OS CALC / GRAPH"), s0 ? COL_YELLOW : COL_CYAN,
                         s0 ? COL_DGREEN : COL_BLACK, 1u, 1u);
        if (!g_sd_ok) {
            fb_draw_text_row(46u, 4u, PSTR("NO SD CARD DETECTED"), COL_RED, COL_BLACK, 1u, 0u);
        } else if (g_sd_count == 0u) {
            fb_draw_text_row(46u, 4u, PSTR("NO .86P/.8XP/.ROM"), COL_LGRAY, COL_BLACK, 1u, 0u);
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
            fb_draw_text_row(46u, 4u, g_net_conn ? PSTR("NO PUBLIC TI PROGS") : PSTR("OFFLINE (Y:RETRY)"),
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
                    if (g_real_rom) (void)cp_upload_open_os_flash();
                    g_prog_in_spiram = 0u; g_prog_size = 0ul;
                    strcpy_P(g_prog_name, PSTR("OPEN OS"));
                    ok = cp_reset_ti_cpu(0u);
                } else {
                    fb_draw_text_row(136u, 8u, PSTR("LOADING TI FILE...  "), COL_CYAN, COL_BLACK, 1u, 1u);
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

        if ((pr & (BTN_B | BTN_START)) && saved_running && !g_machine_lost) {
            g_emu_running = 1u; g_in_browser = 0u;
            restore_live_faceplate();
            /* Force full LCD strip redraw after returning from browser */
            uint8_t f = (uint8_t)(1u | (g_real_rom ? 4u : 0u));
            (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, (uint16_t)(TI86_IO_VM_host_in + 7u),
                                        TI86_IO_VM_DATA_BYTES, &f, 1u, 1u);
            g_scan_y = 0u; g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

/* =========================================================================
 * Input Encoding, 64-Line Dirty-RLE LCD Pump & Coproc Boot
 * ========================================================================= */
static void build_host_in(uint16_t p1_j, uint16_t p2_j, uint8_t p2_en, uint8_t hi[16]) {
    memset(hi, 0, 16u);
    for (uint8_t g = 0u; g < 7u; g++) hi[g] = (g_net_state == NET_PLAYING) ? 0xFFu : g_kb_ti[g];

    if (g_keypad_mode) {
        uint8_t idx = (uint8_t)(g_vk_row * 5u + g_vk_col);
        uint8_t pressed = (p1_j & (BTN_A | BTN_B)) ? 1u : 0u;
        if (pressed != g_vk_pressed) { g_vk_pressed = pressed; g_vk_dirty = 1u; }
        if (pressed) {
            uint8_t g = pgm_read_byte(&k_vkeys[idx].grp);
            uint8_t b = pgm_read_byte(&k_vkeys[idx].bit);
            hi[g] &= (uint8_t)~(1u << b);
        }
        if (p1_j & BTN_Y)  hi[1] &= (uint8_t)~(1u << 0); /* ENTER */
        if (p1_j & BTN_X)  hi[6] &= (uint8_t)~(1u << 0); /* GRAPH */
        if (p1_j & BTN_SL) hi[1] &= (uint8_t)~(1u << 6); /* CLEAR */
        if (p1_j & BTN_SR) hi[6] &= (uint8_t)~(1u << 5); /* 2ND */
    } else {
        if (p1_j & BTN_DOWN)  hi[0] &= (uint8_t)~(1u << 0);
        if (p1_j & BTN_LEFT)  hi[0] &= (uint8_t)~(1u << 1);
        if (p1_j & BTN_RIGHT) hi[0] &= (uint8_t)~(1u << 2);
        if (p1_j & BTN_UP)    hi[0] &= (uint8_t)~(1u << 3);
        if (p1_j & (BTN_A | BTN_B)) hi[6] &= (uint8_t)~(1u << 5); /* 2ND */
        if (p1_j & BTN_Y)     hi[5] &= (uint8_t)~(1u << 7);       /* ALPHA */
        if (p1_j & BTN_X)     hi[1] &= (uint8_t)~(1u << 0);       /* ENTER */
        if (p1_j & BTN_SL)    hi[1] &= (uint8_t)~(1u << 6);       /* CLEAR */
        if (p1_j & BTN_SR)    hi[6] &= (uint8_t)~(1u << 6);       /* MODE */
    }

    hi[7] = (uint8_t)((g_real_rom ? 4u : 0u) | (g_force_pending ? 1u : 0u));
    g_force_pending = 0u; /* the upload after build_host_in is followed by this frame's CPU_STEP */
    if (p2_en) {
        uint8_t p2 = 0x7Fu;
        if (p2_j & BTN_DOWN)  p2 &= (uint8_t)~(1u << 0);
        if (p2_j & BTN_LEFT)  p2 &= (uint8_t)~(1u << 1);
        if (p2_j & BTN_RIGHT) p2 &= (uint8_t)~(1u << 2);
        if (p2_j & BTN_UP)    p2 &= (uint8_t)~(1u << 3);
        if (p2_j & BTN_A)     p2 &= (uint8_t)~(1u << 4);
        if (p2_j & BTN_B)     p2 &= (uint8_t)~(1u << 5);
        if (p2_j & BTN_START) p2 &= (uint8_t)~(1u << 6);
        hi[8] = p2;
    } else {
        hi[8] = 0xFFu;
    }
    hi[9] = g_calc_model;
}

static void ti_pull_lcd_strips(void) {
    /* Pull ONLY the 64 active LCD rows (y = 6..69) using COPROC_FB_PACK_DIRTY_RLE! */
    uint8_t x_byte = (g_calc_model <= MODEL_TI85) ? 8u : 16u;
    uint8_t w_byte = (g_calc_model <= MODEL_TI85) ? 64u : 48u;
    uint16_t scanned = 0u, off_y = g_scan_y;

    for (uint8_t sent = 0u; sent < 16u && scanned < UTI86_LCD_LINES; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (off_y >= UTI86_LCD_LINES) off_y = 0u;
        uint16_t want = (uint16_t)(UTI86_LCD_LINES - off_y);
        if (want > 32u) want = 32u;
        if (want > (uint16_t)(UTI86_LCD_LINES - scanned)) want = (uint16_t)(UTI86_LCD_LINES - scanned);

        coproc_cmd_fb_read_lines_t req = {
            (uint16_t)(UTI86_LCD_Y0 + off_y), want,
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
            uint16_t dy = (uint16_t)(UTI86_LCD_Y0 + off_y + i);
            /* Write ONLY active LCD glass bytes so charcoal case & navy bezel stay untouched! */
            UosSpiWrite(0u, (uint16_t)(dy * COLECO_FB_STRIDE + x_byte), g_row_buf + x_byte, w_byte);
        }
        if (lc == 0u) lc = 1u;
        off_y = (uint16_t)(off_y + lc); if (off_y >= UTI86_LCD_LINES) off_y = 0u;
        scanned = (uint16_t)(scanned + lc);
    }
    g_scan_y = (uint8_t)off_y;
}

static uint8_t uti86_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, UTI86_RX_CAP);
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
    (void)cp_flash_open_scratch();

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

    if (!cp_upload_vm_and_os()) { g_init_err = 6u; goto fail; }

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

    uti86_video_set_palette(UTI86_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLUE);
    fb_draw_text_row(30u, 14u, PSTR("UTI-86 MULTI-TI CALC"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_draw_text_row(46u, 8u,  PSTR("86/85/84/83/82/73/81"), COL_CYAN, COL_BLUE, 1u, 1u);
    fb_draw_text_row(64u, 14u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLUE, 1u, 1u);

    (void)sd_mount_safe();
    sd_scan_files();
    fb_draw_text_row(80u, 14u, g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLUE, 1u, 1u);

    if (!uti86_coproc_init()) {
        char err[24]; strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u)); err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(100u, 14u, err, COL_RED, COL_BLUE, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    /* Boot straight into TI-86 (128x64) Open OS Calculator! Press START for Browser/Models/Games */
    cp_reset_ti_cpu(0u);
    restore_live_faceplate();
    g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0), j1 = ReadJoypad(1);
        uint16_t e0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        /* START or Tab/F12 -> Open 3-Tab Browser / Model Switcher / Party Lobby */
        if ((e0 & BTN_START) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            if (g_net_state == NET_PLAYING) {
                uti86_video_set_palette(UTI86_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { restore_live_faceplate(); continue; }
                if (act == EP_PAUSE_LOBBY) {
                    g_net_state = NET_LOBBY; g_in_browser = 1u;
                    if (!emunet_party_resume(&g_ep_ops)) run_browser();
                    continue;
                }
            }
            run_browser();
            continue;
        }

        /* SELECT -> Toggle [KEYP] Virtual Keypad <-> [GAME] Game Pad Mode */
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
                            g_net_state = NET_LOBBY; g_in_browser = 1u; uti86_video_set_palette(UTI86_PAL_MENU);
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
                g_net_p1_j = g_net_ring[slot].p1;
                g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u;
                g_net_exec_step++;
                uint8_t pkt[5]; pkt[0] = EN_C_INPUT;
                wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt));
                g_net_accum_j = 0u;
            }
            g_net_subframe = (uint8_t)((g_net_subframe + 1u) % NET_STEP_FRAMES);
            p1_j = g_net_p1_j; p2_j = g_net_p2_j; p2_en = 1u;
        }

        uint8_t hi[16];
        build_host_in(p1_j, p2_j, p2_en, hi);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, TI86_IO_VM_host_in,
                                    TI86_IO_VM_DATA_BYTES, hi, 16u, 1u);

        uint32_t rem = UTI86_FRAME_CYC;
        for (uint8_t guard = 0u; guard < 6u && rem > 0ul; guard++) {
            coproc_cmd_cpu_step_t st = { rem, 0u, 0u };
            if (!cp_send_cmd(COPROC_CMD_CPU_STEP, &st, sizeof(st), COPROC_RSP_CPU_RESULT)) break;
            if (g_rx.hdr.length >= sizeof(coproc_rsp_cpu_result_t)) {
                coproc_rsp_cpu_result_t cr;
                memcpy(&cr, ucp_avr_rx_payload(&g_rx), sizeof(cr));
                if (cr.status == COPROC_CPU_STATUS_IO_TRAP) {
                    cp_remap_real_rom_bank((uint8_t)(cr.fault_page & 0xFFu), (uint8_t)(cr.fault_page >> 8));
                    if (cr.cycles_run < rem) rem -= cr.cycles_run;
                    else rem = 0ul;
                    continue;
                }
            }
            break;
        }

        ti_pull_lcd_strips();
        if (g_vk_dirty) calc_draw_keypad();
next_frame:;
    }
    return 0;
}
