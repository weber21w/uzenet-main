/*
 * UNOS Global File & Text Search (FIND.UAP, kind=5, compiled w/ vmcc)
 * Searches filenames AND text contents across ALL 4 drives:
 *   - Local SD:/ (filenames via MBOX_SD_LIST)
 *   - Local U:/ UNOSFS (filenames + ESP8266 text grep via MBOX_FILE_READ)
 *   - Cloud H:/ & S:/ (recursive filename + grep via "find" backend)
 */
#include "unos_app.h"

#define MAX_R 12
static char r_txt[MAX_R * 26];
static char r_nm[MAX_R * 13];
static unsigned char r_drv[MAX_R]; /* 0=SD, 1=U, 2=H, 3=S */
static unsigned char rx[320];
static char q[18], st[24];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, rcnt, sel, scr, qlen;

static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static char up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static int ci_sub(const char *hay, int hlen, const char *ned) {
    int i, j;
    if (!ned[0]) return 1;
    for (i = 0; i < hlen && hay[i]; i++) {
        for (j = 0; ned[j]; j++) {
            if (i + j >= hlen || !hay[i + j] || up(hay[i + j]) != up(ned[j])) break;
        }
        if (!ned[j]) return 1;
    }
    return 0;
}

static void add_res(int drv, const char *nm, const char *tag) {
    int p = 0, i;
    char *d;
    if (rcnt >= MAX_R) return;
    r_drv[rcnt] = (unsigned char)drv;
    scpy(r_nm + rcnt * 13, nm, 12);
    d = r_txt + rcnt * 26;
    d[p++] = (drv == 0) ? 'D' : (drv == 1 ? 'U' : (drv == 2 ? 'H' : 'S'));
    d[p++] = ':';
    for (i = 0; nm[i] && p < 14; i++) d[p++] = nm[i];
    if (tag && tag[0]) {
        d[p++] = ' ';
        for (i = 0; tag[i] && p < 25; i++) d[p++] = tag[i];
    }
    d[p] = 0;
    rcnt++;
}

static void run_search(void) {
    int i, n;
    char nm[13], fbuf[144], cmd[24];
    rcnt = 0; sel = 0; scr = 0;
    if (!qlen) { scpy(st, "Type query & press Enter", 23); return; }

    /* 1. Local U:/ UNOSFS filename + text grep on ESP8266 */
    for (i = 0; i < 48 && rcnt < MAX_R; i++) {
        host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
        if (!input.buf[0] || !input.buf[13]) continue;
        scpy(nm, (const char *)input.buf, 12);
        if (ci_sub(nm, 12, q)) { add_res(1, nm, "(file)"); continue; }
        n = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, nm, 12));
        if (n > 0) {
            int r = (n > 140) ? 140 : n, off, k;
            for (off = 0; off < r; off += 48) {
                int c = (r - off > 48) ? 48 : (r - off);
                host_io(MBOX_FILE_READ, c, off, 0);
                for (k = 0; k < c; k++) fbuf[off + k] = (char)input.buf[k];
            }
            fbuf[r] = 0;
            if (ci_sub(fbuf, r, q)) add_res(1, nm, "(grep)");
        }
    }

    /* 2. Local SD:/ root filename scan */
    host_io(MBOX_SD_LIST, 0, 0, 0);
    n = (int)g_io_aux; if (n > 28) n = 28;
    for (i = 0; i < n && rcnt < MAX_R; i++) {
        if (host_io(MBOX_SD_LIST, 0, i, 0) < 18) break;
        scpy(nm, (const char *)input.buf, 12);
        if (ci_sub(nm, 12, q)) add_res(0, nm, "(SD)");
    }

    /* 3. Cloud H:/ & S:/ recursive grep via "find" backend */
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "find", 5)); nopen = 1; }
    cmd[0] = 'F'; cmd[1] = ' '; scpy(cmd + 2, q, 17);
    { int l = 0; while (cmd[l]) l++; cmd[l++] = '\n'; cmd[l] = 0; }
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, cmd, 23));
    scpy(st, "Searching cloud H:/ S:...", 23);
}

static void poll_net(void) {
    int t, i;
    if (!inf) return;
    for (t = 0; t < 14; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0); if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rxs == 1) rxs = (b == 0xFE) ? 2 : 1;
            else if (rxs == 2) rxs = (b == 0xCA) ? 3 : 1;
            else if (rxs == 3) { rlo = b; rxs = 4; }
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 318) rxw = 318; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 2) {
                        int k, mc = (int)rx[1];
                        for (k = 0; k < mc && rcnt < MAX_R && 2 + k * 27 + 27 <= rxl; k++) {
                            int o = 2 + k * 27;
                            add_res(rx[o] == 'H' ? 2 : 3, (const char *)(rx + o + 1), (const char *)(rx + o + 14));
                        }
                        { char nb[8]; fmt_int(nb, rcnt); scpy(st, "Found: ", 23);
                          { int l = 7, j = 0; while (nb[j]) st[l++] = nb[j++]; scpy(st + l, " matches", 10); } }
                    }
                    return;
                }
            }
        }
    }
}

static void open_match(void) {
    if (!rcnt) return;
    if (r_drv[sel] == 1) {
        /* Copy U:/ match into clipboard & open in EDIT or FILES */
        host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "FILES", 6));
    } else if (r_drv[sel] >= 2) {
        host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DOCS", 5));
    } else {
        host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "FILES", 6));
    }
}

void main(void) {
    scpy(st, "Search SD/U/H/S + grep", 23);
    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;
        poll_net();
        if (k) {
            if (k == 13) run_search();
            else if (k == UOS_KEY_UP && sel) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < rcnt) sel++;
            else if ((k == 8 || k == 127) && qlen) q[--qlen] = 0;
            else if (k >= 32 && k <= 126 && qlen < 16) { q[qlen++] = (char)k; q[qlen] = 0; }
        }
        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 30) {
                if (mx >= 114 && mx < 146) run_search();
                else if (mx >= 146) open_match();
            } else if (my >= 34 && my < 96) {
                int vi = scr + (my - 36) / 10;
                if (vi >= 0 && vi < rcnt) { if (vi == sel) open_match(); else sel = (unsigned char)vi; }
            }
        }
        if (scr > sel) scr = sel;
        if (sel >= scr + 6) scr = (unsigned char)(sel - 5);
        dw_begin();
        dw_rect(6, 17, 174, 14, 3);
        dw_bevel(8, 18, 104, 12, 1, 0);
        dw_text(10, 21, qlen ? q : "search query...", qlen ? 0 : 2);
        dw_btn(114, 18, 32, 12, "Find", 1);
        dw_btn(148, 18, 30, 12, "Open", 0);
        dw_bevel(6, 34, 174, 65, 1, 0);
        for (r = 0; r < 6 && scr + r < rcnt; r++) {
            int vi = scr + r, ry = 36 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(10, ry, r_txt + vi * 26, is_s ? 1 : 0);
        }
        if (!rcnt) dw_text(12, 54, "Type text & click Find", 2);
        dw_text(8, 102, st, 3);
        dw_text(8, 112, "SD:/ U:/ H:/ S:/ Grep", 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
