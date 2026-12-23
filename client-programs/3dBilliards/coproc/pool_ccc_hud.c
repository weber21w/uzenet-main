/*
 * pool_ccc_hud.c - Crisp 48-column 4x8 256-color CCC HUD renderer.
 *
 * Writes top scoreboard (CCC rows 0..1) and bottom dashboard (CCC rows 23..27)
 * directly to SPI RAM (zero UART overhead!).
 */
#include "pool_ccc_hud.h"
#include "pool_spiram.h"
#include "pool_coproc_link.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

const uint8_t POOL_FONT4X8[64][8] PROGMEM = {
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

#define g_hud_r0 (&g_shared_scratch[0])
#define g_hud_r1 (&g_shared_scratch[ROW_BYTES])
static uint8_t g_single_fb = 0u;

void pool_ccc_hud_set_single_fb(uint8_t single) {
    g_single_fb = single ? 1u : 0u;
}

static void row_clear(uint8_t *row, uint8_t bg) {
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row[(uint8_t)(2u * bx)]      = bg;
        row[(uint8_t)(2u * bx + 1u)] = bg;
        row[(uint8_t)(96u + bx)]     = 0x00u;
        row[(uint8_t)(144u + bx)]    = 0x00u;
    }
}

static void row_set_blk(uint8_t *row, uint8_t bx, uint8_t fg, uint8_t bg, uint8_t hi, uint8_t lo) {
    if (bx >= BLOCKS_X) return;
    row[(uint8_t)(2u * bx)]      = fg;
    row[(uint8_t)(2u * bx + 1u)] = bg;
    row[(uint8_t)(96u + bx)]     = hi;
    row[(uint8_t)(144u + bx)]    = lo;
}

static void commit_row(uint8_t by, const uint8_t *row) {
    uint32_t ofs = (uint32_t)by * ROW_BYTES;
    spiram_write_block(SPIRAM_FB0_BASE + ofs, row, ROW_BYTES);
    if (!g_single_fb) spiram_write_block(SPIRAM_FB1_BASE + ofs, row, ROW_BYTES);
}

static void draw_ch_pair(uint8_t bx, char ch, uint8_t fg, uint8_t bg) {
    if (bx >= BLOCKS_X) return;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 32 || ch > 95) ch = ' ';
    uint8_t idx = (uint8_t)(ch - 32);
    uint8_t a0 = pgm_read_byte(&POOL_FONT4X8[idx][0]);
    uint8_t a1 = pgm_read_byte(&POOL_FONT4X8[idx][1]);
    uint8_t a2 = pgm_read_byte(&POOL_FONT4X8[idx][2]);
    uint8_t a3 = pgm_read_byte(&POOL_FONT4X8[idx][3]);
    uint8_t a4 = pgm_read_byte(&POOL_FONT4X8[idx][4]);
    uint8_t a5 = pgm_read_byte(&POOL_FONT4X8[idx][5]);
    uint8_t a6 = pgm_read_byte(&POOL_FONT4X8[idx][6]);
    uint8_t a7 = pgm_read_byte(&POOL_FONT4X8[idx][7]);
    row_set_blk(g_hud_r0, bx, fg, bg, (uint8_t)(a0 | (a1 >> 4)), (uint8_t)(a2 | (a3 >> 4)));
    row_set_blk(g_hud_r1, bx, fg, bg, (uint8_t)(a4 | (a5 >> 4)), (uint8_t)(a6 | (a7 >> 4)));
}

static uint8_t draw_str_pair(uint8_t bx, const char *s, uint8_t fg, uint8_t bg) {
    while (*s && bx < BLOCKS_X) draw_ch_pair(bx++, *s++, fg, bg);
    return bx;
}

static uint8_t draw_str_pair_P(uint8_t bx, const char *ps, uint8_t fg, uint8_t bg) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != 0 && bx < BLOCKS_X) draw_ch_pair(bx++, c, fg, bg);
    return bx;
}

/* Upload 4x8 font (512 B) to ESP8266 Arena Slot UCP_SLOT_FONT for COPROC_FB_OP_GLYPH_RUN */
void pool_ccc_hud_upload_font(void) {
    /* Handled in pool_coproc_link via arena load if needed; copy via 2x256B chunks */
    extern uint8_t pool_coproc_upload_font_pgm(const uint8_t *font_pgm, uint16_t bytes);
    (void)pool_coproc_upload_font_pgm(&POOL_FONT4X8[0][0], 512u);
}

