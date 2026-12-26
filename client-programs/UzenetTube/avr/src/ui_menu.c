/*
 * ui_menu.c - UzenetTube 40x11 widescreen on-TV browser, QWERTY keyboard, and
 *             thumbnail overlay rendered directly into the 160x88 SPI RAM CCC FB!
 *
 * Uses a 320-byte text-row staging buffer (2 block-rows x 160 B) so an entire
 * 40x11 menu redraw flushes to SPI RAM in ~2.0 ms with zero flicker.
 */
#include "ui_menu.h"
#include "font4x8.h"
#include "stream_decoder.h"
#include <string.h>

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#ifndef PSTR
#define PSTR(s) (s)
#endif
#ifndef strcpy_P
#define strcpy_P strcpy
#endif
#ifndef strncpy_P
#define strncpy_P strncpy
#endif
#ifndef pgm_read_word
#define pgm_read_word(addr) (*(const uintptr_t *)(addr))
#endif
#endif

/* Uzebox RGB332 (BBGGGRRR) UI theme palette */
#define COL_BG_DARK      0x40  /* deep navy blue */
#define COL_HDR_BG       0x80  /* rich blue */
#define COL_HDR_FG       0xFF  /* crisp white */
#define COL_BRAND_FG     0x07  /* YouTube red */
#define COL_ACCENT_FG    0x38  /* bright green */
#define COL_TEXT_FG      0xED  /* light gray-white */
#define COL_DIM_FG       0x92  /* muted gray */
#define COL_SEL_BG       0x38  /* bright green highlight */
#define COL_SEL_FG       0x00  /* black text on highlight */
#define COL_KEY_BG       0x49  /* dark slate keycap */
#define COL_KEY_SEL_BG   0x3F  /* yellow selected keycap */
#define COL_KEY_SEL_FG   0x00  /* black text on yellow */
#define COL_FOOTER_BG    0x00  /* pure black */
#define COL_FOOTER_FG    0xF8  /* cyan hints */

static const char KB_ROWS[4][10] PROGMEM = {
    { '1','2','3','4','5','6','7','8','9','0' },
    { 'Q','W','E','R','T','Y','U','I','O','P' },
    { 'A','S','D','F','G','H','J','K','L','-' },
    { 'Z','X','C','V','B','N','M',' ','<','>' }
};

/* Staging buffer for 1 text row = 2 CCC block-rows (384 B SRAM) */
static uint8_t g_ui_trow[2][ROW_BYTES];

static void trow_fill(uint8_t fg_col, uint8_t bg_col) {
    for (uint8_t half = 0; half < 2; half++) {
        for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
            g_ui_trow[half][bx * 2u + 0] = fg_col;
            g_ui_trow[half][bx * 2u + 1] = bg_col;
        }
        memset(&g_ui_trow[half][2u * BLOCKS_X], 0, 2u * BLOCKS_X);
    }
}

static void trow_char(uint8_t col, char ch, uint8_t fg_col, uint8_t bg_col) {
    if (col >= UI_COLS) return;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    uint8_t idx = (ch >= 0x20 && ch <= 0x5F) ? (uint8_t)(ch - 0x20) : 0;

    g_ui_trow[0][col * 2u + 0]        = fg_col;
    g_ui_trow[0][col * 2u + 1]        = bg_col;
    g_ui_trow[0][2u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][0]);
    g_ui_trow[0][3u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][1]);

    g_ui_trow[1][col * 2u + 0]        = fg_col;
    g_ui_trow[1][col * 2u + 1]        = bg_col;
    g_ui_trow[1][2u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][2]);
    g_ui_trow[1][3u * BLOCKS_X + col] = pgm_read_byte(&FONT_4X8[idx][3]);
}

static void trow_text(uint8_t col, const char *str, uint8_t fg_col, uint8_t bg_col) {
    while (*str && col < UI_COLS) {
        trow_char(col++, *str++, fg_col, bg_col);
    }
}

static void trow_text_P(uint8_t col, const char *pstr, uint8_t fg_col, uint8_t bg_col) {
    char ch;
    while ((ch = (char)pgm_read_byte(pstr++)) != '\0' && col < UI_COLS) {
        trow_char(col++, ch, fg_col, bg_col);
    }
}

static void trow_flush(uint8_t row) {
    if (row >= UI_ROWS) return;
    fb_write_row((uint8_t)(row * 2u),     g_ui_trow[0]);
    fb_write_row((uint8_t)(row * 2u + 1), g_ui_trow[1]);
}

/* Public primitives for compatibility */
void ui_clear(uint8_t bg_col) {
    fb_clear(bg_col);
}

void ui_fill_row(uint8_t row, uint8_t fg_col, uint8_t bg_col) {
    trow_fill(fg_col, bg_col);
    trow_flush(row);
}

void ui_draw_char(uint8_t col, uint8_t row, char ch, uint8_t fg_col, uint8_t bg_col) {
    if (col >= UI_COLS || row >= UI_ROWS) return;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    uint8_t idx = (ch >= 0x20 && ch <= 0x5F) ? (uint8_t)(ch - 0x20) : 0;
    fb_set_block(col, (uint8_t)(row * 2u),     fg_col, bg_col,
                 pgm_read_byte(&FONT_4X8[idx][0]),
                 pgm_read_byte(&FONT_4X8[idx][1]));
    fb_set_block(col, (uint8_t)(row * 2u + 1), fg_col, bg_col,
                 pgm_read_byte(&FONT_4X8[idx][2]),
                 pgm_read_byte(&FONT_4X8[idx][3]));
}

