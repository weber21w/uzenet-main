/*
 * ag_hud.c - Crisp pixel-exact 16-color 4bpp 4x8 font & Clubhouse HUD for ArduGolf.
 *
 * Uses 160x112 4bpp (80 B/scanline, 40 character columns of 4x8 pixels).
 * Buffers a 40-char band descriptor (chars + fg/bg nibbles = 80 B) and optional
 * pixel bar, then rasterizes 8 scanlines directly into SPI RAM with zero extra SRAM!
 */
#include "ag_hud.h"
#include "ag_coproc.h"
#include "spiram.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

static const uint8_t FONT4X8[64][8] PROGMEM = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x40,0x40,0x40,0x40,0x40,0x00,0x40,0x00}, /* '!' */
    {0xA0,0xA0,0x00,0x00,0x00,0x00,0x00,0x00}, /* '"' */
    {0xA0,0xF0,0xA0,0xA0,0xF0,0xA0,0x00,0x00}, /* '#' */
    {0x40,0xF0,0xC0,0x60,0xF0,0x40,0x00,0x00}, /* '$' */
    {0x90,0x20,0x40,0x40,0x80,0x90,0x00,0x00}, /* '%' */
    {0x60,0x90,0x60,0xD0,0x90,0x70,0x00,0x00}, /* '&' */
    {0x40,0x40,0x00,0x00,0x00,0x00,0x00,0x00}, /* '\'' */
    {0x20,0x40,0x40,0x40,0x40,0x20,0x00,0x00}, /* '(' */
    {0x40,0x20,0x20,0x20,0x20,0x40,0x00,0x00}, /* ')' */
    {0x00,0xA0,0x40,0xE0,0x40,0xA0,0x00,0x00}, /* '*' */
    {0x00,0x40,0x40,0xE0,0x40,0x40,0x00,0x00}, /* '+' */
    {0x00,0x00,0x00,0x00,0x00,0x40,0x40,0x80}, /* ',' */
    {0x00,0x00,0x00,0xE0,0x00,0x00,0x00,0x00}, /* '-' */
    {0x00,0x00,0x00,0x00,0x00,0x40,0x40,0x00}, /* '.' */
    {0x10,0x20,0x20,0x40,0x40,0x80,0x00,0x00}, /* '/' */
    {0x60,0x90,0xB0,0xD0,0x90,0x60,0x00,0x00}, /* '0' */
    {0x40,0xC0,0x40,0x40,0x40,0xE0,0x00,0x00}, /* '1' */
    {0xE0,0x10,0x60,0x80,0x80,0xF0,0x00,0x00}, /* '2' */
    {0xE0,0x10,0x60,0x10,0x10,0xE0,0x00,0x00}, /* '3' */
    {0x90,0x90,0xF0,0x10,0x10,0x10,0x00,0x00}, /* '4' */
    {0xF0,0x80,0xE0,0x10,0x10,0xE0,0x00,0x00}, /* '5' */
    {0x70,0x80,0xE0,0x90,0x90,0x60,0x00,0x00}, /* '6' */
    {0xF0,0x10,0x20,0x40,0x40,0x40,0x00,0x00}, /* '7' */
    {0x60,0x90,0x60,0x90,0x90,0x60,0x00,0x00}, /* '8' */
    {0x60,0x90,0x70,0x10,0x10,0xE0,0x00,0x00}, /* '9' */
    {0x00,0x40,0x40,0x00,0x40,0x40,0x00,0x00}, /* ':' */
    {0x00,0x40,0x00,0x00,0x40,0x40,0x80,0x00}, /* ';' */
    {0x20,0x40,0x80,0x40,0x20,0x00,0x00,0x00}, /* '<' */
    {0x00,0x00,0xE0,0x00,0xE0,0x00,0x00,0x00}, /* '=' */
    {0x80,0x40,0x20,0x40,0x80,0x00,0x00,0x00}, /* '>' */
    {0x60,0x90,0x20,0x40,0x00,0x40,0x00,0x00}, /* '?' */
    {0x60,0x90,0xB0,0xB0,0x80,0x70,0x00,0x00}, /* '@' */
    {0x60,0x90,0x90,0xF0,0x90,0x90,0x00,0x00}, /* 'A' */
    {0xE0,0x90,0xE0,0x90,0x90,0xE0,0x00,0x00}, /* 'B' */
    {0x70,0x80,0x80,0x80,0x80,0x70,0x00,0x00}, /* 'C' */
    {0xE0,0x90,0x90,0x90,0x90,0xE0,0x00,0x00}, /* 'D' */
    {0xF0,0x80,0xE0,0x80,0x80,0xF0,0x00,0x00}, /* 'E' */
    {0xF0,0x80,0xE0,0x80,0x80,0x80,0x00,0x00}, /* 'F' */
    {0x70,0x80,0xB0,0x90,0x90,0x70,0x00,0x00}, /* 'G' */
    {0x90,0x90,0xF0,0x90,0x90,0x90,0x00,0x00}, /* 'H' */
    {0xE0,0x40,0x40,0x40,0x40,0xE0,0x00,0x00}, /* 'I' */
    {0x10,0x10,0x10,0x90,0x90,0x60,0x00,0x00}, /* 'J' */
    {0x90,0xA0,0xC0,0xA0,0x90,0x90,0x00,0x00}, /* 'K' */
    {0x80,0x80,0x80,0x80,0x80,0xF0,0x00,0x00}, /* 'L' */
    {0x90,0xF0,0xF0,0x90,0x90,0x90,0x00,0x00}, /* 'M' */
    {0x90,0xD0,0xF0,0xB0,0x90,0x90,0x00,0x00}, /* 'N' */
    {0x60,0x90,0x90,0x90,0x90,0x60,0x00,0x00}, /* 'O' */
    {0xE0,0x90,0x90,0xE0,0x80,0x80,0x00,0x00}, /* 'P' */
    {0x60,0x90,0x90,0xB0,0x60,0x10,0x00,0x00}, /* 'Q' */
    {0xE0,0x90,0x90,0xE0,0xA0,0x90,0x00,0x00}, /* 'R' */
    {0x70,0x80,0x60,0x10,0x10,0xE0,0x00,0x00}, /* 'S' */
    {0xE0,0x40,0x40,0x40,0x40,0x40,0x00,0x00}, /* 'T' */
    {0x90,0x90,0x90,0x90,0x90,0x60,0x00,0x00}, /* 'U' */
    {0x90,0x90,0x90,0x90,0x60,0x60,0x00,0x00}, /* 'V' */
    {0x90,0x90,0x90,0xF0,0xF0,0x90,0x00,0x00}, /* 'W' */
    {0x90,0x90,0x60,0x60,0x90,0x90,0x00,0x00}, /* 'X' */
    {0x90,0x90,0x60,0x40,0x40,0x40,0x00,0x00}, /* 'Y' */
    {0xF0,0x10,0x20,0x40,0x80,0xF0,0x00,0x00}, /* 'Z' */
    {0x60,0x40,0x40,0x40,0x40,0x60,0x00,0x00}, /* '[' */
    {0x80,0x40,0x40,0x20,0x20,0x10,0x00,0x00}, /* '\\' */
    {0x60,0x20,0x20,0x20,0x20,0x60,0x00,0x00}, /* ']' */
    {0x40,0xA0,0x00,0x00,0x00,0x00,0x00,0x00}, /* '^' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0xF0,0x00}, /* '_' */
};

