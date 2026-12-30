/*
 * browser_ui.c - UzeNetBrowser v2 Dual-Mode UI renderer & controller.
 *
 * Renders crisp chrome/Home/OSK directly into SPI RAM FB in BOTH:
 *   - Mode 0 (192x144, 48x18 chars, 192 B/block-row) — during Visual Mode web pages
 *   - Mode 1 (224x144, 56x18 chars, 168 B/block-row) — during Home, OSK, and Reader Mode
 */
#include "browser_ui.h"
#include "font4x8.h"
#include "stream_decoder.h"
#include "uzenettube_config.h"
#include <string.h>

#ifdef __AVR__
#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#endif

/* Uzebox RGB332 (BBGGGRRR) palette */
#define COL_BG_NAVY      0x40  /* deep navy */
#define COL_CHROME_BG    0x80  /* rich blue top bar */
#define COL_CHROME_FG    0xFF  /* crisp white */
#define COL_BTN_BG       0xC0  /* bright blue button */
#define COL_BTN_ACT_BG   0x38  /* bright green active badge */
#define COL_BTN_ACT_FG   0x00  /* black on green */
#define COL_URL_BG       0x00  /* black URL field */
#define COL_URL_FG       0x3F  /* yellow URL text */
#define COL_HEAD_FG      0x3F  /* yellow heading */
#define COL_LINK_FG      0xF8  /* bright cyan */
#define COL_TEXT_FG      0xED  /* light gray-white */
#define COL_DIM_FG       0x92  /* muted gray */
#define COL_SEL_BG       0x38  /* green selection highlight */
#define COL_SEL_FG       0x00  /* black text on highlight */
#define COL_KEY_BG       0x49  /* slate keycap */
#define COL_KEY_SEL_BG   0x3F  /* yellow selected keycap */
#define COL_KEY_SEL_FG   0x00  /* black on yellow */
#define COL_STAT_BG      0x49  /* dark slate footer */
#define COL_STAT_FG      0xF8  /* cyan status text */
#define COL_ACCENT_RED   0x07  /* bright red */
#define COL_CURSOR_FG    0x3F  /* bright yellow crosshair */
#define COL_CURSOR_BG    0x07  /* red crosshair outline */

/* Built-in Speed Dial sites (PROGMEM) */
static const char SD_LABEL_0[] PROGMEM = "UZENET.US          - UZEBOX NETWORK PORTAL";
static const char SD_LABEL_1[] PROGMEM = "WIKIPEDIA MOBILE   - FREE ENCYCLOPEDIA";
static const char SD_LABEL_2[] PROGMEM = "HACKER NEWS        - TECH NEWS & LINKS";
static const char SD_LABEL_3[] PROGMEM = "DUCKDUCKGO LITE    - WEB SEARCH ENGINE";
static const char SD_LABEL_4[] PROGMEM = "UZEBOX FORUMS      - COMMUNITY & DEMOS";
static const char SD_LABEL_5[] PROGMEM = "FROGFIND           - RETRO WEB SEARCH";
static const char SD_LABEL_6[] PROGMEM = "68K NEWS           - LIGHTWEIGHT NEWS";
static const char SD_LABEL_7[] PROGMEM = "EMBEDDED VIDEO     - 30FPS CCC DEMO STREAM";

static const char SD_URL_0[] PROGMEM = "https://uzenet.us/";
static const char SD_URL_1[] PROGMEM = "https://en.m.wikipedia.org/";
static const char SD_URL_2[] PROGMEM = "https://news.ycombinator.com/";
static const char SD_URL_3[] PROGMEM = "https://lite.duckduckgo.com/lite/";
static const char SD_URL_4[] PROGMEM = "https://uzebox.org/forums/";
static const char SD_URL_5[] PROGMEM = "http://frogfind.com/";
static const char SD_URL_6[] PROGMEM = "http://68k.news/";
static const char SD_URL_7[] PROGMEM = "youtube:demo_source";

static const char *const SD_LABELS[UI_BUILTIN_SITES] PROGMEM = {
    SD_LABEL_0, SD_LABEL_1, SD_LABEL_2, SD_LABEL_3,
    SD_LABEL_4, SD_LABEL_5, SD_LABEL_6, SD_LABEL_7
};
static const char *const SD_URLS[UI_BUILTIN_SITES] PROGMEM = {
    SD_URL_0, SD_URL_1, SD_URL_2, SD_URL_3,
    SD_URL_4, SD_URL_5, SD_URL_6, SD_URL_7
};

/* URL/Form QWERTY OSK (4 rows x 12 cols) */
#define OSK_ROWS 4
#define OSK_COLS 12
static const char OSK_KEYS[OSK_ROWS][OSK_COLS] PROGMEM = {
    { '1','2','3','4','5','6','7','8','9','0','-','.' },
    { 'q','w','e','r','t','y','u','i','o','p','/',':' },
    { 'a','s','d','f','g','h','j','k','l','?','=','_' },
    { 'z','x','c','v','b','n','m',' ','<','C','G','X' }
};
/* Special keys on row 3 cols 8..11:
 *   8 = '<' (BACKSPACE), 9 = 'C' (CLEAR), 10 = 'G' (GO/SUBMIT), 11 = 'X' (CANCEL) */

/* Single 384-byte staging buffer for 1 text row (2 block rows) in Mode 0 OR Mode 1 */
static uint8_t g_trow[2][ROW_BYTES];