void ui_draw_text(uint8_t col, uint8_t row, const char *str, uint8_t fg_col, uint8_t bg_col) {
    while (*str && col < UI_COLS) {
        ui_draw_char(col++, row, *str++, fg_col, bg_col);
    }
}

void ui_draw_text_P(uint8_t col, uint8_t row, const char *pstr, uint8_t fg_col, uint8_t bg_col) {
    char ch;
    while ((ch = (char)pgm_read_byte(pstr++)) != '\0' && col < UI_COLS) {
        ui_draw_char(col++, row, ch, fg_col, bg_col);
    }
}

static void format_duration(uint16_t sec, uint8_t is_twitch, char out[6]) {
    if (sec == 0) {
        if (is_twitch) {
            out[0]=' '; out[1]='L'; out[2]='I'; out[3]='V'; out[4]='E'; out[5]='\0';
        } else {
            out[0]='-'; out[1]='-'; out[2]=':'; out[3]='-'; out[4]='-'; out[5]='\0';
        }
        return;
    }
    uint16_t m = sec / 60;
    uint16_t s = sec % 60;
    if (m > 99) m = 99;
    out[0] = (char)('0' + (m / 10));
    out[1] = (char)('0' + (m % 10));
    out[2] = ':';
    out[3] = (char)('0' + (s / 10));
    out[4] = (char)('0' + (s % 10));
    out[5] = '\0';
}

typedef struct {
    const char *code;
    const char *name;
    const char *tagline;
    uint8_t     badge_col;
} ServiceInfoP;

static const char S_C0[] PROGMEM = "yt";
static const char S_N0[] PROGMEM = "YOUTUBE";
static const char S_D0[] PROGMEM = "DEMO REEL, FEATURED & SEARCH";

static const char S_C1[] PROGMEM = "bc";
static const char S_N1[] PROGMEM = "BITCHUTE";
static const char S_D1[] PROGMEM = "POPULAR FEED & SEARCH";

static const char S_C2[] PROGMEM = "od";
static const char S_N2[] PROGMEM = "ODYSEE";
static const char S_D2[] PROGMEM = "TRENDING & SEARCH";

static const char S_C3[] PROGMEM = "ia";
static const char S_N3[] PROGMEM = "ARCHIVE.ORG";
static const char S_D3[] PROGMEM = "CLASSICS, CARTOONS & RETRO";

static const char S_C4[] PROGMEM = "pt";
static const char S_N4[] PROGMEM = "PEERTUBE";
static const char S_D4[] PROGMEM = "FEDERATED VIDEO NETWORK";

static const char S_C5[] PROGMEM = "tw";
static const char S_N5[] PROGMEM = "TWITCH LIVE";
static const char S_D5[] PROGMEM = "LIVE RETRO & TOP STREAMS";

static const ServiceInfoP SERVICES[UI_SERVICE_COUNT] PROGMEM = {
    { S_C0, S_N0, S_D0, 0x07 }, /* YouTube red */
    { S_C1, S_N1, S_D1, 0x1F }, /* BitChute orange */
    { S_C2, S_N2, S_D2, 0xC7 }, /* Odysee magenta */
    { S_C3, S_N3, S_D3, 0xF8 }, /* Archive cyan */
    { S_C4, S_N4, S_D4, 0x3F }, /* PeerTube yellow */
    { S_C5, S_N5, S_D5, 0xC5 }, /* Twitch purple */
};

const char *ui_service_code_P(uint8_t svc_idx) {
    if (svc_idx >= UI_SERVICE_COUNT) svc_idx = 0;
    return (const char *)pgm_read_word(&SERVICES[svc_idx].code);
}

const char *ui_service_name_P(uint8_t svc_idx) {
    if (svc_idx >= UI_SERVICE_COUNT) svc_idx = 0;
    return (const char *)pgm_read_word(&SERVICES[svc_idx].name);
}

static uint8_t ui_service_color(uint8_t svc_idx) {
    if (svc_idx >= UI_SERVICE_COUNT) svc_idx = 0;
    return pgm_read_byte(&SERVICES[svc_idx].badge_col);
}

typedef struct {
    const char *id;
    const char *title;
    uint16_t    dur;
} PresetEntryP;

static const char P_ID0[] PROGMEM = "demo_source";
static const char P_T0[]  PROGMEM = "UZENET DEMO REEL (PLAY NOW)";
static const char P_ID1[] PROGMEM = "Te6MFoJr91E";
static const char P_T1[]  PROGMEM = "DISC GAMES LEAST SPACE";
static const char P_ID2[] PROGMEM = "QVtTbTlDhAI";
static const char P_T2[]  PROGMEM = "GAMES BEAT IN 1 HOUR";
static const char P_ID3[] PROGMEM = "nOIWKlx_ZFo";
static const char P_T3[]  PROGMEM = "DIFFERENCES IN PORTS";
static const char P_ID4[] PROGMEM = "RlR-yQSvWCE";
static const char P_T4[]  PROGMEM = "NEVER LEFT JAPAN";
static const char P_ID5[] PROGMEM = "Ij3AnKiIlC4";
static const char P_T5[]  PROGMEM = "WORLD MISSED OUT";