void pool_ccc_hud_draw_top(const PoolHudModel *m) {
    const uint8_t bg_bar  = RGB332(1, 0, 1); /* rich deep mahogany-navy */
    const uint8_t c_gold  = RGB332(7, 6, 1);
    const uint8_t c_white = RGB332(7, 7, 3);
    const uint8_t c_dim   = RGB332(4, 4, 2);
    const uint8_t c_sol   = RGB332(7, 4, 0); /* warm amber/solid badge */
    const uint8_t c_str   = RGB332(2, 6, 3); /* bright cyan/stripe badge */

    row_clear(g_hud_r0, bg_bar);
    row_clear(g_hud_r1, bg_bar);

    if (m->is_menu) {
        draw_str_pair_P(4u, PSTR("3D BILLIARDS 256C  *  COPROC EDITION"), c_gold, bg_bar);
        commit_row(0u, g_hud_r0);
        commit_row(1u, g_hud_r1);
        return;
    }

    /* Left: Player 1 (inset 1 block for CRT overscan safety) */
    uint8_t p1_col = (m->turn == 0u) ? c_gold : c_dim;
    uint8_t x = 2u;
    if (m->turn == 0u) draw_ch_pair(1u, '>', c_gold, bg_bar);
    x = draw_str_pair(x, m->p1_name[0] ? m->p1_name : "P1", p1_col, bg_bar);
    if (m->p1_group == 1u) {
        draw_ch_pair(12u, 'S', c_sol, bg_bar);
        draw_ch_pair(13u, (char)('0' + m->p1_rem), c_white, bg_bar);
    } else if (m->p1_group == 2u) {
        draw_ch_pair(12u, 'T', c_str, bg_bar);
        draw_ch_pair(13u, (char)('0' + m->p1_rem), c_white, bg_bar);
    } else {
        draw_str_pair_P(12u, PSTR("OP"), c_dim, bg_bar);
    }

    /* Center title badge */
    draw_str_pair_P(19u, m->is_net ? PSTR("UZENET 3D") : PSTR("3D 8-BALL"), c_gold, bg_bar);

    /* Right: Player 2 */
    uint8_t p2_col = (m->turn == 1u) ? c_gold : c_dim;
    if (m->p2_group == 1u) {
        draw_ch_pair(33u, 'S', c_sol, bg_bar);
        draw_ch_pair(34u, (char)('0' + m->p2_rem), c_white, bg_bar);
    } else if (m->p2_group == 2u) {
        draw_ch_pair(33u, 'T', c_str, bg_bar);
        draw_ch_pair(34u, (char)('0' + m->p2_rem), c_white, bg_bar);
    } else {
        draw_str_pair_P(33u, PSTR("OP"), c_dim, bg_bar);
    }
    if (m->turn == 1u) draw_ch_pair(36u, '>', c_gold, bg_bar);
    draw_str_pair(37u, m->p2_name[0] ? m->p2_name : "P2", p2_col, bg_bar);

    commit_row(0u, g_hud_r0);
    commit_row(1u, g_hud_r1);
}

