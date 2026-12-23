/*
 * ag_hud.c - Crisp 256-color RGB332 4x8 CCC font & Clubhouse HUD for ArduGolf.
 *
 * Uses 192x112 (48x28 4x4 CCC blocks). Every 4x8 character occupies 1x2 blocks
 * with zero color bleed. Reuses g_shared_scratch[0..383] for two CCC block rows.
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

#define g_hud_row0 (&g_shared_scratch[0])
#define g_hud_row1 (&g_shared_scratch[ROW_BYTES])
static uint32_t g_hud_fb_target = 0xFFFFFFFFUL;

void ag_hud_set_target_fb(uint32_t fb_base) {
    g_hud_fb_target = fb_base;
}

static void row_clear(uint8_t *row, uint8_t bg) {
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row[2u * bx]      = bg;
        row[2u * bx + 1u] = bg;
        row[96u + bx]     = 0x00u;
        row[144u + bx]    = 0x00u;
    }
}

static void row_set_block(uint8_t *row, uint8_t bx, uint8_t fg, uint8_t bg, uint8_t phi, uint8_t plo) {
    if (bx >= BLOCKS_X) return;
    row[2u * bx]      = fg;
    row[2u * bx + 1u] = bg;
    row[96u + bx]     = phi;
    row[144u + bx]    = plo;
}

static void write_row_to_fb(uint8_t row_idx, const uint8_t *row) {
    uint32_t ofs = (uint32_t)row_idx * ROW_BYTES;
    if (g_hud_fb_target == 0xFFFFFFFFUL) {
        spiram_write_block(SPIRAM_FB0_BASE + ofs, row, ROW_BYTES);
        spiram_write_block(SPIRAM_FB1_BASE + ofs, row, ROW_BYTES);
    } else {
        spiram_write_block(g_hud_fb_target + ofs, row, ROW_BYTES);
    }
}

void ag_hud_fill_rows(uint8_t row0, uint8_t count, uint8_t bg) {
    if (g_hud_fb_target == 0xFFFFFFFFUL) {
        spiram_fill_ccc_color(SPIRAM_FB0_BASE, row0, count, bg);
        spiram_fill_ccc_color(SPIRAM_FB1_BASE, row0, count, bg);
    } else {
        spiram_fill_ccc_color(g_hud_fb_target, row0, count, bg);
    }
}

void ag_hud_begin_band(uint8_t bg) {
    row_clear(g_hud_row0, bg);
    row_clear(g_hud_row1, bg);
}

void ag_hud_band_char(uint8_t col, char ch, uint8_t fg, uint8_t bg) {
    if (col >= BLOCKS_X) return;
    uint8_t uc = (uint8_t)ch;
    if (uc >= 'a' && uc <= 'z') uc = (uint8_t)(uc - 32u);
    if (uc < 32u || uc > 95u) uc = '?';
    uint8_t idx = (uint8_t)(uc - 32u);
    uint8_t b0 = pgm_read_byte(&FONT4X8[idx][0]);
    uint8_t b1 = pgm_read_byte(&FONT4X8[idx][1]);
    uint8_t b2 = pgm_read_byte(&FONT4X8[idx][2]);
    uint8_t b3 = pgm_read_byte(&FONT4X8[idx][3]);
    uint8_t b4 = pgm_read_byte(&FONT4X8[idx][4]);
    uint8_t b5 = pgm_read_byte(&FONT4X8[idx][5]);
    uint8_t b6 = pgm_read_byte(&FONT4X8[idx][6]);
    uint8_t b7 = pgm_read_byte(&FONT4X8[idx][7]);
    row_set_block(g_hud_row0, col, fg, bg, (uint8_t)(b0 | (b1 >> 4)), (uint8_t)(b2 | (b3 >> 4)));
    row_set_block(g_hud_row1, col, fg, bg, (uint8_t)(b4 | (b5 >> 4)), (uint8_t)(b6 | (b7 >> 4)));
}

void ag_hud_band_str(uint8_t col, const char *s, uint8_t fg, uint8_t bg) {
    while (*s && col < BLOCKS_X) ag_hud_band_char(col++, *s++, fg, bg);
}

void ag_hud_band_pstr(uint8_t col, const char *ps, uint8_t fg, uint8_t bg) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && col < BLOCKS_X) {
        ag_hud_band_char(col++, c, fg, bg);
    }
}

void ag_hud_band_u16(uint8_t col, uint16_t val, uint8_t min_digits, uint8_t fg, uint8_t bg) {
    char tmp[6];
    uint8_t n = 0u;
    do {
        tmp[n++] = (char)('0' + (val % 10u));
        val /= 10u;
    } while (val > 0u && n < 5u);
    while (n < min_digits && n < 5u) tmp[n++] = '0';
    while (n > 0u && col < BLOCKS_X) ag_hud_band_char(col++, tmp[--n], fg, bg);
}

void ag_hud_band_hline(uint8_t sub_row, uint8_t col0, uint8_t cols, uint8_t fg, uint8_t bg) {
    uint8_t *r = (sub_row < 4u) ? g_hud_row0 : g_hud_row1;
    uint8_t bit = (uint8_t)(sub_row & 3u);
    uint8_t phi = (bit == 0u) ? 0xF0u : (bit == 1u ? 0x0Fu : 0x00u);
    uint8_t plo = (bit == 2u) ? 0xF0u : (bit == 3u ? 0x0Fu : 0x00u);
    for (uint8_t i = 0; i < cols && (uint8_t)(col0 + i) < BLOCKS_X; i++) {
        row_set_block(r, (uint8_t)(col0 + i), fg, bg, phi, plo);
    }
}

void ag_hud_flush_band(uint8_t row0) {
    write_row_to_fb(row0, g_hud_row0);
    write_row_to_fb((uint8_t)(row0 + 1u), g_hud_row1);
}

void ag_hud_draw_topbar(const char *course_name, uint8_t hole_num, uint8_t total_holes,
                        uint8_t par, uint8_t stroke, uint8_t online_mode,
                        uint8_t is_my_turn, uint8_t fine_aim) {
    const uint8_t bg = RGB332(0, 2, 1);
    const uint8_t gold = RGB332(7, 6, 1);
    const uint8_t white = RGB332(7, 7, 3);
    const uint8_t cyan = RGB332(2, 7, 3);
    const uint8_t lime = RGB332(2, 7, 1);

    ag_hud_begin_band(bg);
    /* Clean short course label on left (strip "ArduGolf " prefix and "(...)" suffix) */
    const char *cn = course_name;
    if ((cn[0] == 'A' || cn[0] == 'a') && (cn[1] == 'r' || cn[1] == 'R') &&
        cn[8] == ' ' && cn[9] != '\0') cn += 9;
    uint8_t c = 1u;
    for (uint8_t i = 0; i < 8u && cn[i] && cn[i] != '('; i++) {
        ag_hud_band_char(c++, cn[i], gold, bg);
    }
    ag_hud_band_pstr(11u, PSTR("H"), cyan, bg);
    ag_hud_band_u16(12u, hole_num, 2u, white, bg);
    ag_hud_band_char(14u, '/', cyan, bg);
    ag_hud_band_u16(15u, total_holes, 2u, cyan, bg);

    ag_hud_band_pstr(19u, PSTR("PAR"), lime, bg);
    ag_hud_band_u16(23u, par, 1u, white, bg);

    ag_hud_band_pstr(26u, PSTR("STK"), gold, bg);
    ag_hud_band_u16(30u, stroke, 2u, white, bg);

    if (online_mode) {
        if (is_my_turn) ag_hud_band_pstr(36u, PSTR("YOUR TURN"), RGB332(3, 7, 1), RGB332(0, 3, 0));
        else            ag_hud_band_pstr(36u, PSTR("PEER TURN"), RGB332(7, 5, 1), RGB332(2, 1, 0));
    } else if (fine_aim) {
        ag_hud_band_pstr(39u, PSTR("FINE AIM"), RGB332(7, 7, 1), RGB332(3, 2, 0));
    } else {
        ag_hud_band_pstr(38u, PSTR("ARDUGOLF"), RGB332(4, 7, 2), bg);
    }
    ag_hud_flush_band(0u);
}