static const PresetEntryP STARTER_PRESETS[6] PROGMEM = {
    { P_ID0, P_T0,   45 },
    { P_ID1, P_T1, 3052 },
    { P_ID2, P_T2, 2251 },
    { P_ID3, P_T3, 2288 },
    { P_ID4, P_T4, 2010 },
    { P_ID5, P_T5, 1684 },
};

void ui_load_yt_presets(UiState *ui) {
    ui->result_count = 6;
    ui->selected_idx = 0;
    ui->mini_thumb_valid = 0;
    strcpy_P(ui->query, PSTR("GAME SACK"));
    ui->query_len = 9;
    for (uint8_t i = 0; i < 6; i++) {
        const char *pid = (const char *)pgm_read_word(&STARTER_PRESETS[i].id);
        const char *pt  = (const char *)pgm_read_word(&STARTER_PRESETS[i].title);
        strcpy_P(ui->results[i].video_id, pid);
        strcpy_P(ui->results[i].title, pt);
        ui->results[i].duration_sec = pgm_read_word(&STARTER_PRESETS[i].dur);
    }
}

void ui_init(UiState *ui) {
    memset(ui, 0, sizeof(*ui));
    ui->screen = UI_SCREEN_SERVICES;
    ui->service_idx = SVC_YOUTUBE;
    ui->dirty = 1;
    ui_load_yt_presets(ui);
    strcpy_P(ui->status_msg, PSTR("READY - SELECT A SERVICE"));
}

void ui_set_status_P(UiState *ui, const char *pmsg) {
    strncpy_P(ui->status_msg, pmsg, 32);
    ui->status_msg[32] = '\0';
    ui->dirty = 1;
}

static void trow_flush_cursor(uint8_t row, const UiState *ui) {
    if (ui->mouse_active && ui->mouse_row == row && ui->mouse_col < UI_COLS) {
        /* Crisp inverted pointer highlight right inside the 384 B staging buffer (0 extra SPI!) */
        uint8_t c = ui->mouse_col;
        g_ui_trow[0][c * 2u + 0] = COL_HDR_FG;
        g_ui_trow[0][c * 2u + 1] = COL_BRAND_FG;
        g_ui_trow[1][c * 2u + 0] = COL_HDR_FG;
        g_ui_trow[1][c * 2u + 1] = COL_BRAND_FG;
    }
    trow_flush(row);
}

static void trow_flush_keep_mini(uint8_t row, const UiState *ui) {
    if (ui->mouse_active && ui->mouse_row == row && ui->mouse_col < UI_COLS) {
        uint8_t c = ui->mouse_col;
        if (c < 2u || c >= 24u) {
            g_ui_trow[0][c * 2u + 0] = COL_HDR_FG;
            g_ui_trow[0][c * 2u + 1] = COL_BRAND_FG;
            g_ui_trow[1][c * 2u + 0] = COL_HDR_FG;
            g_ui_trow[1][c * 2u + 1] = COL_BRAND_FG;
        }
    }
    /* Write cols 0..1 and cols 24..47 only, preserving the 88x48 inline thumbnail in cols 2..23! */
    for (uint8_t sub = 0; sub < 2u; sub++) {
        uint8_t by = (uint8_t)(row * 2u + sub);
        uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
        const uint8_t *r = g_ui_trow[sub];
        spiram_raw_write(base,            r,            4u);
        spiram_raw_write(base + 48u,      r + 48u,      48u);
        spiram_raw_write(base + 96u,      r + 96u,      2u);
        spiram_raw_write(base + 96u + 24u, r + 96u + 24u, 24u);
        spiram_raw_write(base + 144u,     r + 144u,     2u);
        spiram_raw_write(base + 144u + 24u, r + 144u + 24u, 24u);
    }
}

