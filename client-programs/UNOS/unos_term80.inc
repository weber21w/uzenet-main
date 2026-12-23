/*
 * UNOS — Split-Screen 80-Column High-Res Code-Tile Terminal (80 x 23 chars)
 *   y =   0.. 15: 288x16 2bpp bitmapped GUI window border + titlebar + [-][+][X]
 *   y =  16..199: 80x23 high-res 19-clk/col code tiles (SPI RAM Bank 0 @ 0x4000)
 *   y = 200..215: 288x16 4+4 bitmapped GUI Taskbar (UNOS | tabs | clock)
 */
#define TERM80_Y0       16u
#define TERM80_Y1      200u
#define TERM80_ROWS     23u
#define TERM80_LOG_ROWS 22u
#define TERM80_COLS     80u
#define TERM80_STRIDE   81u
#define TERM80_FB_SPI   0x4000u  /* Bank 0: 184 x 81 B = 14,904 B */
#define TERM80_TXT_SPI  0xB000u  /* Bank 1:  23 x 80 B =  1,840 B */

extern volatile uint8_t uzos_hires_r27_hi, uzos_hires_r27_lo;
extern volatile uint8_t uzos_hires_res_lo, uzos_hires_res_hi;
extern volatile uint8_t uzos_hires_bg, uzos_hires_fg;

static uint8_t  term80_active = 0u;   /* 0=off, 1=CMD terminal, 2=UAPP 80-col */
static uint8_t  term80_y0 = TERM80_Y0;
static uint8_t  term80_y1 = TERM80_Y1;
static uint8_t  term80_cur_row = TERM80_LOG_ROWS;
static uint8_t  term80_cur_col = 0xFFu;
static uint8_t  term80_log_cnt = 0u;
static uint8_t  term80_dirty[3]; /* 23-bit dirty row mask */

static void term80_mark_row(uint8_t r) { term80_dirty[r >> 3] |= (uint8_t)(1u << (r & 7u)); }
static void term80_mark_all(void)      { term80_dirty[0] = 0xFFu; term80_dirty[1] = 0xFFu; term80_dirty[2] = 0x7Fu; }

static void term80_sync_colors(void) {
    uint8_t bg = custom_ws[0], fg = custom_ws[1];
    if (bg == 0xFFu) fg = 0x00u; else if (fg == bg) fg = 0xFFu;
    uzos_hires_bg = bg; uzos_hires_fg = fg;
}

static void term80_set_band(uint8_t y0, uint8_t y1, uint8_t bg, uint8_t fg) {
    y0 &= 0xF8u; y1 &= 0xF8u;
    if (y0 < TERM80_Y0) y0 = TERM80_Y0;
    if (y0 > 192u) y0 = 192u;
    if (y1 <= y0) y1 = (uint8_t)(y0 + 8u);
    if (y1 > TERM80_Y1) y1 = TERM80_Y1;
    term80_y0 = y0; term80_y1 = y1;
    if (bg == 0xFFu && fg == 0xFFu) term80_sync_colors();
    else { uzos_hires_bg = bg; uzos_hires_fg = fg; }
    uint16_t res_addr = (uint16_t)y1 * UZEOS_FB_STRIDE;
    uzos_hires_res_lo = (uint8_t)(res_addr & 0xFFu);
    uzos_hires_res_hi = (uint8_t)(res_addr >> 8);
    uzos_hires_r27_lo = (uint8_t)(UZEOS_SCREEN_H - y1);
    uzos_hires_r27_hi = (uint8_t)(UZEOS_SCREEN_H - y0);
}

static void term80_render_row_now(uint8_t trow, uint8_t ccol) __attribute__((noinline));
static void term80_render_row_now(uint8_t trow, uint8_t ccol) {
    char *txt = (char *)(rx_buf + 256u);
    uint8_t *scan = rx_buf + 336u;
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(TERM80_TXT_SPI + (uint16_t)trow * TERM80_COLS), txt, TERM80_COLS);
    uint16_t fb_base = (uint16_t)(TERM80_FB_SPI + (uint16_t)trow * (8u * TERM80_STRIDE));
    for (uint8_t r = 0u; r < 8u; r++) {
        for (uint8_t col = 0u; col < TERM80_COLS; col++) {
            uint8_t pat = 0u;
            if (col == ccol) pat = 31u;
            else if (r < 7u && txt[col] > 32 && txt[col] <= 126) {
                uint8_t g[5]; UosGfxGlyph(txt[col], g);
                for (uint8_t c = 0u; c < 5u; c++) pat = (uint8_t)((pat << 1) | ((g[c] >> r) & 1u));
            }
            scan[col] = pat;
        }
        scan[TERM80_COLS] = 32u;
        UosSpiWrite(UZEOS_FB_BANK, (uint16_t)(fb_base + (uint16_t)r * TERM80_STRIDE), scan, TERM80_STRIDE);
    }
}

static void term80_write_row(uint8_t trow, const char *s, uint8_t len) __attribute__((noinline));
static void term80_write_row(uint8_t trow, const char *s, uint8_t len) {
    if (trow >= TERM80_ROWS) return;
    char *row = (char *)(rx_buf + 256u);
    memset(row, ' ', TERM80_COLS);
    if (len > TERM80_COLS) len = TERM80_COLS;
    for (uint8_t n = 0u; n < len && s[n]; n++)
        row[n] = ((uint8_t)s[n] >= 32u && (uint8_t)s[n] <= 126u) ? s[n] : ' ';
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(TERM80_TXT_SPI + (uint16_t)trow * TERM80_COLS), row, TERM80_COLS);
    term80_mark_row(trow);
}

