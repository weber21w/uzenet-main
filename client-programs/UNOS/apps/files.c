/*
 * UNOS File Manager Pro (FILES.UAP, kind=5, compiled w/ vmcc)
 * 4 Drives (SD:/ U:/ H:/ S:/), Real Folders on BOTH U:/ (UNOSFS) & H:/ (Cloud),
 * Sort (A-Z/Size), Prefix Filter, Maximized Split Live Inspector,
 * Copy/Get/Rename/New File/New Folder/Delete, [Zip] & [Dsk] 1-click launch!
 */
#include "unos_app.h"

#define MAX_E 24
static char e_name[MAX_E * 13];
static unsigned char e_type[MAX_E], e_slot[MAX_E], e_fidx[MAX_E], vis[MAX_E], rx[216];
static unsigned short e_size[MAX_E];
static char path[20], inb[14], flt[10];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, drv, cnt, vcnt, sel, scr, srt;
static unsigned char pm, inl, fln, darm, udir;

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
    input.buf[p++] = '\n'; rxs = 1; rxl = 0; inf = 1;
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
    int i, tot, fi = 0;
    cnt = sel = scr = darm = 0;
    if (drv == 1) {
        scpy(path, "U:/", 4, 0);
        if (udir) {
            host_io(MBOX_SD_LIST, 5, 256 + ((int)udir - 1) * 32, 0);
            scpy(path + 3, (const char *)input.buf, 12, 0);
            scpy(nm(0), "..", 3, 0); e_type[0] = 0; e_slot[0] = input.buf[22]; cnt = 1;
        }
        for (i = 0; i < 48 && cnt < MAX_E; i++) {
            host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
            if (!input.buf[0]) continue;
            if (input.buf[22] == udir) {
                scpy(nm(cnt), (const char *)input.buf, 12, 0);
                e_type[cnt] = input.buf[13]; e_slot[cnt] = (unsigned char)i; e_fidx[cnt] = (unsigned char)fi;
                e_size[cnt] = (unsigned short)((int)input.buf[18] | ((int)input.buf[19] << 8));
                cnt++;
            }
            fi++;
        }
    } else {
        host_io(MBOX_SD_LIST, 3, 0xFF02, 0); scpy(path, (const char *)input.buf, 18, 0);
        host_io(MBOX_SD_LIST, 2, 0, 0); tot = (int)g_io_aux; if (tot > MAX_E) tot = MAX_E;
        for (i = 0; i < tot; i++) {
            if (host_io(MBOX_SD_LIST, 2, i, 0) < 18) break;
            scpy(nm(cnt), (const char *)input.buf, 12, 0);
            e_type[cnt] = input.buf[13]; e_fidx[cnt] = (unsigned char)i;
            e_size[cnt] = (unsigned short)((int)input.buf[16] | ((int)input.buf[17] << 8));
            cnt++;
        }
    }
    rebuild();
}

static void sw_drv(int d) {
    drv = (unsigned char)d; fln = 0; flt[0] = 0; udir = 0; set_pm(0);
    if (drv < 2) { host_io(MBOX_SD_LIST, 3, drv ? 0xFF01 : 0xFF00, 0); read_loc(); }
    else { cnt = vcnt = sel = scr = darm = 0; fm_cmd(drv == 2 ? "L H 0" : "L S 0", 0, 0); }
}

static void open_sel(void) {
    int id; if (!vcnt) return;
    id = vis[sel];
    if (drv == 1 && !e_type[id]) { udir = (nm(id)[0] == '.') ? e_slot[id] : (unsigned char)(e_slot[id] + 1); read_loc(); }
    else if (drv < 2) { host_io(MBOX_SD_LIST, 3, (int)e_fidx[id], 0); if (!e_type[id]) read_loc(); }
    else if (!e_type[id]) fm_cmd("CD ", nm(id), 0);
    else fm_cmd("G 0 ", nm(id), 0);
}

static void wr_unfs(int off, int n) {
    input.buf[0] = (unsigned char)(off & 255); input.buf[1] = (unsigned char)(off >> 8); input.buf[2] = (unsigned char)n;
    host_io(MBOX_SD_LIST, 6, 1, 3 + n); host_io(MBOX_SD_LIST, 6, 2, 0);
}