/* ==================== Dual-Mode Text Row Primitives ==================== */

static inline uint8_t glyph_idx(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    return (ch >= 0x20 && ch <= 0x5F) ? (uint8_t)(ch - 0x20) : 0u;
}

static void trow_fill_m0(uint8_t fg, uint8_t bg) {
    for (uint8_t h = 0; h < 2; h++) {
        for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
            g_trow[h][bx * 2u + 0] = fg;
            g_trow[h][bx * 2u + 1] = bg;
        }
        memset(&g_trow[h][2u * BLOCKS_X], 0, 2u * BLOCKS_X);
    }
}

static void trow_char_m0(uint8_t col, char ch, uint8_t fg, uint8_t bg) {
    if (col >= BLOCKS_X) return;
    uint8_t idx = glyph_idx(ch);
    g_trow[0][col * 2u + 0]        = fg;
    g_trow[0][col * 2u + 1]        = bg;
    g_trow[0][2u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][0]);
    g_trow[0][3u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][1]);

    g_trow[1][col * 2u + 0]        = fg;
    g_trow[1][col * 2u + 1]        = bg;
    g_trow[1][2u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][2]);
    g_trow[1][3u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][3]);
}

static void trow_fill_m1(uint8_t fg, uint8_t bg) {
    for (uint8_t h = 0; h < 2; h++) {
        for (uint8_t bx = 0; bx < HIRES_BLOCKS_X; bx++) {
            g_trow[h][bx * 2u + 0] = fg;
            g_trow[h][bx * 2u + 1] = bg;
        }
        memset(&g_trow[h][56], 0, 112);
    }
}

/* Write a single character into Mode 1 staging buffer (col 0..55; block bx = col>>1).
 * Note: both chars in the same 8x4 block share fg/bg; setting a char updates its half-nibble
 * and sets the block's fg/bg. */
static void trow_char_m1(uint8_t col, char ch, uint8_t fg, uint8_t bg) {
    if (col >= 56u) return;
    uint8_t bx = (uint8_t)(col >> 1);
    uint8_t is_r = (uint8_t)(col & 1u);
    uint8_t idx = glyph_idx(ch);

    for (uint8_t h = 0; h < 2u; h++) {
        uint8_t b0 = pgm_read_byte(&FONT_4X8[idx][h * 2u + 0]);
        uint8_t b1 = pgm_read_byte(&FONT_4X8[idx][h * 2u + 1]);
        uint8_t n[4];
        n[0] = (uint8_t)(b0 >> 4);
        n[1] = (uint8_t)(b0 & 0x0Fu);
        n[2] = (uint8_t)(b1 >> 4);
        n[3] = (uint8_t)(b1 & 0x0Fu);

        g_trow[h][bx * 2u + 0] = fg;
        g_trow[h][bx * 2u + 1] = bg;
        for (uint8_t r = 0; r < 4u; r++) {
            uint8_t *p = &g_trow[h][56u + r * HIRES_BLOCKS_X + bx];
            if (!is_r) *p = (uint8_t)((*p & 0x0Fu) | (n[r] << 4));
            else       *p = (uint8_t)((*p & 0xF0u) | n[r]);
        }
    }
}

static void trow_fill(uint8_t mode, uint8_t fg, uint8_t bg) {
    if (mode) trow_fill_m1(fg, bg);
    else      trow_fill_m0(fg, bg);
}

static void trow_char(uint8_t mode, uint8_t col, char ch, uint8_t fg, uint8_t bg) {
    if (mode) trow_char_m1(col, ch, fg, bg);
    else      trow_char_m0(col, ch, fg, bg);
}

static void trow_str(uint8_t mode, uint8_t col, const char *s, uint8_t fg, uint8_t bg, uint8_t max_c) {
    uint8_t limit = mode ? 56u : 48u;
    if (col + max_c < limit) limit = (uint8_t)(col + max_c);
    while (*s && col < limit) trow_char(mode, col++, *s++, fg, bg);
}

static void trow_str_P(uint8_t mode, uint8_t col, const char *ps, uint8_t fg, uint8_t bg) {
    uint8_t limit = mode ? 56u : 48u;
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && col < limit) {
        trow_char(mode, col++, c, fg, bg);
    }
}

static void trow_flush(uint8_t mode, uint8_t text_row) {
    if (text_row >= 18u) return;
    if (mode) {
        fb_write_row_m1((uint8_t)(text_row * 2u),     g_trow[0]);
        fb_write_row_m1((uint8_t)(text_row * 2u + 1), g_trow[1]);
    } else {
        fb_write_row((uint8_t)(text_row * 2u),     g_trow[0]);
        fb_write_row((uint8_t)(text_row * 2u + 1), g_trow[1]);
    }
}

static void format_u8_dec(char *dst, uint8_t v) {
    if (v >= 100u) { *dst++ = (char)('0' + v / 100u); v %= 100u; *dst++ = (char)('0' + v / 10u); }
    else if (v >= 10u) { *dst++ = (char)('0' + v / 10u); }
    *dst++ = (char)('0' + (v % 10u));
    *dst = '\0';
}

/* ==================== EEPROM Persistent Bookmarks ==================== */