static void term80_format_prompt(void) __attribute__((noinline));
static void term80_format_prompt(void) {
    char *row = (char *)(rx_buf + 336u);
    static const char pfx_pgm[4][7] PROGMEM = { "SD:/> ", "U:/> ", "S:/> ", "H:/> " };
    uint8_t drv = (fs_drive_unfs < 4u) ? fs_drive_unfs : 0u;
    uint8_t plen = (uint8_t)strlen_P(pfx_pgm[drv]);
    memcpy_P(row, pfx_pgm[drv], plen);
    if (cmd_in_len) memcpy(row + plen, cmd_in, cmd_in_len);
    term80_write_row(TERM80_LOG_ROWS, row, (uint8_t)(plen + cmd_in_len));
}

static void term80_clear(void) __attribute__((noinline));
static void term80_clear(void) {
    char *blank = (char *)(rx_buf + 256u); memset(blank, ' ', TERM80_COLS);
    for (uint8_t r = 0u; r < TERM80_ROWS; r++)
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(TERM80_TXT_SPI + (uint16_t)r * TERM80_COLS), blank, TERM80_COLS);
    term80_log_cnt = 0u;
    if (term80_active == 1u) term80_format_prompt();
    term80_mark_all();
}

static void term80_push_line(const char *s) __attribute__((noinline));
static void term80_push_line(const char *s) {
    char *row = (char *)(rx_buf + 256u);
    if (term80_log_cnt >= TERM80_LOG_ROWS) {
        for (uint8_t r = 1u; r < TERM80_LOG_ROWS; r++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(TERM80_TXT_SPI + (uint16_t)r * TERM80_COLS), row, TERM80_COLS);
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(TERM80_TXT_SPI + (uint16_t)(r - 1u) * TERM80_COLS), row, TERM80_COLS);
        }
        term80_log_cnt = TERM80_LOG_ROWS - 1u;
        term80_mark_all();
    }
    term80_write_row(term80_log_cnt++, s, TERM80_COLS);
}

static void term80_service(uint8_t max_rows) __attribute__((noinline));
static void term80_service(uint8_t max_rows) {
    if (!term80_active) return;
    uint8_t nrows = (uint8_t)((term80_y1 - term80_y0) >> 3);
    for (uint8_t r = 0u, done = 0u; r < nrows && done < max_rows; r++) {
        uint8_t bit = (uint8_t)(1u << (r & 7u));
        if (term80_dirty[r >> 3] & bit) {
            uint8_t ccol = (term80_active == 1u)
                ? ((r == TERM80_LOG_ROWS) ? (uint8_t)(((fs_drive_unfs == 0u) ? 6u : 5u) + cmd_in_len) : 0xFFu)
                : ((r == term80_cur_row) ? term80_cur_col : 0xFFu);
            term80_render_row_now(r, ccol);
            term80_dirty[r >> 3] &= (uint8_t)~bit;
            done++;
        }
    }
}

static void term80_enter_app(uint8_t y0, uint8_t y1, uint8_t bg, uint8_t fg, uint8_t do_clear) __attribute__((noinline));
static void term80_enter_app(uint8_t y0, uint8_t y1, uint8_t bg, uint8_t fg, uint8_t do_clear) {
    uint8_t prev_y0 = term80_y0, prev_act = term80_active;
    term80_active = 2u;
    if (do_clear) { term80_cur_row = 0xFFu; term80_cur_col = 0xFFu; term80_clear(); }
    if (!prev_act || do_clear) { term80_y0 = TERM80_Y0; term80_y1 = TERM80_Y1; term80_service(TERM80_ROWS); }
    term80_set_band(y0, y1, bg, fg);
    if (prev_act != 2u || term80_y0 != prev_y0) {
        if (term80_y0 > TERM80_Y0) mark_dirty_all();
        else { mark_dirty_rect(0, 0, UZEOS_SCREEN_W, TERM80_Y0); mark_dirty_taskbar(); }
    }
}

static void term80_enter(void) __attribute__((noinline));
static void term80_enter(void) {
    if (term80_active == 1u) return;
    term80_enter_app(TERM80_Y0, TERM80_Y1, 0xFFu, 0xFFu, 1u);
    term80_active = 1u;
    uint8_t start = (cmd_line_cnt > TERM80_LOG_ROWS) ? (uint8_t)(cmd_line_cnt - TERM80_LOG_ROWS) : 0u;
    for (uint8_t i = start; i < cmd_line_cnt; i++) {
        char ln[CMD_LINE_STRIDE];
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(CMD_SPI_ADDR + (uint16_t)i * CMD_LINE_STRIDE), ln, CMD_LINE_STRIDE);
        ln[CMD_LINE_STRIDE - 1u] = 0;
        term80_push_line(ln);
    }
    term80_format_prompt();
    term80_service(TERM80_ROWS);
}

static void term80_exit(void) __attribute__((noinline));
static void term80_exit(void) {
    if (!term80_active) return;
    if (tnet_conn) { tnet_send_pkt('C', NULL, 0u); tnet_conn = 0u; }
    uzos_hires_r27_hi = 0xFFu;
    uzos_hires_r27_lo = 0xFFu;
    term80_active = 0u;
    term80_y0 = TERM80_Y0; term80_y1 = TERM80_Y1;
    mark_dirty_all();
}
