/*
 * doom_hud.c - Razor-sharp 4x8 CCC font + classic Doom 256-color steel HUD & portrait.
 *
 * Every 4x8 character occupies exactly 1x2 4x4 CCC blocks (0 color bleed!).
 * Draws into a single 192-byte CCC block row in SRAM and writes to both FB0 & FB1.
 */
#include "doom_hud.h"
#include "spiram.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

/* Compact 4x8 uppercase/digit/symbol font (ASCII 32..95, 64 glyphs x 8 bytes = 512 B PROGMEM).
 * Each byte has 4 pixels in high nibble [7:4] (MSB = left pixel). */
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

/* Staging pair of CCC block rows (384 B total = 1 full 8-px text row) */
static uint8_t g_hud_rows[2][ROW_BYTES];

static void row_clear(uint8_t *row, uint8_t bg) {
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row[2u * bx]       = bg;
        row[2u * bx + 1u]  = bg;
        row[96u + bx]      = 0x00u;
        row[144u + bx]     = 0x00u;
    }
}

static void row_set_block(uint8_t *row, uint8_t bx, uint8_t fg, uint8_t bg, uint8_t phi, uint8_t plo) {
    if (bx >= BLOCKS_X) return;
    row[2u * bx]       = fg;
    row[2u * bx + 1u]  = bg;
    row[96u + bx]      = phi;
    row[144u + bx]     = plo;
}

static void commit_row_both_fbs(uint8_t by, const uint8_t *row) {
    uint32_t ofs = (uint32_t)by * ROW_BYTES;
    spiram_write_block(SPIRAM_FB0_BASE + ofs, row, ROW_BYTES);
    spiram_write_block(SPIRAM_FB1_BASE + ofs, row, ROW_BYTES);
}

static void draw_char_pair(uint8_t bx, char ch, uint8_t fg, uint8_t bg) {
    if (bx >= BLOCKS_X) return;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 32 || ch > 95) ch = ' ';
    uint8_t idx = (uint8_t)(ch - 32);
    uint8_t r0 = pgm_read_byte(&FONT4X8[idx][0]);
    uint8_t r1 = pgm_read_byte(&FONT4X8[idx][1]);
    uint8_t r2 = pgm_read_byte(&FONT4X8[idx][2]);
    uint8_t r3 = pgm_read_byte(&FONT4X8[idx][3]);
    uint8_t r4 = pgm_read_byte(&FONT4X8[idx][4]);
    uint8_t r5 = pgm_read_byte(&FONT4X8[idx][5]);
    uint8_t r6 = pgm_read_byte(&FONT4X8[idx][6]);
    uint8_t r7 = pgm_read_byte(&FONT4X8[idx][7]);
    row_set_block(g_hud_rows[0], bx, fg, bg, (uint8_t)(r0 | (r1 >> 4)), (uint8_t)(r2 | (r3 >> 4)));
    row_set_block(g_hud_rows[1], bx, fg, bg, (uint8_t)(r4 | (r5 >> 4)), (uint8_t)(r6 | (r7 >> 4)));
}

static void draw_str_pair(uint8_t bx, const char *s, uint8_t fg, uint8_t bg) {
    while (*s && bx < BLOCKS_X) {
        draw_char_pair(bx++, *s++, fg, bg);
    }
}

static void draw_pstr_pair(uint8_t bx, const char *ps, uint8_t fg, uint8_t bg) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && bx < BLOCKS_X) {
        draw_char_pair(bx++, c, fg, bg);
    }
}

static void draw_u16_pair(uint8_t bx, uint16_t val, uint8_t width, uint8_t fg, uint8_t bg) {
    char buf[6];
    uint8_t n = 0;
    if (val == 0u) {
        buf[n++] = '0';
    } else {
        while (val > 0u && n < 5u) {
            buf[n++] = (char)('0' + (val % 10u));
            val /= 10u;
        }
    }
    while (n < width) buf[n++] = ' ';
    for (uint8_t i = 0; i < n; i++) {
        draw_char_pair((uint8_t)(bx + i), buf[n - 1u - i], fg, bg);
    }
}