static void load_bookmarks_eeprom(BrowserUi *ui) {
    ui->bm_count = 0;
#ifdef __AVR__
    uint8_t hdr[5];
    eeprom_read_block(hdr, (const void *)UI_EEPROM_BASE, 5);
    if (hdr[0] != 'U' || hdr[1] != 'Z' || hdr[2] != 'W' || hdr[3] != '2') return;
    uint8_t cnt = hdr[4];
    if (cnt > UI_MAX_BOOKMARKS) cnt = UI_MAX_BOOKMARKS;
    for (uint8_t i = 0; i < cnt; i++) {
        eeprom_read_block(ui->bookmarks[i], (const void *)(UI_EEPROM_BASE + 8u + (uint16_t)i * 40u), 40);
        ui->bookmarks[i][39] = '\0';
    }
    ui->bm_count = cnt;
#endif
}

void bui_add_bookmark(BrowserUi *ui, const char *url) {
    if (!url || !url[0]) return;
    /* Deduplicate */
    for (uint8_t i = 0; i < ui->bm_count; i++) {
        if (strncmp(ui->bookmarks[i], url, 39) == 0) {
            bui_set_status_P(ui, PSTR("ALREADY BOOKMARKED!"));
            return;
        }
    }
    uint8_t slot = (ui->bm_count < UI_MAX_BOOKMARKS) ? ui->bm_count++ : (uint8_t)(UI_MAX_BOOKMARKS - 1u);
    strncpy(ui->bookmarks[slot], url, 39);
    ui->bookmarks[slot][39] = '\0';
#ifdef __AVR__
    uint8_t hdr[5] = { 'U', 'Z', 'W', '2', ui->bm_count };
    eeprom_update_block(hdr, (void *)UI_EEPROM_BASE, 5);
    eeprom_update_block(ui->bookmarks[slot], (void *)(UI_EEPROM_BASE + 8u + (uint16_t)slot * 40u), 40);
#endif
    bui_set_status_P(ui, PSTR("BOOKMARK SAVED TO EEPROM!"));
}

/* ==================== Lifecycle & Helpers ==================== */

void bui_init(BrowserUi *ui) {
    memset(ui, 0, sizeof(*ui));
    ui->screen    = SCR_HOME;
    ui->view_mode = 0;  /* Visual Mode default! */
    ui->fb_mode   = 1;  /* Home Speed Dial uses crisp 56x18 Mode 1 */
    ui->cur_x     = VIDEO_W / 2;
    ui->cur_y     = VIDEO_H / 2;
    ui->dirty     = 1;
    strcpy_P(ui->url, PSTR("uzenet.us"));
    strcpy_P(ui->title, PSTR("UZENETBROWSER V2"));
    strcpy_P(ui->status, PSTR("CONNECTING TO UZENET..."));
    load_bookmarks_eeprom(ui);
}

void bui_set_status_P(BrowserUi *ui, const char *pstr) {
    strncpy_P(ui->status, pstr, UI_MAX_STATUS);
    ui->status[UI_MAX_STATUS] = '\0';
    ui->chrome_dirty = 1;
}

void bui_set_status(BrowserUi *ui, const char *str) {
    strncpy(ui->status, str, UI_MAX_STATUS);
    ui->status[UI_MAX_STATUS] = '\0';
    ui->chrome_dirty = 1;
}

void bui_open_osk(BrowserUi *ui, uint8_t purpose, const char *initial) {
    bui_cursor_hide(ui);
    ui->osk_return_screen = (ui->screen == SCR_OSK) ? SCR_HOME : ui->screen;
    ui->screen      = SCR_OSK;
    ui->osk_purpose = purpose;
    ui->osk_row     = 1;
    ui->osk_col     = 0;
    if (initial && initial[0]) {
        strncpy(ui->osk_buf, initial, UI_MAX_URL);
        ui->osk_buf[UI_MAX_URL] = '\0';
        ui->osk_len = (uint8_t)strlen(ui->osk_buf);
    } else {
        ui->osk_buf[0] = '\0';
        ui->osk_len = 0;
    }
    ui->dirty = 1;
}

/* ==================== Visual Mode 0-ms Hardware Crosshair Cursor ==================== */

void bui_cursor_hide(BrowserUi *ui) {
    if (!ui->cur_drawn) return;
    if (ui->fb_mode == 0u) {
        fb_set_block(ui->cur_bx, ui->cur_by, ui->cur_sv_fg, ui->cur_sv_bg, ui->cur_sv_hi, ui->cur_sv_lo);
    }
    ui->cur_drawn = 0;
}

void bui_cursor_show(BrowserUi *ui) {
    if (ui->screen != SCR_PAGE || ui->fb_mode != 0u) return;
    uint8_t bx = (uint8_t)(ui->cur_x >> 2);
    uint8_t by = (uint8_t)(ui->cur_y >> 2);
    if (bx >= BLOCKS_X) bx = BLOCKS_X - 1u;
    if (by >= BLOCKS_Y) by = BLOCKS_Y - 1u;
    if (ui->cur_drawn && ui->cur_bx == bx && ui->cur_by == by) return;
    bui_cursor_hide(ui);
    fb_get_block(bx, by, &ui->cur_sv_fg, &ui->cur_sv_bg, &ui->cur_sv_hi, &ui->cur_sv_lo);
    ui->cur_bx = bx;
    ui->cur_by = by;
    /* Crisp 4x4 arrow/crosshair pointer: rows 0..3 = 1110, 1100, 1010, 0001 -> 0xEC, 0xA1 */
    fb_set_block(bx, by, COL_CURSOR_FG, COL_CURSOR_BG, 0xECu, 0xA1u);
    ui->cur_drawn = 1;
}

