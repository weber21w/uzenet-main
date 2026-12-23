/*
 * UNOS Embedded FujiNet Battleship Client (BSHIP.UAP, kind=5, compiled w/ vmcc)
 *
 * 100% wire-compatible with the official FujiNet Battleship v2 binary API
 * (https://battleship.carr-designs.com/?bin=1&v=2) via UMX1 Stream 4 bridge
 * ("fujinet:battleship"), PLUS a built-in offline 1v1 Local AI mode!
 */
#include "unos_app.h"

#define P_STRIDE 115
#define T_STRIDE  36

/* Raw FujiNet v2 binary response buffer (Tables, Lobby, or 4-player 509B Game) */
static unsigned char rx[514];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo;

static unsigned char scr, loc, inflight, pdiv, opp, pidx, pdir, rs;
static unsigned char my_s[5], ai_s[5];
static char tbl[10], msg[26];

static const unsigned char s_sz[5] = { 5, 4, 3, 3, 2 };
static const char s_nm[5][6] = { "Carr5", "Bshp4", "Crus3", "Sub 3", "Dest2" };

static int rng(void) { rs = (unsigned char)(rs * 73 + 41); return (int)rs; }

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void scat(char *d, const char *s) {
    int i = 0, j = 0;
    while (d[i]) i++;
    while (s[j] && i < 72) d[i++] = s[j++];
    d[i] = 0;
}

static int find_ship(const unsigned char *sh, int cnt, int pos) {
    int i, k;
    for (i = 0; i < cnt; i++) {
        int sp = (int)sh[i], st = 1;
        if (sp >= 100) { st = 10; sp -= 100; }
        for (k = 0; k < (int)s_sz[i]; k++) if (sp + k * st == pos) return i;
    }
    return -1;
}

static int can_put(const unsigned char *sh, int cnt, int len, int gx, int gy, int dir) {
    int j, st = dir ? 10 : 1, b = gy * 10 + gx;
    if ((dir ? gy : gx) + len > 10) return 0;
    for (j = 0; j < len; j++) if (find_ship(sh, cnt, b + j * st) >= 0) return 0;
    return 1;
}

static void auto_put(unsigned char *sh) {
    int i, t;
    for (i = 0; i < 5; i++) {
        sh[i] = (unsigned char)(i * 10);
        for (t = 0; t < 40; t++) {
            int d = rng() & 1, gx = rng() % 10, gy = rng() % 10;
            if (can_put(sh, i, (int)s_sz[i], gx, gy, d)) { sh[i] = (unsigned char)(d * 100 + gy * 10 + gx); break; }
        }
    }
}

static void net_req(const char *path) {
    char f[74];
    int i = 0, n = 0, k;
    f[0] = 0; scat(f, path);
    if (tbl[0] && path[0] != 't') { scat(f, "?table="); scat(f, tbl); scat(f, "&player=uzeos"); }
    scat(f, "\n");
    while (f[n]) n++;
    rx_st = 1; rx_len = 0; inflight = 1;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)f[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void on_pkt(void) {
    inflight = 0;
    if (!rx_len) { scpy(msg, "Offline? Click [AI]", 25); return; }
    if (scr == 0 && !tbl[0]) { scpy(msg, "Select FujiNet table:", 25); return; }
    if (rx[34] == 0) scr = 1;
    else if (rx[34] == 1) {
        if (scr != 2) { pidx = 0; pdir = 0; scr = 2; }
        scpy(msg, rx[35] == 10 ? "Place 5 ships -> Send" : "Waiting on others...", 25);
    } else {
        if (opp < 1 || opp >= rx[0]) opp = 1;
        scr = 3;
    }
}

static void pump_net(void) {
    int t, i;
    if (loc) return;
    for (t = 0; t < 10; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) {
            if (!inflight && g_io_aux && !scr && !tbl[0] && !rx_len) net_req("tables");
            break;
        }
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 1) { if (b == 0xFE) rx_st = 2; }
            else if (rx_st == 2) rx_st = (b == 0xCA) ? 3 : 1;
            else if (rx_st == 3) { rx_lo = b; rx_st = 4; }
            else if (rx_st == 4) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                if (rx_want > 512) rx_want = 512;
                rx_len = 0;
                if (!rx_want) { rx_st = 0; on_pkt(); } else rx_st = 5;
            } else if (rx_st == 5) {
                if (rx_len < 512) rx[rx_len] = b;
                if (++rx_len >= rx_want) { rx_st = 0; on_pkt(); }
            }
        }
    }
}

