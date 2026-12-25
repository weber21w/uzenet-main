/*
 * UNOS Unified Retro VM Suite v2 (RETROVM.UAP, kind=5, compiled w/ vmcc)
 * Mac Plus (fast-boot 68000 + warm RAM + persistent H:/MAC/), FreeDOS 8086 PC,
 * Apple //e, and Commodore 64 in ONE window + Disk Image Picker & Snapshots!
 */
#include "unos_app.h"

#define MW 128
#define MH 64
#define MSTRIDE 16
#define MBYTES 1024

static unsigned char fb[MBYTES];
static unsigned char rx[72];
static char imgs[4 * 11];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo, inflight;
static unsigned char opened, pdiv, more_dirty, vmode, dbl_arm, drag_on;
static unsigned char vx4, vy4, mach, dlg_m, img_cnt, img_cur;
static char status_txt[21];

static int is_max(void) { return (input.win_x == 0 && input.win_y == 0); }
static void scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 36) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[8]; fmt_int(nb, v); scat(d, nb); }

static void vm_open(void) {
    scpy((char *)input.buf, "retrovm", 8);
    host_io(MBOX_NET_OPEN, 0, 0, 7);
}

static void vm_send(const char *line) {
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

static int vm_poll(void) {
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
                if (rx_want > 70) rx_want = 70;
                rx_len = 0;
                if (!rx_want) { rx_st = 0; inflight = 0; return 1; }
                rx_st = 5;
            } else if (rx_st == 5) {
                if (rx_len < 70) rx[rx_len] = b;
                if (++rx_len >= rx_want) { rx_st = 0; inflight = 0; return 1; }
            }
        }
    }
    return 0;
}

static void handle_pkt(void) {
    int i;
    if (rx_len < 3) return;
    if (rx[0] == 2 && rx_len >= 70) {
        int strip = (int)rx[1];
        vmode = rx[2]; vx4 = rx[3]; vy4 = rx[4];
        more_dirty = (unsigned char)(rx[5] & 1);
        mach = (unsigned char)((rx[5] >> 2) & 3);
        if (strip >= 0 && strip < 16)
            for (i = 0; i < 64; i++) fb[strip * 64 + i] = rx[6 + i];
    } else if (rx[0] == 1 && rx_len >= 27) {
        mach = rx[1]; vmode = rx[2]; vx4 = rx[5]; vy4 = rx[6];
        more_dirty = 0;
        scpy(status_txt, (const char *)(rx + 7), 20);
    } else if (rx[0] == 3) {
        img_cnt = rx[1]; if (img_cnt > 4) img_cnt = 4;
        img_cur = rx[2];
        for (i = 0; i < img_cnt && 3 + i * 14 + 14 <= rx_len; i++)
            scpy(imgs + i * 11, (const char *)(rx + 3 + i * 14), 10);
        dlg_m = 1;
    }
}

static void send_xy(const char *op, int mx, int my, int extra, int full) {
    char cmd[32];
    int vx0 = full ? 4 : 29;
    int rx0 = full ? ((mx - vx0) >> 1) : (mx - vx0);
    int ry0 = full ? ((my - 35) >> 1) : (my - 35);
    int macx, macy;
    if (rx0 < 0) rx0 = 0; if (rx0 >= MW) rx0 = MW - 1;
    if (ry0 < 0) ry0 = 0; if (ry0 >= MH) ry0 = MH - 1;
    macx = vmode ? (((int)vx4 << 2) + rx0) : ((rx0 * 512) / MW);
    macy = vmode ? (((int)vy4 << 2) + ry0) : ((ry0 * 342) / MH);
    cmd[0] = 0; scat(cmd, op); scat(cmd, " "); scati(cmd, macx); scat(cmd, " "); scati(cmd, macy);
    if (extra >= 0) { scat(cmd, " "); scati(cmd, extra); }
    scat(cmd, "\n"); vm_send(cmd);
}

static void send_pan(int dx, int dy) {
    char cmd[22];
    cmd[0] = 0; scat(cmd, "P "); scati(cmd, dx); scat(cmd, " "); scati(cmd, dy); scat(cmd, "\n");
    vm_send(cmd);
}

