/*
 * UNOS Personal Notes & Contacts Suite (NOTES.UAP, kind=5, compiled w/ vmcc)
 * Synced to H:/NOTES.JSON via "notes" backend (NotesSession) with 1-click
 * [Mail] -> UzeMail and [Call] -> UzeNet Phone Dialer integration!
 */
#include "unos_app.h"

#define MAX_IT 8

static unsigned char rx[280];
static char items[MAX_IT * 25];
static char in_txt[26], st[24];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, tab, cnt, sel, add_m, in_len;

static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 42) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[8]; fmt_int(nb, v); scat(d, nb); }

static void n_send(const char *s) {
    int p;
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "notes", 6)); nopen = 1; }
    p = scpy((char *)input.buf, s, 44);
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, p);
}

static void req_list(void) { n_send(tab ? "L C\n" : "L N\n"); }

static void chain(const char *app) {
    host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, app, 9));
}

static void poll_net(void) {
    int t, i;
    if (!inf) return;
    for (t = 0; t < 12; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0); if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rxs == 1) rxs = (b == 0xFE) ? 2 : 1;
            else if (rxs == 2) rxs = (b == 0xCA) ? 3 : 1;
            else if (rxs == 3) { rlo = b; rxs = 4; }
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 278) rxw = 278; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 24) {
                        int k; cnt = rx[1]; if (cnt > MAX_IT) cnt = MAX_IT;
                        scpy(st, (const char *)(rx + 2), 22);
                        for (k = 0; k < cnt; k++) {
                            int o = 24 + k * 25;
                            if (o + 25 > rxl) break;
                            scpy(items + k * 25, (const char *)(rx + o), 24);
                        }
                        if (sel >= cnt && cnt) sel = (unsigned char)(cnt - 1);
                    }
                    return;
                }
            }
        }
    }
}

void main(void) {
    scpy(st, "Syncing H:/ Notes...", 23);
    req_list();

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;

        poll_net();

        if (k) {
            if (add_m) {
                if (k == 27) add_m = 0;
                else if (k == 13 && in_len) {
                    char cmd[44];
                    cmd[0] = 'A'; cmd[1] = ' '; cmd[2] = tab ? 'C' : 'N'; cmd[3] = ' '; cmd[4] = 0;
                    scat(cmd, in_txt); scat(cmd, "\n");
                    add_m = 0; n_send(cmd);
                    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
                } else if ((k == 8 || k == 127) && in_len) {
                    in_txt[--in_len] = 0;
                } else if (k >= 32 && k <= 126 && in_len < 24) {
                    in_txt[in_len++] = (char)k; in_txt[in_len] = 0;
                }
            } else {
                if (k == UOS_KEY_UP && sel) sel--;
                else if (k == UOS_KEY_DOWN && sel + 1 < cnt) sel++;
                else if (k == 'n' || k == 'N') { add_m = 1; in_len = 0; in_txt[0] = 0; }
            }
        }

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 46) { tab = 0; add_m = 0; sel = 0; req_list(); }
                else if (mx < 94) { tab = 1; add_m = 0; sel = 0; req_list(); }
                else if (mx < 136) { add_m = 1; in_len = 0; in_txt[0] = 0; }
                else if (cnt && !add_m) {
                    char cmd[16]; cmd[0] = 'D'; cmd[1] = ' '; cmd[2] = tab ? 'C' : 'N'; cmd[3] = ' '; cmd[4] = 0;
                    scati(cmd, sel); scat(cmd, "\n"); n_send(cmd);
                }
            } else if (add_m && my >= 74 && my < 88 && mx < 70 && in_len) {
                char cmd[44];
                cmd[0] = 'A'; cmd[1] = ' '; cmd[2] = tab ? 'C' : 'N'; cmd[3] = ' '; cmd[4] = 0;
                scat(cmd, in_txt); scat(cmd, "\n");
                add_m = 0; n_send(cmd);
            } else if (!add_m && my >= 33 && my < 96) {
                int vi = (my - 35) / 10;
                if (vi >= 0 && vi < cnt) sel = (unsigned char)vi;
            } else if (!add_m && my >= 106 && my < 119) {
                if (mx < 60) chain("UZEMAIL");
                else if (mx < 120) chain("PHONE");
                else chain("NETMENU");
            }
        }

        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 38, 12, "Notes", !tab);
        dw_btn(46,  17, 46, 12, "Cont",  tab);
        dw_btn(94,  17, 40, 12, "+Add",  add_m);
        dw_btn(136, 17, 42, 12, "Del",   0);

        if (add_m) {
            dw_bevel(6, 33, 174, 64, 1, 0);
            dw_text(10, 38, tab ? "Name:Handle/Ext:" : "New Note text:", 3);
            dw_bevel(10, 50, 166, 14, 1, 0);
            dw_text(13, 53, in_len ? in_txt : "type & press Enter", in_len ? 0 : 2);
            dw_btn(10, 72, 54, 13, "Save", 1);
            dw_text(70, 75, "Esc=cancel", 0);
        } else {
            dw_bevel(6, 33, 174, 64, 1, 0);
            for (r = 0; r < cnt && r < 6; r++) {
                int ry = 35 + r * 10;
                if (r == sel) dw_rect(8, ry - 1, 170, 10, 3);
                dw_text(10, ry, items + r * 25, r == sel ? 1 : 0);
            }
            if (!cnt) dw_text(12, 46, "Empty - click [+Add]", 2);
            dw_text(8, 98, st, 3);
            dw_btn(6,   107, 54, 12, "Mail", 0);
            dw_btn(62,  107, 56, 12, "Call", 0);
            dw_btn(120, 107, 60, 12, "Sync", 0);
        }
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