void ag_hud_draw_bottom(uint8_t power, uint8_t fine_aim, uint8_t guide_on,
                        uint8_t music_on, uint8_t audio_on,
                        uint8_t online_mode, uint8_t peer_strokes,
                        const char *toast_p) {
    const uint8_t trim_bg = RGB332(3, 1, 0);
    const uint8_t trim_fg = RGB332(6, 4, 1);
    const uint8_t panel_bg = RGB332(1, 2, 0);
    const uint8_t white = RGB332(7, 7, 3);
    const uint8_t gold = RGB332(7, 6, 1);

    /* Row 23: 4px wood border trim strip */
    row_clear(g_hud_row0, trim_bg);
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row_set_block(g_hud_row0, bx, trim_fg, trim_bg, 0xF0u, 0x00u);
    }
    write_row_to_fb(HUD_ROW_START, g_hud_row0);

    /* Rows 24..25: Power Meter Bar + Numeric Power + Fine / Peer info */
    ag_hud_begin_band(panel_bg);
    ag_hud_band_pstr(1u, PSTR("PWR"), gold, panel_bg);
    /* 24-block (96px) smooth color-graded power bar covering power 0..128 */
    uint8_t filled_px = (uint8_t)(((uint16_t)power * 96u + 64u) >> 7);
    if (filled_px > 96u) filled_px = 96u;
    for (uint8_t bx = 0u; bx < 24u; bx++) {
        uint8_t col_x = (uint8_t)(5u + bx);
        uint8_t seg_px = (filled_px > (uint8_t)(bx * 4u)) ? (uint8_t)(filled_px - bx * 4u) : 0u;
        if (seg_px > 4u) seg_px = 4u;
        uint8_t bar_col;
        if (bx < 8u)       bar_col = RGB332(1, 7, 1); /* bright emerald */
        else if (bx < 15u) bar_col = RGB332(6, 7, 0); /* vivid yellow-lime */
        else if (bx < 20u) bar_col = RGB332(7, 4, 0); /* warm orange */
        else               bar_col = RGB332(7, 1, 0); /* hot crimson */
        uint8_t trough = RGB332(0, 1, 0);
        uint8_t mask = (seg_px == 4u) ? 0xFu : (seg_px == 3u ? 0xEu : (seg_px == 2u ? 0xCu : (seg_px == 1u ? 0x8u : 0x0u)));
        uint8_t phi = (uint8_t)((mask << 4) | mask);
        /* Top half (y=1..3) + bottom half (y=4..5) bordered inside 8px band */
        row_set_block(g_hud_row0, col_x, bar_col, trough, (uint8_t)(0x00u | mask), phi);
        row_set_block(g_hud_row1, col_x, bar_col, trough, phi, 0x00u);
    }
    ag_hud_band_u16(30u, power, 3u, white, panel_bg);
    if (fine_aim) {
        ag_hud_band_pstr(35u, PSTR("FINE"), RGB332(7, 7, 1), RGB332(4, 2, 0));
    } else if (online_mode) {
        ag_hud_band_pstr(35u, PSTR("PEER:"), RGB332(3, 6, 3), panel_bg);
        ag_hud_band_u16(40u, peer_strokes, 2u, white, panel_bg);
    } else {
        ag_hud_band_pstr(35u, PSTR("L/R:FINE"), RGB332(4, 6, 2), panel_bg);
    }
    ag_hud_flush_band((uint8_t)(HUD_ROW_START + 1u));

    /* Rows 26..27: Control badges or PROGMEM toast message */
    ag_hud_begin_band(RGB332(0, 1, 0));
    if (toast_p) {
        ag_hud_band_pstr(1u, toast_p, RGB332(7, 7, 1), RGB332(0, 1, 0));
    } else {
        ag_hud_band_pstr(1u, PSTR("A:SHOOT"), white, RGB332(0, 1, 0));
        ag_hud_band_pstr(10u, PSTR("B:VIEW"), RGB332(5, 6, 2), RGB332(0, 1, 0));
        ag_hud_band_pstr(18u, guide_on ? PSTR("Y:GUIDE ON") : PSTR("Y:GUIDE OFF"),
                         guide_on ? RGB332(2, 7, 3) : RGB332(3, 3, 1), RGB332(0, 1, 0));
        ag_hud_band_pstr(31u, (audio_on && music_on) ? PSTR("X:MUS ON") : PSTR("X:MUS OFF"),
                         (audio_on && music_on) ? RGB332(7, 6, 1) : RGB332(3, 3, 1), RGB332(0, 1, 0));
        ag_hud_band_pstr(42u, PSTR("ST:MNU"), RGB332(4, 6, 2), RGB332(0, 1, 0));
    }
    ag_hud_flush_band((uint8_t)(HUD_ROW_START + 3u));
}

void ag_hud_draw_banner_screen(const char *title_p, const char *line1_p,
                               const char *line2_p, uint8_t accent_col) {
    const uint8_t bg = RGB332(0, 1, 1);
    ag_hud_fill_rows(0u, BLOCKS_Y, bg);
    ag_hud_begin_band(accent_col);
    ag_hud_band_pstr(4u, title_p, RGB332(7, 7, 3), accent_col);
    ag_hud_flush_band(4u);

    ag_hud_begin_band(bg);
    if (line1_p) ag_hud_band_pstr(4u, line1_p, RGB332(7, 7, 2), bg);
    ag_hud_flush_band(10u);

    ag_hud_begin_band(bg);
    if (line2_p) ag_hud_band_pstr(4u, line2_p, RGB332(4, 7, 3), bg);
    ag_hud_flush_band(14u);
}
