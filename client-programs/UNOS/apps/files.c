/*
 * UNOS File Manager Pro (FILES.UAP, kind=5, compiled w/ vmcc)
 * 4 Drives (SD:/ U:/ H:/ S:/), Sort (A-Z/Size), Prefix Filter, Built-In
 * File Viewer + Split Maximized Inspector, Copy/Get/Rename/New/MkDir/Delete,
 * and 1-click Disk Utility launch!
 */
#include "unos_app.h"

#define MAX_E 24
static char e_name[MAX_E * 13];
static unsigned char e_type[MAX_E], e_slot[MAX_E], vis[MAX_E], rx[216], pv[96];
static unsigned short e_size[MAX_E];
static char path[20], inb[14], flt[10];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, drv, cnt, vcnt, sel, scr, srt, vm, pvl, pvf;
static unsigned char pm, inl, fln, darm;

static char *nm(int i) { return e_name + i * 13; }
static void b12(int x, int y, int w, const char *s, int a) { dw_btn(x, y, w, 12, s, a); }
static char up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }
static int scpy(char *d, const char *s, int cap, int u) {
    int i = 0; while (s[i] && i < cap) { d[i] = u ? up(s[i]) : s[i]; i++; } d[i] = 0; return i;
}
static void set_pm(int m) { pm = (unsigned char)m; inl = 0; inb[0] = 0; }

static void fm_cmd(const char *pre, const char *a, const char *b) {
    int p;
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "filemgr", 8, 0)); nopen = 1; }
    p = scpy((char *)input.buf, pre, 10, 0);
    if (a) p += scpy((char *)input.buf + p, a, 16, 0);
    if (b) { input.buf[p++] = '|'; p += scpy((char *)input.buf + p, b, 14, 0); }
    input.buf[p++] = '\n';
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, p);
}

static void rebuild(void) {
    int i, j, k; vcnt = 0;
    for (i = 0; i < cnt; i++) {
        for (k = 0; k < fln; k++) if (up(nm(i)[k]) != up(flt[k])) break;
        if (k == fln) vis[vcnt++] = (unsigned char)i;
    }
    for (i = 0; i < vcnt; i++) for (j = i + 1; j < vcnt; j++) {
        int a = vis[i], b = vis[j];
        int sw = srt ? (e_size[a] < e_size[b]) : (e_type[a] && (!e_type[b] || up(nm(a)[0]) > up(nm(b)[0])));
        if (sw) { vis[i] = (unsigned char)b; vis[j] = (unsigned char)a; }
    }
    if (sel >= vcnt && vcnt) sel = (unsigned char)(vcnt - 1);
}

static void read_loc(void) {
    int i, tot; cnt = 0; sel = 0; scr = 0; pvf = 255; darm = 0;
    host_io(MBOX_SD_LIST, 3, 0xFF02, 0); scpy(path, (const char *)input.buf, 18, 0);
    host_io(MBOX_SD_LIST, 2, 0, 0); tot = (int)g_io_aux; if (tot > MAX_E) tot = MAX_E;
    for (i = 0; i < tot; i++) {
        if (host_io(MBOX_SD_LIST, 2, i, 0) < 18) break;
        scpy(nm(cnt), (const char *)input.buf, 12, 0);
        e_type[cnt] = input.buf[13]; e_slot[cnt] = (unsigned char)(input.buf[14] & 127);
        e_size[cnt] = (unsigned short)((int)input.buf[16] | ((int)input.buf[17] << 8));
        cnt++;
    }
    rebuild();
}

static void sw_drv(int d) {
    drv = (unsigned char)d; fln = 0; flt[0] = 0; vm = 0; set_pm(0);
    if (drv < 2) { host_io(MBOX_SD_LIST, 3, drv ? 0xFF01 : 0xFF00, 0); read_loc(); }
    else { cnt = vcnt = sel = scr = darm = 0; pvf = 255; fm_cmd(drv == 2 ? "L H 0" : "L S 0", 0, 0); }
}

static void load_pv(int id) {
    int k;
    if (id < 0 || id == pvf) return;
    pvf = (unsigned char)id; pvl = 0;
    if (!e_type[id]) return;
    if (drv < 2) {
        int r = host_io(MBOX_SD_LIST, 1, id, 0); if (r > 48) r = 48;
        if (r > 0) { host_io(MBOX_FILE_READ, r, 0, 0); for (k = 0; k < r; k++) pv[k] = input.buf[k]; pvl = (unsigned char)r; }
    } else if (!inf) fm_cmd("G 0 ", nm(id), 0);
}

static void open_sel(void) {
    int id; if (!vcnt) return;
    id = vis[sel];
    if (drv < 2) { host_io(MBOX_SD_LIST, 3, id, 0); if (!e_type[id]) read_loc(); }
    else if (!e_type[id]) fm_cmd("CD ", nm(id), 0);
    else { vm = 1; pvf = 255; load_pv(id); }
}

