/*
 * UNOS Multi-User Collaborative Whiteboard (WBOARD.UAP, kind=5, vmcc)
 * Shared 64x36 2bpp canvas rendered 2x (128x72) over UzeNet Stream 4 ("wboard").
 * Draw with mouse/joypad, choose 4 colors, Undo, Clear, and watch others live!
 */
#include "fujinet_app.h"

#define WB_W 64
#define WB_H 36
#define WB_STRIDE 16
#define WB_BYTES (WB_STRIDE * WB_H) /* 576 B */
#define CX0 48
#define CY0 34

static unsigned char fb[WB_BYTES];
static unsigned short cur_rev, srv_rev;
static unsigned char cur_col, users, sync_row, synced, pdiv, opened;
static unsigned char pen_down;
static short last_x, last_y;
static char last_u[13];

static int get_px(int x, int y) {
    int idx, sh;
    if (x < 0 || x >= WB_W || y < 0 || y >= WB_H) return 1;
    idx = y * WB_STRIDE + (x >> 2);
    sh = (x & 3) * 2;
    return (fb[idx] >> sh) & 3;
}

static void put_px(int x, int y, int c) {
    int idx, sh;
    if (x < 0 || x >= WB_W || y < 0 || y >= WB_H) return;
    idx = y * WB_STRIDE + (x >> 2);
    sh = (x & 3) * 2;
    fb[idx] = (unsigned char)((fb[idx] & ~(3 << sh)) | ((c & 3) << sh));
}