static int apply_shot(int pi, const unsigned char *sh, int pos) {
    unsigned char *gf = rx + 59 + pi * P_STRIDE;
    unsigned char *sl = rx + 159 + pi * P_STRIDE;
    int si, k, ok = 1, al = 0, sp, st = 1;
    if (gf[pos]) return 0;
    si = find_ship(sh, 5, pos);
    if (si < 0) { gf[pos] = 2; return 11; }
    gf[pos] = 1;
    sp = (int)sh[si];
    if (sp >= 100) { st = 10; sp -= 100; }
    for (k = 0; k < (int)s_sz[si]; k++) if (!gf[sp + k * st]) ok = 0;
    if (ok) {
        for (k = 0; k < (int)s_sz[si]; k++) gf[sp + k * st] = 157;
        sl[si] = 0;
        for (k = 0; k < 5; k++) al += sl[k];
        return al ? 13 : 99;
    }
    return 12;
}

static void draw_grid(int ox, int oy, const unsigned char *sh, int scnt, const unsigned char *gf) {
    int y, x;
    dw_bevel(ox - 1, oy - 1, 72, 72, 0, 0);
    for (y = 0; y < 10; y++) {
        for (x = 0; x < 10; x++) {
            int pos = y * 10 + x, px = ox + x * 7, py = oy + y * 7;
            unsigned char g = gf ? gf[pos] : 0;
            if (scnt && find_ship(sh, scnt, pos) >= 0) dw_rect(px + 1, py + 1, 5, 5, 2);
            if (g == 1) dw_rect(px + 1, py + 1, 5, 5, 3);
            else if (g == 2) dw_rect(px + 2, py + 2, 3, 3, 1);
            else if (g == 157) { dw_rect(px, py, 6, 6, 3); dw_rect(px + 2, py + 2, 2, 2, 1); }
        }
    }
}

static void draw_pips(int ox, const unsigned char *sl) {
    int i, x = ox;
    for (i = 0; i < 5; i++) { int w = (int)s_sz[i] * 3 + 1; dw_rect(x, 113, w, 4, sl[i] ? 3 : 2); x += w + 2; }
}

