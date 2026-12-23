/*
 * doom_hud.c - Pixel-exact 4x8 4bpp font + classic Doom 16-color steel HUD & portrait
 *              + hardware 16-color RGB332 palette tinting (zero-cost damage/pickup flash!).
 */
#include "doom_hud.h"
#include "doom_map_types.h"
#include "doom_assets_data.h"
#include "coproc_link.h"
#include "spiram.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
extern uint8_t g_pal_hi[256];
extern uint8_t g_pal_lo[256];
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
static uint8_t g_pal_hi[256];
static uint8_t g_pal_lo[256];
#endif

/* 16-color master palette indices (matching tools/gen_uzedoom_assets.py BASE_PAL):
 *  0=black, 1=dark charcoal, 2=mid steel, 3=bright steel, 4=tan, 5=rust/hair,
 *  6=olive, 7=bright green, 8=cobalt blue, 9=cyan, 10=crimson red, 11=orange,
 * 12=gold, 13=skin/sand, 14=deep navy (dark crimson on title!), 15=white */
#define C_BLACK    0u
#define C_DK_STL   1u
#define C_MID_STL  2u
#define C_HI_STL   3u
#define C_TAN      4u
#define C_HAIR     5u
#define C_OLIVE    6u
#define C_GREEN    7u
#define C_BLUE     8u
#define C_CYAN     9u
#define C_RED     10u
#define C_ORANGE  11u
#define C_GOLD    12u
#define C_SKIN    13u
#define C_BANNER  14u  /* Deep crimson RGB332(4,0,0) in title palette mode 3! */
#define C_WHITE   15u

#define COLS_X    40u  /* 160 px / 4 px per glyph = 40 crisp columns */

/* Compact 4x8 uppercase/digit/symbol font (ASCII 32..95, 64 glyphs x 8 bytes = 512 B PROGMEM). */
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

static uint8_t g_hud_single_fb = 0u;
static uint8_t g_cur_pal_mode  = 0xFFu;

void doom_hud_set_single_fb(uint8_t single) {
    g_hud_single_fb = single ? 1u : 0u;
}

void doom_hud_set_palette(uint8_t mode) {
    if (mode == g_cur_pal_mode) return;
    g_cur_pal_mode = mode;

    uint8_t p16[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        uint8_t c = pgm_read_byte(&uz_master_pal[i]);
        if (mode == 3u && i == C_BANNER) {
            c = RGB332(4, 0, 0); /* Deep Doom crimson banner on title screen */
        } else if (mode == 1u && i > 0u) {
            /* Pain flash: boost red, dim green/blue */
            uint8_t r = (uint8_t)(c & 7u);
            uint8_t g = (uint8_t)((c >> 3) & 7u);
            uint8_t b = (uint8_t)((c >> 6) & 3u);
            r = (r + 3u > 7u) ? 7u : (uint8_t)(r + 3u);
            g = (g > 1u) ? (uint8_t)(g - 1u) : 0u;
            b = (b > 0u) ? (uint8_t)(b - 1u) : 0u;
            c = RGB332(r, g, b);
        } else if (mode == 2u && i > 0u) {
            /* Pickup flash: warm golden lift */
            uint8_t r = (uint8_t)(c & 7u);
            uint8_t g = (uint8_t)((c >> 3) & 7u);
            uint8_t b = (uint8_t)((c >> 6) & 3u);
            r = (r + 2u > 7u) ? 7u : (uint8_t)(r + 2u);
            g = (g + 2u > 7u) ? 7u : (uint8_t)(g + 2u);
            c = RGB332(r, g, b);
        }
        p16[i] = c;
    }

    for (uint16_t v = 0u; v < 256u; v++) {
        g_pal_hi[v] = p16[v >> 4];
        g_pal_lo[v] = p16[v & 0x0Fu];
    }
}

/* Strip buffer inside g_shared_scratch: 4 scanlines x 80 B = 320 B (<= 592 B!) */
#define STRIP_LINES 4u
#define g_strip     g_shared_scratch

static void strip_clear(uint8_t lines, uint8_t bg) {
    uint8_t pair = (uint8_t)(((bg & 0x0Fu) << 4) | (bg & 0x0Fu));
    uint16_t n = (uint16_t)lines * FB_STRIDE;
    for (uint16_t i = 0u; i < n; i++) g_strip[i] = pair;
}