/* Reuse g_shared_scratch[0..159] for the 40-char band descriptor + 80B scanline */
#define g_band_ch    (&g_shared_scratch[0])   /* 40 B: glyph index 0..63 */
#define g_band_attr  (&g_shared_scratch[40])  /* 40 B: (fg << 4) | bg */
#define g_band_line  (&g_shared_scratch[80])  /* 80 B: rendered 4bpp scanline */

static uint32_t g_hud_fb_target = 0xFFFFFFFFUL;
static uint8_t  g_bar_en = 0u;
static uint8_t  g_bar_x0 = 0u, g_bar_w = 0u, g_bar_fill = 0u;
static uint8_t  g_bar_c_fill = 0u, g_bar_c_trk = 0u, g_bar_c_bdr = 0u;

void ag_hud_set_target_fb(uint32_t fb_base) {
    g_hud_fb_target = fb_base;
}

static void write_line_to_fb(uint8_t y, const uint8_t *line80) {
    uint32_t ofs = (uint32_t)y * ROW_BYTES;
    if (g_hud_fb_target == 0xFFFFFFFFUL) {
        spiram_write_block(SPIRAM_FB0_BASE + ofs, line80, ROW_BYTES);
        spiram_write_block(SPIRAM_FB1_BASE + ofs, line80, ROW_BYTES);
    } else {
        spiram_write_block(g_hud_fb_target + ofs, line80, ROW_BYTES);
    }
}

