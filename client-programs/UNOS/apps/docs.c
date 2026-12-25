/*
 * UNOS Markdown & PDF Document Viewer (DOCS.UAP, kind=5, compiled w/ vmcc)
 * Connects to "docs" server backend (DocsSession) to browse & read .MD, .PDF,
 * and .TXT documents from S:/, H:/, and built-in UNOS manuals with paginated
 * headings, lists, and [+] Maximize full-screen reading view!
 */
#include "unos_app.h"

#define MAX_D 8
#define MAX_L 11

static unsigned char rx[420];
static char dnames[MAX_D * 15];
static char lines[MAX_L * 32];
static unsigned char lcol[MAX_L];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, mode, dcnt, dsel, lcnt, page, pages;
static char title_b[22], st[24];

static int is_max(void) { return (input.win_x == 0 && input.win_y == 0); }
static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 23) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[8]; fmt_int(nb, v); scat(d, nb); }

static void d_send(const char *s) {
    int p;
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "docs", 5)); nopen = 1; }
    p = scpy((char *)input.buf, s, 44);
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, p);
}

static void req_page(int idx, int pg) {
    char cmd[20];
    cmd[0] = 'R'; cmd[1] = ' '; cmd[2] = 0;
    scati(cmd, idx); scat(cmd, " "); scati(cmd, pg); scat(cmd, "\n");
    d_send(cmd);
}

static void poll_net(void) {
    int t, i;
    if (!inf) return;
    for (t = 0; t < 16; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0); if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rxs == 1) rxs = (b == 0xFE) ? 2 : 1;
            else if (rxs == 2) rxs = (b == 0xCA) ? 3 : 1;
            else if (rxs == 3) { rlo = b; rxs = 4; }
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 418) rxw = 418; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 2) {
                        int k; dcnt = rx[1]; if (dcnt > MAX_D) dcnt = MAX_D;
                        for (k = 0; k < dcnt; k++) {
                            int o = 2 + k * 14;
                            if (o + 14 > rxl) break;
                            scpy(dnames + k * 15, (const char *)(rx + o), 14);
                        }
                        mode = 0; scpy(st, "Select MD/PDF to read", 23);
                    } else if (rx[0] == 2 && rxl >= 24) {
                        int k;
                        page = rx[1]; pages = rx[2]; lcnt = rx[3]; if (lcnt > MAX_L) lcnt = MAX_L;
                        scpy(title_b, (const char *)(rx + 4), 20);
                        for (k = 0; k < lcnt; k++) {
                            int o = 24 + k * 33;
                            if (o + 33 > rxl) break;
                            lcol[k] = rx[o];
                            scpy(lines + k * 32, (const char *)(rx + o + 1), 31);
                        }
                        mode = 1;
                        st[0] = 0; scat(st, "Pg "); scati(st, (int)page + 1); scat(st, "/"); scati(st, (int)pages);
                    }
                    return;
                }
            }
        }
    }
}

void main(void) {
    scpy(st, "Loading Docs & PDFs...", 23);
    d_send("L\n");

    for (;;) {
        unsigned char k = input.key;
        int full = is_max();
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;

        poll_net();

        if (k) {
            if (!mode) {
                if (k == UOS_KEY_UP && dsel) dsel--;
                else if (k == UOS_KEY_DOWN && dsel + 1 < dcnt) dsel++;
                else if (k == 13 && dcnt) req_page(dsel, 0);
            } else {
                if ((k == UOS_KEY_LEFT || k == UOS_KEY_UP) && page > 0) req_page(dsel, page - 1);
                else if ((k == UOS_KEY_RIGHT || k == UOS_KEY_DOWN || k == ' ') && page + 1 < pages) req_page(dsel, page + 1);
                else if (k == 27) mode = 0;
            }
        }

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 42) { mode = 0; d_send("L\n"); }
                else if (mode && mx < 86 && page > 0) req_page(dsel, page - 1);
                else if (mode && mx < 130 && page + 1 < pages) req_page(dsel, page + 1);
                else if (!mode && dcnt && mx < 90) req_page(dsel, 0);
            } else if (!mode && my >= 33 && my < 110) {
                int vi = (my - 35) / 10;
                if (vi >= 0 && vi < dcnt) {
                    if (vi == dsel) req_page(dsel, 0);
                    else dsel = (unsigned char)vi;
                }
            }
        }

        g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
        if (full) { fb_clip(4, 16, 280, 180); dw_rect(4, 16, 280, 180, 1); dw_rect(6, 17, 276, 13, 3); }
        else      { fb_clip(g_wx + 4, g_wy + 16, 178, 108); dw_rect(4, 16, 178, 108, 1); dw_rect(6, 17, 174, 13, 3); }

        dw_btn(6, 17, 34, 12, "List", !mode);
        if (mode) {
            dw_btn(42, 17, 40, 12, "<Prv", 0);
            dw_btn(84, 17, 40, 12, "Nxt>", 0);
            dw_text(128, 20, st, 1);
            dw_bevel(6, 32, full ? 276 : 174, full ? 158 : 88, 1, 0);
            dw_text(10, 35, title_b, 3);
            for (r = 0; r < lcnt && r < (full ? MAX_L : 8); r++) {
                dw_text(10, 46 + r * (full ? 12 : 9), lines + r * 32, (int)lcol[r]);
            }
        } else {
            dw_btn(42, 17, 44, 12, "Open", 1);
            dw_text(90, 20, "MD / PDF Reader", 1);
            dw_bevel(6, 32, full ? 276 : 174, full ? 142 : 74, 1, 0);
            for (r = 0; r < dcnt; r++) {
                int ry = 35 + r * 10;
                if (r == dsel) dw_rect(8, ry - 1, full ? 272 : 170, 10, 3);
                dw_text(12, ry, dnames + r * 15, r == dsel ? 1 : 0);
            }
            dw_text(8, full ? 178 : 110, st, 3);
        }
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
