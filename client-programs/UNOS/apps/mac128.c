/*
 * UNOS Real Macintosh Plus Client (MAC128.UAP, kind=5, compiled w/ vmcc)
 * Streams live 68000 Mac Plus video from server umac-headless ("mac128") via
 * 128x64 1bpp delta strips (Fit 512x342 + pixel-perfect 1:1 Zoom/Pan).
 * Clicking [+] Maximize expands the Mac viewport to 2x full-width (256x128)!
 */
#include "unos_app.h"

#define MW 128
#define MH 64
#define MSTRIDE 16
#define MBYTES (MSTRIDE * MH) /* 1,024 B */

static unsigned char fb[MBYTES];
static unsigned char rx[80];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo, inflight;
static unsigned char opened, pdiv, more_dirty, vmode, dbl_arm, drag_on;
static unsigned char vx4, vy4, mac_run;
static char status_txt[21];

static int is_max(void) {
    return (input.win_x == 0 && input.win_y == 0);
}

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void scat(char *d, const char *s) {
    int i = 0, j = 0;
    while (d[i]) i++;
    while (s[j] && i < 38) d[i++] = s[j++];
    d[i] = 0;
}

static int hit(int mx, int my, int x, int y, int w, int h) {
    return (mx >= x && mx < x + w && my >= y && my < y + h);
}

static void mac_open(void) {
    const char *s = "mac128";
    int i;
    for (i = 0; i < 6; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 6);
}

static void mac_send(const char *line) {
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

static int mac_poll(void) {
    int t, i;
    for (t = 0; t < 12; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 1) { if (b == 0xFE) rx_st = 2; }
            else if (rx_st == 2) rx_st = (b == 0xCA) ? 3 : 1;
            else if (rx_st == 3) { rx_lo = b; rx_st = 4; }
            else if (rx_st == 4) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                if (rx_want > 78) rx_want = 78;
                rx_len = 0;
                if (!rx_want) { rx_st = 0; inflight = 0; return 1; }
                rx_st = 5;
            } else if (rx_st == 5) {
                if (rx_len < 78) rx[rx_len] = b;
                if (++rx_len >= rx_want) { rx_st = 0; inflight = 0; return 1; }
            }
        }
    }
    return 0;
}

static void handle_pkt(void) {
    int i;
    if (rx_len < 6) return;
    if (rx[0] == 2 && rx_len >= 70) {
        int strip = (int)rx[1];
        vmode = rx[2];
        vx4 = rx[3];
        vy4 = rx[4];
        more_dirty = (unsigned char)(rx[5] & 1);
        mac_run = (unsigned char)((rx[5] >> 1) & 1);
        if (strip >= 0 && strip < 16) {
            int base = strip * 64;
            for (i = 0; i < 64; i++) fb[base + i] = rx[6 + i];
        }
    } else if (rx[0] == 1 && rx_len >= 27) {
        mac_run = rx[1];
        vmode = rx[2];
        vx4 = rx[5];
        vy4 = rx[6];
        more_dirty = 0;
        scpy(status_txt, (const char *)(rx + 7), 20);
    }
}

static void send_xy(const char *op, int mx, int my, int extra, int full) {
    char cmd[36], nb[8];
    int vx0 = full ? 4 : 29;
    int vy0 = full ? 35 : 35;
    int rx0 = full ? ((mx - vx0) >> 1) : (mx - vx0);
    int ry0 = full ? ((my - vy0) >> 1) : (my - vy0);
    int macx, macy;
    if (rx0 < 0) rx0 = 0; if (rx0 >= MW) rx0 = MW - 1;
    if (ry0 < 0) ry0 = 0; if (ry0 >= MH) ry0 = MH - 1;
    if (vmode) {
        macx = ((int)vx4 << 2) + rx0;
        macy = ((int)vy4 << 2) + ry0;
    } else {
        macx = (rx0 * 512) / MW;
        macy = (ry0 * 342) / MH;
    }
    cmd[0] = 0; scat(cmd, op); scat(cmd, " ");
    fmt_int(nb, macx); scat(cmd, nb); scat(cmd, " ");
    fmt_int(nb, macy); scat(cmd, nb);
    if (extra >= 0) { scat(cmd, " "); fmt_int(nb, extra); scat(cmd, nb); }
    scat(cmd, "\n");
    mac_send(cmd);
}

static void send_pan(int dx, int dy) {
    char cmd[24], nb[8];
    cmd[0] = 0; scat(cmd, "PAN ");
    fmt_int(nb, dx); scat(cmd, nb); scat(cmd, " ");
    fmt_int(nb, dy); scat(cmd, nb); scat(cmd, "\n");
    mac_send(cmd);
}

