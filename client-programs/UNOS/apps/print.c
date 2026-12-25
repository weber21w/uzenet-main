/*
 * UNOS Universal Network, LAN & PDF Print Manager (PRINT.UAP, kind=5, vmcc)
 * Zero ATmega644 flash cost & zero per-driver ESP8266 flash cost!
 *   1. [Web]  PDF 1.4 -> H:/PRINT/*.PDF + live https://uzenet.us/print/ Bridge
 *   2. [LAN]  Direct Home-LAN TCP 9100 via universal COPROC_VM_SYS_NET (0x0A)
 *             Pure-VM drivers: RAW (CRLF+FF), HP PCL, PostScript Level 2 + probe
 *   3. [Net]  Cloud JetDirect 9100 / IPP 631 (RAW / PCL / PS / PDF / IPP)
 *   4. [Que]  Browse H:/PRINT/*.PDF spool queue & open in DOCS.UAP
 */
#include "unos_app.h"

#define MAX_F 8
static char fn[MAX_F * 13];
static unsigned char rx[220];
#define buf_txt ((char *)rx)
static char addr_s[22], lan_s[22], st[26], pair_s[22], ip_s[24];
static const char * const FNM[5] = { "RAW", "PCL", "PS", "PDF", "IPP" };
static const char DEF_LAN[] = "192.168.1.50:9100";
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, mode, fmt, lfmt, cnt, sel, scr, alen, llen, edit_a, lan_init;

static char *nm(int i) { return fn + i * 13; }
static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static int scat(char *d, const char *s, int cap) { int i = 0, j = 0; while (d[i] && i < cap) i++; while (s[j] && i < cap) d[i++] = s[j++]; d[i] = 0; return i; }

static void notify(const char *msg) {
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, msg, 19));
}

static int add_u(char *d, int p, int v) {
    if (v >= 100) d[p++] = (char)('0' + v / 100);
    if (v >= 10)  d[p++] = (char)('0' + (v / 10) % 10);
    d[p++] = (char)('0' + v % 10);
    d[p] = 0;
    return p;
}

static int parse_ip(const char *s, unsigned int *oip, int *opt) {
    int i = 0, oct = 0, v = 0, g = 0, pt = 9100;
    unsigned int ip = 0;
    while (s[i] && s[i] != ':') {
        char c = s[i++];
        if (c >= '0' && c <= '9') { v = v * 10 + (c - '0'); g = 1; if (v > 255) return 0; }
        else if (c == '.' && g && oct < 3) { ip |= (unsigned int)v << (oct++ * 8); v = 0; g = 0; }
        else return 0;
    }
    if (!g || oct != 3) return 0;
    *oip = ip | ((unsigned int)v << 24);
    if (s[i] == ':') {
        pt = 0; i++;
        if (!s[i]) return 0;
        while (s[i]) {
            if (s[i] < '0' || s[i] > '9') return 0;
            pt = pt * 10 + (s[i++] - '0');
            if (pt > 65535) return 0;
        }
        if (!pt) pt = 9100;
    }
    *opt = pt;
    return 1;
}

static void probe_lan(void) {
    int r = __net_io(4, 0, 0, 0), p = 0, k;
    unsigned int u = (unsigned int)r;
    if (r == -38) { scpy(ip_s, "Need ESP FW B25", 23); return; }
    if (!r)       { scpy(ip_s, "LAN: offline/emu", 23); return; }
    p = scpy(ip_s, "LAN:", 23);
    for (k = 0; k < 4; k++) {
        if (k) ip_s[p++] = '.';
        p = add_u(ip_s, p, (int)((u >> (k * 8)) & 255u));
    }
    if (!lan_init) {
        lan_init = 1; p = 0;
        for (k = 0; k < 3; k++) { p = add_u(lan_s, p, (int)((u >> (k * 8)) & 255u)); lan_s[p++] = '.'; }
        lan_s[p] = 0;
        llen = (unsigned char)scat(lan_s, "50:9100", 21);
    }
}

static int ltx(const char *p, int n) {
    int o = 0;
    while (o < n) { int r = __net_io(1, p + o, n - o, 0); if (r <= 0) return -1; o += r; }
    return 0;
}
static int ltxs(const char *s) { int n = 0; while (s[n]) n++; return ltx(s, n); }

