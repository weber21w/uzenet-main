/* UNOS Paint Pro (PAINT.UAP, kind=5, compiled w/ vmcc)
 * 64x36 2bpp canvas rendered crisp 2x (128x72) directly via ESP8266 FB_DRAW!
 * Tools: Pen (interpolated), Line, Rect (hollow/fill), Circle (hollow/fill),
 *        Scanline Flood Fill, Spray Airbrush, 4 Dither Patterns, 1x/2x/3x Size,
 *        Undo, Clear, Save/Load U:/PAINT.IMG, and Wallpaper Export! */
#include "unos_app.h"

#define PW 64
#define PH 36
#define PROW (PW / 4)
#define PBYTES (PROW * PH) /* 16 * 36 = 576 B */

/* Tools */
#define T_PEN   0
#define T_LINE  1
#define T_RECT  2
#define T_CIRC  3
#define T_FILL  4
#define T_SPRAY 5

static unsigned char canvas[PBYTES];
static unsigned char undo_c[PBYTES];
static unsigned char cur_col, cur_tool, cur_size, cur_pat, fill_shape;
static unsigned char has_anchor, status_tag;
static int ax0, ay0, last_x, last_y;
static unsigned short rng_s;

static int rand_u(void) {
    rng_s = (unsigned short)(rng_s * 25173 + 13849);
    return (int)((rng_s >> 8) & 255);
}

static int get_px(int x, int y) {
    int idx, sh;
    if (x < 0 || x >= PW || y < 0 || y >= PH) return 0;
    idx = (y * PROW) + (x >> 2);
    sh = 6 - ((x & 3) << 1);
    return (canvas[idx] >> sh) & 3;
}

static void put_raw(int x, int y, int c) {
    int idx, sh;
    if (x < 0 || x >= PW || y < 0 || y >= PH) return;
    idx = (y * PROW) + (x >> 2);
    sh = 6 - ((x & 3) << 1);
    canvas[idx] = (unsigned char)((canvas[idx] & ~(3 << sh)) | ((c & 3) << sh));
}

static void put_pat(int x, int y, int c) {
    if (cur_pat == 1 && ((x + y) & 1)) return;           /* 50% checker */
    if (cur_pat == 2 && ((x & 1) || (y & 1))) return;    /* 25% stipple */
    if (cur_pat == 3 && ((x - y) & 3)) return;           /* diagonal hatch */
    put_raw(x, y, c);
}

static void brush_dab(int x, int y, int c) {
    int r = (int)cur_size, dy, dx;
    if (r == 0) { put_pat(x, y, c); return; }
    for (dy = -r; dy <= r; dy++) {
        for (dx = -r; dx <= r; dx++) {
            if (r < 2 || dx * dx + dy * dy <= r * r + 1) put_pat(x + dx, y + dy, c);
        }
    }
}