static void render(void) {
    int y, bx;
    int full = is_max();
    int vx0 = full ? 4 : 29;
    int vy0 = 35;
    int sc = full ? 2 : 1;
    int vw = full ? 256 : MW;
    int vh = full ? 128 : MH;

    g_wx = input.win_x;
    g_wy = input.win_y;
    dl_pos = 0;
    if (full) {
        fb_clip(4, 16, 280, 180);
        dw_rect(4, 16, 280, 180, 1);
        dw_rect(6, 17, 276, 13, 3);
        dw_text(10, 20, "Macintosh Plus 2MB", 1);
        dw_btn(126, 17, 30, 12, vmode ? "1:1" : "Fit", vmode);
        dw_btn(158, 17, 30, 12, "Dbl", dbl_arm);
        dw_btn(190, 17, 34, 12, "Disk", 0);
        dw_btn(226, 17, 28, 12, "Rst", 0);
        dw_bevel(vx0 - 1, vy0 - 1, vw + 2, vh + 2, 1, 0);
    } else {
        fb_clip(g_wx + 4, g_wy + 16, 178, 108);
        dw_rect(4, 16, 178, 108, 1);
        dw_rect(6, 17, 174, 13, 3);
        dw_text(8, 20, "Mac+", 1);
        dw_btn(38,  17, 30, 12, vmode ? "1:1" : "Fit", vmode);
        dw_btn(70,  17, 32, 12, "Dbl", dbl_arm);
        dw_btn(104, 17, 36, 12, "Disk", 0);
        dw_btn(142, 17, 36, 12, "Rst", 0);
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

    /* Bottom status & 1:1 pan controls */
    if (full) {
        dw_text(8, 172, status_txt, 0);
        if (vmode) {
            dw_btn(164, 169, 20, 13, "<", 0);
            dw_btn(186, 169, 20, 13, "^", 0);
            dw_btn(208, 169, 20, 13, "v", 0);
            dw_btn(230, 169, 20, 13, ">", 0);
        } else {
            dw_text(184, 172, mac_run ? "68000 LIVE" : "SETUP MODE", mac_run ? 3 : 0);
        }
    } else if (vmode) {
        dw_text(8, 111, status_txt, 0);
        dw_btn(116, 108, 14, 12, "<", 0);
        dw_btn(132, 108, 14, 12, "^", 0);
        dw_btn(148, 108, 14, 12, "v", 0);
        dw_btn(164, 108, 14, 12, ">", 0);
    } else {
        dw_text(8, 111, status_txt, 0);
        dw_text(132, 111, mac_run ? "68K ON" : "SETUP", mac_run ? 3 : 0);
    }
    dl_flush();
}

void main(void) {
    int i;
    for (i = 0; i < MBYTES; i++) fb[i] = 0;
    opened = 0; pdiv = 0; more_dirty = 0; vmode = 0; dbl_arm = 0; drag_on = 0;
    vx4 = 0; vy4 = 0; mac_run = 0; inflight = 0; rx_st = 0; rx_len = 0;
    scpy(status_txt, "Connecting Mac+...", 20);
    mac_open();

    for (;;) {
        unsigned char k = input.key;
        int fl = (int)input.flags;
        int full = is_max();
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int vx0 = full ? 4 : 29;
        int vw = full ? 256 : MW;
        int vh = full ? 128 : MH;

        if (full && mx < 4 && my >= 35 && my < 163) mx += 256;

        if (mac_poll()) handle_pkt();

        if (!inflight) {
            if (!opened && g_io_aux) { opened = 1; mac_send("SYNC\n"); }
            else if (opened && more_dirty) { mac_send("POLL\n"); }
        }

        if (fl & 8) {
            if (++pdiv >= 8) {
                pdiv = 0;
                if (!opened) { mac_open(); opened = 1; mac_send("SYNC\n"); }
                else if (!inflight) mac_send("POLL\n");
            }
        }

        if (k && !inflight) {
            char cmd[16], nb[8];
            cmd[0] = 0; scat(cmd, "KEY "); fmt_int(nb, (int)k); scat(cmd, nb); scat(cmd, "\n");
            mac_send(cmd);
        }

        if (fl & 4) {
            if (mb & 1) {
                int bx_fit = full ? 126 : 38;
                int bx_dbl = full ? 158 : 70;
                int bx_dsk = full ? 190 : 104;
                int bx_rst = full ? 226 : 142;
                if (hit(mx, my, bx_fit, 17, 30, 12)) {
                    vmode ^= 1;
                    mac_send(vmode ? "MODE 1\n" : "MODE 0\n");
                } else if (hit(mx, my, bx_dbl, 17, 32, 12)) {
                    dbl_arm ^= 1;
                } else if (hit(mx, my, bx_dsk, 17, 36, 12)) {
                    scpy(status_txt, "Switching disk...", 20);
                    mac_send("DISK\n");
                } else if (hit(mx, my, bx_rst, 17, 36, 12)) {
                    scpy(status_txt, "Rebooting Mac+...", 20);
                    mac_send("RESET\n");
                } else if (vmode && !full && hit(mx, my, 116, 108, 14, 12)) {
                    send_pan(-64, 0);
                } else if (vmode && !full && hit(mx, my, 132, 108, 14, 12)) {
                    send_pan(0, -40);
                } else if (vmode && !full && hit(mx, my, 148, 108, 14, 12)) {
                    send_pan(0, 40);
                } else if (vmode && !full && hit(mx, my, 164, 108, 14, 12)) {
                    send_pan(64, 0);
                } else if (vmode && full && hit(mx, my, 164, 169, 20, 13)) {
                    send_pan(-64, 0);
                } else if (vmode && full && hit(mx, my, 186, 169, 20, 13)) {
                    send_pan(0, -40);
                } else if (vmode && full && hit(mx, my, 208, 169, 20, 13)) {
                    send_pan(0, 40);
                } else if (vmode && full && hit(mx, my, 230, 169, 20, 13)) {
                    send_pan(64, 0);
                } else if (hit(mx, my, vx0, 35, vw, vh)) {
                    if (dbl_arm) { dbl_arm = 0; send_xy("DBL", mx, my, -1, full); }
                    else { send_xy("CLICK", mx, my, -1, full); }
                    drag_on = 1;
                }
            } else if ((mb & 2) && hit(mx, my, vx0, 35, vw, vh)) {
                send_xy("DBL", mx, my, -1, full);
            } else if ((mb & 4) && hit(mx, my, vx0, 35, vw, vh)) {
                if (!inflight) send_xy("DRAG", mx, my, 1, full);
                drag_on = 1;
            } else if (drag_on && !(mb & 5)) {
                drag_on = 0;
                if (!inflight && hit(mx, my, vx0, 35, vw, vh)) send_xy("DRAG", mx, my, 0, full);
            }
        }

        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
