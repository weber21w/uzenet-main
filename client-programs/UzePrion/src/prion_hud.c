/*
 * prion_hud.c - Razor-sharp 16-color 4bpp 4x8 pixel-exact HUD, gauges, and title UI.
 *               Zero CCC blockiness or color bleed across all 40 text columns!
 */
#include "prion_hud.h"
#include "spiram.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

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

/* Use g_shared_scratch as a 40-char text+color line buffer (40 chars + 40 fg + 80 px = 160 B!) */
#define g_tchar (&g_shared_scratch[0])
#define g_tfg   (&g_shared_scratch[40])
#define g_tpx   (&g_shared_scratch[80])

static uint8_t g_single_fb = 0u;
static uint8_t g_tbg       = PAL_NAVY;

void prion_hud_set_single_fb(uint8_t single) {
    g_single_fb = single ? 1u : 0u;
}

static void commit_line(uint8_t y, const uint8_t *px) {
    uint32_t ofs = (uint32_t)y * ROW_BYTES;
    spiram_write_block(SPIRAM_FB0_BASE + ofs, px, ROW_BYTES);
    if (!g_single_fb) spiram_write_block(SPIRAM_FB1_BASE + ofs, px, ROW_BYTES);
}

static void fill_band(uint8_t y0, uint8_t h, uint8_t bg) {
    spiram_fill_4bpp(SPIRAM_FB0_BASE, y0, h, bg);
    if (!g_single_fb) spiram_fill_4bpp(SPIRAM_FB1_BASE, y0, h, bg);
}

static void tline_clear(uint8_t bg) {
    g_tbg = (uint8_t)(bg & 0x0Fu);
    for (uint8_t i = 0; i < TEXT_COLS; i++) {
        g_tchar[i] = ' ';
        g_tfg[i]   = PAL_WHITE;
    }
}

static void tline_ch(uint8_t col, char ch, uint8_t fg) {
    if (col >= TEXT_COLS) return;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    g_tchar[col] = (uint8_t)((ch >= 32 && ch <= 95) ? ch : ' ');
    g_tfg[col]   = (uint8_t)(fg & 0x0Fu);
}

static uint8_t tline_str(uint8_t col, const char *s, uint8_t fg) {
    while (*s && col < TEXT_COLS) tline_ch(col++, *s++, fg);
    return col;
}