static void redraw_services(const UiState *ui) {
    /* Row 0: Branded header */
    trow_fill(COL_HDR_FG, COL_HDR_BG);
    trow_text_P(1,  PSTR("UZENET"), COL_HDR_FG, COL_HDR_BG);
    trow_text_P(7,  PSTR("TUBE"), COL_BRAND_FG, COL_HDR_BG);
    trow_text_P(12, PSTR("HD224"), COL_KEY_SEL_BG, COL_HDR_BG);
    trow_text_P(33, PSTR("SELECT SERVICE"), COL_ACCENT_FG, COL_HDR_BG);
    trow_flush_cursor(0, ui);

    /* Row 1: blank */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(1, ui);

    /* Row 2: Subtitle */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_text_P(2, PSTR("CHOOSE A VIDEO SERVICE:"), COL_HDR_FG, COL_BG_DARK);
    trow_flush_cursor(2, ui);

    /* Row 3: blank */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(3, ui);

    /* Rows 4..9: 6 video services */
    for (uint8_t i = 0; i < UI_SERVICE_COUNT; i++) {
        uint8_t row = (uint8_t)(4 + i);
        uint8_t sel = (i == ui->service_idx);
        uint8_t bg  = sel ? COL_SEL_BG : COL_BG_DARK;
        uint8_t fg  = sel ? COL_SEL_FG : COL_TEXT_FG;
        uint8_t bcol = sel ? COL_SEL_FG : ui_service_color(i);
        const char *sname = ui_service_name_P(i);
        const char *stag  = (const char *)pgm_read_word(&SERVICES[i].tagline);

        trow_fill(fg, bg);
        trow_char(2, sel ? '>' : (char)('1' + i), fg, bg);
        trow_text_P(4, sname, bcol, bg);
        trow_text_P(17, stag, sel ? COL_SEL_FG : COL_DIM_FG, bg);
        trow_flush_cursor(row, ui);
    }

    /* Rows 10..14: Helpful hints */
    for (uint8_t r = 10; r <= 14; r++) {
        trow_fill(COL_TEXT_FG, COL_BG_DARK);
        if (r == 11) {
            trow_text_P(2, PSTR("PRESS A TO BROWSE OR Y TO SEARCH DIRECTLY."), COL_DIM_FG, COL_BG_DARK);
        } else if (r == 12) {
            trow_text_P(2, PSTR("PRESS B IN ANY LIST TO SWITCH SERVICES."), COL_DIM_FG, COL_BG_DARK);
        }
        trow_flush_cursor(r, ui);
    }

    /* Row 15: Live status line */
    trow_fill(COL_KEY_SEL_BG, COL_BG_DARK);
    trow_text(2, ui->status_msg, COL_KEY_SEL_BG, COL_BG_DARK);
    trow_flush_cursor(15, ui);

    /* Row 16: spacer */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(16, ui);

    /* Row 17: Footer */
    trow_fill(COL_FOOTER_FG, COL_FOOTER_BG);
    trow_text_P(2, PSTR("UP/DN:PICK      A:OPEN      Y:SEARCH"), COL_FOOTER_FG, COL_FOOTER_BG);
    trow_flush_cursor(17, ui);
}

static void redraw_results(const UiState *ui) {
    /* Row 0: Branded header with active service badge (48 cols) */
    trow_fill(COL_HDR_FG, COL_HDR_BG);
    trow_text_P(1, PSTR("UZENET"), COL_HDR_FG, COL_HDR_BG);
    trow_text_P(8, ui_service_name_P(ui->service_idx), ui_service_color(ui->service_idx), COL_HDR_BG);
    trow_text_P(20, PSTR("Q:"), COL_DIM_FG, COL_HDR_BG);
    if (ui->query[0]) {
        trow_text(22, ui->query, COL_ACCENT_FG, COL_HDR_BG);
    } else {
        trow_text_P(22, PSTR("FEATURED"), COL_ACCENT_FG, COL_HDR_BG);
    }
    trow_flush_cursor(0, ui);

    /* Row 1: blank spacer */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(1, ui);

    /* Rows 2..8: Video list (31-char title + 5-char MM:SS cleanly spaced across 48 cols!) */
    uint8_t is_tw = (ui->service_idx == SVC_TWITCH) ? 1u : 0u;
    for (uint8_t i = 0; i < UI_MAX_RESULTS; i++) {
        uint8_t row = (uint8_t)(2 + i);
        if (i < ui->result_count) {
            uint8_t sel = (i == ui->selected_idx);
            uint8_t fg = sel ? COL_SEL_FG : COL_TEXT_FG;
            uint8_t bg = sel ? COL_SEL_BG : COL_BG_DARK;
            trow_fill(fg, bg);
            trow_char(1, sel ? '>' : ' ', fg, bg);

            const char *t = ui->results[i].title;
            for (uint8_t c = 0; c < 31 && t[c]; c++) {
                trow_char((uint8_t)(3 + c), t[c], fg, bg);
            }
            char dur[6];
            format_duration(ui->results[i].duration_sec, is_tw, dur);
            trow_text(42, dur, sel ? COL_SEL_FG : (is_tw && ui->results[i].duration_sec == 0 ? COL_BRAND_FG : COL_DIM_FG), bg);
        } else {
            trow_fill(COL_TEXT_FG, COL_BG_DARK);
        }
        trow_flush_cursor(row, ui);
    }

    /* Rows 9..14: Inline 88x48 cursor thumbnail (cols 2..23) + selected video info card (cols 25..47) */
    const UzenetTubeSearchEntry *cur =
        (ui->selected_idx < ui->result_count) ? &ui->results[ui->selected_idx] : 0;
    for (uint8_t r = 9; r <= 14; r++) {
        trow_fill(COL_TEXT_FG, COL_BG_DARK);
        if (!ui->mini_thumb_valid) {
            for (uint8_t c = 2; c < 24; c++) {
                trow_char(c, ' ', COL_DIM_FG, COL_FOOTER_BG);
            }
            if (r == 11) {
                trow_text_P(6, PSTR("PREVIEW..."), COL_DIM_FG, COL_FOOTER_BG);
            }
        }
        if (cur) {
            if (r == 9) {
                for (uint8_t c = 0; c < 22 && cur->title[c]; c++) {
                    trow_char((uint8_t)(25 + c), cur->title[c], COL_HDR_FG, COL_BG_DARK);
                }
            } else if (r == 10) {
                uint8_t len = (uint8_t)strlen(cur->title);
                if (len > 22) {
                    for (uint8_t c = 22; c < len && c < 31; c++) {
                        trow_char((uint8_t)(25 + (c - 22)), cur->title[c], COL_HDR_FG, COL_BG_DARK);
                    }
                }
            } else if (r == 11) {
                char dur[6];
                format_duration(cur->duration_sec, is_tw, dur);
                trow_text_P(25, PSTR("TIME: "), COL_DIM_FG, COL_BG_DARK);
                trow_text(31, dur, COL_ACCENT_FG, COL_BG_DARK);
            } else if (r == 12) {
                trow_text_P(25, PSTR("ID: "), COL_DIM_FG, COL_BG_DARK);
                trow_text(29, cur->video_id, COL_DIM_FG, COL_BG_DARK);
            } else if (r == 14) {
                trow_text_P(25, PSTR("A:PLAY  X:FULL THUMB"), COL_KEY_SEL_BG, COL_BG_DARK);
            }
        }
        if (ui->mini_thumb_valid) {
            trow_flush_keep_mini(r, ui);
        } else {
            trow_flush_cursor(r, ui);
        }
    }

    /* Row 15: Live status line */
    trow_fill(COL_KEY_SEL_BG, COL_BG_DARK);
    trow_text(2, ui->status_msg, COL_KEY_SEL_BG, COL_BG_DARK);
    trow_flush_cursor(15, ui);

    /* Row 16: spacer */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(16, ui);

    /* Row 17: Footer key hints */
    trow_fill(COL_FOOTER_FG, COL_FOOTER_BG);
    trow_text_P(2, PSTR("A:PLAY  X:THUMB  Y:SEARCH  B:SERVICE"), COL_FOOTER_FG, COL_FOOTER_BG);
    trow_flush_cursor(17, ui);
}

