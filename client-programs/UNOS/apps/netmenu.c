/*
 * UNOS Network Menu & Account Manager (NETMENU.UAP, kind=5, compiled w/ vmcc)
 * Live ESP8266/UzeNet Connection Status, Online Users, Ping RTT, NTP Clock Sync,
 * GUI UzeNet Account Login/Logout (unlocks H:/ RW across all UNOS apps!),
 * H:/ Cloud Quota Bar, and 1-click shortcuts to Live, Net Diag, VNC, & Web!
 */
#include "unos_app.h"

static unsigned char rx[48];
static char user[15], status_txt[24], in_u[15], in_p[15];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, logged, online_cnt, login_m, fld, ulen, plen;
static unsigned short used_kb, quot_kb, ping_ms, ping_t0, ping_wait;

static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 26) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[10]; fmt_int(nb, v); scat(d, nb); }
static int u16(const unsigned char *p) { return (int)p[0] | ((int)p[1] << 8); }

static void nm_send(const char *s) {
    int p;
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "netmenu", 8)); nopen = 1; }
    p = scpy((char *)input.buf, s, 44);
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, p);
}

static void do_login(void) {
    char cmd[36]; int p = 0;
    if (!ulen || !plen) return;
    cmd[p++] = 'L'; cmd[p++] = ' ';
    p += scpy(cmd + p, in_u, 14);
    cmd[p++] = '|';
    p += scpy(cmd + p, in_p, 14);
    cmd[p++] = '\n'; cmd[p] = 0;
    login_m = 0; scpy(status_txt, "Authenticating...", 22);
    nm_send(cmd);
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
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 46) rxw = 46; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 22) {
                        logged = rx[1]; online_cnt = rx[2];
                        used_kb = (unsigned short)u16(rx + 4);
                        quot_kb = (unsigned short)u16(rx + 6);
                        scpy(user, (const char *)(rx + 8), 14);
                        scpy(status_txt, logged ? "H:/ Cloud RW Active" : "Guest (S:/ RO only)", 22);
                    } else if (rx[0] == 2 && rxl >= 22) {
                        scpy(status_txt, (const char *)(rx + 2), 22);
                        if (rx[1]) nm_send("S\n");
                    } else if (rx[0] == 3) {
                        host_io(MBOX_SYSINFO, 0, 0, 12);
                        { int dt = u16(input.buf + 4) - (int)ping_t0; if (dt < 1) dt = 1; ping_ms = (unsigned short)(dt * 17); }
                        ping_wait = 0;
                        status_txt[0] = 0; scat(status_txt, "Hub PONG: "); scati(status_txt, (int)ping_ms); scat(status_txt, " ms");
                    }
                    return;
                }
            }
        }
    }
}

static void chain(const char *app) { host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, app, 10)); }