/* ==================== Top Chrome Bar & Bottom Status Bar ==================== */

void bui_draw_chrome(BrowserUi *ui) {
    uint8_t m = ui->fb_mode;
    uint8_t cols = m ? 56u : 48u;

    /* Row 0: Top toolbar [<][>][R][V/T] URL_OR_TITLE [*][H] */
    trow_fill(m, COL_CHROME_FG, COL_CHROME_BG);
    trow_str_P(m, 0, PSTR("< > R "), COL_CHROME_FG, COL_BTN_BG);
    trow_str_P(m, 6, ui->view_mode ? PSTR("RDR ") : PSTR("VIS "), COL_BTN_ACT_FG, COL_BTN_ACT_BG);

    uint8_t url_start = 10u;
    uint8_t url_w = (uint8_t)(cols - 16u);
    for (uint8_t c = 0; c < url_w; c++) {
        trow_char(m, (uint8_t)(url_start + c), ' ', COL_URL_FG, COL_URL_BG);
    }
    const char *bar_txt = (ui->screen == SCR_PAGE && ui->title[0]) ? ui->title : ui->url;
    trow_str(m, url_start, bar_txt, COL_URL_FG, COL_URL_BG, url_w);

    trow_str_P(m, (uint8_t)(cols - 6u), PSTR(" *  H "), COL_HEAD_FG, COL_BTN_BG);
    trow_flush(m, 0);

    /* Row 17: Bottom status bar */
    trow_fill(m, COL_STAT_FG, COL_STAT_BG);
    if (ui->screen == SCR_PAGE) {
        char num[6];
        trow_str_P(m, 0, ui->view_mode ? PSTR("[RDR ") : PSTR("[VIS "), COL_HEAD_FG, COL_STAT_BG);
        format_u8_dec(num, ui->scroll_pct);
        trow_str(m, 5, num, COL_HEAD_FG, COL_STAT_BG, 3);
        trow_str_P(m, 8, PSTR("%] "), COL_HEAD_FG, COL_STAT_BG);

        if (ui->view_mode == 1 && ui->link_cnt > 0) {
            trow_str_P(m, 11, PSTR("L:"), COL_LINK_FG, COL_STAT_BG);
            format_u8_dec(num, (uint8_t)(ui->link_idx + 1u));
            trow_str(m, 13, num, COL_LINK_FG, COL_STAT_BG, 3);
            trow_char(m, 16, '/', COL_LINK_FG, COL_STAT_BG);
            format_u8_dec(num, ui->link_cnt);
            trow_str(m, 17, num, COL_LINK_FG, COL_STAT_BG, 3);
            trow_str(m, 21, ui->status, COL_TEXT_FG, COL_STAT_BG, (uint8_t)(cols - 21u));
        } else {
            trow_str(m, 11, ui->status, COL_TEXT_FG, COL_STAT_BG, (uint8_t)(cols - 11u));
        }
    } else {
        trow_str(m, 0, ui->status, COL_STAT_FG, COL_STAT_BG, cols);
    }
    trow_flush(m, 17);
    ui->chrome_dirty = 0;
}

/* ==================== Full Screen Draw (Home / OSK / Page Chrome) ==================== */

static void draw_home_screen(BrowserUi *ui) {
    uint8_t m = 1; /* Crisp 56x18 Mode 1 Hi-Res */
    ui->fb_mode = 1;
    bui_draw_chrome(ui);

    /* Row 1: Banner */
    trow_fill(m, COL_HEAD_FG, COL_BG_NAVY);
    trow_str_P(m, 1, PSTR("UZENETBROWSER V2  -  VISUAL 192X128 + READER 224X128"), COL_HEAD_FG, COL_BG_NAVY);
    trow_flush(m, 1);

    /* Row 2: Action prompt */
    trow_fill(m, COL_LINK_FG, COL_BG_NAVY);
    trow_str_P(m, 1, PSTR("SELECT SITE [A/ENTER]  TYPE URL [Y]  MODE [X]: "), COL_TEXT_FG, COL_BG_NAVY);
    trow_str_P(m, 48, ui->view_mode ? PSTR("READER") : PSTR("VISUAL"), COL_BTN_ACT_FG, COL_BTN_ACT_BG);
    trow_flush(m, 2);

    /* Rows 3..10: 8 Built-in Speed Dial sites */
    for (uint8_t i = 0; i < UI_BUILTIN_SITES; i++) {
        uint8_t sel = (ui->home_sel == i);
        uint8_t fg = sel ? COL_SEL_FG : COL_TEXT_FG;
        uint8_t bg = sel ? COL_SEL_BG : COL_BG_NAVY;
        trow_fill(m, fg, bg);
        trow_char(m, 1, sel ? '>' : ' ', sel ? COL_SEL_FG : COL_HEAD_FG, bg);
        trow_char(m, 2, (char)('1' + i), sel ? COL_SEL_FG : COL_LINK_FG, bg);
        trow_char(m, 3, '.', fg, bg);
        const char *lbl = (const char *)pgm_read_word(&SD_LABELS[i]);
        trow_str_P(m, 5, lbl, fg, bg);
        trow_flush(m, (uint8_t)(3u + i));
    }

    /* Row 11: Bookmarks divider */
    trow_fill(m, COL_HEAD_FG, COL_BG_NAVY);
    trow_str_P(m, 1, PSTR("-- SAVED EEPROM BOOKMARKS (CLICK * ON ANY PAGE) --------"), COL_DIM_FG, COL_BG_NAVY);
    trow_flush(m, 11);

    /* Rows 12..15: 4 EEPROM Bookmark slots */
    for (uint8_t i = 0; i < UI_MAX_BOOKMARKS; i++) {
        uint8_t idx = (uint8_t)(UI_BUILTIN_SITES + i);
        uint8_t sel = (ui->home_sel == idx);
        uint8_t fg = sel ? COL_SEL_FG : (i < ui->bm_count ? COL_LINK_FG : COL_DIM_FG);
        uint8_t bg = sel ? COL_SEL_BG : COL_BG_NAVY;
        trow_fill(m, fg, bg);
        trow_char(m, 1, sel ? '>' : ' ', fg, bg);
        trow_char(m, 2, '*', fg, bg);
        if (i < ui->bm_count) {
            trow_str(m, 4, ui->bookmarks[i], fg, bg, 50);
        } else {
            trow_str_P(m, 4, PSTR("(EMPTY BOOKMARK SLOT)"), fg, bg);
        }
        trow_flush(m, (uint8_t)(12u + i));
    }

    /* Row 16: Controls help */
    trow_fill(m, COL_DIM_FG, COL_BG_NAVY);
    trow_str_P(m, 1, PSTR("MOUSE+PAD+PS/2 KBD | L/R:SCROLL | X:VIS/RDR | B:BACK"), COL_DIM_FG, COL_BG_NAVY);
    trow_flush(m, 16);
}