static void render(void) {
    int i;
    dw_begin();
    if (scr == 0) {
        dw_text(6, 19, "FujiNet Battleship", 3);
        dw_btn(120, 17, 28, 12, "Refr", 0);
        dw_btn(150, 17, 28, 12, "AI", 1);
        dw_text(6, 31, msg, 0);
        if (rx_len > 1 && rx[0]) {
            for (i = 0; i < (int)rx[0] && i < 6; i++) {
                int o = 1 + i * T_STRIDE, ry = 42 + i * 13;
                dw_bevel(6, ry, 172, 12, 2, 1);
                dw_text(10, ry + 3, (const char *)(rx + o + 9), 0);
                dw_text(142, ry + 3, (const char *)(rx + o + 30), 3);
            }
        } else {
            dw_text(10, 54, "battleship.carr-designs", 3);
            dw_text(10, 70, "Click [AI] for local!", 0);
        }
    } else if (scr == 1) {
        dw_text(6, 19, (const char *)(rx + 38), 3);
        dw_btn(108, 17, 36, 12, "Ready", rx[35] == 3);
        dw_btn(146, 17, 32, 12, "Back", 0);
        dw_text(6, 32, (const char *)(rx + 1), 0);
        dw_rect(6, 44, 172, 56, 0);
        for (i = 0; i < (int)rx[0] && i < 4; i++) {
            int o = 59 + i * 10;
            dw_text(10, 48 + i * 12, (const char *)(rx + o), 1);
            dw_text(116, 48 + i * 12, rx[o + 9] == 3 ? "READY" : "WAIT", rx[o + 9] == 3 ? 3 : 2);
        }
    } else if (scr == 2) {
        dw_text(6, 18, msg, 3);
        draw_grid(8, 30, my_s, (int)pidx, 0);
        dw_btn(86,  30, 44, 14, pdir ? "Dir:V" : "Dir:H", 0);
        dw_btn(132, 30, 44, 14, "Auto", 0);
        dw_btn(86,  48, 44, 14, "Clr",  0);
        dw_btn(132, 48, 44, 14, "Send", pidx == 5);
        for (i = 0; i < 5; i++) dw_text(86, 68 + i * 9, s_nm[i], i == pidx ? 3 : (i < pidx ? 2 : 0));
    } else {
        char hdr[24];
        scpy(hdr, (const char *)(rx + 1), 22);
        dw_text(6, 18, hdr, !rx[36] ? 3 : 0);
        dw_btn(148, 17, 30, 11, rx[34] == 99 ? "New" : "End", 0);
        dw_text(8, 29, "MY FLEET", 0);
        dw_text(96, 29, (const char *)(rx + 49 + opp * P_STRIDE), 3);
        if (rx[0] > 2) dw_btn(156, 28, 20, 10, ">", 0);
        draw_grid(8, 39, rx + 39, 5, rx + 59);
        draw_grid(96, 39, 0, 0, rx + 59 + opp * P_STRIDE);
        draw_pips(8, rx + 159);
        draw_pips(96, rx + 159 + opp * P_STRIDE);
    }
    dl_flush();
}