static void sub_prompt(void) {
    int id = vcnt ? (int)vis[sel] : -1, i, k, slot = -1;
    if (inl) {
        if (drv == 2) fm_cmd(pm == 4 ? "M " : (pm == 2 ? "R " : "P 0 "), pm == 2 ? nm(id) : inb, pm == 2 ? inb : 0);
        else if (drv == 1) {
            for (i = 0; i < 48 && slot < 0; i++) { host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0); if (!input.buf[0]) slot = i; }
            if ((pm == 4 && slot >= 0) || (pm == 2 && id >= 0)) {
                for (k = 0; k < 24; k++) input.buf[3 + k] = 0;
                scpy((char *)input.buf + 3, inb, 12, 1);
                if (pm == 4) { input.buf[25] = udir; wr_unfs(256 + slot * 32, 24); }
                else wr_unfs(256 + (int)e_slot[id] * 32, 13);
            } else {
                int n = (pm == 3 && id >= 0) ? host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, nm(id), 12, 0)) : 0;
                host_io(MBOX_FILE_WRITE, 0, n, scpy((char *)input.buf, inb, 12, 1));
                if (udir && slot >= 0) { input.buf[3] = udir; wr_unfs(256 + slot * 32 + 22, 1); }
            }
            read_loc();
        }
    }
    set_pm(0);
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
                    if (rx[0] == 1) {
                        int c = (rx[1] > MAX_E) ? MAX_E : (int)rx[1];
                        scpy(path, (const char *)(rx + 4), 18, 0); cnt = 0;
                        for (k = 0; k < c; k++) {
                            int o = 26 + k * 18;
                            scpy(nm(cnt), (const char *)(rx + o), 12, 0); e_type[cnt] = rx[o + 13];
                            e_size[cnt] = (unsigned short)((int)rx[o + 14] | ((int)rx[o + 15] << 8));
                            cnt++;
                        }
                        rebuild();
                    } else if (rx[0] == 2 && vcnt) {
                        int cl = (rx[1] > 48) ? 48 : (int)rx[1];
                        for (k = 0; k < cl; k++) input.buf[k] = rx[4 + k];
                        host_io(MBOX_FILE_WRITE, cl, 0, cl);
                        host_io(MBOX_FILE_WRITE, 0, cl, scpy((char *)input.buf, nm(vis[sel]), 12, 1));
                        scpy(path, "Saved to U:/!", 18, 0);
                    } else if (rx[0] == 3) { scpy(path, (const char *)(rx + 2), 18, 0); if (drv >= 2) sw_drv(drv); }
                    return;
                }
            }
        }
    }
}

void main(void) {
    static const char *dlbl[4] = { "SD", "U:", "H:", "S:" };
    static const char *albl[6] = { "Opn", "Cp", "Rn", "+Fl", "+Dr", "Del" };
    static const unsigned char ax[6] = { 6, 36, 62, 86, 114, 144 };
    static const unsigned char aw[6] = { 28, 24, 22, 26, 28, 34 };
    sw_drv(0);

    for (;;) {
        unsigned char k = input.key;
        int full = (input.win_x == 0 && input.win_y == 0), mx = (int)input.ctl[0], my = (int)input.ctl[1];
        int vr = full ? 11 : 6, by = full ? 160 : 108, bw = full ? 280 : 178, bh = full ? 180 : 108;
        int row, id, i; char szb[10];

        poll_net();
        if (k) {
            darm = 0;
            if (pm) { if (k == 27) set_pm(0); else if (k == 13) sub_prompt(); else edit_ch(k, inb, &inl, 12); }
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
                else if (mx < 149) host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "ZIP", 4, 0));
                else if (mx < 179) host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DISKUTIL", 9, 0));
            } else if (pm) {
                if (my >= by && my < by + 13) { if (mx >= bw - 34) set_pm(0); else if (mx >= bw - 66) sub_prompt(); }
            } else if (my >= 30 && my < 40 && mx >= 140) {
                if (mx < 156 && scr) scr--; else if (mx >= 156 && scr + vr < vcnt) scr++;
            } else if (my >= 41 && my < 43 + vr * 10 && mx >= 6 && mx < 170) {
                int r = (my - 43) / 10, vi = scr + r;
                if (r >= 0 && vi < vcnt) { if (vi == sel) open_sel(); else { sel = (unsigned char)vi; darm = 0; } }
            } else if (my >= by && my < by + 13) {
                if (mx < 35) open_sel();
                else if (mx < 61 && vcnt && e_type[vis[sel]]) {
                    if (drv == 1) set_pm(3); else if (drv >= 2) fm_cmd("G 0 ", nm(vis[sel]), 0);
                } else if (mx < 143 && (drv == 1 || drv == 2)) set_pm(mx < 85 ? 2 : (mx < 113 ? 1 : 4));
                else if (mx < 179 && vcnt) {
                    id = vis[sel];
                    if (!darm) darm = 1;
                    else { darm = 0; if (drv == 1) { host_io(MBOX_SD_LIST, 6, 0, scpy((char *)input.buf, nm(id), 12, 0)); read_loc(); } else if (drv == 2) fm_cmd("D ", nm(id), 0); }
                }
            }
        }

        if (scr > sel) scr = sel;
        if (sel >= scr + vr) scr = (unsigned char)(sel - vr + 1);
        g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
        fb_clip(full ? 4 : g_wx + 4, full ? 16 : g_wy + 16, bw, bh);
        dw_rect(4, 16, bw, bh, 1); dw_rect(6, 17, bw - 4, 13, 3);
        for (i = 0; i < 4; i++) b12(6 + i * 21, 17, 20, dlbl[i], drv == i);
        b12(93, 17, 26, srt ? "Sz" : "A-Z", 0); b12(121, 17, 28, "Zip", 0); b12(151, 17, 28, "Dsk", 0);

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
            id = vis[sel];
            dw_bevel(174, 32, 106, 122, 1, 0); dw_text(178, 38, nm(id), 3);
            dw_text(178, 52, !e_type[id] ? "Folder" : "File", 0);
            fmt_int(szb, (int)e_size[id]); dw_text(178, 66, szb, 0);
        }
        if (pm) { dw_bevel(6, by, bw - 74, 12, 1, 0); dw_text(9, by + 3, inb, 0); b12(bw - 66, by, 30, "OK", 1); b12(bw - 34, by, 30, "Cn", 0); }
        else {
            for (i = 0; i < 6; i++) b12(ax[i], by, aw[i], (i == 1 && drv >= 2) ? "Gt" : ((i == 5 && darm) ? "DEL?" : albl[i]), !i || (i == 5 && darm));
        }
        dl_flush();
        input.status = APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0);
        __yield();
    }
}