static void draw_osk_screen(BrowserUi *ui) {
    uint8_t m = 1;
    ui->fb_mode = 1;
    bui_draw_chrome(ui);

    /* Row 1: Title */
    trow_fill(m, COL_HEAD_FG, COL_BG_NAVY);
    trow_str_P(m, 1,
        ui->osk_purpose ? PSTR("FORM INPUT - TYPE WITH PS/2 KEYBOARD OR PAD:")
                        : PSTR("ENTER WEBSITE URL OR SEARCH TERMS:"),
        COL_HEAD_FG, COL_BG_NAVY);
    trow_flush(m, 1);

    /* Row 2: Input box */
    trow_fill(m, COL_URL_FG, COL_URL_BG);
    trow_char(m, 0, '>', COL_BTN_ACT_BG, COL_URL_BG);
    uint8_t start = (ui->osk_len > 52u) ? (uint8_t)(ui->osk_len - 52u) : 0u;
    trow_str(m, 2, ui->osk_buf + start, COL_URL_FG, COL_URL_BG, 52u);
    uint8_t cur_col = (uint8_t)(2u + (ui->osk_len - start));
    if (cur_col < 55u) trow_char(m, cur_col, '_', COL_BTN_ACT_BG, COL_URL_BG);
    trow_flush(m, 2);

    /* Row 3: Blank spacer */
    trow_fill(m, COL_BG_NAVY, COL_BG_NAVY);
    trow_flush(m, 3);

    /* Rows 4, 6, 8, 10: 4x12 QWERTY keyboard */
    for (uint8_t r = 0; r < OSK_ROWS; r++) {
        trow_fill(m, COL_TEXT_FG, COL_BG_NAVY);
        for (uint8_t c = 0; c < OSK_COLS; c++) {
            uint8_t x = (uint8_t)(4u + c * 4u);
            uint8_t sel = (ui->osk_row == r && ui->osk_col == c);
            uint8_t fg = sel ? COL_KEY_SEL_FG : COL_CHROME_FG;
            uint8_t bg = sel ? COL_KEY_SEL_BG : COL_KEY_BG;
            char k = (char)pgm_read_byte(&OSK_KEYS[r][c]);
            if (r == 3 && c >= 8) {
                const char *tag = (c == 8) ? PSTR("DEL") :
                                  (c == 9) ? PSTR("CLR") :
                                  (c == 10)? PSTR("GO!") : PSTR("ESC");
                if (!sel && c == 10) { bg = COL_BTN_ACT_BG; fg = COL_BTN_ACT_FG; }
                if (!sel && c == 11) { bg = COL_ACCENT_RED; fg = COL_CHROME_FG; }
                trow_str_P(m, x, tag, fg, bg);
            } else {
                trow_char(m, x, ' ', fg, bg);
                trow_char(m, (uint8_t)(x + 1u), (k == ' ') ? '_' : k, fg, bg);
                trow_char(m, (uint8_t)(x + 2u), ' ', fg, bg);
            }
        }
        trow_flush(m, (uint8_t)(4u + r * 2u));
        trow_fill(m, COL_BG_NAVY, COL_BG_NAVY);
        trow_flush(m, (uint8_t)(5u + r * 2u));
    }

    /* Rows 12..16: Quick prefix tips & shortcuts */
    for (uint8_t row = 12; row <= 16; row++) {
        trow_fill(m, COL_DIM_FG, COL_BG_NAVY);
        if (row == 13) trow_str_P(m, 2, PSTR("TIP: TYPE DOMAIN (WIKIPEDIA.ORG) OR ANY SEARCH QUERY"), COL_LINK_FG, COL_BG_NAVY);
        if (row == 14) trow_str_P(m, 2, PSTR("     OR YOUTUBE:DEMO_SOURCE FOR 30FPS VIDEO STREAM!"), COL_TEXT_FG, COL_BG_NAVY);
        if (row == 15) trow_str_P(m, 2, PSTR("A/CLICK:KEY | B:DEL | START/ENTER:GO | SELECT/ESC:BACK"), COL_DIM_FG, COL_BG_NAVY);
        trow_flush(m, row);
    }
}