static void sub_prompt(void) {
    int id = vcnt ? (int)vis[sel] : -1, k;
    if (inl) {
        if (drv == 2) fm_cmd(pm == 1 ? "M " : "R ", pm == 1 ? inb : nm(id), pm == 1 ? 0 : inb);
        else if (drv == 1) {
            if (pm == 2 && id >= 0) {
                int off = 256 + (int)e_slot[id] * 32;
                input.buf[0] = (unsigned char)(off & 255); input.buf[1] = (unsigned char)(off >> 8); input.buf[2] = 13;
                for (k = 0; k < 13; k++) input.buf[3 + k] = (k < inl) ? (unsigned char)up(inb[k]) : 0;
                host_io(MBOX_SD_LIST, 6, 1, 16); host_io(MBOX_SD_LIST, 6, 2, 0);
            } else {
                int n = (pm == 3 && id >= 0) ? host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, nm(id), 12, 0)) : 0;
                host_io(MBOX_FILE_WRITE, 0, n, scpy((char *)input.buf, inb, 12, 1));
            }
            read_loc();
        }
    }
    set_pm(0);
}

static void draw_pv(int x0, int y0, int rows, int cols) {
    int r, c, p = 0; char ln[28];
    if (!pvl) { dw_text(x0, y0, "(Empty)", 0); return; }
    for (r = 0; r < rows && p < pvl; r++) {
        int o = 0;
        for (c = 0; c < cols && p < pvl; c++) {
            unsigned char v = pv[p++]; if (v == 10) break;
            if (v != 13) ln[o++] = (v >= 32 && v <= 126) ? (char)v : '.';
        }
        ln[o] = 0; dw_text(x0, y0 + r * 9, ln, 0);
    }
}

static int edit_ch(unsigned char k, char *b, unsigned char *l, int mx) {
    if (k == 8 || k == 127) { if (*l) b[--(*l)] = 0; return 1; }
    if (k >= 33 && k <= 126 && *l < mx) { b[(*l)++] = (char)k; b[*l] = 0; return 1; }
    return 0;
}

static void poll_net(void) {
    int t, i, k;
    if (!inf) return;
    for (t = 0; t < 16; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0); if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rxs == 1) rxs = (b == 0xFE) ? 2 : 1;
            else if (rxs == 2) rxs = (b == 0xCA) ? 3 : 1;
            else if (rxs == 3) { rlo = b; rxs = 4; }
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 214) rxw = 214; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 26) {
                        int c = (rx[1] > MAX_E) ? MAX_E : (int)rx[1];
                        scpy(path, (const char *)(rx + 4), 18, 0); cnt = 0;
                        for (k = 0; k < c; k++) {
                            int o = 26 + k * 18;
                            scpy(nm(cnt), (const char *)(rx + o), 12, 0); e_type[cnt] = rx[o + 13];
                            e_size[cnt] = (unsigned short)((int)rx[o + 14] | ((int)rx[o + 15] << 8));
                            cnt++;
                        }
                        rebuild();
                    } else if (rx[0] == 2 && rxl >= 4) {
                        pvl = (rx[1] > 96) ? 96 : rx[1]; for (k = 0; k < pvl; k++) pv[k] = rx[4 + k];
                    } else if (rx[0] == 3 && rxl >= 22) { scpy(path, (const char *)(rx + 2), 18, 0); if (drv >= 2) sw_drv(drv); }
                    return;
                }
            }
        }
    }
}