static void local_line(int x0, int y0, int x1, int y1, int c) {
    int dx = x1 - x0, dy = y1 - y0, sx = 1, sy = 1, err, e2, step;
    if (dx < 0) { dx = -dx; sx = -1; }
    if (dy < 0) { dy = -dy; sy = -1; }
    err = dx - dy;
    for (step = 0; step < 120; step++) {
        put_px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

static void send_row_req(int r0) {
    char cmd[14], nb[6];
    cmd[0] = 0; scat(cmd, "ROW "); fmt_int(nb, r0); scat(cmd, nb); scat(cmd, "\n");
    fn_send(cmd);
}

static void send_draw_cmd(int x0, int y0, int x1, int y1, int c) {
    char cmd[36], nb[8];
    cmd[0] = 0; scat(cmd, "DRAW ");
    fmt_int(nb, x0); scat(cmd, nb); scat(cmd, " ");
    fmt_int(nb, y0); scat(cmd, nb); scat(cmd, " ");
    fmt_int(nb, x1); scat(cmd, nb); scat(cmd, " ");
    fmt_int(nb, y1); scat(cmd, nb); scat(cmd, " ");
    fmt_int(nb, c);  scat(cmd, nb); scat(cmd, " 0\n");
    fn_send(cmd);
}

static void handle_pkt(void) {
    if (rx_len < 4) return;
    if (rx[0] == 1 && rx_len >= 16) {
        srv_rev = (unsigned short)((int)rx[1] | ((int)rx[2] << 8));
        users = rx[3];
        scpy(last_u, (const char *)(rx + 4), 12);
        if (srv_rev != cur_rev && sync_row >= WB_H) sync_row = 0;
    } else if (rx[0] == 2 && rx_len >= 6 + 96) {
        int r0 = (int)rx[3], i;
        srv_rev = (unsigned short)((int)rx[1] | ((int)rx[2] << 8));
        users = rx[4];
        if (r0 <= WB_H - 6) {
            for (i = 0; i < 96; i++) fb[r0 * WB_STRIDE + i] = rx[6 + i];
        }
        sync_row = (unsigned char)(r0 + 6);
        if (sync_row >= WB_H) { cur_rev = srv_rev; synced = 1; }
    }
}

static void render(void) {
    int y, x, c;
    char st[26], nb[8];
    dw_begin();
    /* Top header bar */
    dw_rect(6, 17, 174, 13, 3);
    dw_text(9, 20, "Whiteboard", 1);
    st[0] = 0; fmt_int(nb, users ? (int)users : 1); scat(st, nb); scat(st, " usr");
    dw_text(82, 20, st, 1);
    dw_btn(126, 17, 25, 12, "Und", 0);
    dw_btn(153, 17, 26, 12, "Clr", 0);

    /* Left tool rail: 4 color swatches + Sync */
    dw_text(8, 34, "Color", 0);
    for (c = 0; c < 4; c++) {
        int sy = 44 + c * 13;
        dw_bevel(8, sy, 34, 11, c, cur_col != c);
        if (cur_col == c) dw_rect(36, sy + 3, 4, 5, (c == 3) ? 1 : 3);
    }
    dw_btn(8, 97, 34, 12, "Sync", 0);

    /* Shared 64x36 canvas rendered crisp 2x (128x72) with horizontal run batching */
    dw_bevel(CX0 - 1, CY0 - 1, 130, 74, 1, 0);
    for (y = 0; y < WB_H; y++) {
        int x0 = 0;
        while (x0 < WB_W) {
            int col = get_px(x0, y);
            int x1 = x0 + 1;
            while (x1 < WB_W && get_px(x1, y) == col) x1++;
            if (col != 1) dw_rect(CX0 + x0 * 2, CY0 + y * 2, (x1 - x0) * 2, 2, col);
            x0 = x1;
        }
    }

    /* Footer */
    st[0] = 0;
    scat(st, synced ? "Live:" : "Syncing...");
    if (synced && last_u[0]) scat(st, last_u);
    dw_text(8, 112, st, 0);
    dl_flush();
}

void main(void) {
    int i;
    for (i = 0; i < WB_BYTES; i++) fb[i] = 0x55;
    cur_rev = 0; srv_rev = 1; cur_col = 0; users = 1;
    sync_row = 0; synced = 0; pdiv = 0; opened = 0; pen_down = 0;
    inflight = 0; rx_st = 0; rx_len = 0;
    scpy(last_u, "UNOS", 12);
    fn_open("wboard");

    for (;;) {
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];

        if (fn_poll()) handle_pkt();

        if (!inflight) {
            if (!opened && g_io_aux) { opened = 1; sync_row = 0; send_row_req(0); }
            else if (opened && sync_row < WB_H) { send_row_req((int)sync_row); }
        }

        if (fl & 8) {
            if (++pdiv >= 18) {
                pdiv = 0;
                if (!opened) { fn_open("wboard"); opened = 1; sync_row = 0; send_row_req(0); }
                else if (!inflight && sync_row >= WB_H) fn_send("POLL\n");
            }
        }

        if (fl & 4) {
            if (mb & 1) {
                if (hit(mx, my, 126, 17, 25, 12)) {
                    fn_send("UNDO\n"); sync_row = 0;
                } else if (hit(mx, my, 153, 17, 26, 12)) {
                    for (i = 0; i < WB_BYTES; i++) fb[i] = 0x55;
                    fn_send("CLEAR\n");
                } else if (hit(mx, my, 8, 97, 34, 12)) {
                    sync_row = 0; if (!inflight) send_row_req(0);
                } else if (mx >= 8 && mx < 42 && my >= 44 && my < 96) {
                    int ci = (my - 44) / 13;
                    if (ci >= 0 && ci < 4) cur_col = (unsigned char)ci;
                } else if (hit(mx, my, CX0, CY0, 128, 72)) {
                    int cx = (mx - CX0) >> 1, cy = (my - CY0) >> 1;
                    put_px(cx, cy, (int)cur_col);
                    last_x = (short)cx; last_y = (short)cy; pen_down = 1;
                    if (!inflight) send_draw_cmd(cx, cy, cx, cy, (int)cur_col);
                }
            } else if ((mb & 4) && hit(mx, my, CX0, CY0, 128, 72)) {
                int cx = (mx - CX0) >> 1, cy = (my - CY0) >> 1;
                if (!pen_down) { last_x = (short)cx; last_y = (short)cy; pen_down = 1; }
                if (cx != (int)last_x || cy != (int)last_y) {
                    local_line((int)last_x, (int)last_y, cx, cy, (int)cur_col);
                    if (!inflight) send_draw_cmd((int)last_x, (int)last_y, cx, cy, (int)cur_col);
                    last_x = (short)cx; last_y = (short)cy;
                }
            } else if (!(mb & 5)) {
                pen_down = 0;
            }
        }
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
