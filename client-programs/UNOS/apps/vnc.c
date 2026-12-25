/*
 * UNOS Remote Desktop (VNC) & Live Remote Assistance — VNC.UAP, kind=5
 * [VNC] RFB 3.3/3.8 client | [Share] Share YOUR UNOS (6-digit code) | [Assist] Join UNOS
 */
#include "unos_app.h"

#define FB_MAX 768

static unsigned char tab, srv_st, rmode, zmode, ra_kern, edit_f, opened, pdiv;
static char status_s[24], code_s[8], chat_s[22], bm_s[36], host_s[24], join_s[8], edit_b[24];
static int edit_n, gmx, gmy, gvx0, gsx, gsy, gvw, gvh, gbx, gpx, gpy, gfull;
static unsigned char rx[86];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo;
static unsigned char fb[FB_MAX];

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void scat(char *d, const char *s) {
    int i = 0, j = 0;
    while (d[i]) i++;
    while (s[j]) d[i++] = s[j++];
    d[i] = 0;
}

static int h(int x, int y, int w, int ht) { return gmx >= x && gmx < x + w && gmy >= y && gmy < y + ht; }

static void vnc_send(const char *s) {
    int i = 0;
    while (s[i]) {
        int ch = 0;
        while (s[i + ch] && ch < 28) { input.buf[ch] = (unsigned char)s[i + ch]; ch++; }
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void send_kv(const char *op, const char *arg) {
    char cmd[48];
    cmd[0] = 0; scat(cmd, op);
    if (arg[0]) { scat(cmd, " "); scat(cmd, arg); }
    scat(cmd, "\n"); vnc_send(cmd);
}

static void send_3i(const char *op, int a, int b, int c) {
    char cmd[32], nb[8];
    cmd[0] = 0; scat(cmd, op);
    scat(cmd, " "); fmt_int(nb, a); scat(cmd, nb);
    scat(cmd, " "); fmt_int(nb, b); scat(cmd, nb);
    if (c >= 0) { scat(cmd, " "); fmt_int(nb, c); scat(cmd, nb); }
    scat(cmd, "\n"); vnc_send(cmd);
}

static void set_ra(int m) {
    input.buf[0] = (unsigned char)m;
    host_io(MBOX_BL6_PREF, 1, 18, 1);
    ra_kern = (unsigned char)m;
}

static void copy_rx(char *dst, int off, int cap) {
    int j = rx_len - off, i;
    if (j > cap) j = cap;
    for (i = 0; i < j; i++) dst[i] = (char)rx[off + i];
    dst[j] = 0;
}

static void handle_pkt(void) {
    int i, j, cnt, pos, y, st, hh;
    unsigned char op = rx[0];
    if (op == 1 && rx_len >= 4) {
        srv_st = rx[1]; zmode = rx[2] & 1; rmode = (rx[2] >> 1) & 1;
        copy_rx(status_s, 4, 22);
    } else if ((op == 2 || op == 3) && rx_len >= 2) {
        st = (op == 2) ? 16 : 20; hh = (op == 2) ? 48 : 38;
        cnt = (int)rx[1]; pos = 2;
        for (i = 0; i < cnt && pos + st + 1 <= rx_len; i++) {
            y = (int)rx[pos++];
            if (y < hh) {
                int base = y * st;
                for (j = 0; j < st; j++) fb[base + j] = rx[pos + j];
            }
            pos += st;
        }
    } else if (op == 4 && rx_len >= 2) {
        if (rx[1] == 1) copy_rx(bm_s, 2, 34);
        else if (rx[1] == 2) copy_rx(code_s, 2, 6);
        else if (rx[1] == 3) copy_rx(chat_s, 2, 20);
    }
}

static void poll_net(void) {
    int tries = 0, got, i;
    while (tries++ < 8) {
        got = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (got <= 0) break;
        for (i = 0; i < got; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 0) { if (b == 0xAA) rx_st = 1; }
            else if (rx_st == 1) { rx_lo = b; rx_st = 2; }
            else if (rx_st == 2) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                rx_len = 0; rx_st = (rx_want > 0 && rx_want <= 86) ? 3 : 0;
            } else {
                rx[rx_len++] = b;
                if (rx_len >= rx_want) { rx_st = 0; handle_pkt(); }
            }
        }
    }
}

static void upd_geom(void) {
    gfull = (input.win_x == 0 && input.win_y == 0);
    gbx = gfull ? 126 : 118; gpx = gfull ? 172 : 114; gpy = gfull ? 170 : 100;
    if (rmode) {
        gvw = 80; gvh = 38; gvx0 = gfull ? 24 : 12; gsx = gfull ? 3 : 2; gsy = gfull ? 3 : 1;
    } else {
        gvw = 128; gvh = 48; gvx0 = gfull ? 16 : 28; gsx = gfull ? 2 : 1; gsy = gsx;
    }
}

static int px_at(int base, int x) {
    if (rmode) return (fb[base + (x >> 2)] >> ((3 - (x & 3)) << 1)) & 3;
    return (fb[base + (x >> 3)] >> (7 - (x & 7))) & 1;
}