static void draw_line_c(int x0, int y0, int x1, int y1, int c) {
    int dx = x1 - x0, dy = y1 - y0, sx = 1, sy = 1, err, e2;
    if (dx < 0) { dx = -dx; sx = -1; }
    if (dy < 0) { dy = -dy; sy = -1; }
    err = dx - dy;
    for (;;) {
        brush_dab(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

static void draw_rect_c(int x0, int y0, int x1, int y1, int c, int filled) {
    int t, x, y;
    if (x0 > x1) { t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { t = y0; y0 = y1; y1 = t; }
    if (filled) {
        for (y = y0; y <= y1; y++)
            for (x = x0; x <= x1; x++) put_pat(x, y, c);
    } else {
        for (x = x0; x <= x1; x++) { brush_dab(x, y0, c); brush_dab(x, y1, c); }
        for (y = y0; y <= y1; y++) { brush_dab(x0, y, c); brush_dab(x1, y, c); }
    }
}

static void hspan_c(int x0, int x1, int y, int c) {
    int x;
    for (x = x0; x <= x1; x++) put_pat(x, y, c);
}

static void draw_circ_c(int cx, int cy, int r, int c, int filled) {
    int x = r, y = 0, err = 1 - r;
    if (r <= 0) { brush_dab(cx, cy, c); return; }
    while (x >= y) {
        if (filled) {
            hspan_c(cx - x, cx + x, cy + y, c);
            hspan_c(cx - x, cx + x, cy - y, c);
            hspan_c(cx - y, cx + y, cy + x, c);
            hspan_c(cx - y, cx + y, cy - x, c);
        } else {
            brush_dab(cx + x, cy + y, c); brush_dab(cx - x, cy + y, c);
            brush_dab(cx + x, cy - y, c); brush_dab(cx - x, cy - y, c);
            brush_dab(cx + y, cy + x, c); brush_dab(cx - y, cy + x, c);
            brush_dab(cx + y, cy - x, c); brush_dab(cx - y, cy - x, c);
        }
        y++;
        if (err < 0) err += (y << 1) + 1;
        else { x--; err += ((y - x) << 1) + 1; }
    }
}

static void save_undo(void) {
    int i;
    for (i = 0; i < PBYTES; i++) undo_c[i] = canvas[i];
}

static void swap_undo(void) {
    int i;
    for (i = 0; i < PBYTES; i++) {
        unsigned char t = canvas[i]; canvas[i] = undo_c[i]; undo_c[i] = t;
    }
}

static void clear_c(int c) {
    unsigned char fill = (unsigned char)(c | (c << 2) | (c << 4) | (c << 6));
    int i;
    for (i = 0; i < PBYTES; i++) canvas[i] = fill;
}

/* Scanline flood fill: fills entire 64x36 canvas using tiny stack! */
static void flood_fill(int sx, int sy, int fc) {
    unsigned char qx[64], qy[64];
    int tgt = get_px(sx, sy), sp = 0;
    if (tgt == fc) return;
    save_undo();
    qx[sp] = (unsigned char)sx; qy[sp] = (unsigned char)sy; sp++;
    while (sp > 0) {
        int x, y, lx, rx, span_u, span_d;
        sp--; x = qx[sp]; y = qy[sp];
        if (y < 0 || y >= PH || get_px(x, y) != tgt) continue;
        lx = x; while (lx > 0 && get_px(lx - 1, y) == tgt) lx--;
        rx = x; while (rx < PW - 1 && get_px(rx + 1, y) == tgt) rx++;
        span_u = 0; span_d = 0;
        for (x = lx; x <= rx; x++) {
            put_raw(x, y, fc);
            if (y > 0) {
                int m = (get_px(x, y - 1) == tgt);
                if (m && !span_u && sp < 63) { qx[sp] = (unsigned char)x; qy[sp] = (unsigned char)(y - 1); sp++; }
                span_u = m;
            }
            if (y < PH - 1) {
                int m = (get_px(x, y + 1) == tgt);
                if (m && !span_d && sp < 63) { qx[sp] = (unsigned char)x; qy[sp] = (unsigned char)(y + 1); sp++; }
                span_d = m;
            }
        }
    }
}

static void file_io_named(int is_save, const char *fn) {
    int off, chunk, i, fnl = 0;
    if (is_save) {
        for (off = 0; off < PBYTES; off += 48) {
            chunk = PBYTES - off; if (chunk > 48) chunk = 48;
            for (i = 0; i < chunk; i++) input.buf[i] = canvas[off + i];
            host_io(MBOX_FILE_WRITE, chunk, off, chunk);
        }
        while (fn[fnl] && fnl < 12) { input.buf[fnl] = (unsigned char)fn[fnl]; fnl++; }
        input.buf[fnl] = 0;
        host_io(MBOX_FILE_WRITE, 0, PBYTES, fnl);
        status_tag = 1;
    } else {
        while (fn[fnl] && fnl < 12) { input.buf[fnl] = (unsigned char)fn[fnl]; fnl++; }
        input.buf[fnl] = 0;
        if (host_io(MBOX_FILE_READ, 0, 0, fnl) >= PBYTES) {
            save_undo();
            for (off = 0; off < PBYTES; off += 48) {
                chunk = PBYTES - off; if (chunk > 48) chunk = 48;
                host_io(MBOX_FILE_READ, chunk, off, chunk);
                for (i = 0; i < chunk; i++) canvas[off + i] = input.buf[i];
            }
            status_tag = 2;
        }
    }
}
static void file_io(int is_save) { file_io_named(is_save, "PAINT.IMG"); }

static void export_wall(void) {
    /* Resample 64x36 -> 96x56 packed 2bpp (24 B/row) into host wallpaper */
    int y, x, i;
    for (y = 0; y < 56; y++) {
        int sy = (y * PH) / 56;
        for (i = 0; i < 24; i++) input.buf[i] = 0;
        for (x = 0; x < 96; x++) {
            int sx = (x * PW) / 96;
            int c = get_px(sx, sy);
            int bx = x >> 2;
            int sh = 6 - ((x & 3) << 1);
            input.buf[bx] |= (unsigned char)(c << sh);
        }
        host_io(MBOX_WALL, 1, y * 24, 24);
    }
    host_io(MBOX_WALL, 2, 1, 0);
    status_tag = 3;
}

static int isqrt_i(int n) {
    int r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}

static void render(void) {
    int c, y, bidx, px;
    char sb[8];
    dw_begin();
    /* Top bar: 4 color swatches + Undo / Clear / Save / Load / Wall */
    for (c = 0; c < 4; c++) dw_bevel(6 + c * 11, 18, 10, 11, c, cur_col != c);
    dw_btn(52, 18, 22, 12, "Un", 0);
    dw_btn(76, 18, 22, 12, "Cl", 0);
    dw_btn(100, 18, 24, 12, "Sv", status_tag == 1);
    dw_btn(126, 18, 24, 12, "Ld", status_tag == 2);
    dw_btn(152, 18, 26, 12, "Wl", status_tag == 3);

    /* Left tool palette (2 cols x 3 rows) */
    dw_btn(6,  33, 19, 12, "Pn", cur_tool == T_PEN);
    dw_btn(26, 33, 19, 12, "Ln", cur_tool == T_LINE);
    dw_btn(6,  47, 19, 12, "Bx", cur_tool == T_RECT);
    dw_btn(26, 47, 19, 12, "Ci", cur_tool == T_CIRC);
    dw_btn(6,  61, 19, 12, "Fl", cur_tool == T_FILL);
    dw_btn(26, 61, 19, 12, "Sp", cur_tool == T_SPRAY);

    /* Size, Fill-mode, and Pattern toggles */
    sb[0] = (char)('1' + cur_size); sb[1] = 'x'; sb[2] = 0;
    dw_btn(6,  77, 19, 12, sb, cur_size > 0);
    dw_btn(26, 77, 19, 12, fill_shape ? "Sf" : "Sh", fill_shape);
    sb[0] = 'P'; sb[1] = (char)('0' + cur_pat); sb[2] = 0;
    dw_btn(6,  91, 39, 12, sb, cur_pat > 0);

    /* Status hint */
    dw_text(6, 108, has_anchor ? "End?" : (status_tag == 1 ? "Savd" : (status_tag == 3 ? "Wall" : "64x36")), 0);

    /* Canvas frame (48, 33 -> 130x74 outer, 49,34 -> 128x72 inner) */
    dw_bevel(48, 33, PW * 2 + 2, PH * 2 + 2, 1, 0);
    for (y = 0; y < PH; y++) {
        unsigned char *row = canvas + y * PROW;
        int run_c = 1, run_x = 0;
        for (bidx = 0; bidx < PROW; bidx++) {
            unsigned char byte = row[bidx];
            if (byte == 0x55 && run_c == 1) continue;
            for (px = 0; px < 4; px++) {
                int gx = (bidx << 2) + px;
                int col = (byte >> (6 - (px << 1))) & 3;
                if (col != run_c) {
                    if (run_c != 1) dw_rect(49 + run_x * 2, 34 + y * 2, (gx - run_x) * 2, 2, run_c);
                    run_c = col; run_x = gx;
                }
            }
        }
        if (run_c != 1) dw_rect(49 + run_x * 2, 34 + y * 2, (PW - run_x) * 2, 2, run_c);
    }
    /* Show anchor crosshair for 2-click Line/Rect/Circle */
    if (has_anchor) {
        dw_rect(49 + ax0 * 2, 34 + ay0 * 2, 2, 2, cur_col == 0 ? 3 : 0);
    }
    dl_flush();
}

int main(void) {
    int x, y;
    cur_col = 3; cur_tool = T_PEN; cur_size = 0; cur_pat = 0; fill_shape = 0;
    has_anchor = 0; status_tag = 0; last_x = -1; last_y = -1; rng_s = 0x5A3Cu;
    clear_c(1);
    /* Starter retro landscape */
    draw_rect_c(0, 26, 63, 35, 2, 1);
    draw_circ_c(52, 9, 5, 3, 1);
    draw_rect_c(10, 14, 30, 26, 3, 0);
    draw_line_c(9, 14, 20, 6, 0);
    draw_line_c(20, 6, 31, 14, 0);
    draw_rect_c(17, 19, 23, 26, 0, 1);
    save_undo();
    if (input.buf[0] >= 33 && input.buf[0] <= 126) {
        char fn[13]; int i = 0;
        while (input.buf[i] && i < 12) { fn[i] = (char)input.buf[i]; i++; }
        fn[i] = 0;
        file_io_named(0, fn);
    }

    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 7)) {
            if ((mb & 1) && my >= 18 && my < 29) {
                has_anchor = 0;
                if (mx >= 6 && mx < 50) cur_col = (unsigned char)((mx - 6) / 11);
                else if (mx >= 52 && mx < 74) swap_undo();
                else if (mx >= 76 && mx < 98) { save_undo(); clear_c(1); status_tag = 0; }
                else if (mx >= 100 && mx < 124) file_io(1);
                else if (mx >= 126 && mx < 150) file_io(0);
                else if (mx >= 152 && mx < 178) export_wall();
            } else if ((mb & 1) && mx >= 6 && mx < 46 && my >= 33 && my < 104) {
                has_anchor = 0;
                if (my < 45) cur_tool = (mx < 26) ? T_PEN : T_LINE;
                else if (my < 59) cur_tool = (mx < 26) ? T_RECT : T_CIRC;
                else if (my < 73) cur_tool = (mx < 26) ? T_FILL : T_SPRAY;
                else if (my < 89) {
                    if (mx < 26) cur_size = (unsigned char)((cur_size + 1) % 3);
                    else fill_shape = (unsigned char)(!fill_shape);
                } else {
                    cur_pat = (unsigned char)((cur_pat + 1) & 3);
                }
            } else if (mx >= 49 && mx < 49 + PW * 2 && my >= 34 && my < 34 + PH * 2) {
                int lx = (mx - 49) >> 1, ly = (my - 34) >> 1;
                int col = (mb & 2) ? 1 : (int)cur_col; /* Right-click erases to white! */
                status_tag = 0;
                if (cur_tool == T_PEN) {
                    if (mb & 1) { save_undo(); last_x = lx; last_y = ly; brush_dab(lx, ly, col); }
                    else if (mb & 4) {
                        if (last_x >= 0) draw_line_c(last_x, last_y, lx, ly, col);
                        else brush_dab(lx, ly, col);
                        last_x = lx; last_y = ly;
                    } else if (mb & 2) { save_undo(); brush_dab(lx, ly, 1); last_x = lx; last_y = ly; }
                } else if (cur_tool == T_SPRAY) {
                    int s;
                    if (mb & 1) save_undo();
                    for (s = 0; s < 6; s++) {
                        int dx = (rand_u() % 9) - 4, dy = (rand_u() % 9) - 4;
                        if (dx * dx + dy * dy <= 16) put_pat(lx + dx, ly + dy, col);
                    }
                } else if ((mb & 1) && cur_tool == T_FILL) {
                    flood_fill(lx, ly, col);
                } else if ((mb & 1) && (cur_tool == T_LINE || cur_tool == T_RECT || cur_tool == T_CIRC)) {
                    if (!has_anchor) {
                        ax0 = lx; ay0 = ly; has_anchor = 1;
                    } else {
                        save_undo();
                        if (cur_tool == T_LINE) draw_line_c(ax0, ay0, lx, ly, col);
                        else if (cur_tool == T_RECT) draw_rect_c(ax0, ay0, lx, ly, col, fill_shape);
                        else {
                            int dx = lx - ax0, dy = ly - ay0;
                            draw_circ_c(ax0, ay0, isqrt_i(dx * dx + dy * dy), col, fill_shape);
                        }
                        has_anchor = 0;
                    }
                }
            }
        } else {
            last_x = -1; last_y = -1;
        }
        if (k >= '1' && k <= '4') cur_col = (unsigned char)(k - '1');
        else if (k == 'z' || k == 'Z') swap_undo();
        else if (k == 'x' || k == 'X') { save_undo(); clear_c(1); has_anchor = 0; }
        else if (k == 'p' || k == 'P') { cur_tool = T_PEN; has_anchor = 0; }
        else if (k == 'l' || k == 'L') { cur_tool = T_LINE; has_anchor = 0; }
        else if (k == 'r' || k == 'R') { cur_tool = T_RECT; has_anchor = 0; }
        else if (k == 'o' || k == 'O') { cur_tool = T_CIRC; has_anchor = 0; }
        else if (k == 'f' || k == 'F') { cur_tool = T_FILL; has_anchor = 0; }
        else if (k == 's' || k == 'S') { cur_tool = T_SPRAY; has_anchor = 0; }
        else if (k == UOS_KEY_ESC) has_anchor = 0;
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
