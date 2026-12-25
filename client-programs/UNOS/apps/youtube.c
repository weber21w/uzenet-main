/*
 * UNOS Windowed YouTube Player (YOUTUBE.UAP, kind=5, compiled w/ vmcc)
 * Search YouTube via server yt-dlp ("youtube") and watch live 128x64
 * Bayer-dithered 1bpp streaming video right inside a desktop window!
 * Clicking [+] Maximize expands the video viewport to 2x (256x128)!
 */
#include "unos_app.h"

#define MW 128
#define MH 64
#define MSTRIDE 16
#define MBYTES 1024

static unsigned char fb[MBYTES];
static unsigned char rx[164];
static char query[20];
static char status_txt[21];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo, inflight;
static unsigned char opened, pdiv, more_dirty, view, paused, rcnt, qlen;

static char *dur_ptr(int i) { return (char *)(fb + i * 32); }
static char *tit_ptr(int i) { return (char *)(fb + i * 32 + 8); }

static int is_max(void) {
    return (input.win_x == 0 && input.win_y == 0);
}

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static int hit(int mx, int my, int x, int y, int w, int h) {
    return (mx >= x && mx < x + w && my >= y && my < y + h);
}

static void yt_open(void) {
    const char *s = "youtube";
    int i;
    for (i = 0; i < 7; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 7);
}

static void yt_send(const char *line) {
    int n = 0, i = 0, k;
    while (line[n]) n++;
    rx_st = 1; rx_len = 0; inflight = 1;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)line[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static int yt_poll(void) {
    int t, i;
    for (t = 0; t < 16; t++) {
        int n = host_io(MBOX_NET_RECV, 64, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 1) { if (b == 0xFE) rx_st = 2; }
            else if (rx_st == 2) rx_st = (b == 0xCA) ? 3 : 1;
            else if (rx_st == 3) { rx_lo = b; rx_st = 4; }
            else if (rx_st == 4) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                if (rx_want > 162) rx_want = 162;
                rx_len = 0;
                if (!rx_want) { rx_st = 0; inflight = 0; return 1; }
                rx_st = 5;
            } else if (rx_st == 5) {
                if (rx_len < 162) rx[rx_len] = b;
                if (++rx_len >= rx_want) { rx_st = 0; inflight = 0; return 1; }
            }
        }
    }
    return 0;
}

static void handle_pkt(void) {
    int i;
    if (rx_len < 4) return;
    if (rx[0] == 3 && rx_len >= 22) {
        int c = (int)rx[1];
        if (c > 5) c = 5;
        rcnt = (unsigned char)c;
        scpy(status_txt, (const char *)(rx + 2), 20);
        for (i = 0; i < c; i++) {
            int off = 22 + i * 28;
            if (off + 28 <= rx_len) {
                scpy(dur_ptr(i), (const char *)(rx + off), 5);
                scpy(tit_ptr(i), (const char *)(rx + off + 6), 21);
            }
        }
        more_dirty = 0;
    } else if (rx[0] == 2 && rx_len >= 68) {
        int strip = (int)rx[1];
        unsigned char fl = rx[2];
        more_dirty = (unsigned char)(fl & 1);
        paused = (unsigned char)((fl >> 2) & 1);
        if (strip >= 0 && strip < 16) {
            int base = strip * 64;
            for (i = 0; i < 64; i++) fb[base + i] = rx[4 + i];
        }
    } else if (rx[0] == 1 && rx_len >= 22) {
        paused = (unsigned char)((rx[1] >> 2) & 1);
        more_dirty = 0;
        scpy(status_txt, (const char *)(rx + 2), 20);
    }
}

static void start_search(void) {
    char cmd[28];
    int i;
    if (!qlen) return;
    cmd[0] = 'S'; cmd[1] = ' ';
    for (i = 0; i < qlen && i < 21; i++) cmd[2 + i] = query[i];
    cmd[2 + i] = '\n';
    cmd[3 + i] = 0;
    scpy(status_txt, "Searching...", 20);
    yt_send(cmd);
}