static inline void strip_pset(uint8_t x, uint8_t y, uint8_t col) {
    if (x >= VIDEO_W || y >= STRIP_LINES) return;
    uint16_t idx = (uint16_t)y * FB_STRIDE + (x >> 1);
    uint8_t v = (uint8_t)(col & 0x0Fu);
    if (x & 1u) g_strip[idx] = (uint8_t)((g_strip[idx] & 0xF0u) | v);
    else        g_strip[idx] = (uint8_t)((g_strip[idx] & 0x0Fu) | (uint8_t)(v << 4));
}

static void strip_hline(uint8_t x0, uint8_t x1, uint8_t y, uint8_t col) {
    for (uint8_t x = x0; x < x1; x++) strip_pset(x, y, col);
}

static void strip_commit(uint8_t y_dst, uint8_t lines) {
    uint32_t ofs = (uint32_t)y_dst * FB_STRIDE;
    uint16_t len = (uint16_t)lines * FB_STRIDE;
    spiram_write_block(SPIRAM_FB0_BASE + ofs, g_strip, len);
    if (!g_hud_single_fb) {
        spiram_write_block(SPIRAM_FB1_BASE + ofs, g_strip, len);
    }
}

/* Draw 4 rows (half=0: glyph rows 0..3; half=1: glyph rows 4..7) of a 4x8 char into g_strip */
static void strip_char_half(uint8_t col, char ch, uint8_t fg, uint8_t bg, uint8_t half) {
    if (col >= COLS_X) return;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 32 || ch > 95) ch = ' ';
    uint8_t idx = (uint8_t)(ch - 32);
    uint8_t x0 = (uint8_t)(col * 2u); /* byte index (2 bytes = 4 px!) */
    uint8_t r0 = half ? 4u : 0u;
    for (uint8_t gy = 0u; gy < 4u; gy++) {
        uint8_t bits = pgm_read_byte(&FONT4X8[idx][r0 + gy]);
        uint8_t p0 = (bits & 0x80u) ? fg : bg;
        uint8_t p1 = (bits & 0x40u) ? fg : bg;
        uint8_t p2 = (bits & 0x20u) ? fg : bg;
        uint8_t p3 = (bits & 0x10u) ? fg : bg;
        uint16_t off = (uint16_t)gy * FB_STRIDE + x0;
        g_strip[off]      = (uint8_t)((p0 << 4) | p1);
        g_strip[off + 1u] = (uint8_t)((p2 << 4) | p3);
    }
}

static void strip_str_half(uint8_t col, const char *s, uint8_t fg, uint8_t bg, uint8_t half) {
    while (*s && col < COLS_X) strip_char_half(col++, *s++, fg, bg, half);
}

static void strip_pstr_half(uint8_t col, const char *ps, uint8_t fg, uint8_t bg, uint8_t half) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && col < COLS_X) {
        strip_char_half(col++, c, fg, bg, half);
    }
}

static void strip_u16_half(uint8_t col, uint16_t val, uint8_t width, uint8_t fg, uint8_t bg, uint8_t half) {
    char buf[6];
    uint8_t n = 0u;
    if (val == 0u) {
        buf[n++] = '0';
    } else {
        while (val > 0u && n < 5u) {
            buf[n++] = (char)('0' + (val % 10u));
            val /= 10u;
        }
    }
    while (n < width) buf[n++] = ' ';
    for (uint8_t i = 0u; i < n; i++) {
        strip_char_half((uint8_t)(col + i), buf[n - 1u - i], fg, bg, half);
    }
}

void doom_hud_draw_top_bar(const DoomHudState *hud) {
    const char *mstr = (hud->render_mode == 0u) ? PSTR("TEX")
                     : (hud->render_mode == 1u) ? PSTR("CEL") : PSTR("SLD");
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_DK_STL);
        strip_str_half(2u, hud->map_code[0] ? hud->map_code : "DOOM", C_GOLD, C_DK_STL, half);
        if (hud->toast[0]) {
            strip_str_half(7u, hud->toast, C_WHITE, C_DK_STL, half);
        } else if (hud->map_title[0]) {
            strip_str_half(7u, hud->map_title, C_CYAN, C_DK_STL, half);
        } else {
            strip_pstr_half(7u, PSTR("UZEDOOM 16C PORTAL 3D"), C_CYAN, C_DK_STL, half);
        }
        strip_pstr_half(28u, mstr, C_GREEN, C_DK_STL, half);
        strip_pstr_half(32u, PSTR("FPS"), C_HI_STL, C_DK_STL, half);
        strip_u16_half(36u, hud->fps, 2u, C_GOLD, C_DK_STL, half);
        strip_commit((uint8_t)(half * 4u), 4u);
    }
}

