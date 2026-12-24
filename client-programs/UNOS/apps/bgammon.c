/*
 * UNOS Backgammon Client (BGAMMON.UAP, kind=5, vmcc)
 * Full 24-point Backgammon over UzeNet Stream 4 ("bgammon") with Bar,
 * Bear-Off, Dice, legal move hints, and smart AI opponent!
 */
#include "fujinet_app.h"

static unsigned char opened, pdiv;
static unsigned char st_turn, st_d1, st_d2, st_rem, st_woff, st_boff, st_sel, st_win, st_on;
static signed char pts[26];
static char msg[22];

/* Point column X (1..12 bottom right->left? Standard: 13..24 top L->R, 12..1 bottom L->R) */
static int pt_x(int p) {
    int col;
    if (p >= 13 && p <= 24) col = p - 13;
    else col = 12 - p;
    return 10 + col * 12 + (col >= 6 ? 12 : 0);
}

static void parse_state(void) {
    int i;
    if (rx_len < 56) return;
    st_turn = rx[0]; st_d1 = rx[1]; st_d2 = rx[2]; st_rem = rx[3];
    st_woff = rx[4]; st_boff = rx[5]; st_sel = rx[6]; st_win = rx[7]; st_on = rx[8];
    for (i = 0; i < 26; i++) pts[i] = (signed char)rx[9 + i];
    scpy(msg, (const char *)(rx + 35), 21);
}

static void draw_checkers(int x, int y, int dir, int cnt, int is_white, int is_sel) {
    int n = cnt > 5 ? 5 : cnt, i;
    for (i = 0; i < n; i++) {
        int cy = y + dir * (i * 6);
        int fill = is_white ? 1 : 0;
        dw_circle(x + 5, cy + 3, 3, is_sel && i == n - 1 ? 3 : fill, 0);
        dw_circle(x + 5, cy + 3, 3, is_white ? 0 : 2, 1);
    }
    if (cnt > 5) {
        char nb[4];
        fmt_int(nb, cnt);
        dw_text(x + 2, y + dir * 24, nb, 3);
    }
}

static void render(void) {
    int p, i;
    char ln[24], nb[6];
    dw_begin();
    /* Header */
    dw_rect(6, 17, 174, 13, 3);
    dw_text(9, 20, "Backgammon", 1);
    if (st_d1) {
        ln[0] = '['; ln[1] = (char)('0' + st_d1); ln[2] = ','; ln[3] = (char)('0' + st_d2); ln[4] = ']'; ln[5] = 0;
        dw_text(74, 20, ln, 1);
    }
    dw_btn(110, 17, 34, 12, "Roll", st_rem == 0 && !st_win);
    dw_btn(146, 17, 33, 12, "New", 0);

    /* Board frame (x=8..166, y=31..107) + Bear-Off tray (x=167..179) */
    dw_bevel(8, 31, 158, 76, 2, 0);
    /* Center Bar */
    dw_rect(82, 32, 10, 74, 0);
    /* 12 top and 12 bottom points */
    for (i = 0; i < 12; i++) {
        int px = 10 + i * 12 + (i >= 6 ? 12 : 0);
        int ctop = (i & 1) ? 3 : 1;
        int cbot = (i & 1) ? 1 : 3;
        dw_rect(px + 2, 32, 7, 28, ctop);
        dw_rect(px + 2, 78, 7, 28, cbot);
    }
    /* Checkers on points 1..24 */
    for (p = 1; p <= 24; p++) {
        int v = (int)pts[p];
        if (!v) continue;
        int px = pt_x(p);
        int top = (p >= 13);
        draw_checkers(px, top ? 33 : 99, top ? 1 : -1, v > 0 ? v : -v, v > 0, (int)st_sel == p);
    }
    /* Bar checkers */
    if (pts[0] > 0) draw_checkers(82, 74, 1, (int)pts[0], 1, st_sel == 0);
    if (pts[25] < 0) draw_checkers(82, 58, -1, -(int)pts[25], 0, 0);

    /* Bear-off tray on right */
    dw_bevel(167, 31, 13, 76, 1, 0);
    dw_text(169, 36, "W", 3);
    fmt_int(nb, (int)st_woff); dw_text(169, 46, nb, 0);
    dw_text(169, 78, "B", 0);
    fmt_int(nb, (int)st_boff); dw_text(169, 88, nb, 0);

    /* Status line */
    dw_text(8, 111, msg, 0);
    dl_flush();
}

static void send_click_pt(int pt) {
    char cmd[16], nb[6];
    cmd[0] = 0; scat(cmd, "CLICK "); fmt_int(nb, pt); scat(cmd, nb); scat(cmd, "\n");
    fn_send(cmd);
}

static void on_click(int mx, int my) {
    if (hit(mx, my, 110, 17, 34, 12)) { fn_send("ROLL\n"); return; }
    if (hit(mx, my, 146, 17, 33, 12)) { fn_send("NEW\n"); return; }
    if (hit(mx, my, 167, 31, 13, 76)) { send_click_pt(26); return; }
    if (hit(mx, my, 82, 31, 10, 76)) { send_click_pt(0); return; }
    if (my >= 31 && my < 107 && mx >= 10 && mx < 166) {
        int rel = mx - 10;
        int col;
        if (rel >= 72 && rel < 84) return;
        col = (rel < 72) ? (rel / 12) : (6 + (rel - 84) / 12);
        if (col >= 0 && col < 12) {
            int pt = (my < 69) ? (13 + col) : (12 - col);
            send_click_pt(pt);
        }
    }
}

void main(void) {
    int i;
    opened = 0; pdiv = 0; inflight = 0; rx_st = 0; rx_len = 0;
    st_turn = 0; st_d1 = 0; st_d2 = 0; st_rem = 0; st_woff = 0; st_boff = 0; st_sel = 255; st_win = 0;
    for (i = 0; i < 26; i++) pts[i] = 0;
    pts[1] = 2; pts[12] = 5; pts[17] = 3; pts[19] = 5;
    pts[24] = -2; pts[13] = -5; pts[8] = -3; pts[6] = -5;
    scpy(msg, "Connecting Backgammon", 21);
    fn_open("bgammon");

    for (;;) {
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fn_poll()) parse_state();
        if (!opened && !inflight && g_io_aux) { opened = 1; fn_send("POLL\n"); }
        if (fl & 8) {
            if (!opened && ++pdiv >= 18) { pdiv = 0; fn_open("bgammon"); opened = 1; fn_send("POLL\n"); }
        }
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