static void play_idx(int idx) {
    char cmd[8];
    int i;
    for (i = 0; i < MBYTES; i++) fb[i] = 0;
    view = 1;
    paused = 0;
    cmd[0] = 'P'; cmd[1] = ' '; cmd[2] = (char)('0' + idx); cmd[3] = '\n'; cmd[4] = 0;
    scpy(status_txt, "Loading...", 20);
    yt_send(cmd);
}

static void render_browse(int full) {
    int i;
    int bw = full ? 280 : 178;
    int bh = full ? 180 : 108;
    int rw = full ? 268 : 168;
    int gox = full ? 236 : 146;
    char qdisp[24];
    scpy(qdisp, query, 20);
    for (i = 0; qdisp[i]; i++) ;
    qdisp[i] = '_'; qdisp[i + 1] = 0;

    fb_clip(full ? 4 : g_wx + 4, full ? 16 : g_wy + 16, bw, bh);
    dw_rect(4, 16, bw, bh, 1);
    dw_rect(6, 17, bw - 4, 13, 3);
    dw_bevel(8, 18, gox - 12, 11, 1, 0);
    dw_text(11, 20, qlen ? qdisp : "Search YT...", qlen ? 0 : 2);
    dw_btn(gox, 17, 34, 12, "Go", 0);

    for (i = 0; i < rcnt; i++) {
        int ry = 33 + i * (full ? 24 : 15);
        int rh = full ? 21 : 13;
        dw_bevel(8, ry, rw, rh, 2, 1);
        dw_rect(10, ry + 2, 32, rh - 4, 3);
        dw_text(12, ry + 3, dur_ptr(i), 1);
        dw_text(45, ry + 3, tit_ptr(i), 0);
    }
    dw_text(8, full ? 172 : 111, status_txt, 0);
}

static void render_player(int full) {
    int y, bx;
    int vx0 = full ? 4 : 29;
    int vy0 = 35;
    int sc = full ? 2 : 1;
    int vw = full ? 256 : MW;
    int vh = full ? 128 : MH;

    if (full) {
        fb_clip(4, 16, 280, 180);
        dw_rect(4, 16, 280, 180, 1);
        dw_rect(6, 17, 276, 13, 3);
        dw_btn(8,   17, 38, 12, "Back", 0);
        dw_btn(48,  17, 42, 12, paused ? "Play" : "Paus", paused);
        dw_btn(92,  17, 32, 12, "-15", 0);
        dw_btn(126, 17, 32, 12, "+15", 0);
        dw_text(164, 20, "YT TV", 1);
        dw_bevel(vx0 - 1, vy0 - 1, vw + 2, vh + 2, 1, 0);
    } else {
        fb_clip(g_wx + 4, g_wy + 16, 178, 108);
        dw_rect(4, 16, 178, 108, 1);
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 32, 12, "Back", 0);
        dw_btn(40,  17, 36, 12, paused ? "Play" : "Paus", paused);
        dw_btn(78,  17, 28, 12, "-15",  0);
        dw_btn(108, 17, 28, 12, "+15",  0);
        dw_text(140, 20, "YT TV", 1);
        dw_bevel(vx0 - 4, vy0 - 4, vw + 8, vh + 8, 2, 1);
        dw_bevel(vx0 - 1, vy0 - 1, vw + 2, vh + 2, 1, 0);
    }

    for (y = 0; y < MH; y++) {
        int roff = y * MSTRIDE;
        int dy = vy0 + (full ? (y << 1) : y);
        int run_s = -1;
        for (bx = 0; bx < MSTRIDE; bx++) {
            unsigned char b = fb[roff + bx];
            if (b == 0) {
                if (run_s >= 0) {
                    int w = (bx << 3) - run_s;
                    dw_rect(vx0 + (full ? (run_s << 1) : run_s), dy, full ? (w << 1) : w, sc, 0);
                    run_s = -1;
                }
            } else if (b == 0xFF) {
                if (run_s < 0) run_s = bx << 3;
            } else {
                int bit, x0 = bx << 3;
                for (bit = 0; bit < 8; bit++) {
                    if (b & (0x80 >> bit)) {
                        if (run_s < 0) run_s = x0 + bit;
                    } else if (run_s >= 0) {
                        int w = (x0 + bit) - run_s;
                        dw_rect(vx0 + (full ? (run_s << 1) : run_s), dy, full ? (w << 1) : w, sc, 0);
                        run_s = -1;
                    }
                }
            }
        }
        if (run_s >= 0) {
            int w = MW - run_s;
            dw_rect(vx0 + (full ? (run_s << 1) : run_s), dy, full ? (w << 1) : w, sc, 0);
        }
    }

    dw_text(8, full ? 172 : 111, status_txt, 0);
}