/* Pixel-exact 16x20 Doomguy portrait at x = 80..95, y = 110..129 (inside HUD y = 108..131) */
static void draw_face_in_strip(uint8_t strip_y0, uint8_t face_state, uint8_t health) {
    uint8_t skin  = (health < 35u) ? C_TAN : C_SKIN;
    uint8_t blood = (health < 45u) ? C_RED : skin;
    for (uint8_t sy = 0u; sy < 4u; sy++) {
        uint8_t fy = (uint8_t)(strip_y0 + sy); /* 0..23 inside HUD */
        if (fy < 2u || fy > 21u) continue;
        /* Recessed dark frame x = 79..96 */
        strip_hline(79u, 97u, sy, C_BLACK);
        uint8_t r = (uint8_t)(fy - 2u); /* 0..19 inside portrait */
        if (r == 0u) {
            strip_hline(83u, 93u, sy, C_HAIR);
        } else if (r <= 3u) {
            strip_hline(81u, 95u, sy, C_HAIR);
            if (r == 3u) { strip_pset(86u, sy, skin); strip_pset(89u, sy, skin); }
        } else if (r <= 6u) {
            strip_hline(81u, 95u, sy, skin);
            strip_pset(81u, sy, C_HAIR); strip_pset(94u, sy, C_HAIR);
            if (r == 5u && health < 45u) { strip_pset(84u, sy, blood); strip_pset(91u, sy, blood); }
            if (r == 6u) { strip_hline(83u, 87u, sy, C_HAIR); strip_hline(89u, 93u, sy, C_HAIR); }
        } else if (r <= 9u) {
            /* Eyes */
            strip_hline(81u, 95u, sy, skin);
            if (r == 7u || r == 8u) {
                uint8_t eye_c = (face_state == 5u || face_state == 4u) ? C_RED : C_BLACK;
                uint8_t eye_bg = (face_state == 4u) ? C_RED : C_WHITE;
                strip_hline(83u, 86u, sy, eye_bg);
                strip_hline(90u, 93u, sy, eye_bg);
                uint8_t lx = (face_state == 1u) ? 83u : (face_state == 2u) ? 85u : 84u;
                uint8_t rx = (face_state == 1u) ? 90u : (face_state == 2u) ? 92u : 91u;
                strip_pset(lx, sy, eye_c);
                strip_pset(rx, sy, eye_c);
            }
        } else if (r <= 13u) {
            /* Cheeks & nose */
            strip_hline(81u, 95u, sy, skin);
            if (r == 11u || r == 12u) { strip_pset(87u, sy, C_TAN); strip_pset(88u, sy, C_TAN); }
            if (r == 13u) { strip_pset(81u, sy, C_BLACK); strip_pset(94u, sy, C_BLACK); }
        } else if (r <= 17u) {
            /* Mouth & jaw */
            uint8_t inset = (r >= 16u) ? 2u : 1u;
            strip_hline((uint8_t)(81u + inset), (uint8_t)(95u - inset), sy, skin);
            if (r == 15u || r == 16u) {
                uint8_t mc = (face_state == 3u) ? C_WHITE : (face_state == 4u ? C_RED : C_HAIR);
                strip_hline(85u, 91u, sy, mc);
            }
        } else {
            /* Chin */
            strip_hline(84u, 92u, sy, (r == 18u) ? skin : C_TAN);
        }
    }
}