/* Colors in Uzebox RGB332 (BBGGGRRR) */
#define COL_BLACK     RGB332(0, 0, 0)
#define COL_DARK_STL  RGB332(1, 1, 0)
#define COL_MID_STL   RGB332(2, 2, 1)
#define COL_HI_STL    RGB332(5, 5, 2)
#define COL_BORDER    RGB332(3, 3, 1)
#define COL_RED       RGB332(7, 1, 0)
#define COL_DK_RED    RGB332(4, 0, 0)
#define COL_ORANGE    RGB332(7, 4, 0)
#define COL_GOLD      RGB332(7, 6, 0)
#define COL_GREEN     RGB332(1, 7, 0)
#define COL_CYAN      RGB332(1, 7, 3)
#define COL_WHITE     RGB332(7, 7, 3)
#define COL_SKIN      RGB332(6, 4, 1)
#define COL_HAIR      RGB332(3, 1, 0)

void doom_hud_draw_top_bar(const DoomHudState *hud) {
    /* Row 0: dark steel top bevel */
    row_clear(g_hud_rows[0], COL_DARK_STL);
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row_set_block(g_hud_rows[0], bx, COL_HI_STL, COL_DARK_STL, 0xF0u, 0x00u);
    }
    commit_row_both_fbs(0u, g_hud_rows[0]);

    /* Rows 1..2: E1M1 | TOAST MESSAGE | MODE | FPS */
    row_clear(g_hud_rows[0], COL_DARK_STL);
    row_clear(g_hud_rows[1], COL_DARK_STL);
    draw_pstr_pair(1u, PSTR("E1M1"), COL_GOLD, COL_DARK_STL);
    if (hud->toast[0]) {
        draw_str_pair(7u, hud->toast, COL_WHITE, COL_DARK_STL);
    } else {
        draw_pstr_pair(7u, PSTR("HANGAR - COPROC 256C"), COL_CYAN, COL_DARK_STL);
    }
    const char *mstr = (hud->render_mode == 0u) ? PSTR("TEX")
                     : (hud->render_mode == 1u) ? PSTR("CEL") : PSTR("SLD");
    draw_pstr_pair(35u, mstr, COL_GREEN, COL_DARK_STL);
    draw_pstr_pair(40u, PSTR("FPS"), COL_HI_STL, COL_DARK_STL);
    draw_u16_pair(44u, hud->fps, 2u, COL_GOLD, COL_DARK_STL);

    commit_row_both_fbs(1u, g_hud_rows[0]);
    commit_row_both_fbs(2u, g_hud_rows[1]);
}