static void draw_vp(void) {
    int st = rmode ? 20 : 16, y, x, run, c;
    dw_rect(gvx0, 33, gvw * gsx, gvh * gsy, 0);
    for (y = 0; y < gvh; y++) {
        int base = y * st, py = 33 + y * gsy;
        x = 0;
        while (x < gvw) {
            c = px_at(base, x); run = 1;
            while (x + run < gvw && px_at(base, x + run) == c) run++;
            if (c) dw_rect(gvx0 + x * gsx, py, run * gsx, gsy, c);
            x += run;
        }
    }
}

static void start_edit(int f, const char *v) {
    edit_f = (unsigned char)f; scpy(edit_b, v, 22);
    edit_n = 0; while (edit_b[edit_n]) edit_n++;
}

static void commit_edit(void) {
    if (edit_f == 1) { scpy(host_s, edit_b, 22); if (host_s[0]) send_kv("VNC", host_s); }
    else if (edit_f == 2) { scpy(join_s, edit_b, 6); if (edit_n == 6) send_kv("JOIN", join_s); }
    else if (edit_f == 3 && edit_n > 0) send_kv("CHAT", edit_b);
    edit_f = 0;
}

static int get_bm(int idx, char *out) {
    int i = 0, cur = 0, p = 0;
    while (bm_s[i]) {
        if (bm_s[i] == '|') { if (cur == idx) break; cur++; i++; continue; }
        if (cur == idx && p < 24) out[p++] = bm_s[i];
        i++;
    }
    out[p] = 0; return p > 0;
}

static void render(int live) {
    int i, cw = gfull ? 280 : 178, ch = gfull ? 180 : 108;
    g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
    fb_clip(g_wx + 4, g_wy + 16, cw, ch);
    dw_rect(4, 16, cw, ch, 1);

    dw_btn(6, 17, 30, 12, "VNC", tab == 0);
    dw_btn(38, 17, 36, 12, "Share", tab == 1);
    dw_btn(76, 17, 40, 12, "Assist", tab == 2);

    if (live) {
        dw_btn(gbx, 17, 22, 12, rmode ? "4c" : "1b", rmode);
        dw_btn(gbx + 24, 17, 22, 12, zmode ? "1:1" : "Fit", zmode);
        if (gfull) {
            dw_btn(gbx + 48, 17, 28, 12, tab ? "Chat" : "CAD", 0);
            dw_btn(gbx + 78, 17, 30, 12, "Disc", 0);
        } else dw_btn(gbx + 48, 17, 14, 12, "X", 0);
    }

    if (edit_f) {
        dw_bevel(8, 34, 170, 56, 2, 1);
        dw_text(14, 38, (edit_f == 1) ? "host:port [pass]:" : (edit_f == 2) ? "6-Digit Code:" : "Chat:", 0);
        dw_bevel(12, 50, 162, 14, 1, 0);
        dw_text(15, 53, edit_b, 0);
        dw_btn(14, 70, 44, 13, "OK", 1);
        dw_btn(62, 70, 48, 13, "Cancel", 0);
        dl_flush(); return;
    }

    if (live) {
        draw_vp();
        if (zmode) {
            const char *pl = "<^v>"; char s2[2]; s2[1] = 0;
            for (i = 0; i < 4; i++) { s2[0] = pl[i]; dw_btn(gpx + i * 17, gpy, 15, 11, s2, 0); }
        }
        dw_text(8, gpy + 2, status_s, 3);
        if (tab == 2 && chat_s[0]) dw_text(8, gpy + 13, chat_s, 0);
        dl_flush(); return;
    }

    if (tab == 0) {
        char bm[26];
        dw_text(8, 34, "host:port [pass]:", 3);
        dw_bevel(8, 45, 118, 13, 1, 0);
        dw_text(11, 48, host_s[0] ? host_s : "(click)", 0);
        dw_btn(130, 45, 48, 13, "Connect", 1);
        for (i = 0; i < 3; i++) if (get_bm(i, bm)) dw_btn(8, 66 + i * 12, 170, 11, bm, 0);
    } else if (tab == 1) {
        if (ra_kern && code_s[0]) {
            dw_bevel(8, 40, 92, 18, 0, 0);
            dw_text(14, 45, "CODE:", 2); dw_text(48, 45, code_s, 1);
            dw_btn(104, 41, 74, 15, (ra_kern == 2) ? "Ctrl:ON" : "ViewOnly", ra_kern == 2);
            dw_btn(8, 63, 58, 13, "Stop", 0);
            dw_btn(70, 63, 48, 13, "Chat", 0);
            dw_text(8, 82, "uzenet.us/assist/", 0);
            dw_text(8, 94, chat_s[0] ? chat_s : "Shift+Esc stops", 3);
        } else {
            dw_btn(8, 48, 84, 15, "Start Share", 1);
            dw_text(8, 72, "uzenet.us/assist/", 3);
        }
    } else {
        dw_text(8, 34, "6-Digit Code:", 3);
        dw_bevel(8, 48, 84, 15, 1, 0);
        dw_text(14, 52, join_s[0] ? join_s : "______", 0);
        dw_btn(98, 48, 56, 15, "Join", 1);
        dw_text(8, 72, "uzenet.us/assist/", 3);
    }
    dw_text(8, 111, status_s, 0);
    dl_flush();
}

