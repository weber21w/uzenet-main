/*
 * ui_menu.h - Zero-SRAM-overhead on-TV Menu, Search Browser, On-Screen Keyboard,
 *             and Thumbnail Preview rendered directly into the 128x72 CCC framebuffer.
 */
#ifndef UI_MENU_H
#define UI_MENU_H

#include <stdint.h>
#include "uzenettube_config.h"
#include "snes_pad.h"

#define UI_COLS          48  /* 192 px / 4 px per char */
#define UI_ROWS          18  /* 144 px / 8 px per char */
#define UI_MAX_RESULTS   7
#define UI_MAX_QUERY     24
#define UI_SERVICE_COUNT 6

typedef enum {
    SVC_YOUTUBE  = 0,
    SVC_BITCHUTE = 1,
    SVC_ODYSEE   = 2,
    SVC_ARCHIVE  = 3,
    SVC_PEERTUBE = 4,
    SVC_TWITCH   = 5
} UiService;

typedef enum {
    UI_SCREEN_SERVICES = 0,
    UI_SCREEN_RESULTS  = 1,
    UI_SCREEN_KEYBOARD = 2,
    UI_SCREEN_THUMB    = 3,
    UI_SCREEN_PLAYING  = 4
} UiScreen;

typedef enum {
    UI_ACTION_NONE           = 0,
    UI_ACTION_SEARCH         = 1,
    UI_ACTION_FETCH_THUMB    = 2,
    UI_ACTION_PLAY           = 3,
    UI_ACTION_BROWSE_SERVICE = 4
} UiAction;

typedef struct {
    UiScreen              screen;
    uint8_t               service_idx; /* 0..UI_SERVICE_COUNT-1 */
    UzenetTubeSearchEntry results[UI_MAX_RESULTS];
    uint8_t               result_count;
    uint8_t               selected_idx;
    char                  query[UI_MAX_QUERY + 1];
    uint8_t               query_len;
    uint8_t               kb_row;   /* 0..3 */
    uint8_t               kb_col;   /* 0..9 */
    uint8_t               mouse_active;
    uint8_t               mouse_col; /* 0..47 */
    uint8_t               mouse_row; /* 0..17 */
    uint8_t               mini_thumb_valid; /* 1 = preserve 88x48 inline thumb (cols 2..23, rows 9..14) */
    uint8_t               dirty;    /* 1 = redraw CCC framebuffer */
    char                  status_msg[33];
} UiState;

/* Low-level CCC text rendering primitives (write straight into ccc_fg/bg/pat_hi/pat_lo) */
void ui_clear(uint8_t bg_col);
void ui_fill_row(uint8_t row, uint8_t fg_col, uint8_t bg_col);
void ui_draw_char(uint8_t col, uint8_t row, char ch, uint8_t fg_col, uint8_t bg_col);
void ui_draw_text(uint8_t col, uint8_t row, const char *str, uint8_t fg_col, uint8_t bg_col);
void ui_draw_text_P(uint8_t col, uint8_t row, const char *pstr, uint8_t fg_col, uint8_t bg_col);

/* High-level UI state machine */
void ui_init(UiState *ui);
void ui_load_yt_presets(UiState *ui);
const char *ui_service_code_P(uint8_t svc_idx);
const char *ui_service_name_P(uint8_t svc_idx);
void ui_set_status_P(UiState *ui, const char *pmsg);
void ui_draw_buffering_screen(const UiState *ui);
void ui_redraw(UiState *ui);
UiAction ui_handle_input(UiState *ui, const SnesPadState *pad);

#endif /* UI_MENU_H */