static void emit_run(int vx0, int dy, int rs, int re, int full) {
    int w = re - rs;
    dw_rect(vx0 + (full ? (rs << 1) : rs), dy, full ? (w << 1) : w, full ? 2 : 1, 0);
}

static void render(void) {
    int y, bx, full = is_max();
    int vx0 = full ? 4 : 29, vw = full ? 256 : MW, vh = full ? 128 : MH;
    int bw = full ? 34 : 24, x0 = 6;

    g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
    fb_clip(g_wx + 4, g_wy + 16, full ? 280 : 178, full ? 180 : 108);
    dw_rect(4, 16, full ? 280 : 178, full ? 180 : 108, 1);
    dw_rect(6, 17, full ? 276 : 174, 13, 3);
    {
        static const char * const tb[7] = { "Mac","DOS","A2e","C64","Zm","Dk","Rs" };
        int i;
        for (i = 0; i < 7; i++) {
            int sel = (i < 4) ? (mach == i) : (i == 4 ? vmode : (i == 5 ? dlg_m : 0));
            dw_btn(x0 + i * (bw + 1), 17, bw, 12, tb[i], sel);
        }
    }

    if (dlg_m) {
        int k, by = full ? 165 : 107;
        dw_bevel(8, 33, full ? 268 : 170, full ? 128 : 72, 1, 0);
        dw_text(12, 36, "Disks & Snaps:", 3);
        for (k = 0; k < img_cnt; k++) {
            int ry = 46 + k * 11;
            if (k == img_cur) dw_rect(10, ry - 1, full ? 264 : 166, 10, 3);
            dw_text(14, ry, imgs + k * 11, k == img_cur ? 1 : 0);
        }
        if (!img_cnt) dw_text(14, 50, "No images", 0);
        dw_btn(8,   by, 42, 12, "SvSnp", 0);
        dw_btn(52,  by, 42, 12, "LdSnp", 0);
        dw_btn(96,  by, 38, 12, "Demo",  0);
        dw_btn(136, by, 40, 12, "Back",  1);
        dl_flush(); return;
    }

    dw_bevel(vx0 - 1, 34, vw + 2, vh + 2, 1, 0);
    for (y = 0; y < MH; y++) {
        int roff = y * MSTRIDE, dy = 35 + (full ? (y << 1) : y), rs = -1;
        for (bx = 0; bx < MSTRIDE; bx++) {
            unsigned char b = fb[roff + bx];
            if (!b) { if (rs >= 0) { emit_run(vx0, dy, rs, bx << 3, full); rs = -1; } }
            else if (b == 0xFF) { if (rs < 0) rs = bx << 3; }
            else {
                int bit, px0 = bx << 3;
                for (bit = 0; bit < 8; bit++) {
                    if (b & (0x80 >> bit)) { if (rs < 0) rs = px0 + bit; }
                    else if (rs >= 0) { emit_run(vx0, dy, rs, px0 + bit, full); rs = -1; }
                }
            }
        }
        if (rs >= 0) emit_run(vx0, dy, rs, MW, full);
    }

    {
        int sy = full ? 169 : 108;
        dw_text(8, sy + 3, status_txt, 0);
        if (mach == 0 && vmode) {
            int px = full ? 164 : 116, pw = full ? 20 : 14;
            dw_btn(px,            sy, pw, 12, "<", 0);
            dw_btn(px + pw + 2,   sy, pw, 12, "^", 0);
            dw_btn(px + pw*2 + 4, sy, pw, 12, "v", 0);
            dw_btn(px + pw*3 + 6, sy, pw, 12, ">", 0);
        } else {
            dw_btn(full ? 230 : 144, sy, 34, 12, "Dbl", dbl_arm);
        }
    }
    dl_flush();
}

