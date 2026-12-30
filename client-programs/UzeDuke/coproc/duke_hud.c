/*
 * duke_hud.c - Pixel-exact 160x112 2bpp 40-column 4x8 HUD, Title/Setup menu,
 *              and 4-player UzeNet display-name scoreboard (zero color clash!).
 *
 * Uses PAL_HUD (0=dark slate, 1=steel gray, 2=Duke amber gold, 3=crisp white).
 * Each character is 4 pixels wide (= 1 single 2bpp byte!) x 8 scanlines tall ->
 * ultra-fast direct byte writes into an 8-scanline (320 B) band inside g_shared_scratch!
 */
#include "duke_hud.h"
#include "duke_coproc.h"
#include "spiram.h"
#include "../network/DukeNet.h"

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

/* Expand a 4-bit glyph nibble (bits 7..4) into a packed 2bpp byte for fg/bg shades (0..3) */
static inline uint8_t pack_4px(uint8_t bits_hi, uint8_t fg, uint8_t bg) {
    uint8_t p0 = (bits_hi & 0x80u) ? fg : bg;
    uint8_t p1 = (bits_hi & 0x40u) ? fg : bg;
    uint8_t p2 = (bits_hi & 0x20u) ? fg : bg;
    uint8_t p3 = (bits_hi & 0x10u) ? fg : bg;
    return (uint8_t)((p0 << 6) | (p1 << 4) | (p2 << 2) | p3);
}

/* 8-scanline band buffer = 8 * 40 = 320 B inside g_shared_scratch[0..319] */
#define g_band g_shared_scratch
static uint8_t g_hud_single_fb = 0u;

void duke_hud_set_single_fb(uint8_t single) {
    g_hud_single_fb = single ? 1u : 0u;
}

static void band_clear(uint8_t lines, uint8_t bg_shade) {
    uint8_t fill = (uint8_t)((bg_shade & 3u) * 0x55u);
    uint16_t n = (uint16_t)lines * ROW_BYTES;
    for (uint16_t i = 0; i < n; i++) g_band[i] = fill;
}

static void flush_lines(uint8_t y0, uint8_t lines) {
    uint32_t off = (uint32_t)y0 * ROW_BYTES;
    uint16_t len = (uint16_t)lines * ROW_BYTES;
    spiram_write_block(SPIRAM_FB0_BASE + off, g_band, len);
    if (!g_hud_single_fb) {
        spiram_write_block(SPIRAM_FB1_BASE + off, g_band, len);
    }
}

void duke_hud_clear_screen(uint8_t shade) {
    band_clear(8u, shade);
    for (uint8_t y = 0u; y < VIDEO_H; y += 8u) {
        flush_lines(y, 8u);
    }
}

static void draw_char(uint8_t col, char c, uint8_t fg, uint8_t bg) {
    if (col >= TEXT_COLS) return;
    if (c >= 'a' && c <= 'z') c = (char)(c - ('a' - 'A'));
    uint8_t gi = (c >= 32 && c < 96) ? (uint8_t)(c - 32) : 0u;
    for (uint8_t r = 0u; r < 8u; r++) {
        uint8_t bits = pgm_read_byte(&FONT4X8[gi][r]);
        g_band[(uint16_t)r * ROW_BYTES + col] = pack_4px(bits, fg, bg);
    }
}

static uint8_t draw_str(uint8_t col, const char *s, uint8_t fg, uint8_t bg) {
    while (*s && col < TEXT_COLS) draw_char(col++, *s++, fg, bg);
    return col;
}

static uint8_t draw_pstr(uint8_t col, const char *ps, uint8_t fg, uint8_t bg) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && col < TEXT_COLS) draw_char(col++, c, fg, bg);
    return col;
}