static int lan_open(int tmo) {
    unsigned int ip = 0; int port = 9100, r;
    if (!parse_ip(lan_s, &ip, &port)) { scpy(st, "Bad IP:port", 25); return -1; }
    r = __net_io(0, (int)ip, port, tmo);
    if (r == -38) { scpy(st, "Old FW -> use Web", 25); return -1; }
    if (r < 0)    { scpy(st, "LAN unreachable", 25); return -1; }
    return 0;
}

static void do_lan_print(int n) {
    int i = 0, err = 0;
    char ln[96];
    if (lan_open(2500) < 0) return;

    if (lfmt == 1) {
        /* Pure-VM HP PCL driver */
        if (ltxs("\x1b" "E\x1b&k2G") < 0 || ltx(buf_txt, n) < 0 || ltxs("\x0c\x1b" "E") < 0) err = 1;
    } else if (lfmt == 0) {
        /* Pure-VM RAW text driver (CRLF + Form Feed) */
        while (i < n && !err) {
            int p = 0;
            while (i < n && p < 90) {
                char c = buf_txt[i++];
                if (c == '\r') continue;
                if (c == '\n') { ln[p++] = '\r'; ln[p++] = '\n'; break; }
                ln[p++] = (c >= 32 && c <= 126) ? c : ' ';
            }
            if (p && ltx(ln, p) < 0) err = 1;
        }
        if (!err && ltx("\r\n\x0c", 3) < 0) err = 1;
    } else {
        /* Pure-VM PostScript Level 2 driver (Courier 10pt, multi-page) */
        int y = 740;
        if (ltxs("%!PS-Adobe-3.0\n/Courier findfont 10 scalefont setfont\n") < 0) err = 1;
        while (i < n && !err) {
            int p = scpy(ln, "54 ", 90), col = 0;
            p = add_u(ln, p, y);
            p = scat(ln, " moveto (", 90);
            while (i < n && col < 70 && p < 84) {
                char c = buf_txt[i++];
                if (c == '\r') continue;
                if (c == '\n') break;
                if (c == '(' || c == ')' || c == '\\') ln[p++] = '\\';
                ln[p++] = (c >= 32 && c <= 126) ? c : ' ';
                col++;
            }
            ln[p] = 0;
            p = scat(ln, ") show\n", 95);
            if (ltx(ln, p) < 0) { err = 1; break; }
            y -= 12;
            if (y < 48 && i < n) { if (ltxs("showpage\n") < 0) err = 1; y = 740; }
        }
        if (!err && ltxs("showpage\n%%EOF\n") < 0) err = 1;
    }
    __net_io(3, 0, 0, 0);
    scpy(st, err ? "LAN send interrupted!" : "Direct LAN Print Sent!", 25);
    if (!err) notify("LAN Print Sent!");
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

static int load_src(void) {
    int n = 0, off, k;
    if (!cnt) return 0;
    if (sel == 0) {
        n = host_io(MBOX_CLIP, 0, 0, 48);
        for (k = 0; k < n; k++) buf_txt[k] = (char)input.buf[k];
    } else {
        n = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, nm(sel), 12));
        if (n > 210) n = 210;
        for (off = 0; off < n; off += 48) {
            int c = (n - off > 48) ? 48 : (n - off);
            host_io(MBOX_FILE_READ, c, off, 0);
            for (k = 0; k < c; k++) buf_txt[off + k] = (char)input.buf[k];
        }
    }
    buf_txt[n] = 0;
    return n;
}