static void redraw_keyboard(const UiState *ui) {
    /* Row 0: Header */
    trow_fill(COL_HDR_FG, COL_HDR_BG);
    trow_text_P(2, PSTR("SEARCH "), COL_HDR_FG, COL_HDR_BG);
    trow_text_P(9, ui_service_name_P(ui->service_idx), ui_service_color(ui->service_idx), COL_HDR_BG);
    trow_text_P(38, PSTR("START:GO"), COL_ACCENT_FG, COL_HDR_BG);
    trow_flush_cursor(0, ui);

    /* Row 1: spacer */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(1, ui);

    /* Row 2: Input box */
    trow_fill(COL_TEXT_FG, COL_FOOTER_BG);
    trow_text(2, ui->query, COL_KEY_SEL_BG, COL_FOOTER_BG);
    if (ui->query_len < UI_MAX_QUERY) {
        trow_char((uint8_t)(2 + ui->query_len), '_', COL_ACCENT_FG, COL_FOOTER_BG);
    }
    trow_flush_cursor(2, ui);

    /* Rows 3..4: spacers */
    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    trow_flush_cursor(3, ui);
    trow_flush_cursor(4, ui);

    /* Rows 5..8: 4x10 QWERTY grid centered across 48 columns */
    for (uint8_t r = 0; r < 4; r++) {
        uint8_t screen_row = (uint8_t)(5 + r);
        uint8_t row_bg = (r & 1) ? COL_KEY_BG : COL_BG_DARK;
        trow_fill(COL_TEXT_FG, row_bg);
        for (uint8_t c = 0; c < 10; c++) {
            uint8_t col = (uint8_t)(6 + c * 3 + (c >= 5 ? 2 : 0));
            uint8_t sel = (r == ui->kb_row && c == ui->kb_col);
            uint8_t fg = sel ? COL_KEY_SEL_FG : COL_TEXT_FG;
            uint8_t bg = sel ? COL_KEY_SEL_BG : row_bg;
            char ch = (char)pgm_read_byte(&KB_ROWS[r][c]);

            if (r == 3 && c == 7) {
                trow_text_P(col, PSTR("SP"), fg, bg);
            } else if (r == 3 && c == 8) {
                trow_text_P(col, PSTR("BS"), fg, bg);
            } else if (r == 3 && c == 9) {
                trow_text_P(col, PSTR("GO"), sel ? COL_KEY_SEL_FG : COL_ACCENT_FG, bg);
            } else {
                trow_char(col, ch, fg, bg);
                trow_char((uint8_t)(col + 1), ' ', fg, bg);
            }
        }
        trow_flush_cursor(screen_row, ui);
    }

    trow_fill(COL_TEXT_FG, COL_BG_DARK);
    for (uint8_t r = 9; r <= 16; r++) {
        trow_flush_cursor(r, ui);
    }

    /* Row 17: Footer */
    trow_fill(COL_FOOTER_FG, COL_FOOTER_BG);
    trow_text_P(2, PSTR("A:TYPE   B:DEL   START:GO   SEL:CANCEL"), COL_FOOTER_FG, COL_FOOTER_BG);
    trow_flush_cursor(17, ui);
}

static void redraw_thumb_overlay(const UiState *ui) {
    /* Stamp crisp bottom overlay on row 17 while keeping 192x136 thumbnail intact above */
    trow_fill(COL_FOOTER_FG, COL_FOOTER_BG);
    if (ui->selected_idx < ui->result_count) {
        const char *t = ui->results[ui->selected_idx].title;
        for (uint8_t c = 0; c < 31 && t[c]; c++) {
            trow_char((uint8_t)(1 + c), t[c], COL_HDR_FG, COL_FOOTER_BG);
        }
    }
    trow_text_P(34, PSTR("A:PLAY  B:BK"), COL_ACCENT_FG, COL_FOOTER_BG);
    trow_flush(17);
}