static uint8_t tline_u16(uint8_t col, uint16_t v, uint8_t digits, uint8_t fg) {
    char buf[6];
    uint8_t n = 0;
    do { buf[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v && n < 5u);
    while (n < digits) buf[n++] = '0';
    while (n--) tline_ch(col++, buf[n], fg);
    return col;
}

/* Render the 40-column text buffer into 8 crisp 4bpp scanlines at y0..y0+7! */
static void tline_commit(uint8_t y0) {
    uint8_t bg = g_tbg;
    for (uint8_t sy = 0; sy < 8u; sy++) {
        uint8_t *dst = g_tpx;
        for (uint8_t col = 0; col < TEXT_COLS; col++) {
            uint8_t ch = (uint8_t)(g_tchar[col] - 32u);
            uint8_t fg = g_tfg[col];
            uint8_t bits = pgm_read_byte(&FONT4X8[ch][sy]);
            uint8_t p0 = (bits & 0x80u) ? fg : bg;
            uint8_t p1 = (bits & 0x40u) ? fg : bg;
            uint8_t p2 = (bits & 0x20u) ? fg : bg;
            uint8_t p3 = (bits & 0x10u) ? fg : bg;
            *dst++ = (uint8_t)((p0 << 4) | p1);
            *dst++ = (uint8_t)((p2 << 4) | p3);
        }
        commit_line((uint8_t)(y0 + sy), g_tpx);
    }
}

static void draw_bar_px(uint8_t *px, uint8_t x0, uint8_t width_px,
                        uint8_t val, uint8_t max_v, uint8_t fg, uint8_t bg) {
    uint16_t filled = (max_v > 0u) ? ((uint16_t)val * width_px) / max_v : 0u;
    if (filled > width_px) filled = width_px;
    for (uint8_t i = 0; i < width_px; i++) {
        uint8_t x = (uint8_t)(x0 + i);
        if (x >= VIDEO_W) break;
        uint8_t c = (i < filled) ? fg : bg;
        uint8_t bi = (uint8_t)(x >> 1);
        if (x & 1u) px[bi] = (uint8_t)((px[bi] & 0xF0u) | c);
        else        px[bi] = (uint8_t)((px[bi] & 0x0Fu) | (uint8_t)(c << 4));
    }
}

void prion_hud_draw_title(uint8_t coproc_ok, uint8_t turbo, uint8_t has_umx,
                          uint32_t arena_cap, uint8_t sel_mode,
                          const char *status_line) {
    fill_band(0u, VIDEO_H, PAL_NAVY);

    /* Top header banner (y = 8..22) */
    fill_band(8u, 14u, PAL_BLUE);
    tline_clear(PAL_BLUE);
    tline_str(6u, "UZEPRION 3D - ZARCH / VIRUS", PAL_YELLOW);
    tline_commit(11u);

    /* Subtitle (y = 28..35) */
    tline_clear(PAL_NAVY);
    tline_str(5u, "16-COLOR CRISP 4BPP COPROC VM", PAL_CYAN);
    tline_commit(28u);

    /* Hardware telemetry bar (y = 42..49) */
    tline_clear(PAL_NAVY);
    uint8_t x = tline_str(3u, "COPROC:", PAL_LGRAY);
    const char *bstr = (turbo >= 4u) ? "3.58M " : (turbo == 3u ? "1.79M " : (turbo == 2u ? "895K  " : (turbo == 1u ? "447K  " : "BOOT  ")));
    x = tline_str(x, coproc_ok ? bstr : "NONE  ", coproc_ok ? PAL_LIME : PAL_RED);
    x = tline_str(x, "RAM:", PAL_LGRAY);
    x = tline_u16(x, (uint16_t)(arena_cap >> 10), 2u, PAL_WHITE);
    x = tline_str(x, "K UMX:", PAL_LGRAY);
    tline_str(x, has_umx ? "OK" : "NO", has_umx ? PAL_LIME : PAL_ORANGE);
    tline_commit(42u);

    /* Mode Menu (y = 62..108) */
    static const char *const modes[3] = {
        "1P SOLO MISSION (WAVES 1-10)",
        "2P UZENET CO-OP DEFENSE",
        "2P UZENET DOGFIGHT ARENA"
    };
    for (uint8_t i = 0; i < 3u; i++) {
        uint8_t y0 = (uint8_t)(62u + i * 16u);
        uint8_t bg = (sel_mode == i) ? PAL_BLUE : PAL_NAVY;
        uint8_t fg = (sel_mode == i) ? PAL_YELLOW : PAL_WHITE;
        fill_band((uint8_t)(y0 - 2u), 12u, bg);
        tline_clear(bg);
        tline_str(3u, (sel_mode == i) ? "> " : "  ", PAL_YELLOW);
        tline_str(5u, modes[i], fg);
        tline_commit(y0);
    }

    /* Controls hint (y = 118..125) */
    tline_clear(PAL_NAVY);
    tline_str(3u, "PAD/MOUSE:TILT  B:THRUST  A:FIRE", PAL_LGRAY);
    tline_commit(118u);

    /* Status footer (y = 138..151) */
    fill_band(138u, 14u, PAL_BLUE);
    tline_clear(PAL_BLUE);
    tline_str(3u, status_line ? status_line : "", PAL_WHITE);
    tline_commit(141u);
}

void prion_hud_draw_top(const PrionVmOut *vm, uint8_t mode, uint8_t fps,
                        uint8_t net_online, uint8_t seat) {
    fill_band(0u, 1u, PAL_NAVY);
    fill_band(9u, 1u, PAL_BLACK);

    tline_clear(PAL_NAVY);
    uint8_t x = 2u;
    if (vm->game_state == 1u) {
        x = tline_str(x, "WAVE ", PAL_YELLOW);
        x = tline_u16(x, vm->wave, 2u, PAL_WHITE);
        x = tline_str(x, " CLEAR! BONUS +", PAL_LIME);
        tline_u16(x, vm->bonus_score, 4u, PAL_YELLOW);
    } else if (vm->game_state == 2u) {
        tline_str(4u, "GAME OVER! PRESS START TO RETRY", PAL_RED);
    } else if (vm->game_state == 3u) {
        tline_str(3u, "EARTH SAVED! VICTORY! PRESS START", PAL_LIME);
    } else {
        x = tline_str(x, "SC:", PAL_CYAN);
        x = tline_u16(x, vm->score, 5u, PAL_WHITE);
        x = tline_str(x, " W:", PAL_CYAN);
        x = tline_u16(x, vm->wave, 2u, PAL_YELLOW);
        x = tline_str(x, " L:", PAL_CYAN);
        x = tline_u16(x, vm->lives, 1u, (vm->lives <= 1u) ? PAL_RED : PAL_LIME);
        x = tline_str(x, " M:", PAL_CYAN);
        x = tline_u16(x, vm->missiles, 1u, PAL_YELLOW);
        if (mode != 0u) {
            x = tline_str(x, net_online ? (seat ? " P2:" : " P1:") : " LOC:", PAL_LIME);
            tline_u16(x, vm->p2_score, 4u, PAL_YELLOW);
        } else {
            x = tline_str(x, " G:", PAL_CYAN);
            x = tline_u16(x, vm->gravity_lvl, 1u, PAL_WHITE);
            x = tline_str(x, " ", PAL_WHITE);
            x = tline_u16(x, fps, 2u, PAL_LIME);
            tline_str(x, "FPS", PAL_CYAN);
        }
    }
    tline_commit(1u);
}

void prion_hud_draw_bottom(const PrionVmOut *vm, uint8_t mode, uint8_t seat, uint8_t full_redraw) {
    /* Separator line y = HUD_BOT_Y0 (only needs drawing once!) */
    if (full_redraw) fill_band(HUD_BOT_Y0, 1u, PAL_BLACK);

    /* Labels & live counters: y = HUD_BOT_Y0+1..+8 */
    tline_clear(PAL_NAVY);
    tline_str(2u, "FUEL", (vm->fuel < 25u) ? PAL_RED : PAL_YELLOW);
    tline_u16(7u, vm->fuel, 3u, PAL_WHITE);
    tline_str(12u, "ALT", PAL_LIME);
    tline_u16(16u, vm->altitude, 3u, PAL_WHITE);
    tline_str(21u, "VIRUS", (vm->infected_pct > 50u) ? PAL_RED : PAL_CYAN);
    tline_u16(27u, vm->infected_pct, 2u, PAL_WHITE);
    tline_ch(29u, '%', PAL_WHITE);
    if (mode == 2u) {
        tline_str(32u, seat ? "P1:" : "P2:", PAL_YELLOW);
        tline_u16(35u, vm->p2_lives, 1u, PAL_LIME);
        tline_str(37u, "VS", PAL_RED);
    } else {
        tline_str(32u, "FOE:", PAL_CYAN);
        tline_u16(36u, vm->enemies_left, 2u, PAL_YELLOW);
    }
    tline_commit((uint8_t)(HUD_BOT_Y0 + 1u));

    /* Crisp 3px pixel-exact gauge bars: y = HUD_BOT_Y0+9..+11 */
    uint8_t bg_fill = (uint8_t)((PAL_NAVY << 4) | PAL_NAVY);
    for (uint8_t i = 0; i < ROW_BYTES; i++) g_tpx[i] = bg_fill;
    draw_bar_px(g_tpx,   8u, 32u, vm->fuel, 100u, (vm->fuel < 25u) ? PAL_RED : PAL_YELLOW, PAL_DGRAY);
    draw_bar_px(g_tpx,  48u, 32u, (vm->altitude > 200u) ? 200u : vm->altitude, 200u, PAL_LIME, PAL_DGRAY);
    draw_bar_px(g_tpx,  84u, 36u, vm->infected_pct, 100u, PAL_RED, PAL_DGRAY);
    if (mode != 0u) {
        draw_bar_px(g_tpx, 128u, 28u, vm->p2_fuel, 100u, PAL_CYAN, PAL_DGRAY);
    } else {
        draw_bar_px(g_tpx, 128u, 28u, vm->enemies_left, 20u, PAL_CYAN, PAL_DGRAY);
    }
    for (uint8_t gy = 0; gy < 3u; gy++) commit_line((uint8_t)(HUD_BOT_Y0 + 9u + gy), g_tpx);

    /* Static controls footer: only draw on full_redraw (saves 20 SPI RAM lines/update!) */
    if (full_redraw) {
        fill_band((uint8_t)(HUD_BOT_Y0 + 12u), 10u, PAL_BLACK);
        tline_clear(PAL_BLACK);
        tline_str(2u, "B:THRUST A:LASER X:MISSILE START:MENU", PAL_LGRAY);
        tline_commit((uint8_t)(HUD_BOT_Y0 + 13u));
    }
}