void bui_draw_full(BrowserUi *ui) {
    bui_cursor_hide(ui);
    if (ui->screen == SCR_HOME) {
        draw_home_screen(ui);
    } else if (ui->screen == SCR_OSK) {
        draw_osk_screen(ui);
    } else if (ui->screen == SCR_PAGE) {
        bui_draw_chrome(ui);
        bui_cursor_show(ui);
    }
    ui->dirty = 0;
}

void bui_draw_buffering(BrowserUi *ui) {
    ui->fb_mode = 0;
    fb_clear(COL_BG_NAVY);
    trow_fill_m0(COL_HEAD_FG, COL_CHROME_BG);
    trow_str_P(0, 8, PSTR("UZENETBROWSER V2 - VIDEO STREAM"), COL_HEAD_FG, COL_CHROME_BG);
    trow_flush(0, 0);
    trow_fill_m0(COL_LINK_FG, COL_BG_NAVY);
    trow_str_P(0, 9, PSTR("BUFFERING 30FPS CCC + ADPCM..."), COL_LINK_FG, COL_BG_NAVY);
    trow_flush(0, 8);
    trow_fill_m0(COL_DIM_FG, COL_BG_NAVY);
    trow_str_P(0, 5, PSTR("START:PAUSE  L/R:SEEK  SELECT/B:BACK"), COL_DIM_FG, COL_BG_NAVY);
    trow_flush(0, 10);
}

/* ==================== Input Handling ==================== */

static BrowserAction trigger_home_selection(BrowserUi *ui) {
    if (ui->home_sel < UI_BUILTIN_SITES) {
        const char *pu = (const char *)pgm_read_word(&SD_URLS[ui->home_sel]);
        strncpy_P(ui->nav_url, pu, UI_MAX_URL);
        ui->nav_url[UI_MAX_URL] = '\0';
        return BACT_NAV;
    }
    uint8_t bm = (uint8_t)(ui->home_sel - UI_BUILTIN_SITES);
    if (bm < ui->bm_count && ui->bookmarks[bm][0]) {
        strncpy(ui->nav_url, ui->bookmarks[bm], UI_MAX_URL);
        ui->nav_url[UI_MAX_URL] = '\0';
        return BACT_NAV;
    }
    bui_open_osk(ui, 0, "");
    return BACT_NONE;
}

static BrowserAction handle_toolbar_click(BrowserUi *ui, uint8_t px) {
    uint8_t col = (uint8_t)(px >> 2);
    uint8_t cols = ui->fb_mode ? 56u : 48u;
    if (col < 2u) {
        ui->server_act = ACT_BACK;
        return ui->has_page ? BACT_SERVER_ACT : BACT_NONE;
    }
    if (col < 4u) {
        ui->server_act = ACT_FORWARD;
        return ui->has_page ? BACT_SERVER_ACT : BACT_NONE;
    }
    if (col < 6u) {
        ui->server_act = ACT_RELOAD;
        return ui->has_page ? BACT_SERVER_ACT : BACT_NONE;
    }
    if (col < 10u) {
        if (ui->screen == SCR_PAGE) {
            ui->server_act = ACT_TOGGLE_VR;
            return BACT_SERVER_ACT;
        }
        ui->view_mode = !ui->view_mode;
        ui->dirty = 1;
        return BACT_NONE;
    }
    if (col >= (uint8_t)(cols - 3u)) {
        bui_cursor_hide(ui);
        ui->screen = SCR_HOME;
        ui->dirty = 1;
        return BACT_NONE;
    }
    if (col >= (uint8_t)(cols - 6u)) {
        bui_add_bookmark(ui, ui->url);
        return BACT_NONE;
    }
    bui_open_osk(ui, 0, ui->url);
    return BACT_NONE;
}

static BrowserAction handle_home_input(BrowserUi *ui, const SnesPadState *pad) {
    uint8_t total = (uint8_t)(UI_BUILTIN_SITES + UI_MAX_BOOKMARKS);
    uint8_t k = pad->key;

    if ((pad->pressed & BTN_UP) || k == KEY_UP) {
        ui->home_sel = (ui->home_sel == 0) ? (uint8_t)(total - 1u) : (uint8_t)(ui->home_sel - 1u);
        ui->dirty = 1;
    } else if ((pad->pressed & BTN_DOWN) || k == KEY_DOWN) {
        ui->home_sel = (uint8_t)((ui->home_sel + 1u) % total);
        ui->dirty = 1;
    } else if ((pad->pressed & BTN_X) || k == KEY_TAB || k == 'v' || k == 'V') {
        ui->view_mode = !ui->view_mode;
        ui->dirty = 1;
    } else if ((pad->pressed & (BTN_Y | BTN_START)) || k == 'g' || k == 'G' || k == '/') {
        bui_open_osk(ui, 0, "");
    } else if ((pad->pressed & BTN_A) || k == KEY_ENTER) {
        return trigger_home_selection(ui);
    } else if (k >= '1' && k <= '8') {
        ui->home_sel = (uint8_t)(k - '1');
        return trigger_home_selection(ui);
    } else if (pad->mouse_btn_pressed & MOUSE_BTN_LEFT) {
        uint8_t tr = (uint8_t)(pad->mouse_y >> 3);
        if (tr == 0u) return handle_toolbar_click(ui, pad->mouse_x);
        if (tr >= 3u && tr < 3u + UI_BUILTIN_SITES) {
            ui->home_sel = (uint8_t)(tr - 3u);
            return trigger_home_selection(ui);
        }
        if (tr >= 12u && tr < 12u + UI_MAX_BOOKMARKS) {
            ui->home_sel = (uint8_t)(UI_BUILTIN_SITES + (tr - 12u));
            return trigger_home_selection(ui);
        }
    } else if ((pad->pressed & BTN_B) && ui->has_page) {
        ui->screen = SCR_PAGE;
        ui->dirty = 1;
    }
    return BACT_NONE;
}