void main(void) {
    int i;
    for (i = 0; i < MBYTES; i++) fb[i] = 0;
    scpy(status_txt, "Retro VM...", 20);
    vm_open();

    for (;;) {
        unsigned char k = input.key;
        int fl = (int)input.flags, full = is_max();
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int vx0 = full ? 4 : 29, vw = full ? 256 : MW, vh = full ? 128 : MH;

        if (full && mx < 4 && my >= 35 && my < 163) mx += 256;
        if (vm_poll()) handle_pkt();

        if (!inflight) {
            if (!opened && g_io_aux) { opened = 1; vm_send("W\n"); }
            else if (opened && more_dirty && !dlg_m) vm_send("Q\n");
        }
        if ((fl & 8) && ++pdiv >= 6) {
            pdiv = 0;
            if (!opened) { vm_open(); opened = 1; vm_send("W\n"); }
            else if (!inflight && !dlg_m) vm_send("Q\n");
        }
        if (k && !inflight && !dlg_m) {
            char cmd[14]; cmd[0] = 0; scat(cmd, "K "); scati(cmd, (int)k); scat(cmd, "\n"); vm_send(cmd);
        }
        if (fl & 4) {
            if (mb & 1) {
                int bw = full ? 34 : 24, sy = full ? 169 : 108;
                if (my >= 17 && my < 29 && mx >= 6) {
                    int idx = (mx - 6) / (bw + 1);
                    if (idx < 4) { char c[6]; c[0]='S';c[1]=' ';c[2]=(char)('0'+idx);c[3]='\n';c[4]=0; dlg_m=0; vm_send(c); }
                    else if (idx == 4) { dlg_m = 0; vm_send("Z\n"); }
                    else if (idx == 5) vm_send("I\n");
                    else if (idx == 6) { dlg_m = 0; vm_send("R\n"); }
                } else if (dlg_m) {
                    int by = full ? 165 : 107;
                    if (my >= by && my < by + 13) {
                        if (mx < 50) { dlg_m = 0; vm_send("N S\n"); }
                        else if (mx < 94) { dlg_m = 0; vm_send("N L\n"); }
                        else if (mx < 134) { dlg_m = 0; vm_send("D\n"); }
                        else { dlg_m = 0; vm_send("W\n"); }
                    } else if (my >= 45 && my < 45 + img_cnt * 11) {
                        int pick = (my - 45) / 11;
                        char mc[10]; mc[0] = 'M'; mc[1] = ' '; mc[2] = 0; scati(mc, pick); scat(mc, "\n");
                        dlg_m = 0; vm_send(mc);
                    }
                } else if (my >= sy && my < sy + 13) {
                    if (mach == 0 && vmode) {
                        int px = full ? 164 : 116, pw = full ? 20 : 14;
                        if (mx >= px) {
                            int pi = (mx - px) / (pw + 2);
                            if (pi == 0) send_pan(-64, 0);
                            else if (pi == 1) send_pan(0, -40);
                            else if (pi == 2) send_pan(0, 40);
                            else if (pi == 3) send_pan(64, 0);
                        }
                    } else if (mx >= (full ? 230 : 144)) dbl_arm ^= 1;
                } else if (mach == 0 && mx >= vx0 && mx < vx0 + vw && my >= 35 && my < 35 + vh) {
                    if (dbl_arm) { dbl_arm = 0; send_xy("G", mx, my, -1, full); }
                    else send_xy("C", mx, my, -1, full);
                    drag_on = 1;
                }
            } else if (!dlg_m && mach == 0 && (mb & 2) && mx >= vx0 && mx < vx0 + vw && my >= 35 && my < 35 + vh) {
                send_xy("G", mx, my, -1, full);
            } else if (!dlg_m && mach == 0 && (mb & 4) && mx >= vx0 && mx < vx0 + vw && my >= 35 && my < 35 + vh) {
                if (!inflight) send_xy("B", mx, my, 1, full);
                drag_on = 1;
            } else if (drag_on && !(mb & 5)) {
                drag_on = 0;
                if (!dlg_m && mach == 0 && !inflight && mx >= vx0 && mx < vx0 + vw && my >= 35 && my < 35 + vh)
                    send_xy("B", mx, my, 0, full);
            }
        }
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