void ui_draw_buffering_screen(const UiState *ui) {
    trow_fill(COL_HDR_FG, COL_HDR_BG);
    trow_text_P(1,  PSTR("UZENET"), COL_HDR_FG, COL_HDR_BG);
    trow_text_P(7,  PSTR("TUBE"), COL_BRAND_FG, COL_HDR_BG);
    trow_text_P(13, PSTR("192/224X144 ADAPTIVE HD"), COL_ACCENT_FG, COL_HDR_BG);
    trow_flush(0);

    for (uint8_t r = 1; r < 17; r++) {
        trow_fill(COL_TEXT_FG, COL_BG_DARK);
        if (r == 7) {
            trow_text_P(14, PSTR("BUFFERING STREAM..."), COL_KEY_SEL_BG, COL_BG_DARK);
        } else if (r == 9 && ui->selected_idx < ui->result_count) {
            trow_text(8, ui->results[ui->selected_idx].title, COL_TEXT_FG, COL_BG_DARK);
        }
        trow_flush(r);
    }

    trow_fill(COL_FOOTER_FG, COL_FOOTER_BG);
    trow_text_P(2, PSTR("SEL:STOP   START:PAUSE   L/R:SEEK   Y:OSD"), COL_FOOTER_FG, COL_FOOTER_BG);
    trow_flush(17);
}

void ui_redraw(UiState *ui) {
    if (!ui->dirty) return;
    if (ui->screen == UI_SCREEN_SERVICES) {
        redraw_services(ui);
    } else if (ui->screen == UI_SCREEN_RESULTS) {
        redraw_results(ui);
    } else if (ui->screen == UI_SCREEN_KEYBOARD) {
        redraw_keyboard(ui);
    } else if (ui->screen == UI_SCREEN_THUMB) {
        redraw_thumb_overlay(ui);
    }
    ui->dirty = 0;
}

static uint8_t kb_col_from_cell_x(uint8_t cx) {
    if (cx < 6) return 0;
    uint8_t adj = (cx >= 22) ? (uint8_t)(cx - 2) : cx;
    uint8_t k = (uint8_t)((adj - 6) / 3);
    return (k > 9) ? 9 : k;
}