void ag_hud_fill_lines(uint8_t y0, uint8_t line_count, uint8_t bg_idx) {
    if (g_hud_fb_target == 0xFFFFFFFFUL) {
        spiram_fill_4bpp(SPIRAM_FB0_BASE, y0, line_count, bg_idx);
        spiram_fill_4bpp(SPIRAM_FB1_BASE, y0, line_count, bg_idx);
    } else {
        spiram_fill_4bpp(g_hud_fb_target, y0, line_count, bg_idx);
    }
}

void ag_hud_begin_band(uint8_t bg_idx) {
    uint8_t attr = (uint8_t)(((bg_idx & 0x0Fu) << 4) | (bg_idx & 0x0Fu));
    for (uint8_t c = 0u; c < TEXT_COLS; c++) {
        g_band_ch[c]   = 0u;
        g_band_attr[c] = attr;
    }
    g_bar_en = 0u;
}

void ag_hud_band_char(uint8_t col, char ch, uint8_t fg_idx, uint8_t bg_idx) {
    if (col >= TEXT_COLS) return;
    uint8_t uc = (uint8_t)ch;
    if (uc >= 'a' && uc <= 'z') uc = (uint8_t)(uc - 32u);
    if (uc < 32u || uc > 95u) uc = '?';
    g_band_ch[col]   = (uint8_t)(uc - 32u);
    g_band_attr[col] = (uint8_t)(((fg_idx & 0x0Fu) << 4) | (bg_idx & 0x0Fu));
}

void ag_hud_band_str(uint8_t col, const char *s, uint8_t fg_idx, uint8_t bg_idx) {
    while (*s && col < TEXT_COLS) ag_hud_band_char(col++, *s++, fg_idx, bg_idx);
}

void ag_hud_band_pstr(uint8_t col, const char *ps, uint8_t fg_idx, uint8_t bg_idx) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && col < TEXT_COLS) {
        ag_hud_band_char(col++, c, fg_idx, bg_idx);
    }
}

void ag_hud_band_u16(uint8_t col, uint16_t val, uint8_t min_digits, uint8_t fg_idx, uint8_t bg_idx) {
    char tmp[6];
    uint8_t n = 0u;
    do {
        tmp[n++] = (char)('0' + (val % 10u));
        val /= 10u;
    } while (val > 0u && n < 5u);
    while (n < min_digits && n < 5u) tmp[n++] = '0';
    while (n > 0u && col < TEXT_COLS) ag_hud_band_char(col++, tmp[--n], fg_idx, bg_idx);
}

void ag_hud_band_bar(uint8_t col0, uint8_t cols, uint8_t fill_px,
                     uint8_t fill_idx, uint8_t track_idx, uint8_t border_idx) {
    g_bar_en     = 1u;
    g_bar_x0     = (uint8_t)(col0 * 4u);
    g_bar_w      = (uint8_t)(cols * 4u);
    g_bar_fill   = (fill_px > g_bar_w) ? g_bar_w : fill_px;
    g_bar_c_fill = (uint8_t)(fill_idx & 0x0Fu);
    g_bar_c_trk  = (uint8_t)(track_idx & 0x0Fu);
    g_bar_c_bdr  = (uint8_t)(border_idx & 0x0Fu);
}

