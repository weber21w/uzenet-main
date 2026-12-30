/*
 * browser_ui.h - UzeNetBrowser v2 Dual-Mode UI (Home Speed Dial, Dual-Mode Chrome Bar,
 *                Visual 0-ms Hardware Cursor, URL/Form QWERTY OSK, and EEPROM Bookmarks).
 */
#ifndef BROWSER_UI_H
#define BROWSER_UI_H

#include <stdint.h>
#include "snes_pad.h"

#define UI_MAX_URL        64
#define UI_MAX_TITLE      40
#define UI_MAX_STATUS     44
#define UI_BUILTIN_SITES   8
#define UI_MAX_BOOKMARKS   4
#define UI_EEPROM_BASE     0x400u

typedef enum {
    SCR_HOME  = 0,  /* Speed Dial + Bookmarks (Mode 1 56x18 Hi-Res) */
    SCR_PAGE  = 1,  /* Live Web Page (Mode 0 192x128 Visual OR Mode 1 224x128 Reader) */
    SCR_OSK   = 2,  /* URL Bar or Form Field On-Screen QWERTY Keyboard (Mode 1 56x18) */
    SCR_VIDEO = 3   /* Full-screen Embedded 30fps CCC + ADPCM Video */
} BrowserScreen;

typedef enum {
    BACT_NONE       = 0,
    BACT_NAV        = 1,  /* Load ui->nav_url in ui->view_mode */
    BACT_CLICK      = 2,  /* Click (ui->click_x, ui->click_y, ui->click_btn) */
    BACT_SCROLL     = 3,  /* Scroll by ui->scroll_dy */
    BACT_SERVER_ACT = 4,  /* Send BMSG_ACTION(ui->server_act) */
    BACT_TYPE_TEXT  = 5   /* Submit ui->osk_buf to focused page input */
} BrowserAction;

typedef struct {
    BrowserScreen screen;
    BrowserScreen osk_return_screen;
    uint8_t  view_mode;      /* 0 = Visual (192x128), 1 = Reader (224x128) */
    uint8_t  fb_mode;        /* Active framebuffer mode (0 or 1) */
    uint8_t  dirty;          /* Full screen or chrome redraw pending */
    uint8_t  chrome_dirty;   /* Only top/bottom bars need redraw */
    uint8_t  has_page;       /* 1 if a remote page has been loaded */

    /* Page metadata */
    char     url[UI_MAX_URL + 1];
    char     title[UI_MAX_TITLE + 1];
    char     status[UI_MAX_STATUS + 1];
    uint8_t  scroll_pct;
    uint8_t  link_idx;
    uint8_t  link_cnt;
    uint8_t  page_flags;

    /* Home Speed Dial + Bookmarks */
    uint8_t  home_sel;
    uint8_t  bm_count;
    char     bookmarks[UI_MAX_BOOKMARKS][40];

    /* URL / Form OSK state */
    char     osk_buf[UI_MAX_URL + 1];
    uint8_t  osk_len;
    uint8_t  osk_purpose;    /* 0 = URL entry, 1 = Page Form input */
    uint8_t  osk_row;
    uint8_t  osk_col;

    /* Visual Mode 0-ms crosshair cursor + saved underlying 4x4 block */
    uint8_t  cur_x;          /* 0..191 */
    uint8_t  cur_y;          /* 0..143 */
    uint8_t  cur_drawn;
    uint8_t  cur_bx;
    uint8_t  cur_by;
    uint8_t  cur_sv_fg;
    uint8_t  cur_sv_bg;
    uint8_t  cur_sv_hi;
    uint8_t  cur_sv_lo;
    uint8_t  dpad_hold;

    /* Outbound action parameters */
    char     nav_url[UI_MAX_URL + 1];
    uint8_t  click_x;
    uint8_t  click_y;
    uint8_t  click_btn;
    int16_t  scroll_dy;
    uint8_t  server_act;
} BrowserUi;

void bui_init(BrowserUi *ui);
void bui_set_status_P(BrowserUi *ui, const char *pstr);
void bui_set_status(BrowserUi *ui, const char *str);
void bui_open_osk(BrowserUi *ui, uint8_t purpose, const char *initial);
void bui_add_bookmark(BrowserUi *ui, const char *url);

/* Drawing (call in VBLANK or with g_video_spi_enable == 0) */
void bui_cursor_hide(BrowserUi *ui);
void bui_cursor_show(BrowserUi *ui);
void bui_draw_chrome(BrowserUi *ui);
void bui_draw_full(BrowserUi *ui);
void bui_draw_buffering(BrowserUi *ui);

/* Input handling -> returns BrowserAction for main loop to dispatch over UMX1 */
BrowserAction bui_handle_input(BrowserUi *ui, const SnesPadState *pad);

#endif /* BROWSER_UI_H */