static void on_click(int mb, int live) {
    int i;
    if (edit_f) {
        if (mb & 1) {
            if (h(14, 70, 44, 13)) commit_edit();
            else if (h(62, 70, 48, 13)) edit_f = 0;
        }
        return;
    }
    if ((mb & 6) && live && h(gvx0, 33, gvw * gsx, gvh * gsy)) {
        send_3i("CLICK", (gmx - gvx0) / gsx, (gmy - 33) / gsy, (mb & 2) ? 2 : 4);
        return;
    }
    if (!(mb & 1)) return;
    if (h(6, 17, 30, 12)) { tab = 0; return; }
    if (h(38, 17, 36, 12)) { tab = 1; if (ra_kern) vnc_send("HOST\n"); return; }
    if (h(76, 17, 40, 12)) { tab = 2; return; }
    if (live) {
        if (h(gbx, 17, 22, 12)) vnc_send("RMODE\n");
        else if (h(gbx + 24, 17, 22, 12)) vnc_send("ZOOM\n");
        else if (gfull && h(gbx + 48, 17, 28, 12)) { if (tab) start_edit(3, ""); else vnc_send("CAD\n"); }
        else if (h(gfull ? gbx + 78 : gbx + 48, 17, gfull ? 30 : 14, 12)) vnc_send("DISC\n");
        else if (zmode && h(gpx, gpy, 68, 11)) {
            int d = (gmx - gpx) / 17;
            send_3i("PAN", (d == 0) ? -64 : (d == 3) ? 64 : 0, (d == 1) ? -40 : (d == 2) ? 40 : 0, -1);
        } else if (h(gvx0, 33, gvw * gsx, gvh * gsy)) {
            send_3i("CLICK", (gmx - gvx0) / gsx, (gmy - 33) / gsy, 1);
        }
    } else if (tab == 0) {
        if (h(8, 45, 118, 13)) start_edit(1, host_s);
        else if (h(130, 45, 48, 13)) { if (host_s[0]) send_kv("VNC", host_s); else start_edit(1, ""); }
        else for (i = 0; i < 3; i++) {
            char bm[26];
            if (h(8, 66 + i * 12, 170, 11) && get_bm(i, bm)) { scpy(host_s, bm, 32); send_kv("VNC", host_s); break; }
        }
    } else if (tab == 1) {
        if (ra_kern && code_s[0]) {
            if (h(104, 41, 74, 15)) set_ra((ra_kern == 2) ? 1 : 2);
            else if (h(8, 63, 58, 13)) { set_ra(0); vnc_send("STOPHOST\n"); code_s[0] = 0; }
            else if (h(70, 63, 48, 13)) start_edit(3, "");
        } else if (h(8, 48, 84, 15)) { set_ra(1); vnc_send("HOST\n"); }
    } else {
        if (h(8, 48, 84, 15)) start_edit(2, join_s);
        else if (h(98, 48, 56, 15)) { if (join_s[5]) send_kv("JOIN", join_s); else start_edit(2, join_s); }
    }
}

int main(void) {
    scpy(status_s, "Connecting...", 32);
    if (host_io(MBOX_BL6_PREF, 0, 0, 0) >= 19) ra_kern = input.buf[18];
    if (ra_kern) tab = 1;
    input.buf[0] = 'v'; input.buf[1] = 'n'; input.buf[2] = 'c';
    host_io(MBOX_NET_OPEN, 0, 0, 3);

    for (;;) {
        unsigned char fl = input.flags, k = input.key;
        int live = ((tab == 0 && srv_st == 1) || (tab == 2 && srv_st == 3));
        gmx = (int)input.ctl[0]; gmy = (int)input.ctl[1];
        upd_geom();
        poll_net();
        if (!opened && g_io_aux) { opened = 1; vnc_send(ra_kern ? "HOST\n" : "POLL\n"); }
        if ((fl & 8) && ++pdiv >= (live ? 4 : 10)) {
            pdiv = 0;
            if (host_io(MBOX_BL6_PREF, 0, 0, 0) >= 19) ra_kern = input.buf[18];
            vnc_send("POLL\n");
        }
        if (k) {
            if (edit_f) {
                if (k == UOS_KEY_ESC) edit_f = 0;
                else if (k == UOS_KEY_ENTER) commit_edit();
                else if (k == UOS_KEY_BKSP) { if (edit_n > 0) edit_b[--edit_n] = 0; }
                else if (k >= 32 && k < 127 && edit_n < 22) {
                    if (edit_f != 2 || (k >= '0' && k <= '9' && edit_n < 6)) {
                        edit_b[edit_n++] = (char)k; edit_b[edit_n] = 0;
                    }
                }
            } else if (live) send_3i("KEY", (int)k, 0, -1);
            else if (tab == 2 && k >= '0' && k <= '9') { join_s[0] = (char)k; join_s[1] = 0; start_edit(2, join_s); }
        }
        if (fl & 4) on_click((int)input.ctl[2], live);
        render(live);
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
    return 0;
}