void pool_ccc_hud_draw_bottom(const PoolHudModel *m) {
    const uint8_t bg_trim = RGB332(2, 1, 0); /* mahogany trim */
    const uint8_t bg_hud  = RGB332(0, 1, 1); /* dark slate */
    const uint8_t bg_chat = RGB332(0, 0, 1); /* deep navy chat bar */
    const uint8_t c_gold  = RGB332(7, 6, 1);
    const uint8_t c_white = RGB332(7, 7, 3);
    const uint8_t c_cyan  = RGB332(2, 6, 3);

    /* Row 23 (4 px): Sleek brass/mahogany trim (power gauge only during gameplay) */
    row_clear(g_hud_r0, bg_trim);
    if (!m->is_menu) {
        /* Power gauge across blocks 2..27 (26 blocks = 104 px) */
        uint8_t filled = (uint8_t)(((uint16_t)m->power * 26u) / 100u);
        for (uint8_t i = 0; i < 26u; i++) {
            uint8_t col;
            if (i < filled) {
                if (i < 10u)      col = RGB332(1, 6, 1); /* green */
                else if (i < 19u) col = RGB332(7, 6, 0); /* gold */
                else              col = RGB332(7, 1, 0); /* crimson */
                row_set_blk(g_hud_r0, (uint8_t)(2u + i), col, RGB332(1, 0, 0), 0x0Fu, 0xF0u);
            } else {
                row_set_blk(g_hud_r0, (uint8_t)(2u + i), RGB332(1, 1, 1), bg_trim, 0x0Fu, 0xF0u);
            }
        }
        /* Mini spin dot indicator at blocks 31..33 (3 blocks = 12x4 px) */
        uint8_t sx_blk = (uint8_t)(32 + (m->spin_x > 0 ? 1 : (m->spin_x < 0 ? -1 : 0)));
        uint8_t sy_pat = (m->spin_y > 0) ? 0x66u : (m->spin_y < 0) ? 0x00u : 0x06u;
        uint8_t sy_lo  = (m->spin_y < 0) ? 0x66u : (m->spin_y > 0) ? 0x00u : 0x60u;
        for (uint8_t bx = 31u; bx <= 33u; bx++) {
            row_set_blk(g_hud_r0, bx, RGB332(7, 7, 3), bg_trim, 0xFFu, 0xFFu);
        }
        row_set_blk(g_hud_r0, sx_blk, RGB332(7, 0, 0), RGB332(7, 7, 3), sy_pat, sy_lo);
    }
    commit_row(23u, g_hud_r0);

    /* Rows 24..25 (8 px): Status / action prompt / cam + pocket */
    row_clear(g_hud_r0, bg_hud);
    row_clear(g_hud_r1, bg_hud);
    draw_str_pair(2u, m->status_line, c_white, bg_hud);
    if (!m->is_menu) {
        if (m->cam_mode == 0u)      draw_str_pair_P(40u, PSTR("CAM:3D"), c_gold, bg_hud);
        else if (m->cam_mode == 1u) draw_str_pair_P(40u, PSTR("CAM:LO"), c_gold, bg_hud);
        else                        draw_str_pair_P(40u, PSTR("CAM:HI"), c_gold, bg_hud);
    }
    commit_row(24u, g_hud_r0);
    commit_row(25u, g_hud_r1);

    /* Rows 26..27 (8 px): Keyboard chat bar or control hint */
    row_clear(g_hud_r0, bg_chat);
    row_clear(g_hud_r1, bg_chat);
    if (m->chat_line[0]) {
        draw_str_pair(2u, m->chat_line, m->chat_active ? c_gold : c_cyan, bg_chat);
    } else if (m->is_menu) {
        draw_str_pair_P(4u, PSTR("ESP8266 3D SPHERES  *  UZENET 2P + CHAT"), c_cyan, bg_chat);
    } else if (m->is_net) {
        draw_str_pair_P(2u, PSTR("X/KEY:CHAT L/R:ORBIT SEL:CAM START:MENU"), RGB332(3, 5, 2), bg_chat);
    } else {
        draw_str_pair_P(2u, PSTR("A:SHOOT Y:SPIN L/R:ORBIT SEL:CAM START:MENU"), RGB332(3, 5, 2), bg_chat);
    }
    commit_row(26u, g_hud_r0);
    commit_row(27u, g_hud_r1);
}

void pool_ccc_hud_draw_boot_banner(const char *line1, const char *line2) {
    spiram_fill_ccc_color(SPIRAM_FB0_BASE, 0u, BLOCKS_Y, RGB332(0, 0, 1));
    spiram_fill_ccc_color(SPIRAM_FB1_BASE, 0u, BLOCKS_Y, RGB332(0, 0, 1));
    row_clear(g_hud_r0, RGB332(0, 0, 1));
    row_clear(g_hud_r1, RGB332(0, 0, 1));
    draw_str_pair(8u, line1, RGB332(7, 6, 1), RGB332(0, 0, 1));
    commit_row(10u, g_hud_r0);
    commit_row(11u, g_hud_r1);
    row_clear(g_hud_r0, RGB332(0, 0, 1));
    row_clear(g_hud_r1, RGB332(0, 0, 1));
    draw_str_pair(8u, line2, RGB332(7, 7, 3), RGB332(0, 0, 1));
    commit_row(13u, g_hud_r0);
    commit_row(14u, g_hud_r1);
}
