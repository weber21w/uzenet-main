/*
 * UNOS Virtual Print-to-PDF Spooler (PRINT.UAP, kind=5, compiled w/ vmcc)
 * Prints any U:/ file or the System Clipboard to a genuine Adobe PDF 1.4
 * file in H:/PRINT/<NAME>.PDF via "print" backend, viewable in DOCS.UAP!
 */
#include "unos_app.h"

#define MAX_F 10
static char fn[MAX_F * 13];
static unsigned char rx[220];
static char buf_txt[360], st[25];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, tab, cnt, sel, scr;

static char *nm(int i) { return fn + i * 13; }
static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }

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

static void do_print(void) {
    int n = 0, off, k;
    char hdr[28], ch[44];
    if (!cnt || tab) return;
    if (sel == 0) {
        n = host_io(MBOX_CLIP, 0, 0, 48);
        for (k = 0; k < n; k++) buf_txt[k] = (char)input.buf[k];
    } else {
        n = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, nm(sel), 12));
        if (n > 340) n = 340;
        for (off = 0; off < n; off += 48) {
            int c = (n - off > 48) ? 48 : (n - off);
            host_io(MBOX_FILE_READ, c, off, 0);
            for (k = 0; k < c; k++) buf_txt[off + k] = (char)input.buf[k];
        }
    }
    if (n <= 0) { scpy(st, "Empty source!", 24); return; }
    buf_txt[n] = 0;
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "print", 6)); nopen = 1; }
    /* Begin print job: B <name>\n */
    hdr[0] = 'B'; hdr[1] = ' '; scpy(hdr + 2, sel == 0 ? "CLIPBOARD" : nm(sel), 12);
    { int l = 0; while (hdr[l]) l++; hdr[l++] = '\n'; hdr[l] = 0; }
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, hdr, 24));
    /* Stream text lines in 34-byte chunks: D <sanitized>\n */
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
    /* End & render PDF: E\n */
    scpy(st, "Rendering PDF...", 24);
    p_send("E\n");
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
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 218) rxw = 218; rxl = 0; rxs = 5; }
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
                        input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
                        host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, st, 19));
                    }
                    return;
                }
            }
        }
    }
}

void main(void) {
    scpy(st, "Print U:/ or Clip -> PDF", 24);
    scan_u();
    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;
        poll_net();
        if (k) {
            if (k == UOS_KEY_UP && sel) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < cnt) sel++;
            else if (k == 13) do_print();
        }
        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 46) { tab = 0; scan_u(); scpy(st, "Select source to print", 24); }
                else if (mx < 94) { tab = 1; scpy(st, "Loading H:/PRINT/...", 24); p_send("L\n"); }
                else if (mx < 138) do_print();
                else host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "DOCS", 5));
            } else if (my >= 33 && my < 96) {
                int vi = scr + (my - 35) / 10;
                if (vi >= 0 && vi < cnt) sel = (unsigned char)vi;
            }
        }
        if (scr > sel) scr = sel;
        if (sel >= scr + 6) scr = (unsigned char)(sel - 5);
        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 38, 12, "Src",   !tab);
        dw_btn(46,  17, 46, 12, "Queue", tab);
        dw_btn(94,  17, 42, 12, "PrtPDF", 1);
        dw_btn(138, 17, 42, 12, "Docs",  0);
        dw_bevel(6, 33, 174, 65, 1, 0);
        for (r = 0; r < 6 && scr + r < cnt; r++) {
            int vi = scr + r, ry = 35 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(12, ry, nm(vi), is_s ? 1 : 0);
        }
        dw_text(8, 102, st, 3);
        dw_text(8, 112, "Saves to H:/PRINT/*.PDF", 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