/* Draw 16x20 (4x5 CCC blocks) Doomguy face portrait into rows 26..30 at columns 22..25 */
static void draw_doomguy_face_slice(uint8_t slice, uint8_t face_state, uint8_t health) {
    /* 4 blocks wide (bx = 22..25) */
    uint8_t skin = (health < 35u) ? RGB332(5, 3, 1) : COL_SKIN;
    uint8_t blood = (health < 45u) ? COL_RED : skin;
    uint8_t bg = COL_BLACK;
    switch (slice) {
        case 0: /* Hair top */
            row_set_block(g_hud_rows[0], 22u, COL_HAIR, bg, 0x07u, 0xFFu);
            row_set_block(g_hud_rows[0], 23u, COL_HAIR, bg, 0xFFu, 0xFFu);
            row_set_block(g_hud_rows[0], 24u, COL_HAIR, bg, 0xFFu, 0xFFu);
            row_set_block(g_hud_rows[0], 25u, COL_HAIR, bg, 0x0Eu, 0xFFu);
            break;
        case 1: /* Forehead & brows */
            row_set_block(g_hud_rows[1], 22u, skin, COL_HAIR, 0x37u, 0x7Fu);
            row_set_block(g_hud_rows[1], 23u, skin, blood,    0xFFu, 0xDFu);
            row_set_block(g_hud_rows[1], 24u, skin, blood,    0xFFu, 0xFBu);
            row_set_block(g_hud_rows[1], 25u, skin, COL_HAIR, 0xCEu, 0xFEu);
            break;
        case 2: { /* Eyes (animated left/right/center/hurt/dead) */
            uint8_t l_pat = (face_state == 1u) ? 0x62u : (face_state == 2u) ? 0x64u : 0x66u;
            uint8_t r_pat = (face_state == 1u) ? 0x62u : (face_state == 2u) ? 0x64u : 0x66u;
            uint8_t eye_c = (face_state == 5u) ? COL_RED : COL_BLACK;
            if (face_state == 4u) { l_pat = 0x0Fu; r_pat = 0x0Fu; eye_c = COL_RED; }
            row_set_block(g_hud_rows[0], 22u, skin, bg, 0x77u, 0x77u);
            row_set_block(g_hud_rows[0], 23u, eye_c, skin, 0xF0u, l_pat);
            row_set_block(g_hud_rows[0], 24u, eye_c, skin, 0xF0u, r_pat);
            row_set_block(g_hud_rows[0], 25u, skin, bg, 0xEEu, 0xEEu);
            break;
        }
        case 3: /* Nose & cheeks */
            row_set_block(g_hud_rows[1], 22u, skin, bg, 0x77u, 0x33u);
            row_set_block(g_hud_rows[1], 23u, skin, COL_HAIR, 0xFFu, 0xFEu);
            row_set_block(g_hud_rows[1], 24u, skin, COL_HAIR, 0xFFu, 0x7Fu);
            row_set_block(g_hud_rows[1], 25u, skin, bg, 0xEEu, 0xCCu);
            break;
        default: { /* Jaw & mouth (grin on pickup, shout on hurt) */
            uint8_t m_col = (face_state == 3u) ? COL_WHITE : (face_state == 4u ? COL_RED : COL_HAIR);
            uint8_t m_pat = (face_state == 3u) ? 0xFFu : (face_state == 4u ? 0x77u : 0x0Fu);
            row_set_block(g_hud_rows[0], 22u, skin, bg, 0x31u, 0x00u);
            row_set_block(g_hud_rows[0], 23u, m_col, skin, m_pat, 0x00u);
            row_set_block(g_hud_rows[0], 24u, m_col, skin, m_pat, 0x00u);
            row_set_block(g_hud_rows[0], 25u, skin, bg, 0xC8u, 0x00u);
            break;
        }
    }
}