void main(void) {
    static const char *dlbl[4] = { "SD", "U:", "H:", "S:" };
    static const char *albl[6] = { "Opn", "Cp", "Rn", "Nw", "Del", "Rf" };
    static const unsigned char ax[6] = { 6, 38, 68, 96, 124, 158 };
    static const unsigned char aw[6] = { 30, 28, 26, 26, 32, 22 };
    pvf = 255; sw_drv(0);

    for (;;) {
        unsigned char k = input.key;
        int full = (input.win_x == 0 && input.win_y == 0), mx = (int)input.ctl[0], my = (int)input.ctl[1];
        int vr = full ? 11 : 6, by = full ? 160 : 108, bw = full ? 280 : 178, bh = full ? 180 : 108;
        int row, id, i; char szb[10];

        poll_net();
        if (k) {
            darm = 0;
            if (pm) { if (k == 27) set_pm(0); else if (k == 13) sub_prompt(); else edit_ch(k, inb, &inl, 12); }
            else if (vm) { if (k == 27 || k == 8) vm = 0; }
            else if (k == UOS_KEY_UP && sel) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < vcnt) sel++;
            else if (k == 13) open_sel();
            else if (k == 27) { fln = 0; flt[0] = 0; rebuild(); }
            else if (edit_ch(k, flt, &fln, 8)) { sel = 0; scr = 0; rebuild(); }
        }
        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 91) sw_drv((mx - 6) / 21);
                else if (mx < 119) { srt ^= 1; rebuild(); }
                else if (mx < 149) host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DISKUTIL", 9, 0));
                else if (mx < 179) { vm ^= 1; if (vm && vcnt) { pvf = 255; load_pv(vis[sel]); } }
            } else if (vm) { vm = 0; }
            else if (pm) {
                if (my >= by && my < by + 13) { if (mx >= bw - 34) set_pm(0); else if (mx >= bw - 66) sub_prompt(); }
            } else if (my >= 30 && my < 40 && mx >= 140) {
                if (mx < 156 && scr) scr--; else if (mx >= 156 && scr + vr < vcnt) scr++;
            } else if (my >= 41 && my < 43 + vr * 10 && mx >= 6 && mx < 170) {
                int r = (my - 43) / 10, vi = scr + r;
                if (r >= 0 && vi < vcnt) { if (vi == sel) open_sel(); else { sel = (unsigned char)vi; darm = 0; } }
            } else if (my >= by && my < by + 13) {
                if (mx < 36) open_sel();
                else if (mx < 66 && vcnt) {
                    id = vis[sel];
                    if (e_type[id] && drv == 1) set_pm(3);
                    else if (e_type[id] && drv >= 2 && pvl) {
                        int n = (pvl > 48) ? 48 : (int)pvl;
                        for (i = 0; i < n; i++) input.buf[i] = pv[i];
                        host_io(MBOX_FILE_WRITE, n, 0, n);
                        host_io(MBOX_FILE_WRITE, 0, n, scpy((char *)input.buf, nm(id), 12, 1));
                    } else if (drv >= 2) load_pv(id);
                } else if (mx < 122 && (drv == 1 || drv == 2)) set_pm(mx < 94 ? 2 : 1);
                else if (mx < 156 && vcnt) {
                    id = vis[sel];
                    if (!darm) darm = 1;
                    else { darm = 0; if (drv == 1) { host_io(MBOX_SD_LIST, 6, 0, scpy((char *)input.buf, nm(id), 12, 0)); read_loc(); } else if (drv == 2) fm_cmd("D ", nm(id), 0); }
                } else if (mx < 180) sw_drv(drv);
            }
        }

        if (scr > sel) scr = sel;
        if (sel >= scr + vr) scr = (unsigned char)(sel - vr + 1);
        g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
        fb_clip(full ? 4 : g_wx + 4, full ? 16 : g_wy + 16, bw, bh);
        dw_rect(4, 16, bw, bh, 1); dw_rect(6, 17, bw - 4, 13, 3);
        for (i = 0; i < 4; i++) b12(6 + i * 21, 17, 20, dlbl[i], drv == i);
        b12(93, 17, 26, srt ? "Sz" : "A-Z", 0); b12(121, 17, 28, "Dsk", 0); b12(151, 17, 28, vm ? "Lst" : "Vw", vm);

        if (vm) {
            dw_bevel(6, 32, bw - 8, full ? 124 : 72, 1, 0);
            if (vcnt) { dw_text(10, 35, nm(vis[sel]), 3); draw_pv(10, 46, full ? 11 : 6, full ? 26 : 24); }
        } else {
            dw_text(6, 31, fln ? flt : path, fln ? 3 : 0);
            dw_text(144, 31, "^  v", 3);
            dw_bevel(6, 41, 164, vr * 10 + 3, 1, 0);
            for (row = 0; row < vr && scr + row < vcnt; row++) {
                int vi = scr + row, ry = 43 + row * 10, is_s = (vi == sel);
                id = vis[vi];
                if (is_s) dw_rect(8, ry - 1, 160, 10, 3);
                dw_text(9, ry, !e_type[id] ? "/" : (e_type[id] == 3 ? "*" : " "), is_s ? 1 : 3);
                dw_text(16, ry, nm(id), is_s ? 1 : 0);
                if (!e_type[id]) dw_text(118, ry, "<DIR>", is_s ? 1 : 3);
                else { fmt_int(szb, (int)e_size[id]); dw_text(118, ry, szb, is_s ? 1 : 0); }
            }
            if (full && vcnt) {
                id = vis[sel]; load_pv(id);
                dw_bevel(174, 32, 106, 122, 1, 0); dw_text(178, 36, nm(id), 3); draw_pv(178, 48, 10, 15);
            }
            if (pm) { dw_bevel(6, by, bw - 74, 12, 1, 0); dw_text(9, by + 3, inb, 0); b12(bw - 66, by, 30, "OK", 1); b12(bw - 34, by, 30, "Cn", 0); }
            else {
                for (i = 0; i < 6; i++) b12(ax[i], by, aw[i], (i == 1 && drv >= 2) ? "Get" : ((i == 4 && darm) ? "DEL?" : albl[i]), !i || (i == 4 && darm));
            }
        }
        dl_flush();
        input.status = APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0);
        __yield();
    }
}