int main(void) {
    int i;
    const char *tgt = "fujinet:battleship";
    scr = 0; loc = 0; inflight = 0; pdiv = 0; opp = 1; pidx = 0; pdir = 0; rs = 37;
    tbl[0] = 0; rx_len = 0; rx_st = 0;
    scpy(msg, "Connecting FujiNet...", 25);
    for (i = 0; tgt[i]; i++) input.buf[i] = (unsigned char)tgt[i];
    host_io(MBOX_NET_OPEN, 0, 0, i);

    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        rs = (unsigned char)(rs + input.ctl[3] + 1);
        pump_net();

        if (!loc && (fl & 8) && !inflight && g_io_aux && ++pdiv >= 10) {
            pdiv = 0;
            if (scr == 1 || scr == 3 || (scr == 2 && rx[35] != 10)) net_req("state");
        }

        if ((fl & 4) && (mb & 3)) {
            if (scr == 0 && (mb & 1)) {
                if (my < 30 && mx >= 120 && mx < 148) { tbl[0] = 0; net_req("tables"); }
                else if (my < 30 && mx >= 150) { loc = 1; pidx = 0; pdir = 0; scr = 2; scpy(msg, "Local AI: Place 5 ships", 25); }
                else if (my >= 42 && rx_len > 1 && rx[0]) {
                    int r = (my - 42) / 13;
                    if (r < (int)rx[0] && r < 6) { scpy(tbl, (const char *)(rx + 1 + r * T_STRIDE), 8); scr = 1; net_req("state"); }
                }
            } else if (scr == 1 && (mb & 1) && my < 30) {
                if (mx >= 108 && mx < 144) net_req("ready");
                else if (mx >= 146) { net_req("leave"); tbl[0] = 0; scr = 0; rx_len = 0; }
            } else if (scr == 2) {
                if ((mb & 2) || (mx >= 86 && mx < 130 && my >= 30 && my < 44)) pdir ^= 1;
                else if (mx >= 8 && mx < 78 && my >= 30 && my < 100 && pidx < 5) {
                    int gx = (mx - 8) / 7, gy = (my - 30) / 7;
                    if (can_put(my_s, pidx, (int)s_sz[pidx], gx, gy, pdir)) {
                        my_s[pidx++] = (unsigned char)(pdir * 100 + gy * 10 + gx);
                        if (pidx == 5) scpy(msg, "Ready! Click Send", 25);
                    }
                } else if (mx >= 132 && my >= 30 && my < 44) { auto_put(my_s); pidx = 5; scpy(msg, "Auto placed -> Send", 25); }
                else if (mx >= 86 && mx < 130 && my >= 48 && my < 62) { pidx = 0; scpy(msg, "Place 5 ships", 25); }
                else if (mx >= 132 && my >= 48 && my < 62 && pidx == 5) {
                    if (loc) {
                        for (i = 0; i < 280; i++) rx[i] = 0;
                        rx[0] = 2; rx[34] = 10; rx[36] = 0;
                        scpy((char *)(rx + 1), "Your turn! Click radar", 25);
                        scpy((char *)(rx + 49), "you", 8);
                        scpy((char *)(rx + 49 + P_STRIDE), "fujibot", 8);
                        for (i = 0; i < 5; i++) { rx[39 + i] = my_s[i]; rx[159 + i] = 1; rx[159 + P_STRIDE + i] = 1; }
                        auto_put(ai_s); opp = 1; scr = 3;
                    } else {
                        char p[36], num[8]; p[0] = 0; scat(p, "place/");
                        for (i = 0; i < 5; i++) { if (i) scat(p, ","); fmt_int(num, (int)my_s[i]); scat(p, num); }
                        net_req(p);
                    }
                }
            } else if (scr == 3 && (mb & 1)) {
                if (mx >= 148 && my < 28) {
                    if (!loc) net_req("leave");
                    loc = 0; tbl[0] = 0; scr = 0; rx_len = 0;
                } else if (rx[0] > 2 && mx >= 156 && my >= 28 && my < 38) {
                    if (++opp >= rx[0]) opp = 1;
                } else if (mx >= 96 && mx < 166 && my >= 39 && my < 109) {
                    int pos = ((my - 39) / 7) * 10 + (mx - 96) / 7;
                    if (loc && rx[34] != 99) {
                        int r = apply_shot(1, ai_s, pos);
                        if (r == 99) { rx[34] = 99; scpy((char *)(rx + 1), "VICTORY! Fleet sunk!", 25); }
                        else if (r) {
                            int ap = -1;
                            for (i = 0; i < 40 && ap < 0; i++) { int q = rng() % 100; if (!rx[59 + q]) ap = q; }
                            if (ap < 0) for (i = 0; i < 100; i++) if (!rx[59 + i]) { ap = i; break; }
                            if (ap >= 0 && apply_shot(0, my_s, ap) == 99) { rx[34] = 99; scpy((char *)(rx + 1), "DEFEAT! FujiBot won!", 25); }
                            else { rx[34] = (unsigned char)r; scpy((char *)(rx + 1), r == 13 ? "SUNK ship!" : (r == 12 ? "HIT!" : "MISS! Your turn"), 25); }
                        }
                    } else if (!loc && !rx[36] && !inflight) {
                        char ap[16], num[8]; ap[0] = 0; scat(ap, "attack/"); fmt_int(num, pos); scat(ap, num); net_req(ap);
                    }
                }
            }
        } else if (k && scr == 2) {
            if (k == 'r' || k == 'R') pdir ^= 1;
            else if (k == 'a' || k == 'A') { auto_put(my_s); pidx = 5; }
        }

        render();
        input.status = (unsigned char)(APP_ST_DIRTY | (loc ? 0 : APP_ST_WANT_TICK));
        __yield();
    }
    return 0;
}