void doom_hud_draw_status_bar(const DoomHudState *hud) {
    /* Row 24: Bright metallic bevel separator */
    row_clear(g_hud_rows[0], COL_MID_STL);
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row_set_block(g_hud_rows[0], bx, COL_HI_STL, COL_DARK_STL, 0xF0u, 0x0Fu);
    }
    commit_row_both_fbs(24u, g_hud_rows[0]);

    /* Row 25: Upper panel border */
    row_clear(g_hud_rows[0], COL_MID_STL);
    commit_row_both_fbs(25u, g_hud_rows[0]);

    /* Rows 26..27: Big red/gold numeric readouts + top of Doomguy face */
    row_clear(g_hud_rows[0], COL_MID_STL);
    row_clear(g_hud_rows[1], COL_MID_STL);
    draw_u16_pair(2u, hud->ammo, 3u, COL_RED, COL_MID_STL);
    draw_u16_pair(9u, hud->health, 3u, (hud->health < 30u) ? COL_ORANGE : COL_RED, COL_MID_STL);
    draw_char_pair(12u, '%', COL_RED, COL_MID_STL);
    draw_pstr_pair(15u, PSTR("ARMS"), COL_HI_STL, COL_MID_STL);
    draw_u16_pair(29u, hud->armor, 3u, COL_RED, COL_MID_STL);
    draw_char_pair(32u, '%', COL_RED, COL_MID_STL);
    draw_u16_pair(38u, hud->frags, 3u, COL_GOLD, COL_MID_STL);
    draw_doomguy_face_slice(0u, hud->face_state, hud->health);
    draw_doomguy_face_slice(1u, hud->face_state, hud->health);
    commit_row_both_fbs(26u, g_hud_rows[0]);
    commit_row_both_fbs(27u, g_hud_rows[1]);

    /* Rows 28..29: Weapon numbers 1..5 + labels + mid Doomguy face */
    row_clear(g_hud_rows[0], COL_MID_STL);
    row_clear(g_hud_rows[1], COL_MID_STL);
    draw_pstr_pair(2u, PSTR("AMMO"), COL_HI_STL, COL_MID_STL);
    draw_pstr_pair(9u, PSTR("HLTH"), COL_HI_STL, COL_MID_STL);
    for (uint8_t w = 0; w < 5u; w++) {
        uint8_t owned = (hud->weapon_mask & (1u << w)) ? 1u : 0u;
        uint8_t col = (w == hud->weapon) ? COL_CYAN : (owned ? COL_GOLD : COL_DARK_STL);
        draw_char_pair((uint8_t)(15u + w), (char)('1' + w), col, COL_MID_STL);
    }
    draw_pstr_pair(29u, PSTR("ARMR"), COL_HI_STL, COL_MID_STL);
    draw_pstr_pair(38u, PSTR("FRGS"), COL_HI_STL, COL_MID_STL);
    draw_doomguy_face_slice(2u, hud->face_state, hud->health);
    draw_doomguy_face_slice(3u, hud->face_state, hud->health);
    commit_row_both_fbs(28u, g_hud_rows[0]);
    commit_row_both_fbs(29u, g_hud_rows[1]);

    /* Row 30: Bottom of Doomguy face + active weapon name */
    row_clear(g_hud_rows[0], COL_MID_STL);
    row_clear(g_hud_rows[1], COL_MID_STL);
    static const char W0[] PROGMEM = "PISTOL";
    static const char W1[] PROGMEM = "SHOTGUN";
    static const char W2[] PROGMEM = "CHAINGUN";
    static const char W3[] PROGMEM = "ROCKET LNCH";
    static const char W4[] PROGMEM = "PLASMA GUN";
    const char *wname = (hud->weapon == 0u) ? W0 : (hud->weapon == 1u) ? W1
                      : (hud->weapon == 2u) ? W2 : (hud->weapon == 3u) ? W3 : W4;
    draw_pstr_pair(2u, wname, COL_GOLD, COL_MID_STL);
    draw_pstr_pair(29u, PSTR("ESP8266 3D"), COL_CYAN, COL_MID_STL);
    draw_doomguy_face_slice(4u, hud->face_state, hud->health);
    commit_row_both_fbs(30u, g_hud_rows[0]);
    commit_row_both_fbs(31u, g_hud_rows[1]);

    /* Row 32: Bevel divider */
    row_clear(g_hud_rows[0], COL_DARK_STL);
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        row_set_block(g_hud_rows[0], bx, COL_HI_STL, COL_DARK_STL, 0xF0u, 0x00u);
    }
    commit_row_both_fbs(32u, g_hud_rows[0]);

    /* Rows 33..34: Controls legend */
    row_clear(g_hud_rows[0], COL_DARK_STL);
    row_clear(g_hud_rows[1], COL_DARK_STL);
    draw_pstr_pair(1u, PSTR("B:FIRE A:USE L/R:STRF Y:WEAP SEL:MODE"), COL_HI_STL, COL_DARK_STL);
    commit_row_both_fbs(33u, g_hud_rows[0]);
    commit_row_both_fbs(34u, g_hud_rows[1]);

    /* Row 35: Bottom dark border */
    row_clear(g_hud_rows[0], COL_BLACK);
    commit_row_both_fbs(35u, g_hud_rows[0]);
}