static BrowserAction handle_osk_input(BrowserUi *ui, const SnesPadState *pad) {
    uint8_t k = pad->key;
    /* Direct PS/2 keyboard typing! */
    if (k == KEY_ESC) {
        ui->screen = ui->osk_return_screen;
        ui->dirty = 1;
        return BACT_NONE;
    }
    if (k == KEY_ENTER) {
        goto submit_osk;
    }
    if (k == KEY_BACKSPACE) {
        if (ui->osk_len > 0) { ui->osk_buf[--ui->osk_len] = '\0'; ui->dirty = 1; }
        return BACT_NONE;
    }
    if (k >= 0x20u && k <= 0x7Eu) {
        if (ui->osk_len < UI_MAX_URL) {
            ui->osk_buf[ui->osk_len++] = (char)k;
            ui->osk_buf[ui->osk_len] = '\0';
            ui->dirty = 1;
        }
        return BACT_NONE;
    }

    /* SNES Joypad OSK navigation */
    if (pad->pressed & BTN_UP)    { ui->osk_row = (ui->osk_row == 0) ? (OSK_ROWS - 1u) : (uint8_t)(ui->osk_row - 1u); ui->dirty = 1; }
    if (pad->pressed & BTN_DOWN)  { ui->osk_row = (uint8_t)((ui->osk_row + 1u) % OSK_ROWS); ui->dirty = 1; }
    if (pad->pressed & BTN_LEFT)  { ui->osk_col = (ui->osk_col == 0) ? (OSK_COLS - 1u) : (uint8_t)(ui->osk_col - 1u); ui->dirty = 1; }
    if (pad->pressed & BTN_RIGHT) { ui->osk_col = (uint8_t)((ui->osk_col + 1u) % OSK_COLS); ui->dirty = 1; }

    if (pad->pressed & BTN_B) {
        if (ui->osk_len > 0) { ui->osk_buf[--ui->osk_len] = '\0'; ui->dirty = 1; }
        return BACT_NONE;
    }
    if (pad->pressed & BTN_SELECT) {
        ui->screen = ui->osk_return_screen;
        ui->dirty = 1;
        return BACT_NONE;
    }
    if (pad->pressed & BTN_START) {
        goto submit_osk;
    }

    uint8_t press_key = (pad->pressed & BTN_A) ? 1u : 0u;
    if (pad->mouse_btn_pressed & MOUSE_BTN_LEFT) {
        uint8_t tr = (uint8_t)(pad->mouse_y >> 3);
        uint8_t tc = (uint8_t)(pad->mouse_x >> 2);
        if (tr >= 4u && tr <= 10u && (tr & 1u) == 0u && tc >= 4u && tc < 4u + OSK_COLS * 4u) {
            ui->osk_row = (uint8_t)((tr - 4u) >> 1);
            ui->osk_col = (uint8_t)((tc - 4u) >> 2);
            press_key = 1;
        }
    }

    if (press_key) {
        if (ui->osk_row == 3 && ui->osk_col == 8) {
            if (ui->osk_len > 0) { ui->osk_buf[--ui->osk_len] = '\0'; ui->dirty = 1; }
        } else if (ui->osk_row == 3 && ui->osk_col == 9) {
            ui->osk_len = 0; ui->osk_buf[0] = '\0'; ui->dirty = 1;
        } else if (ui->osk_row == 3 && ui->osk_col == 10) {
            goto submit_osk;
        } else if (ui->osk_row == 3 && ui->osk_col == 11) {
            ui->screen = ui->osk_return_screen;
            ui->dirty = 1;
        } else {
            char ch = (char)pgm_read_byte(&OSK_KEYS[ui->osk_row][ui->osk_col]);
            if (ui->osk_len < UI_MAX_URL) {
                ui->osk_buf[ui->osk_len++] = ch;
                ui->osk_buf[ui->osk_len] = '\0';
                ui->dirty = 1;
            }
        }
    }
    return BACT_NONE;

submit_osk:
    if (ui->osk_purpose == 1u) {
        ui->screen = SCR_PAGE;
        return BACT_TYPE_TEXT;
    }
    if (ui->osk_len == 0) {
        ui->screen = ui->osk_return_screen;
        ui->dirty = 1;
        return BACT_NONE;
    }
    strncpy(ui->nav_url, ui->osk_buf, UI_MAX_URL);
    ui->nav_url[UI_MAX_URL] = '\0';
    return BACT_NAV;
}

