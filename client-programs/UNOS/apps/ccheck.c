/*
 * UNOS Chinese Checkers Client (CCHECK.UAP, kind=5, vmcc)
 * Classic 121-hole Hex Star over UzeNet Stream 4 ("ccheck") with multi-hop
 * chain jumps and AI opponent!
 */
#include "fujinet_app.h"

static unsigned char opened, pdiv;
static unsigned char st_turn, st_sel, st_win, st_moves, st_on;
static unsigned char board[121];
static char msg[25];

static void parse_state(void) {
    int i;
    if (rx_len < 150) return;
    st_turn = rx[0]; st_sel = rx[1]; st_win = rx[2]; st_moves = rx[3]; st_on = rx[4];
    for (i = 0; i < 121; i++) board[i] = rx[5 + i];
    scpy(msg, (const char *)(rx + 126), 24);
}

static void init_local_board(void) {
    int r, q, idx = 0;
    for (r = -8; r <= 8; r++) {
        for (q = -8; q <= 8; q++) {
            int s = -q - r;
            if ((q >= -4 && r >= -4 && s >= -4) || (q <= 4 && r <= 4 && s <= 4)) {
                board[idx++] = (unsigned char)(r > 4 ? 1 : (r < -4 ? 2 : 0));
            }
        }
    }
}

static void render(void) {
    int r, q, idx = 0;
    char ln[16], nb[6];
    dw_begin();
    /* Header */
    dw_rect(6, 17, 174, 12, 3);
    dw_text(9, 19, "Chinese Checkers", 1);
    dw_btn(148, 17, 31, 12, "New", 0);

    /* Star board background */
    dw_bevel(6, 30, 174, 80, 2, 0);
    dw_text(10, 34, "AI", 0);
    dw_text(10, 96, "You", 3);
    ln[0] = 'M'; ln[1] = ':'; ln[2] = 0; fmt_int(nb, (int)st_moves); scat(ln, nb);
    dw_text(146, 34, ln, 0);

    /* Render all 121 hex star holes */
    for (r = -8; r <= 8; r++) {
        for (q = -8; q <= 8; q++) {
            int s = -q - r;
            if ((q >= -4 && r >= -4 && s >= -4) || (q <= 4 && r <= 4 && s <= 4)) {
                int px = 93 + (2 * q + r) * 5;
                int py = 70 + r * 4;
                unsigned char v = board[idx];
                if (idx == (int)st_sel) {
                    dw_circle(px, py, 3, 3, 1);
                    dw_circle(px, py, 2, 1, 0);
                } else if (v == 1) {
                    dw_circle(px, py, 2, 3, 0);
                } else if (v == 2) {
                    dw_circle(px, py, 2, 0, 0);
                } else {
                    dw_rect(px - 1, py - 1, 2, 2, 1);
                }
                idx++;
            }
        }
    }

    dw_text(8, 112, msg, 0);
    dl_flush();
}

static void on_click(int mx, int my) {
    int r, q, idx = 0, best = -1, best_d = 30;
    if (hit(mx, my, 148, 17, 31, 12)) { fn_send("NEW\n"); return; }
    for (r = -8; r <= 8; r++) {
        for (q = -8; q <= 8; q++) {
            int s = -q - r;
            if ((q >= -4 && r >= -4 && s >= -4) || (q <= 4 && r <= 4 && s <= 4)) {
                int px = 93 + (2 * q + r) * 5;
                int py = 70 + r * 4;
                int dx = mx - px, dy = my - py;
                int d2 = dx * dx + dy * dy;
                if (d2 < best_d) { best_d = d2; best = idx; }
                idx++;
            }
        }
    }
    if (best >= 0) {
        char cmd[16], nb[6];
        cmd[0] = 0; scat(cmd, "CLICK "); fmt_int(nb, best); scat(cmd, nb); scat(cmd, "\n");
        fn_send(cmd);
    }
}

void main(void) {
    opened = 0; pdiv = 0; inflight = 0; rx_st = 0; rx_len = 0;
    st_turn = 1; st_sel = 255; st_win = 0; st_moves = 0; st_on = 0;
    init_local_board();
    scpy(msg, "Connecting C.Checkers...", 24);
    fn_open("ccheck");

    for (;;) {
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fn_poll()) parse_state();
        if (!opened && !inflight && g_io_aux) { opened = 1; fn_send("POLL\n"); }
        if (fl & 8) {
            if (!opened && ++pdiv >= 18) { pdiv = 0; fn_open("ccheck"); opened = 1; fn_send("POLL\n"); }
        }
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