void main(void) {
    int i;
    for (i = 0; i < MBYTES; i++) fb[i] = 0;
    opened = 0; pdiv = 0; more_dirty = 0; view = 0; paused = 0; rcnt = 0; qlen = 0;
    inflight = 0; rx_st = 0; rx_len = 0; query[0] = 0;
    scpy(status_txt, "Connecting...", 20);
    yt_open();

    for (;;) {
        unsigned char k = input.key;
        int fl = (int)input.flags;
        int full = is_max();
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];

        if (yt_poll()) handle_pkt();

        if (!inflight) {
            if (!opened && g_io_aux) { opened = 1; yt_send("L\n"); }
            else if (opened && view && more_dirty) { yt_send("F\n"); }
        }

        if (fl & 8) {
            int lim = view ? 2 : 12;
            if (++pdiv >= lim) {
                pdiv = 0;
                if (!opened) { yt_open(); opened = 1; yt_send("L\n"); }
                else if (!inflight) yt_send(view ? "F\n" : "L\n");
            }
        }

        if (k) {
            if (!view) {
                if (k == 8 || k == 127) {
                    if (qlen > 0) query[--qlen] = 0;
                } else if (k == 13 || k == 10) {
                    start_search();
                } else if (k >= 32 && k <= 126 && qlen < 20) {
                    query[qlen++] = (char)k;
                    query[qlen] = 0;
                }
            } else if (!inflight) {
                if (k == 27) { view = 0; yt_send("X\n"); }
                else if (k == ' ') { yt_send("T\n"); }
                else if (k == UOS_KEY_LEFT) { yt_send("B\n"); }
                else if (k == UOS_KEY_RIGHT) { yt_send("N\n"); }
            }
        }

        if ((fl & 4) && (mb & 1)) {
            if (!view) {
                int gox = full ? 236 : 146;
                int rw = full ? 268 : 168;
                int step = full ? 24 : 15;
                int rh = full ? 21 : 13;
                if (hit(mx, my, gox, 17, 34, 12)) {
                    start_search();
                } else {
                    for (i = 0; i < rcnt; i++) {
                        if (hit(mx, my, 8, 33 + i * step, rw, rh)) {
                            play_idx(i);
                            break;
                        }
                    }
                }
            } else {
                if (full) {
                    if (hit(mx, my, 8, 17, 38, 12)) { view = 0; yt_send("X\n"); }
                    else if (hit(mx, my, 48, 17, 42, 12)) yt_send("T\n");
                    else if (hit(mx, my, 92, 17, 32, 12)) yt_send("B\n");
                    else if (hit(mx, my, 126, 17, 32, 12)) yt_send("N\n");
                } else {
                    if (hit(mx, my, 6, 17, 32, 12)) { view = 0; yt_send("X\n"); }
                    else if (hit(mx, my, 40, 17, 36, 12)) yt_send("T\n");
                    else if (hit(mx, my, 78, 17, 28, 12)) yt_send("B\n");
                    else if (hit(mx, my, 108, 17, 28, 12)) yt_send("N\n");
                }
            }
        }

        g_wx = input.win_x;
        g_wy = input.win_y;
        dl_pos = 0;
        if (view) render_player(full);
        else render_browse(full);
        dl_flush();

        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
