/* UNOS Embedded Paint (PAINT.UAP, kind=5, compiled w/ vmcc)
 * 48x28 2bpp canvas rendered crisp 2x (96x56) directly via ESP8266 FB_DRAW!
 * Tools: Pen, Box, Fill, Undo, Clear, Wall (export 96x56 to custom desktop wallpaper!) */
#include "unos_app.h"

#define PW 48
#define PH 28
#define PBYTES (PW * PH / 4)

static unsigned char canvas[PBYTES];
static unsigned char undo_c[PBYTES];
static unsigned char cur_col, cur_tool, saved_msg;

static int get_px(int x, int y) {
    int idx, sh;
    if (x < 0 || x >= PW || y < 0 || y >= PH) return 0;
    idx = (y * PW + x) >> 2;
    sh = 6 - ((x & 3) << 1);
    return (canvas[idx] >> sh) & 3;
}

static void put_px(int x, int y, int c) {
    int idx, sh;
    if (x < 0 || x >= PW || y < 0 || y >= PH) return;
    idx = (y * PW + x) >> 2;
    sh = 6 - ((x & 3) << 1);
    canvas[idx] = (unsigned char)((canvas[idx] & ~(3 << sh)) | ((c & 3) << sh));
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

static void flood_fill(int sx, int sy, int fc) {
    unsigned char qx[96], qy[96];
    int tgt = get_px(sx, sy), sp = 0;
    if (tgt == fc) return;
    save_undo();
    qx[sp] = (unsigned char)sx; qy[sp] = (unsigned char)sy; sp++;
    while (sp > 0) {
        int x, y;
        sp--; x = qx[sp]; y = qy[sp];
        if (x < 0 || x >= PW || y < 0 || y >= PH || get_px(x, y) != tgt) continue;
        put_px(x, y, fc);
        if (sp < 92) {
            qx[sp] = (unsigned char)(x + 1); qy[sp] = (unsigned char)y; sp++;
            qx[sp] = (unsigned char)(x - 1); qy[sp] = (unsigned char)y; sp++;
            qx[sp] = (unsigned char)x; qy[sp] = (unsigned char)(y + 1); sp++;
            qx[sp] = (unsigned char)x; qy[sp] = (unsigned char)(y - 1); sp++;
        }
    }
}

static void export_wall(void) {
    /* Upscale 48x28 -> 96x56 packed 2bpp (24 B/row) into host IMG_SPI_ADDR */
    int y, x;
    for (y = 0; y < PH; y++) {
        int i;
        for (i = 0; i < 24; i++) input.buf[i] = 0;
        for (x = 0; x < PW; x++) {
            int c = get_px(x, y);
            int bx = x >> 1;
            int sh = (x & 1) ? 0 : 4;
            input.buf[bx] |= (unsigned char)((c << (sh + 2)) | (c << sh));
        }
        host_io(MBOX_WALL, 1, (y * 2) * 24, 24);
        host_io(MBOX_WALL, 1, (y * 2 + 1) * 24, 24);
    }
    host_io(MBOX_WALL, 2, 1, 0);
    saved_msg = 1;
}

static void render(void) {
    int c, y, x;
    dw_begin();
    for (c = 0; c < 4; c++) dw_bevel(8 + c * 11, 18, 10, 12, c, cur_col != c);
    dw_btn(54, 18, 22, 12, "Pn", cur_tool == 0);
    dw_btn(78, 18, 22, 12, "Bx", cur_tool == 1);
    dw_btn(102, 18, 22, 12, "Fl", cur_tool == 2);
    dw_btn(126, 18, 24, 12, "Un", 0);
    dw_btn(152, 18, 26, 12, "Wl", saved_msg);
    dw_btn(8, 35, 24, 14, "Clr", 0);
    dw_bevel(38, 34, PW * 2 + 2, PH * 2 + 2, 1, 0);
    /* Fast inline run-length horizontal span batching directly from packed 2bpp rows! */
    for (y = 0; y < PH; y++) {
        unsigned char *row = canvas + y * 12;
        int run_c = 1, run_x = 0, bidx, px;
        for (bidx = 0; bidx < 12; bidx++) {
            unsigned char byte = row[bidx];
            if (byte == 0x55 && run_c == 1) continue; /* Fast-skip 4 white pixels! */
            for (px = 0; px < 4; px++) {
                int gx = (bidx << 2) + px;
                int col = (byte >> (6 - (px << 1))) & 3;
                if (col != run_c) {
                    if (run_c != 1) dw_rect(39 + run_x * 2, 35 + y * 2, (gx - run_x) * 2, 2, run_c);
                    run_c = col; run_x = gx;
                }
            }
        }
        if (run_c != 1) dw_rect(39 + run_x * 2, 35 + y * 2, (PW - run_x) * 2, 2, run_c);
    }
    dl_flush();
}

int main(void) {
    int x, y;
    cur_col = 3; cur_tool = 0; saved_msg = 0;
    clear_c(1);
    for (x = 4; x < 44; x++) put_px(x, 22, 2);
    for (y = 6; y < 22; y++) { put_px(14, y, 3); put_px(32, y, 3); }
    for (x = 14; x <= 32; x++) { put_px(x, 6, 3); put_px(x, 21, 0); }
    save_undo();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 5)) {
            if ((mb & 1) && my >= 18 && my < 30) {
                if (mx >= 8 && mx < 52) cur_col = (unsigned char)((mx - 8) / 11);
                else if (mx >= 54 && mx < 76) cur_tool = 0;
                else if (mx >= 78 && mx < 100) cur_tool = 1;
                else if (mx >= 102 && mx < 124) cur_tool = 2;
                else if (mx >= 126 && mx < 150) swap_undo();
                else if (mx >= 152 && mx < 178) export_wall();
            } else if ((mb & 1) && mx >= 8 && mx < 32 && my >= 35 && my < 49) {
                save_undo(); clear_c(1); saved_msg = 0;
            } else if (mx >= 39 && mx < 39 + PW * 2 && my >= 35 && my < 35 + PH * 2) {
                int lx = (mx - 39) >> 1, ly = (my - 35) >> 1;
                saved_msg = 0;
                if (cur_tool == 0) {
                    if (mb & 1) save_undo();
                    put_px(lx, ly, cur_col);
                } else if ((mb & 1) && cur_tool == 1) {
                    int bx, by;
                    save_undo();
                    for (by = ly - 3; by <= ly + 3; by++)
                        for (bx = lx - 4; bx <= lx + 4; bx++) put_px(bx, by, cur_col);
                } else if ((mb & 1) && cur_tool == 2) {
                    flood_fill(lx, ly, cur_col);
                }
            }
        } else if (k >= '1' && k <= '4') {
            cur_col = (unsigned char)(k - '1');
        } else if (k == 'z' || k == 'Z') {
            swap_undo();
        } else if (k == 'x' || k == 'X') {
            save_undo(); clear_c(1);
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