void doom_hud_draw_status_bar(const DoomHudState *hud) {
    static const char W0[] PROGMEM = "KNIFE";
    static const char W1[] PROGMEM = "PISTOL";
    static const char W2[] PROGMEM = "SHOTGUN";
    static const char W3[] PROGMEM = "SUPERSG";
    static const char W4[] PROGMEM = "CHAINGN";
    static const char W5[] PROGMEM = "ROCKET";
    static const char W6[] PROGMEM = "PLASMA";
    static const char W7[] PROGMEM = "RAILGUN";
    const char *wname = (hud->weapon == 0u) ? W0 : (hud->weapon == 1u) ? W1
                      : (hud->weapon == 2u) ? W2 : (hud->weapon == 3u) ? W3
                      : (hud->weapon == 4u) ? W4 : (hud->weapon == 5u) ? W5
                      : (hud->weapon == 6u) ? W6 : W7;

    /* 6 strips x 4 lines = 24 lines (y = 108..131) */
    /* Strip 0 (HUD y = 0..3): Metallic top bevel + top of portrait */
    strip_clear(4u, C_MID_STL);
    strip_hline(0u, VIDEO_W, 0u, C_HI_STL);
    strip_hline(0u, VIDEO_W, 1u, C_HI_STL);
    strip_hline(0u, VIDEO_W, 2u, C_DK_STL);
    draw_face_in_strip(0u, hud->face_state, hud->health);
    strip_commit((uint8_t)(HUD_Y_START + 0u), 4u);

    /* Strips 1..2 (HUD y = 4..11): Big numeric readouts + ARMS 1..8 */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_MID_STL);
        if (hud->weapon == 0u) strip_pstr_half(1u, PSTR("---"), C_GOLD, C_MID_STL, half);
        else                   strip_u16_half(1u, hud->ammo, 3u, C_RED, C_MID_STL, half);
        strip_u16_half(6u, hud->health, 3u, (hud->health < 30u) ? C_ORANGE : C_RED, C_MID_STL, half);
        strip_char_half(9u, '%', C_RED, C_MID_STL, half);
        for (uint8_t w = 0u; w < 8u; w++) {
            uint8_t owned = (hud->weapon_mask & (1u << w)) ? 1u : 0u;
            uint8_t col = (w == hud->weapon) ? C_CYAN : (owned ? C_GOLD : C_DK_STL);
            strip_char_half((uint8_t)(11u + w), (char)('1' + w), col, C_MID_STL, half);
        }
        strip_u16_half(26u, hud->armor, 3u, C_RED, C_MID_STL, half);
        strip_char_half(29u, '%', C_RED, C_MID_STL, half);
        strip_u16_half(33u, hud->frags, 3u, C_GOLD, C_MID_STL, half);
        draw_face_in_strip((uint8_t)(4u + half * 4u), hud->face_state, hud->health);
        strip_commit((uint8_t)(HUD_Y_START + 4u + half * 4u), 4u);
    }

    /* Strips 3..4 (HUD y = 12..19): Labels + active weapon name */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_MID_STL);
        strip_pstr_half(1u, PSTR("AMMO"), C_HI_STL, C_MID_STL, half);
        strip_pstr_half(6u, PSTR("HLTH"), C_HI_STL, C_MID_STL, half);
        strip_pstr_half(11u, wname, C_GOLD, C_MID_STL, half);
        strip_pstr_half(26u, PSTR("ARMR"), C_HI_STL, C_MID_STL, half);
        strip_pstr_half(33u, PSTR("FRGS"), C_HI_STL, C_MID_STL, half);
        draw_face_in_strip((uint8_t)(12u + half * 4u), hud->face_state, hud->health);
        strip_commit((uint8_t)(HUD_Y_START + 12u + half * 4u), 4u);
    }

    /* Strip 5 (HUD y = 20..23): Bottom metallic bevel + portrait chin */
    strip_clear(4u, C_MID_STL);
    strip_hline(0u, VIDEO_W, 2u, C_DK_STL);
    strip_hline(0u, VIDEO_W, 3u, C_BLACK);
    draw_face_in_strip(20u, hud->face_state, hud->health);
    strip_commit((uint8_t)(HUD_Y_START + 20u), 4u);
}