static inline void set_px4(uint8_t *line80, uint8_t x, uint8_t col) {
    uint8_t bi = (uint8_t)(x >> 1);
    if (x & 1u) line80[bi] = (uint8_t)((line80[bi] & 0xF0u) | (col & 0x0Fu));
    else        line80[bi] = (uint8_t)((line80[bi] & 0x0Fu) | ((col & 0x0Fu) << 4));
}

void ag_hud_flush_band(uint8_t y0) {
    for (uint8_t sy = 0u; sy < 8u; sy++) {
        uint8_t y = (uint8_t)(y0 + sy);
        if (y >= VIDEO_H) break;
        for (uint8_t c = 0u; c < TEXT_COLS; c++) {
            uint8_t bits = pgm_read_byte(&FONT4X8[g_band_ch[c]][sy]);
            uint8_t attr = g_band_attr[c];
            uint8_t fg = (uint8_t)(attr >> 4);
            uint8_t bg = (uint8_t)(attr & 0x0Fu);
            uint8_t p0 = (bits & 0x80u) ? fg : bg;
            uint8_t p1 = (bits & 0x40u) ? fg : bg;
            uint8_t p2 = (bits & 0x20u) ? fg : bg;
            uint8_t p3 = (bits & 0x10u) ? fg : bg;
            g_band_line[c * 2u + 0u] = (uint8_t)((p0 << 4) | p1);
            g_band_line[c * 2u + 1u] = (uint8_t)((p2 << 4) | p3);
        }
        if (g_bar_en && sy >= 1u && sy <= 6u) {
            for (uint8_t dx = 0u; dx < g_bar_w; dx++) {
                uint8_t x = (uint8_t)(g_bar_x0 + dx);
                if (x >= VIDEO_W) break;
                uint8_t col;
                if (sy == 1u || sy == 6u || dx == 0u || dx == (uint8_t)(g_bar_w - 1u)) {
                    col = g_bar_c_bdr;
                } else {
                    col = (dx <= g_bar_fill) ? g_bar_c_fill : g_bar_c_trk;
                }
                set_px4(g_band_line, x, col);
            }
        }
        write_line_to_fb(y, g_band_line);
    }
}

void ag_hud_draw_topbar(const char *course_name, uint8_t hole_num, uint8_t total_holes,
                        uint8_t par, uint8_t stroke, uint8_t online_mode,
                        uint8_t is_my_turn, uint8_t fine_aim) {
    uint8_t bg = COL_WATER_DEEP;
    ag_hud_begin_band(bg);

    /* Short course label on cols 1..7 ("CLASSIC" for "ArduGolf Classic") */
    const char *lbl = course_name;
    if (lbl[0] == 'A' && lbl[4] == 'G' && lbl[8] == ' ' && lbl[9]) lbl += 9;
    for (uint8_t i = 0u; i < 7u && lbl[i]; i++) {
        ag_hud_band_char((uint8_t)(1u + i), lbl[i], COL_GOLD, bg);
    }

    /* H01/18 */
    ag_hud_band_char(9u, 'H', COL_CYAN, bg);
    ag_hud_band_u16(10u, hole_num, 2u, COL_WHITE, bg);
    ag_hud_band_char(12u, '/', COL_CYAN, bg);
    ag_hud_band_u16(13u, total_holes, 2u, COL_CYAN, bg);

    /* PAR 3 */
    ag_hud_band_pstr(16u, PSTR("PAR"), COL_GRASS_LIT, bg);
    ag_hud_band_u16(20u, par, 1u, COL_WHITE, bg);

    /* STK 01 */
    ag_hud_band_pstr(22u, PSTR("STK"), COL_GOLD, bg);
    ag_hud_band_u16(26u, stroke, 2u, COL_WHITE, bg);

    /* Status badge cols 29..39 */
    if (online_mode) {
        if (is_my_turn) ag_hud_band_pstr(29u, PSTR(" YOUR TURN "), COL_WHITE, COL_GRASS_DARK);
        else            ag_hud_band_pstr(29u, PSTR(" PEER TURN "), COL_GOLD,  COL_WALL_DARK);
    } else if (fine_aim) {
        ag_hud_band_pstr(29u, PSTR(" FINE AIM  "), COL_BLACK, COL_CYAN);
    } else {
        ag_hud_band_pstr(30u, PSTR("ARDUGOLF"), COL_GRASS_LIT, bg);
    }

    ag_hud_flush_band(0u);
}