static BrowserAction handle_page_input(BrowserUi *ui, const SnesPadState *pad) {
    uint8_t k = pad->key;

    /* Global page shortcuts */
    if ((pad->pressed & BTN_X) || k == 'v' || k == 'V') {
        ui->server_act = ACT_TOGGLE_VR;
        return BACT_SERVER_ACT;
    }
    if ((pad->pressed & BTN_Y) || k == 'g' || k == 'G' || k == '/') {
        bui_open_osk(ui, 0, ui->url);
        return BACT_NONE;
    }
    if ((pad->pressed & BTN_SELECT) || k == KEY_ESC) {
        bui_cursor_hide(ui);
        ui->screen = SCR_HOME;
        ui->dirty = 1;
        return BACT_NONE;
    }
    if ((pad->pressed & BTN_B) || k == KEY_BACKSPACE) {
        ui->server_act = ACT_BACK;
        return BACT_SERVER_ACT;
    }
    if ((pad->pressed & BTN_START) || k == 'r' || k == 'R') {
        ui->server_act = ACT_RELOAD;
        return BACT_SERVER_ACT;
    }
    if ((pad->pressed & BTN_L) || k == KEY_PGUP) {
        ui->scroll_dy = -96;
        return BACT_SCROLL;
    }
    if ((pad->pressed & BTN_R) || k == KEY_PGDN) {
        ui->scroll_dy = 96;
        return BACT_SCROLL;
    }

    if (ui->view_mode == 1u) {
        /* Reader Mode (Mode 1 224x128): Up/Down scroll, Left/Right/Tab cycle links, A/Enter open */
        if ((pad->pressed & BTN_UP) || k == KEY_UP) {
            ui->scroll_dy = -64;
            return BACT_SCROLL;
        }
        if ((pad->pressed & BTN_DOWN) || k == KEY_DOWN) {
            ui->scroll_dy = 64;
            return BACT_SCROLL;
        }
        if ((pad->pressed & BTN_RIGHT) || k == KEY_TAB || k == KEY_RIGHT) {
            ui->server_act = ACT_NEXT_LINK;
            return BACT_SERVER_ACT;
        }
        if ((pad->pressed & BTN_LEFT) || k == KEY_LEFT) {
            ui->server_act = ACT_PREV_LINK;
            return BACT_SERVER_ACT;
        }
        if ((pad->pressed & BTN_A) || k == KEY_ENTER) {
            ui->server_act = ACT_OPEN_LINK;
            return BACT_SERVER_ACT;
        }
        if (pad->mouse_btn_pressed & MOUSE_BTN_LEFT) {
            if (pad->mouse_y < 8u) return handle_toolbar_click(ui, pad->mouse_x);
            if (pad->mouse_y < 136u) {
                ui->click_x = pad->mouse_x;
                ui->click_y = (uint8_t)(pad->mouse_y - 8u);
                ui->click_btn = 0;
                return BACT_CLICK;
            }
        }
        return BACT_NONE;
    }

    /* Visual Mode (Mode 0 192x128): 0-ms hardware crosshair cursor driven by SNES Mouse OR D-Pad! */
    int16_t nx = ui->cur_x;
    int16_t ny = ui->cur_y;
    if (pad->mouse_moved) {
        nx = pad->mouse_x;
        ny = pad->mouse_y;
    } else if (pad->held & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)) {
        if (ui->dpad_hold < 40u) ui->dpad_hold++;
        int8_t step = (ui->dpad_hold > 14u) ? 4 : 2;
        if (pad->held & BTN_LEFT)  nx -= step;
        if (pad->held & BTN_RIGHT) nx += step;
        if (pad->held & BTN_UP)    ny -= step;
        if (pad->held & BTN_DOWN)  ny += step;
    } else {
        ui->dpad_hold = 0;
        if (k == KEY_UP)    ny -= 8;
        if (k == KEY_DOWN)  ny += 8;
        if (k == KEY_LEFT)  nx -= 8;
        if (k == KEY_RIGHT) nx += 8;
    }
    if (nx < 0) nx = 0;
    if (nx >= VIDEO_W) nx = VIDEO_W - 1;
    if (ny < 0) ny = 0;
    if (ny >= 136) ny = 135;
    if ((uint8_t)nx != ui->cur_x || (uint8_t)ny != ui->cur_y) {
        ui->cur_x = (uint8_t)nx;
        ui->cur_y = (uint8_t)ny;
        bui_cursor_show(ui);
    }

    if ((pad->pressed & BTN_A) || (pad->mouse_btn_pressed & MOUSE_BTN_LEFT) || k == KEY_ENTER) {
        if (ui->cur_y < 8u) return handle_toolbar_click(ui, ui->cur_x);
        ui->click_x = ui->cur_x;
        ui->click_y = (uint8_t)(ui->cur_y - 8u);
        ui->click_btn = 0;
        return BACT_CLICK;
    }
    if (pad->mouse_btn_pressed & MOUSE_BTN_RIGHT) {
        ui->server_act = ACT_BACK;
        return BACT_SERVER_ACT;
    }
    return BACT_NONE;
}

BrowserAction bui_handle_input(BrowserUi *ui, const SnesPadState *pad) {
    if (ui->screen == SCR_HOME) return handle_home_input(ui, pad);
    if (ui->screen == SCR_OSK)  return handle_osk_input(ui, pad);
    if (ui->screen == SCR_PAGE) return handle_page_input(ui, pad);
    return BACT_NONE;
}
