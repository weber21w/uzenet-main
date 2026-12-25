/*
 * UNOS Universal Network & PDF Print Manager (PRINT.UAP v2, kind=5, vmcc)
 * Supports ALL 3 print paths from one unified window:
 *   1. [Web]  PDF 1.4 -> H:/PRINT/*.PDF + live https://uzenet.us/print/ Bridge
 *             (auto-opens OS Print Dialog for AirPrint/Wi-Fi/USB/CUPS + LAN bridge)
 *   2. [LAN]  Direct Home-LAN TCP 9100 straight from ESP8266 Wi-Fi (Zero PC/Cloud!)
 *             Supports TXT+FF, HP PCL, and PostScript Level 2 + [Test] probe!
 *   3. [Net]  Cloud Direct JetDirect 9100 / IPP 631 (PDF / PS / PCL / RAW / IPP)
 */
#include "unos_app.h"

#define MAX_F 8
static char fn[MAX_F * 13];
static unsigned char rx[160];
static char buf_txt[340], addr_s[22], st[25], pair_s[22];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, mode, fmt, cnt, sel, scr, alen, edit_a;

static char *nm(int i) { return fn + i * 13; }
static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 42) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[8]; fmt_int(nb, v); scat(d, nb); }

static void notify(const char *msg) {
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, msg, 19));
}

static void p_send(const char *s) {
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "print", 6)); nopen = 1; }
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, s, 44));
}

static void scan_u(void) {
    int i; cnt = 0; sel = 0; scr = 0;
    scpy(nm(cnt++), "[Clipboard]", 12);
    for (i = 0; i < 48 && cnt < MAX_F; i++) {
        host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
        if (!input.buf[0] || !input.buf[13]) continue;
        scpy(nm(cnt++), (const char *)input.buf, 12);
    }
}

static int parse_ip_port(const char *s, unsigned char ip[4], int *port) {
    int oct = 0, v = 0, has = 0, i = 0;
    *port = 9100;
    for (; s[i]; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') { v = v * 10 + (c - '0'); has = 1; }
        else if (c == '.' && oct < 3 && has) { ip[oct++] = (unsigned char)v; v = 0; has = 0; }
        else if (c == ':' && oct == 3 && has) {
            ip[3] = (unsigned char)v; v = 0; has = 0; oct = 4;
        }
    }
    if (oct == 3 && has) { ip[3] = (unsigned char)v; return 1; }
    if (oct == 4 && has) { *port = v; return 1; }
    return 0;
}

static int lan_io(int op, int flags, const unsigned char ip[4], int port, const unsigned char *data, int dlen) {
    int k;
    input.buf[0] = (unsigned char)op;
    input.buf[1] = (unsigned char)flags;
    input.buf[2] = (unsigned char)(port & 255);
    input.buf[3] = (unsigned char)((port >> 8) & 255);
    for (k = 0; k < 4; k++) input.buf[4 + k] = ip[k];
    for (k = 0; k < dlen && k < 38; k++) input.buf[8 + k] = data[k];
    return host_io(MBOX_BL6_PREF, 1, 24, 8 + dlen);
}

static int load_src(void) {
    int n = 0, off, k;
    if (!cnt) return 0;
    if (sel == 0) {
        n = host_io(MBOX_CLIP, 0, 0, 48);
        for (k = 0; k < n; k++) buf_txt[k] = (char)input.buf[k];
    } else {
        n = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, nm(sel), 12));
        if (n > 320) n = 320;
        for (off = 0; off < n; off += 48) {
            int c = (n - off > 48) ? 48 : (n - off);
            host_io(MBOX_FILE_READ, c, off, 0);
            for (k = 0; k < c; k++) buf_txt[off + k] = (char)input.buf[k];
        }
    }
    buf_txt[n] = 0;
    return n;
}

static void do_lan_probe(void) {
    unsigned char ip[4]; int port, r;
    if (!parse_ip_port(addr_s, ip, &port)) { ip[0]=0;ip[1]=0;ip[2]=0;ip[3]=0; }
    r = lan_io(3, 0, ip, port, 0, 0);
    if (r < 8) { scpy(st, "Update ESP FW or use Web", 24); return; }
    if (input.buf[0] == 0) {
        st[0] = 0;
        if (ip[0]) scat(st, "LAN OK! My:");
        else scat(st, "WiFi IP:");
        scati(st, input.buf[4]); scat(st, "."); scati(st, input.buf[5]);
        scat(st, "."); scati(st, input.buf[6]); scat(st, "."); scati(st, input.buf[7]);
    } else if (input.buf[0] == 1) scpy(st, "ESP WiFi not connected", 24);
    else scpy(st, "Printer unreachable", 24);
}