void doom_hud_draw_title(uint8_t coproc_ok, uint8_t turbo, uint8_t has_portal,
                         uint32_t arena_cap, const char *status_line) {
    /* Clear full 36-row screen to deep crimson/black */
    for (uint8_t r = 0; r < BLOCKS_Y; r++) {
        uint8_t bg = (r < 10u) ? COL_DK_RED : COL_BLACK;
        row_clear(g_hud_rows[0], bg);
        commit_row_both_fbs(r, g_hud_rows[0]);
    }

    /* Bold title banner */
    row_clear(g_hud_rows[0], COL_DK_RED);
    row_clear(g_hud_rows[1], COL_DK_RED);
    draw_pstr_pair(14u, PSTR("=== U Z E D O O M ==="), COL_GOLD, COL_DK_RED);
    commit_row_both_fbs(3u, g_hud_rows[0]);
    commit_row_both_fbs(4u, g_hud_rows[1]);

    row_clear(g_hud_rows[0], COL_DK_RED);
    row_clear(g_hud_rows[1], COL_DK_RED);
    draw_pstr_pair(8u, PSTR("256-COLOR COPROCESSOR PORTAL 3D"), COL_WHITE, COL_DK_RED);
    commit_row_both_fbs(6u, g_hud_rows[0]);
    commit_row_both_fbs(7u, g_hud_rows[1]);

    /* Coprocessor status */
    row_clear(g_hud_rows[0], COL_BLACK);
    row_clear(g_hud_rows[1], COL_BLACK);
    if (!coproc_ok) {
        draw_pstr_pair(6u, PSTR("ESP8266 COPROC: NOT DETECTED!"), COL_RED, COL_BLACK);
    } else if (!has_portal) {
        draw_pstr_pair(5u, PSTR("ESP8266: UPDATE FIRMWARE (NO 3D)"), COL_ORANGE, COL_BLACK);
    } else {
        draw_pstr_pair(5u, turbo ? PSTR("COPROC: 3.58M TURBO  PORTAL3D OK")
                                 : PSTR("COPROC: 1.79M LINK   PORTAL3D OK"),
                       COL_GREEN, COL_BLACK);
    }
    commit_row_both_fbs(12u, g_hud_rows[0]);
    commit_row_both_fbs(13u, g_hud_rows[1]);

    row_clear(g_hud_rows[0], COL_BLACK);
    row_clear(g_hud_rows[1], COL_BLACK);
    draw_pstr_pair(7u, PSTR("ARENA:"), COL_HI_STL, COL_BLACK);
    draw_u16_pair(14u, (uint16_t)(arena_cap >> 10), 2u, COL_CYAN, COL_BLACK);
    draw_pstr_pair(17u, PSTR("KB   MAP: E1M1 HANGAR"), COL_CYAN, COL_BLACK);
    commit_row_both_fbs(15u, g_hud_rows[0]);
    commit_row_both_fbs(16u, g_hud_rows[1]);

    /* Features */
    row_clear(g_hud_rows[0], COL_BLACK);
    row_clear(g_hud_rows[1], COL_BLACK);
    draw_pstr_pair(5u, PSTR("TEXTURED WALLS, FLATS & PHOBOS SKY"), COL_ORANGE, COL_BLACK);
    commit_row_both_fbs(19u, g_hud_rows[0]);
    commit_row_both_fbs(20u, g_hud_rows[1]);

    row_clear(g_hud_rows[0], COL_BLACK);
    row_clear(g_hud_rows[1], COL_BLACK);
    draw_pstr_pair(4u, PSTR("SNES PAD + SNES MOUSE + PS/2 WASD"), COL_HI_STL, COL_BLACK);
    commit_row_both_fbs(22u, g_hud_rows[0]);
    commit_row_both_fbs(23u, g_hud_rows[1]);

    /* Status / Prompt */
    row_clear(g_hud_rows[0], COL_BLACK);
    row_clear(g_hud_rows[1], COL_BLACK);
    if (status_line && status_line[0]) {
        draw_str_pair(8u, status_line, COL_GOLD, COL_BLACK);
    } else {
        draw_pstr_pair(9u, PSTR("PRESS START / A / ENTER"), COL_GOLD, COL_BLACK);
    }
    commit_row_both_fbs(28u, g_hud_rows[0]);
    commit_row_both_fbs(29u, g_hud_rows[1]);
}