void ag_hud_draw_bottom(uint8_t power, uint8_t fine_aim, uint8_t guide_on,
                        uint8_t music_on, uint8_t audio_on,
                        uint8_t online_mode, uint8_t peer_strokes,
                        const char *toast_p) {
    /* Band 1 (y = 96..103): Power meter + numeric power + Peer / Fine badge */
    uint8_t bg1 = COL_GRASS_DARK;
    ag_hud_begin_band(bg1);
    ag_hud_band_pstr(1u, PSTR("PWR"), COL_GOLD, bg1);

    /* 18 cols = 72 px bar (cols 5..22) */
    uint8_t fill_px = (uint8_t)(((uint16_t)power * 70u) / 128u);
    uint8_t pcol = (power < 56u) ? COL_GRASS_LIT
                 : (power < 96u) ? COL_GOLD
                 : COL_RED;
    ag_hud_band_bar(5u, 18u, fill_px, pcol, COL_BLACK, COL_WALL_LIT);

    ag_hud_band_u16(24u, power, 3u, COL_WHITE, bg1);
    if (online_mode) {
        ag_hud_band_pstr(29u, PSTR("PEER:"), COL_CYAN, bg1);
        ag_hud_band_u16(34u, peer_strokes, 2u, COL_WHITE, bg1);
    } else if (fine_aim) {
        ag_hud_band_pstr(29u, PSTR("[FINE]"), COL_CYAN, bg1);
    } else {
        ag_hud_band_pstr(29u, PSTR("L/R:FINE"), COL_SKY_HORIZ, bg1);
    }
    ag_hud_flush_band(HUD_Y_START);

    /* Band 2 (y = 104..111): Toast or crisp control strip */
    uint8_t bg2 = COL_BLACK;
    ag_hud_begin_band(bg2);
    if (toast_p && pgm_read_byte(toast_p) != '\0') {
        ag_hud_band_pstr(1u, toast_p, COL_GOLD, bg2);
    } else {
        ag_hud_band_pstr(1u, PSTR("A:SHOOT"), COL_WHITE, bg2);
        ag_hud_band_pstr(9u, PSTR("B:MENU"), COL_SKY_HORIZ, bg2);
        ag_hud_band_pstr(16u, guide_on ? PSTR("Y:GDE+") : PSTR("Y:GDE-"),
                         guide_on ? COL_CYAN : COL_HILL, bg2);
        ag_hud_band_pstr(24u, (music_on && audio_on) ? PSTR("X:MUS+") : PSTR("X:MUS-"),
                         (music_on && audio_on) ? COL_GOLD : COL_HILL, bg2);
        ag_hud_band_pstr(32u, PSTR("ST:OPT"), COL_GRASS_LIT, bg2);
    }
    ag_hud_flush_band((uint8_t)(HUD_Y_START + 8u));
}

void ag_hud_draw_banner_screen(const char *title_p, const char *line1_p,
                               const char *line2_p, uint8_t accent_idx) {
    ag_hud_fill_lines(0u, VIDEO_H, COL_WATER_DEEP);

    ag_hud_begin_band(accent_idx);
    ag_hud_band_pstr(3u, title_p, COL_GOLD, accent_idx);
    ag_hud_flush_band(16u);

    ag_hud_begin_band(COL_WATER_DEEP);
    ag_hud_band_pstr(2u, line1_p, COL_WHITE, COL_WATER_DEEP);
    ag_hud_flush_band(48u);

    ag_hud_begin_band(COL_WATER_DEEP);
    ag_hud_band_pstr(2u, line2_p, COL_CYAN, COL_WATER_DEEP);
    ag_hud_flush_band(68u);

    ag_hud_begin_band(accent_idx);
    ag_hud_band_pstr(3u, PSTR("16-COLOR 4BPP + ADPCM + UZENET V4"), COL_WHITE, accent_idx);
    ag_hud_flush_band(92u);
}