void doom_hud_draw_title(uint8_t coproc_ok, uint8_t baud_mode, uint8_t has_portal,
                         uint32_t arena_cap, uint8_t map_count, uint8_t sel_idx,
                         const char *map_code, const char *map_title,
                         const char *status_line) {
    doom_hud_set_palette(3u); /* Deep crimson banner on slot 14 */

    /* Clear screen: deep crimson header (y=0..35) + pure black body (y=36..131) */
    spiram_fill_4bpp_lines(SPIRAM_FB0_BASE, 0u, 36u, C_BANNER);
    spiram_fill_4bpp_lines(SPIRAM_FB0_BASE, 36u, (uint8_t)(VIDEO_H - 36u), C_BLACK);
    if (!g_hud_single_fb) {
        spiram_fill_4bpp_lines(SPIRAM_FB1_BASE, 0u, 36u, C_BANNER);
        spiram_fill_4bpp_lines(SPIRAM_FB1_BASE, 36u, (uint8_t)(VIDEO_H - 36u), C_BLACK);
    }

    /* Banner title (y = 8..15) */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_BANNER);
        strip_pstr_half(9u, PSTR("=== U Z E D O O M ==="), C_GOLD, C_BANNER, half);
        strip_commit((uint8_t)(8u + half * 4u), 4u);
    }
    /* Subtitle (y = 20..27) */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_BANNER);
        strip_pstr_half(4u, PSTR("16C PIXEL-EXACT COPROC PORTAL 3D"), C_WHITE, C_BANNER, half);
        strip_commit((uint8_t)(20u + half * 4u), 4u);
    }

    /* Coprocessor status (y = 44..51) */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_BLACK);
        if (!coproc_ok) {
            strip_pstr_half(5u, PSTR("ESP8266 COPROC: NOT DETECTED!"), C_RED, C_BLACK, half);
        } else if (!has_portal) {
            strip_pstr_half(4u, PSTR("ESP8266: UPDATE FIRMWARE (NO 3D)"), C_ORANGE, C_BLACK, half);
        } else {
            const char *lbl = (baud_mode == 4u) ? PSTR("COPROC 3.58M  ARENA:")
                            : (baud_mode == 3u) ? PSTR("COPROC 1.79M  ARENA:")
                            : (baud_mode == 2u) ? PSTR("COPROC 895K   ARENA:")
                            : (baud_mode == 1u) ? PSTR("COPROC 447K   ARENA:")
                                                : PSTR("COPROC 9600   ARENA:");
            strip_pstr_half(2u, lbl, C_GREEN, C_BLACK, half);
            strip_u16_half(23u, (uint16_t)(arena_cap >> 10), 2u, C_CYAN, C_BLACK, half);
            strip_pstr_half(25u, PSTR("K "), C_CYAN, C_BLACK, half);
            if (g_coproc_info.fb_h) {
                strip_u16_half(27u, g_coproc_info.fb_h, 3u, C_GOLD, C_BLACK, half);
                strip_pstr_half(30u, PSTR("P 16C"), C_GOLD, C_BLACK, half);
            }
        }
        strip_commit((uint8_t)(44u + half * 4u), 4u);
    }

    /* Interactive SD Map Selector bar (y = 64..71) */
    uint8_t bar_bg = map_count ? C_DK_STL : C_BLACK;
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, bar_bg);
        if (map_count > 0u) {
            strip_pstr_half(2u, PSTR("<"), C_GOLD, bar_bg, half);
            strip_u16_half(4u, (uint16_t)(sel_idx + 1u), 2u, C_CYAN, bar_bg, half);
            strip_char_half(6u, '/', C_HI_STL, bar_bg, half);
            strip_u16_half(7u, map_count, 2u, C_HI_STL, bar_bg, half);
            if (map_code)  strip_str_half(11u, map_code,  C_GOLD,  bar_bg, half);
            if (map_title) strip_str_half(18u, map_title, C_WHITE, bar_bg, half);
            strip_pstr_half(37u, PSTR(">"), C_GOLD, bar_bg, half);
        } else {
            strip_pstr_half(4u, PSTR("SD CARD: PUT UZEDOOM.UZE IN ROOT"), C_ORANGE, C_BLACK, half);
        }
        strip_commit((uint8_t)(64u + half * 4u), 4u);
    }

    /* Controls hint (y = 88..95) */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_BLACK);
        strip_pstr_half(3u, PSTR("LEFT/RIGHT: MAP   START: PLAY/MENU"), C_HI_STL, C_BLACK, half);
        strip_commit((uint8_t)(88u + half * 4u), 4u);
    }

    /* Status / Prompt (y = 112..119) */
    for (uint8_t half = 0u; half < 2u; half++) {
        strip_clear(4u, C_BLACK);
        if (status_line && status_line[0]) {
            strip_str_half(4u, status_line, C_GOLD, C_BLACK, half);
        } else {
            strip_pstr_half(8u, PSTR("PRESS START / A / ENTER"), C_GOLD, C_BLACK, half);
        }
        strip_commit((uint8_t)(112u + half * 4u), 4u);
    }
}
