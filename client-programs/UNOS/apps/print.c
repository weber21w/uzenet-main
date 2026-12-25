/*
 * UNOS Network & PDF Print Manager (PRINT.UAP, kind=5, compiled w/ vmcc)
 * Zero ESP8266 firmware flash cost! Supports:
 *   1. [Web]   PDF 1.4 -> H:/PRINT/*.PDF + live https://uzenet.us/print/ Bridge
 *              (auto-opens OS Print Dialog for AirPrint/Wi-Fi/USB/CUPS + LAN bridge)
 *   2. [Net]   Direct JetDirect 9100 / IPP 631 (RAW / PCL / PS / PDF / IPP)
 *   3. [Queue] Browse H:/PRINT/*.PDF spool queue & jump to DOCS.UAP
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

static void do_print(void) {
    int n, off, k;
    char hdr[28], ch[44];
    if (mode == 2) return;
    n = load_src();
    if (n <= 0) { scpy(st, "Empty source!", 24); return; }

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
    if (mode == 1) {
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
                    if (rx[0] == 1 && rxl >= 2) {
                        int k; cnt = rx[1]; if (cnt > MAX_F) cnt = MAX_F;
                        sel = 0; scr = 0;
                        for (k = 0; k < cnt && 2 + k * 14 + 14 <= rxl; k++)
                            scpy(nm(k), (const char *)(rx + 2 + k * 14), 12);
                        scpy(st, cnt ? "H:/PRINT/*.PDF Ready" : "No PDFs printed yet", 24);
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
    scpy(addr_s, "printer.lan:9100", 21); alen = 16;
    scpy(pair_s, "uzenet.us/print/", 21);
    scpy(st, "Select doc & click Prt!", 24);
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
                if (mx < 38) { mode = 0; scan_u(); scpy(st, "Web Bridge + PDF", 24); }
                else if (mx < 70) { mode = 1; scan_u(); scpy(st, "JetDirect 9100 / IPP", 24); }
                else if (mx < 102) { mode = 2; scpy(st, "Loading H:/PRINT/...", 24); p_send("L\n"); }
                else if (mx < 138) do_print();
                else host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DOCS", 5));
            } else if (mode == 1 && my >= 32 && my < 45) {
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
        dw_btn(6,   17, 30, 12, "Web",  mode == 0);
        dw_btn(38,  17, 30, 12, "Net",  mode == 1);
        dw_btn(70,  17, 30, 12, "Que",  mode == 2);
        dw_btn(102, 17, 36, 12, "Prt!", 1);
        dw_btn(140, 17, 40, 12, "Docs", 0);

        if (mode == 1) {
            static const char * const fl[5] = { "RAW", "PCL", "PS", "PDF", "IPP" };
            dw_bevel(6, 32, 130, 13, edit_a ? 1 : 2, 0);
            dw_text(9, 35, alen ? addr_s : "host:port", 0);
            dw_btn(138, 32, 42, 13, fl[fmt % 5], 0);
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
        dw_text(8, 113, mode == 1 ? "JetDirect 9100 / IPP 631" : "H:/PRINT + uzenet.us/print", 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