static void do_print(void) {
    int n, off, k;
    char hdr[28], ch[44];
    if (mode == 3) return;
    n = load_src();
    if (n <= 0) { scpy(st, "Empty source!", 25); return; }
    if (mode == 1) { do_lan_print(n); return; }

    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "print", 6)); nopen = 1; }
    scpy(hdr, "B ", 24); scat(hdr, sel == 0 ? "CLIPBOARD" : nm(sel), 20); scat(hdr, "\n", 24);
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
        char nc[44];
        if (!alen) { scpy(st, "Enter host:port", 25); return; }
        scpy(nc, "N ", 42); scat(nc, addr_s, 42); scat(nc, " ", 42); scat(nc, FNM[fmt % 5], 42); scat(nc, "\n", 42);
        scpy(st, "Sending Net job..", 25);
        p_send(nc);
    } else {
        scpy(st, "Spooling /print/..", 25);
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
                    if (rx[0] == 1 && rxl >= 2) {
                        int k; cnt = rx[1]; if (cnt > MAX_F) cnt = MAX_F;
                        sel = 0; scr = 0;
                        for (k = 0; k < cnt && 2 + k * 14 + 14 <= rxl; k++)
                            scpy(nm(k), (const char *)(rx + 2 + k * 14), 12);
                        scpy(st, cnt ? "H:/PRINT/*.PDF Ready" : "No PDFs printed yet", 25);
                    } else if (rx[0] == 2 && rxl >= 22) {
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
    llen = (unsigned char)scpy(lan_s, DEF_LAN, 21);
    alen = (unsigned char)scpy(addr_s, "printer.lan:9100", 21);
    scpy(pair_s, "uzenet.us/print/", 21);
    scpy(ip_s, "Direct LAN TCP 9100", 23);
    scpy(st, "Pick doc & click Prt!", 25);
    scan_u();
    p_send("C\n");

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2], r;
        poll_net();

        if (k) {
            if (edit_a) {
                char *es = (mode == 1) ? lan_s : addr_s;
                unsigned char *el = (mode == 1) ? &llen : &alen;
                if (k == 13 || k == 27) edit_a = 0;
                else if ((k == 8 || k == 127) && *el) es[--(*el)] = 0;
                else if (k >= 33 && k <= 126 && *el < 20) { es[(*el)++] = (char)k; es[*el] = 0; }
            } else {
                if (k == UOS_KEY_UP && sel) sel--;
                else if (k == UOS_KEY_DOWN && sel + 1 < cnt) sel++;
                else if (k == 13) do_print();
            }
        }

        if ((input.flags & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                edit_a = 0;
                if (mx < 34)       { mode = 0; scan_u(); scpy(st, "Web Bridge + PDF", 25); }
                else if (mx < 62)  { mode = 1; scan_u(); probe_lan(); scpy(st, "Pure-VM Direct LAN 9100", 25); }
                else if (mx < 90)  { mode = 2; scan_u(); scpy(st, "Cloud JetDirect / IPP", 25); }
                else if (mx < 118) { mode = 3; scpy(st, "Loading H:/PRINT/...", 25); p_send("L\n"); }
                else if (mx < 149) do_print();
                else host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DOCS", 5));
            } else if (mode == 1 && my >= 32 && my < 45) {
                if (mx < 120) edit_a = 1;
                else if (mx < 151) { edit_a = 0; lfmt = (unsigned char)((lfmt + 1) % 3); }
                else {
                    edit_a = 0; probe_lan();
                    if (lan_open(1500) == 0) { __net_io(3, 0, 0, 0); scpy(st, "LAN Printer Reachable!", 25); notify("LAN Printer OK!"); }
                }
            } else if (mode == 2 && my >= 32 && my < 45) {
                if (mx < 138) edit_a = 1;
                else { edit_a = 0; fmt = (unsigned char)((fmt + 1) % 5); }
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
        dw_btn(6,   17, 27, 12, "Web",  mode == 0);
        dw_btn(34,  17, 27, 12, "LAN",  mode == 1);
        dw_btn(62,  17, 27, 12, "Net",  mode == 2);
        dw_btn(90,  17, 27, 12, "Que",  mode == 3);
        dw_btn(118, 17, 30, 12, "Prt!", 1);
        dw_btn(149, 17, 31, 12, "Doc",  0);

        if (mode == 1) {
            dw_bevel(6, 32, 112, 13, edit_a ? 1 : 2, 0);
            dw_text(8, 35, llen ? lan_s : DEF_LAN, 0);
            dw_btn(120, 32, 29, 13, FNM[lfmt % 3], 0);
            dw_btn(151, 32, 29, 13, "Tst", 0);
        } else if (mode == 2) {
            dw_bevel(6, 32, 130, 13, edit_a ? 1 : 2, 0);
            dw_text(9, 35, alen ? addr_s : "host:port", 0);
            dw_btn(138, 32, 42, 13, FNM[fmt % 5], 0);
        } else {
            dw_text(8, 34, "/print/ ", 3);
            dw_text(56, 34, pair_s, 0);
        }

        dw_bevel(6, 47, 174, 53, 1, 0);
        for (r = 0; r < 5 && scr + r < cnt; r++) {
            int vi = scr + r, ry = 49 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(12, ry, nm(vi), is_s ? 1 : 0);
        }
        dw_text(8, 103, st, 3);
        dw_text(8, 113, mode == 1 ? ip_s : (mode == 2 ? "JetDirect 9100 / IPP 631" : "H:/PRINT + uzenet.us/print"), 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