static uint8_t draw_u16(uint8_t col, uint16_t v, uint8_t min_d, uint8_t fg, uint8_t bg) {
    char buf[6];
    uint8_t n = 0u;
    do { buf[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v && n < 5u);
    while (n < min_d) buf[n++] = '0';
    while (n--) draw_char(col++, buf[n], fg, bg);
    return col;
}

void duke_hud_draw_top_bar(const DukeHudState *hud) {
    band_clear(8u, 0u);
    if (hud->joining) {
        draw_pstr(9u, PSTR("PLAYER JOINING SYNC..."), 2u, 0u);
        flush_lines(0u, 8u);
        return;
    }

    if (hud->cam_active) {
        uint8_t col = draw_pstr(1u, PSTR("CAM "), 3u, 0u);
        col = draw_u16(col, hud->cam_active, 1u, 2u, 0u);
        draw_char(col++, '/', 1u, 0u);
        col = draw_u16(col, hud->cam_count, 1u, 2u, 0u);
        draw_pstr((uint8_t)(col + 1u), PSTR("A:NEXT B:EXIT"), 3u, 0u);
    } else if (hud->toast[0]) {
        draw_str(1u, hud->toast, 2u, 0u);
    } else {
        uint8_t col = draw_str(1u, hud->map_code, 2u, 0u);
        if (hud->online) {
            col = draw_pstr((uint8_t)(col + 1u), PSTR("NET P"), 3u, 0u);
            draw_u16(col, (uint16_t)(hud->local_seat + 1u), 1u, 2u, 0u);
        } else {
            draw_pstr((uint8_t)(col + 1u), PSTR("UZEDUKE 3D"), 3u, 0u);
        }
    }

    const char *mstr = (hud->render_mode == 0u) ? PSTR("TEX") :
                       (hud->render_mode == 1u) ? PSTR("FL+") : PSTR("SLD");
    draw_pstr(29u, mstr, 1u, 0u);
    uint8_t col = draw_u16(33u, hud->fps, 2u, 2u, 0u);
    draw_pstr(col, PSTR("FPS"), 3u, 0u);
    flush_lines(0u, 8u);
}

void duke_hud_draw_status_bar(const DukeHudState *hud) {
    /* Lines 92..95 (4 px): crisp amber/steel bevel divider */
    band_clear(4u, 0u);
    for (uint8_t x = 0u; x < ROW_BYTES; x++) {
        g_band[x] = 0xAAu;                   /* line 92: amber gold highlight */
        g_band[ROW_BYTES + x] = 0x55u;       /* line 93: steel gray */
        g_band[2u * ROW_BYTES + x] = 0x55u;  /* line 94: steel gray */
        g_band[3u * ROW_BYTES + x] = 0x00u;  /* line 95: dark slate */
    }
    flush_lines(HUD_Y_START, 4u);

    /* Lines 96..103 (8 px): labels HP ARM AMO JET MED FRG 12345 */
    band_clear(8u, 1u);
    draw_pstr(1u,  PSTR("HP"),   2u, 1u);
    draw_pstr(6u,  PSTR("ARM"),  3u, 1u);
    draw_pstr(11u, PSTR("AMO"),  2u, 1u);
    draw_pstr(16u, hud->jet_active ? PSTR("JET*") : PSTR("JET"), hud->jet_active ? 3u : 2u, 1u);
    draw_pstr(22u, PSTR("MED"),  3u, 1u);
    draw_pstr(27u, PSTR("FRG"),  2u, 1u);
    for (uint8_t w = 0u; w < 5u; w++) {
        uint8_t active = (w == hud->weapon);
        uint8_t fg = active ? 0u : ((hud->weapon_mask & (uint8_t)(1u << w)) ? 3u : 0u);
        uint8_t bg = active ? 2u : 1u;
        draw_char((uint8_t)(33u + w), (char)('1' + w), fg, bg);
    }
    flush_lines((uint8_t)(HUD_Y_START + 4u), 8u);

    /* Lines 104..111 (8 px): live numeric values */
    band_clear(8u, 0u);
    draw_u16(1u,  hud->health,     3u, (hud->health > 25u) ? 3u : 2u, 0u);
    draw_u16(6u,  hud->armor,      3u, 1u, 0u);
    draw_u16(11u, hud->ammo,       3u, 2u, 0u);
    draw_u16(16u, hud->jet_fuel,   3u, hud->jet_active ? 2u : 3u, 0u);
    draw_u16(22u, hud->med_charge, 3u, 3u, 0u);
    draw_u16(27u, hud->frags,      2u, 2u, 0u);
    const char *wname = (hud->weapon == 0u) ? PSTR("PISTL") :
                        (hud->weapon == 1u) ? PSTR("SHOTG") :
                        (hud->weapon == 2u) ? PSTR("RIPPR") :
                        (hud->weapon == 3u) ? PSTR("R.P.G") : PSTR("SHRNK");
    draw_pstr(33u, wname, 2u, 0u);
    flush_lines((uint8_t)(HUD_Y_START + 12u), 8u);
}

void duke_hud_draw_title(const DukeTitleState *ts) {
    duke_hud_clear_screen(0u);

    /* Banner (y = 4..11, 12..19) */
    band_clear(8u, 1u);
    draw_pstr(11u, PSTR("== UZE DUKE 3D =="), 2u, 1u);
    flush_lines(4u, 8u);

    band_clear(8u, 1u);
    draw_pstr(5u, PSTR("TURBO 2BPP COPROC + UZENET 4P"), 3u, 1u);
    flush_lines(12u, 8u);

    /* Coproc hardware line (y = 24..31) */
    band_clear(8u, 0u);
    if (ts->coproc_ok) {
        uint8_t col = draw_pstr(2u, PSTR("ESP8266 "), 3u, 0u);
        const char *bstr = (ts->baud_tier >= 3u) ? PSTR("3.58M ") :
                           (ts->baud_tier == 2u) ? PSTR("1.79M ") :
                           (ts->baud_tier == 1u) ? PSTR("895K ")  : PSTR("115K ");
        col = draw_pstr(col, bstr, 2u, 0u);
        col = draw_pstr(col, ts->has_portal ? PSTR("PORTAL3D ") : PSTR("NO-P3D "), 3u, 0u);
        col = draw_u16(col, (uint16_t)(ts->arena_cap >> 10), 2u, 2u, 0u);
        draw_pstr(col, PSTR("KB"), 1u, 0u);
    } else {
        draw_pstr(3u, PSTR("ESP8266 COPROCESSOR REQUIRED!"), 2u, 0u);
    }
    flush_lines(24u, 8u);

    /* Row 0: MODE (y = 36..43) */
    uint8_t bg = (ts->sel_row == 0u) ? 2u : 0u;
    uint8_t fg = (ts->sel_row == 0u) ? 0u : 3u;
    band_clear(8u, bg);
    draw_pstr(2u, (ts->sel_row == 0u) ? PSTR("> MODE:") : PSTR("  MODE:"), fg, bg);
    const char *mname = (ts->mode == 0u) ? PSTR("UZENET 4P ONLINE") :
                        (ts->mode == 1u) ? PSTR("BOT DEATHMATCH")   :
                                           PSTR("SOLO EXPLORE");
    draw_pstr(11u, mname, (ts->sel_row == 0u) ? 0u : 2u, bg);
    flush_lines(36u, 8u);

    /* Row 1: MAP (y = 48..55) */
    bg = (ts->sel_row == 1u) ? 2u : 0u;
    fg = (ts->sel_row == 1u) ? 0u : 3u;
    band_clear(8u, bg);
    draw_pstr(2u, (ts->sel_row == 1u) ? PSTR("> MAP :") : PSTR("  MAP :"), fg, bg);
    if (ts->map_count > 0u) {
        uint8_t col = draw_str(11u, ts->map_code, fg, bg);
        draw_char(col++, ' ', fg, bg);
        draw_str(col, ts->map_title, (ts->sel_row == 1u) ? 0u : 2u, bg);
    } else {
        draw_pstr(11u, PSTR("NO UZEDUKE.DAT ON SD!"), 2u, bg);
    }
    flush_lines(48u, 8u);

    /* Row 2: FRAG LIMIT (y = 60..67) */
    bg = (ts->sel_row == 2u) ? 2u : 0u;
    fg = (ts->sel_row == 2u) ? 0u : 3u;
    band_clear(8u, bg);
    draw_pstr(2u, (ts->sel_row == 2u) ? PSTR("> FRAG:") : PSTR("  FRAG:"), fg, bg);
    if (ts->frag_limit == 0u) draw_pstr(11u, PSTR("UNLIMITED"), (ts->sel_row == 2u) ? 0u : 2u, bg);
    else                      draw_u16(11u, ts->frag_limit, 2u, (ts->sel_row == 2u) ? 0u : 2u, bg);
    flush_lines(60u, 8u);

    /* Row 3: BOTS / MUSIC (y = 72..79) */
    bg = (ts->sel_row == 3u) ? 2u : 0u;
    fg = (ts->sel_row == 3u) ? 0u : 3u;
    band_clear(8u, bg);
    draw_pstr(2u, (ts->sel_row == 3u) ? PSTR("> BOTS:") : PSTR("  BOTS:"), fg, bg);
    draw_u16(11u, ts->bot_count, 1u, (ts->sel_row == 3u) ? 0u : 2u, bg);
    draw_pstr(18u, PSTR("MUSIC:"), fg, bg);
    draw_pstr(25u, ts->music_on ? PSTR("ON") : PSTR("OFF"), (ts->sel_row == 3u) ? 0u : 2u, bg);
    flush_lines(72u, 8u);

    /* Status / Prompt (y = 86..93) */
    band_clear(8u, 0u);
    if (ts->status_line && ts->status_line[0]) {
        draw_str(2u, ts->status_line, 2u, 0u);
    } else {
        draw_pstr(6u, PSTR("PRESS START OR A TO PLAY"), 3u, 0u);
    }
    flush_lines(86u, 8u);

    /* Controls footer (y = 100..107) */
    band_clear(8u, 1u);
    draw_pstr(1u, PSTR("B:FIRE A:USE X:JMP Y:WPN SEL:MODE"), 3u, 1u);
    flush_lines(100u, 8u);
}

void duke_hud_draw_scoreboard(const char *heading_pgm, uint8_t active_mask,
                              const uint8_t frags[4], uint8_t local_seat,
                              uint8_t is_online, uint8_t sel_quit) {
    /* Cleanly render scoreboard inside viewport (y = 14..85) */
    band_clear(8u, 2u);
    draw_pstr(8u, heading_pgm, 0u, 2u);
    flush_lines(14u, 8u);

    for (uint8_t s = 0u; s < 4u; s++) {
        uint8_t is_me = (s == local_seat);
        uint8_t bg = is_me ? 1u : 0u;
        band_clear(8u, bg);
        if (active_mask & (uint8_t)(1u << s)) {
            draw_pstr(3u, PSTR("P"), 2u, bg);
            draw_u16(4u, (uint16_t)(s + 1u), 1u, 2u, bg);
            if (is_online) {
                const char *nm = DukeNetName(s);
                if (nm && nm[0]) draw_str(7u, nm, 3u, bg);
                else             draw_pstr(7u, PSTR("UZENET"), 3u, bg);
            } else {
                draw_pstr(7u, is_me ? PSTR("DUKE") : PSTR("BOT"), 3u, bg);
            }
            draw_pstr(25u, PSTR("FRAGS:"), 1u, bg);
            draw_u16(32u, frags[s], 2u, 2u, bg);
        }
        flush_lines((uint8_t)(26u + s * 11u), 8u);
    }

    band_clear(8u, 0u);
    draw_pstr(4u,  sel_quit ? PSTR("  CONTINUE") : PSTR("> CONTINUE"), sel_quit ? 1u : 2u, 0u);
    draw_pstr(20u, sel_quit ? PSTR("> QUIT TO MENU") : PSTR("  QUIT TO MENU"), sel_quit ? 2u : 1u, 0u);
    flush_lines(76u, 8u);
}