static void do_print(void) {
    int n = load_src(), off, k;
    char hdr[28], ch[44];
    if (n <= 0) { scpy(st, "Empty source!", 24); return; }

    /* Mode 1: Direct Home-LAN TCP 9100 straight from ESP8266 */
    if (mode == 1) {
        unsigned char ip[4]; int port, fl, r;
        if (!parse_ip_port(addr_s, ip, &port)) { scpy(st, "Enter IP e.g. 192.168.1.5", 24); return; }
        fl = (fmt == 1) ? 2 : ((fmt == 2) ? 4 : 1); /* 0=TXT+FF, 1=PCL, 2=PS */
        r = lan_io(0, fl, ip, port, 0, 0);
        if (r < 8) { scpy(st, "Update ESP FW / Use Web", 24); return; }
        if (input.buf[0] != 0) { scpy(st, "LAN Connect Failed", 24); return; }
        for (off = 0; off < n; off += 36) {
            int c = (n - off > 36) ? 36 : (n - off);
            r = lan_io(1, fl, ip, port, (const unsigned char *)(buf_txt + off), c);
            if (r < 8 || input.buf[0] != 0) { lan_io(2, fl, ip, port, 0, 0); scpy(st, "LAN Send Failed", 24); return; }
        }
        lan_io(2, fl, ip, port, 0, 0);
        scpy(st, "LAN Print Sent OK!", 24);
        notify("Printed on LAN 9100!");
        return;
    }

    /* Mode 0 (Web/PDF) & Mode 2 (Cloud Net 9100/IPP) */
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "print", 6)); nopen = 1; }
    hdr[0] = 'B'; hdr[1] = ' '; scpy(hdr + 2, sel == 0 ? "CLIPBOARD" : nm(sel), 12);
    { int l = 0; while (hdr[l]) l++; hdr[l++] = '\n'; hdr[l] = 0; }
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, hdr, 24));
    for (off = 0; off < n; off += 34) {
        int p = 2, c = (n - off > 34) ? 34 : (n - off);
        ch[0] = 'D'; ch[1] = ' ';
        for (k = 0; k < c; k++) {
            unsigned char b = (unsigned char)buf_txt[off + k];
            ch[p++] = (b == '\n' || b == '\r') ? '~' : ((b >= 32 && b <= 125) ? (char)b : ' ');
        }
        ch[p++] = '\n'; ch[p] = 0;
        host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, ch, 42));
    }
    if (mode == 2) {
        static const char * const fnm[5] = { "RAW", "PCL", "PS", "PDF", "IPP" };
        char nc[44];
        if (!alen) { scpy(st, "Enter host:port first", 24); return; }
        nc[0] = 'N'; nc[1] = ' '; nc[2] = 0;
        scat(nc, addr_s); scat(nc, " "); scat(nc, fnm[fmt % 5]); scat(nc, "\n");
        scpy(st, "Sending to Net Printer..", 24);
        p_send(nc);
    } else {
        scpy(st, "Spooling PDF + /print/..", 24);
        p_send("E\n");
    }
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
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 158) rxw = 158; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 2 && rxl >= 22) {
                        scpy(st, (const char *)(rx + 2), 20);
                        notify(st);
                    } else if (rx[0] == 3 && rxl >= 22) {
                        scpy(pair_s, (const char *)(rx + 2), 20);
                    }
                    return;
                }
            }
        }
    }
}

void main(void) {
    scpy(addr_s, "192.168.1.50:9100", 21); alen = 17;
    scpy(pair_s, "uzenet.us/print/", 21);
    scpy(st, "Select doc & Print!", 24);
    scan_u();
    p_send("C\n");

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;
        poll_net();

        if (k) {
            if (edit_a) {
                if (k == 13 || k == 27) edit_a = 0;
                else if ((k == 8 || k == 127) && alen) addr_s[--alen] = 0;
                else if (k >= 33 && k <= 126 && alen < 20) { addr_s[alen++] = (char)k; addr_s[alen] = 0; }
            } else {
                if (k == UOS_KEY_UP && sel) sel--;
                else if (k == UOS_KEY_DOWN && sel + 1 < cnt) sel++;
                else if (k == 13) do_print();
            }
        }

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                edit_a = 0;
                if (mx < 38) mode = 0;
                else if (mx < 70) { mode = 1; if (fmt > 2) fmt = 0; }
                else if (mx < 102) mode = 2;
                else if (mx < 138) do_print();
                else if (mode == 1) do_lan_probe();
                else host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DOCS", 5));
            } else if (mode >= 1 && my >= 32 && my < 45) {
                if (mx < 138) edit_a = 1;
                else { edit_a = 0; fmt = (unsigned char)((fmt + 1) % (mode == 1 ? 3 : 5)); }
            } else if (my >= 47 && my < 98) {
                int vi = scr + (my - 49) / 10;
                edit_a = 0;
                if (vi >= 0 && vi < cnt) sel = (unsigned char)vi;
            }
        }

        if (scr > sel) scr = sel;
        if (sel >= scr + 5) scr = (unsigned char)(sel - 4);
        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 30, 12, "Web",  mode == 0);
        dw_btn(38,  17, 30, 12, "LAN",  mode == 1);
        dw_btn(70,  17, 30, 12, "Net",  mode == 2);
        dw_btn(102, 17, 36, 12, "Prt!", 1);
        dw_btn(140, 17, 40, 12, mode == 1 ? "Test" : "Docs", 0);

        if (mode == 0) {
            dw_text(8, 34, "/print/ ", 3);
            dw_text(56, 34, pair_s, 0);
        } else {
            static const char * const fl[5] = { "TXT", "PCL", "PS", "PDF", "IPP" };
            dw_bevel(6, 32, 130, 13, edit_a ? 1 : 2, 0);
            dw_text(9, 35, alen ? addr_s : "ip:port", 0);
            dw_btn(138, 32, 42, 13, fl[fmt % 5], 0);
        }

        dw_bevel(6, 47, 174, 53, 1, 0);
        for (r = 0; r < 5 && scr + r < cnt; r++) {
            int vi = scr + r, ry = 49 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(12, ry, nm(vi), is_s ? 1 : 0);
        }
        dw_text(8, 103, st, 3);
        dw_text(8, 113, mode == 1 ? "Direct ESP8266 WiFi->9100" : (mode == 2 ? "Cloud JetDirect/IPP" : "H:/PRINT + uzenet.us/print"), 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