void main(void) {
    scpy(user, "Guest", 14);
    scpy(status_txt, "Querying UzeNet Hub...", 22);
    nm_send("S\n");

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1];
        int rpkts, rconn, rur, fw;
        char ln[28], stars[15];

        poll_net();

        if (k && login_m) {
            if (k == 27) login_m = 0;
            else if (k == 9) fld ^= 1;
            else if (k == 13) { if (!fld) fld = 1; else do_login(); }
            else if (k == 8 || k == 127) {
                if (!fld && ulen) in_u[--ulen] = 0;
                else if (fld && plen) in_p[--plen] = 0;
            } else if (k >= 33 && k <= 126) {
                if (!fld && ulen < 13) { in_u[ulen++] = (char)k; in_u[ulen] = 0; }
                else if (fld && plen < 13) { in_p[plen++] = (char)k; in_p[plen] = 0; }
            }
        }

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (login_m) {
                if (my >= 17 && my < 29 && mx >= 140) login_m = 0;
                else if (my >= 42 && my < 54) fld = 0;
                else if (my >= 67 && my < 79) fld = 1;
                else if (my >= 86 && my < 99 && mx < 70) do_login();
            } else {
                if (my >= 17 && my < 29) {
                    if (mx >= 140) nm_send("S\n");
                    else if (mx >= 96) {
                        if (logged) nm_send("O\n");
                        else { login_m = 1; fld = 0; ulen = 0; plen = 0; in_u[0] = 0; in_p[0] = 0; }
                    }
                } else if (my >= 88 && my < 101) {
                    if (mx < 48) {
                        host_io(MBOX_SYSINFO, 0, 0, 12); ping_t0 = (unsigned short)u16(input.buf + 4);
                        ping_wait = 1; nm_send("P\n");
                    } else if (mx < 94) {
                        input.buf[0] = 127; host_io(MBOX_BL6_PREF, 1, 7, 1);
                        scpy(status_txt, "NTP Clock Synced!", 22);
                    } else if (mx < 138) chain("NETDIAG");
                    else chain("LIVE");
                } else if (my >= 103 && my < 116) {
                    if (mx < 58) chain("VNC");
                    else if (mx < 118) chain("WEB");
                    else chain("CHAT");
                }
            }
        }

        host_io(MBOX_SYSINFO, 0, 0, 12);
        rpkts = u16(input.buf + 6);
        rconn = input.buf[8];
        rur   = input.buf[9];

        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        if (login_m) {
            int i;
            dw_text(8, 20, "UzeNet Login", 1);
            dw_btn(142, 17, 36, 12, "Back", 0);
            dw_text(8, 33, "Username:", 0);
            dw_bevel(8, 42, 168, 12, !fld ? 1 : 2, 0);
            dw_text(11, 45, ulen ? in_u : "type username", ulen ? 0 : 2);
            dw_text(8, 58, "Password (Tab=next):", 0);
            dw_bevel(8, 67, 168, 12, fld ? 1 : 2, 0);
            for (i = 0; i < plen; i++) stars[i] = '*'; stars[plen] = 0;
            dw_text(11, 70, plen ? stars : "type password", plen ? 0 : 2);
            dw_btn(8, 86, 56, 13, "Sign In", 1);
            dw_text(8, 108, "Unlocks H:/ RW in all apps", 3);
        } else {
            dw_text(8, 20, "Network Menu", 1);
            dw_btn(96,  17, 42, 12, logged ? "Logut" : "Login", !logged);
            dw_btn(140, 17, 38, 12, "Refr", 0);

            ln[0] = 0; scat(ln, "Hub: "); scat(ln, rconn ? "ONLINE" : "STANDBY");
            scat(ln, "  On:"); scati(ln, (int)online_cnt);
            dw_text(8, 34, ln, rconn ? 3 : 0);

            ln[0] = 0; scat(ln, "UMX Pkts:"); scati(ln, rpkts);
            scat(ln, " Ur:"); scati(ln, rur);
            dw_text(8, 44, ln, 0);

            ln[0] = 0; scat(ln, "Acct: "); scat(ln, user);
            dw_text(8, 55, ln, 3);

            /* H:/ Cloud Quota Bar */
            dw_bevel(8, 65, 168, 9, 1, 0);
            if (logged && quot_kb) {
                fw = ((int)used_kb * 166) / (int)quot_kb;
                if (fw > 166) fw = 166;
                if (fw > 0) dw_rect(9, 66, fw, 7, 3);
            }
            dw_text(8, 76, status_txt, 0);

            dw_btn(6,   88, 40, 12, "Ping", 0);
            dw_btn(48,  88, 44, 12, "Sync", 0);
            dw_btn(94,  88, 42, 12, "Diag", 0);
            dw_btn(138, 88, 42, 12, "Live", 0);

            dw_btn(6,   104, 54, 12, "VNC/RA", 0);
            dw_btn(62,  104, 56, 12, "Web",    0);
            dw_btn(120, 104, 60, 12, "Chat",   0);
        }
        dl_flush();
        input.status = APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0);
        __yield();
    }
}