UiAction ui_handle_input(UiState *ui, const SnesPadState *pad) {
    uint16_t p = pad->pressed;
    uint8_t k = pad->key;
    uint8_t mb = pad->mouse_btn_pressed;

    /* Track SNES Mouse cell cursor on menu/keyboard screens (zero redraw unless cell changes) */
    if (pad->mouse_present) {
        uint8_t mc = (uint8_t)(pad->mouse_x >> 2);
        uint8_t mr = (uint8_t)(pad->mouse_y >> 3);
        if (mc >= UI_COLS) mc = UI_COLS - 1;
        if (mr >= UI_ROWS) mr = UI_ROWS - 1;
        if (!ui->mouse_active || mc != ui->mouse_col || mr != ui->mouse_row) {
            ui->mouse_active = 1;
            ui->mouse_col = mc;
            ui->mouse_row = mr;
            if (ui->screen == UI_SCREEN_SERVICES && mr >= 4 && mr < (uint8_t)(4 + UI_SERVICE_COUNT)) {
                ui->service_idx = (uint8_t)(mr - 4);
            } else if (ui->screen == UI_SCREEN_RESULTS && mr >= 2 && mr < (uint8_t)(2 + ui->result_count)) {
                ui->selected_idx = (uint8_t)(mr - 2);
            } else if (ui->screen == UI_SCREEN_KEYBOARD && mr >= 5 && mr <= 8) {
                ui->kb_row = (uint8_t)(mr - 5);
                ui->kb_col = kb_col_from_cell_x(mc);
            }
            if (ui->screen == UI_SCREEN_SERVICES || ui->screen == UI_SCREEN_RESULTS || ui->screen == UI_SCREEN_KEYBOARD) {
                ui->dirty = 1;
            }
        }
    } else if (ui->mouse_active) {
        ui->mouse_active = 0;
        ui->dirty = 1;
    }

    if (p == 0 && k == 0 && mb == 0) return UI_ACTION_NONE;

    if (ui->screen == UI_SCREEN_SERVICES) {
        if (mb & MOUSE_BTN_LEFT) {
            if (ui->mouse_row >= 4 && ui->mouse_row < (uint8_t)(4 + UI_SERVICE_COUNT)) {
                ui->service_idx = (uint8_t)(ui->mouse_row - 4);
                p |= BTN_A;
            } else if (ui->mouse_row == 17 && ui->mouse_col >= 28) {
                p |= BTN_Y;
            } else if (ui->mouse_row == 17 && ui->mouse_col >= 16) {
                p |= BTN_A;
            }
        }
        if (k >= '1' && k < (uint8_t)('1' + UI_SERVICE_COUNT)) {
            ui->service_idx = (uint8_t)(k - '1');
            p |= BTN_A;
        } else if (k == KEY_UP) p |= BTN_UP;
        else if (k == KEY_DOWN) p |= BTN_DOWN;
        else if (k == KEY_ENTER) p |= BTN_A;
        else if (k == '/' || k == 'Y' || k == 'F') p |= BTN_Y;

        if ((p & BTN_UP) && ui->service_idx > 0) {
            ui->service_idx--;
            ui->dirty = 1;
        } else if ((p & BTN_DOWN) && ui->service_idx + 1 < UI_SERVICE_COUNT) {
            ui->service_idx++;
            ui->dirty = 1;
        } else if (p & BTN_Y) {
            ui->query[0] = '\0';
            ui->query_len = 0;
            ui->screen = UI_SCREEN_KEYBOARD;
            ui->dirty = 1;
        } else if (p & (BTN_A | BTN_START)) {
            ui->mini_thumb_valid = 0;
            ui->screen = UI_SCREEN_RESULTS;
            ui->dirty = 1;
            if (ui->service_idx == SVC_YOUTUBE) {
                ui_load_yt_presets(ui);
                return UI_ACTION_NONE;
            }
            ui->result_count = 0;
            ui->selected_idx = 0;
            ui->query[0] = '\0';
            ui->query_len = 0;
            return UI_ACTION_BROWSE_SERVICE;
        }
        return UI_ACTION_NONE;
    }

    if (ui->screen == UI_SCREEN_RESULTS) {
        /* Mouse clicks on Results screen */
        if (mb & MOUSE_BTN_LEFT) {
            if (ui->mouse_row == 0 && ui->mouse_col < 19) {
                ui->screen = UI_SCREEN_SERVICES;
                ui->mini_thumb_valid = 0;
                ui->dirty = 1;
                return UI_ACTION_NONE;
            }
            if (ui->mouse_row == 0 && ui->mouse_col >= 19) {
                ui->screen = UI_SCREEN_KEYBOARD;
                ui->dirty = 1;
                return UI_ACTION_NONE;
            }
            if (ui->mouse_row >= 2 && ui->mouse_row < (uint8_t)(2 + ui->result_count)) {
                ui->selected_idx = (uint8_t)(ui->mouse_row - 2);
                ui->screen = UI_SCREEN_PLAYING;
                return UI_ACTION_PLAY;
            }
            if (ui->mouse_row == 17) {
                if (ui->mouse_col >= 29) {
                    ui->screen = UI_SCREEN_SERVICES;
                    ui->mini_thumb_valid = 0;
                    ui->dirty = 1;
                    return UI_ACTION_NONE;
                }
                if (ui->mouse_col >= 19) {
                    ui->screen = UI_SCREEN_KEYBOARD;
                    ui->dirty = 1;
                    return UI_ACTION_NONE;
                }
                if (ui->mouse_col >= 10 && ui->result_count > 0) {
                    ui->screen = UI_SCREEN_THUMB;
                    ui->dirty = 1;
                    return UI_ACTION_FETCH_THUMB;
                }
                if (ui->result_count > 0) {
                    ui->screen = UI_SCREEN_PLAYING;
                    return UI_ACTION_PLAY;
                }
            }
        }
        if ((mb & MOUSE_BTN_RIGHT) && ui->result_count > 0) {
            if (ui->mouse_row >= 2 && ui->mouse_row < (uint8_t)(2 + ui->result_count)) {
                ui->selected_idx = (uint8_t)(ui->mouse_row - 2);
            }
            ui->screen = UI_SCREEN_THUMB;
            ui->dirty = 1;
            return UI_ACTION_FETCH_THUMB;
        }

        /* Keyboard shortcuts on Results screen */
        if (k == KEY_UP) p |= BTN_UP;
        else if (k == KEY_DOWN) p |= BTN_DOWN;
        else if (k == KEY_ENTER) p |= BTN_A;
        else if (k == 'X' || k == 'T') p |= BTN_X;
        else if (k == '/' || k == 'Y' || k == 'F' || k == KEY_TAB) p |= BTN_Y;
        else if (k == KEY_ESC || k == KEY_BACKSPACE || k == 'B') p |= BTN_B;

        if ((p & BTN_UP) && ui->selected_idx > 0) {
            ui->selected_idx--;
            ui->dirty = 1;
        } else if ((p & BTN_DOWN) && ui->selected_idx + 1 < ui->result_count) {
            ui->selected_idx++;
            ui->dirty = 1;
        } else if (p & (BTN_B | BTN_SELECT)) {
            ui->screen = UI_SCREEN_SERVICES;
            ui->mini_thumb_valid = 0;
            ui->dirty = 1;
        } else if (p & BTN_Y) {
            ui->screen = UI_SCREEN_KEYBOARD;
            ui->dirty = 1;
        } else if ((p & BTN_X) && ui->result_count > 0) {
            ui->screen = UI_SCREEN_THUMB;
            ui->dirty = 1;
            return UI_ACTION_FETCH_THUMB;
        } else if ((p & (BTN_A | BTN_START)) && ui->result_count > 0) {
            ui->screen = UI_SCREEN_PLAYING;
            return UI_ACTION_PLAY;
        }
        return UI_ACTION_NONE;
    }

    if (ui->screen == UI_SCREEN_THUMB) {
        if ((p & BTN_B) || (mb & MOUSE_BTN_RIGHT) || k == KEY_ESC || k == KEY_BACKSPACE) {
            ui->screen = UI_SCREEN_RESULTS;
            ui->dirty = 1;
        } else if ((p & (BTN_A | BTN_START)) || (mb & MOUSE_BTN_LEFT) || k == KEY_ENTER) {
            ui->screen = UI_SCREEN_PLAYING;
            return UI_ACTION_PLAY;
        }
        return UI_ACTION_NONE;
    }

    if (ui->screen == UI_SCREEN_KEYBOARD) {
        /* Direct PS/2 Keyboard typing (instant YouTube query entry!) */
        if (k == KEY_ESC) {
            ui->screen = (ui->result_count > 0) ? UI_SCREEN_RESULTS : UI_SCREEN_SERVICES;
            ui->dirty = 1;
            return UI_ACTION_NONE;
        }
        if (k == KEY_ENTER) {
            ui->screen = UI_SCREEN_RESULTS;
            ui->dirty = 1;
            return UI_ACTION_SEARCH;
        }
        if (k == KEY_BACKSPACE) {
            if (ui->query_len > 0) {
                ui->query[--ui->query_len] = '\0';
                ui->dirty = 1;
            }
            return UI_ACTION_NONE;
        }
        if (k >= 0x20u && k <= 0x5Fu) {
            if (ui->query_len < UI_MAX_QUERY) {
                ui->query[ui->query_len++] = (char)k;
                ui->query[ui->query_len] = '\0';
                ui->dirty = 1;
            }
            return UI_ACTION_NONE;
        }

        /* Mouse clicks on QWERTY keyboard screen */
        if (mb & MOUSE_BTN_RIGHT) {
            if (ui->query_len > 0) {
                ui->query[--ui->query_len] = '\0';
                ui->dirty = 1;
            } else {
                ui->screen = (ui->result_count > 0) ? UI_SCREEN_RESULTS : UI_SCREEN_SERVICES;
                ui->dirty = 1;
            }
            return UI_ACTION_NONE;
        }
        if (mb & MOUSE_BTN_LEFT) {
            if (ui->mouse_row == 0 && ui->mouse_col >= 37) {
                ui->screen = UI_SCREEN_RESULTS;
                ui->dirty = 1;
                return UI_ACTION_SEARCH;
            }
            if (ui->mouse_row == 17) {
                if (ui->mouse_col >= 30) {
                    ui->screen = (ui->result_count > 0) ? UI_SCREEN_RESULTS : UI_SCREEN_SERVICES;
                    ui->dirty = 1;
                    return UI_ACTION_NONE;
                }
                if (ui->mouse_col >= 19) {
                    ui->screen = UI_SCREEN_RESULTS;
                    ui->dirty = 1;
                    return UI_ACTION_SEARCH;
                }
                if (ui->mouse_col >= 10) {
                    if (ui->query_len > 0) { ui->query[--ui->query_len] = '\0'; ui->dirty = 1; }
                    return UI_ACTION_NONE;
                }
            }
            if (ui->mouse_row >= 5 && ui->mouse_row <= 8) {
                ui->kb_row = (uint8_t)(ui->mouse_row - 5);
                ui->kb_col = kb_col_from_cell_x(ui->mouse_col);
                p |= BTN_A;
            }
        }

        if (k == KEY_UP) p |= BTN_UP;
        else if (k == KEY_DOWN) p |= BTN_DOWN;
        else if (k == KEY_LEFT) p |= BTN_LEFT;
        else if (k == KEY_RIGHT) p |= BTN_RIGHT;

        if (p & BTN_UP)    { ui->kb_row = (ui->kb_row == 0) ? 3 : (uint8_t)(ui->kb_row - 1); ui->dirty = 1; }
        if (p & BTN_DOWN)  { ui->kb_row = (ui->kb_row == 3) ? 0 : (uint8_t)(ui->kb_row + 1); ui->dirty = 1; }
        if (p & BTN_LEFT)  { ui->kb_col = (ui->kb_col == 0) ? 9 : (uint8_t)(ui->kb_col - 1); ui->dirty = 1; }
        if (p & BTN_RIGHT) { ui->kb_col = (ui->kb_col == 9) ? 0 : (uint8_t)(ui->kb_col + 1); ui->dirty = 1; }

        if (p & BTN_SELECT) {
            ui->screen = (ui->result_count > 0) ? UI_SCREEN_RESULTS : UI_SCREEN_SERVICES;
            ui->dirty = 1;
            return UI_ACTION_NONE;
        }
        if (p & BTN_B) {
            if (ui->query_len > 0) {
                ui->query[--ui->query_len] = '\0';
                ui->dirty = 1;
            }
            return UI_ACTION_NONE;
        }
        if (p & BTN_START) {
            ui->screen = UI_SCREEN_RESULTS;
            ui->dirty = 1;
            return UI_ACTION_SEARCH;
        }
        if (p & BTN_A) {
            if (ui->kb_row == 3 && ui->kb_col == 8) {
                if (ui->query_len > 0) ui->query[--ui->query_len] = '\0';
                ui->dirty = 1;
            } else if (ui->kb_row == 3 && ui->kb_col == 9) {
                ui->screen = UI_SCREEN_RESULTS;
                ui->dirty = 1;
                return UI_ACTION_SEARCH;
            } else if (ui->query_len < UI_MAX_QUERY) {
                char ch = (char)pgm_read_byte(&KB_ROWS[ui->kb_row][ui->kb_col]);
                ui->query[ui->query_len++] = ch;
                ui->query[ui->query_len] = '\0';
                ui->dirty = 1;
            }
        }
    }

    return UI_ACTION_NONE;
}
