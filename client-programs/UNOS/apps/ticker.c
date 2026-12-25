/* UNOS Live Stock & Crypto Ticker + Sparkline Charts (TICKER.UAP, kind=5)
 * Real-time Yahoo Finance / Coinbase quotes + 32-point sparkline charts (1D/5D/1M).
 * Guests can customize symbols for their session; registered users save to H:/.unos_ticker.json! */
#include "unos_app.h"

#define MAX_SYMS 6
static unsigned char tab;      /* 0=Watchlist, 1=Chart */
static unsigned char editing;  /* 1=typing new symbol */
static unsigned char range_id; /* 0=1D, 1=5D, 2=1M */
static int nsyms, sel;
static char syms[MAX_SYMS][10];
static char rows[MAX_SYMS][28];
static char ch_hdr[28];
static char ch_sub[28];
static unsigned char pts[32];  /* normalized 0..40 sparkline Y values */
static int npts;
static char sym_in[12];
static int sym_len;
static char rx_line[96];
static int rx_pos;

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void tk_open(void) {
    const char *s = "ticker";
    int i;
    for (i = 0; i < 6; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 6);
}

static void tk_send(const char *s) {
    int n = 0, i = 0, k;
    while (s[n]) n++;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)s[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void req_chart(int idx) {
    char cmd[22];
    int p = 0, i = 0;
    if (idx < 0 || idx >= nsyms) return;
    sel = idx;
    tab = 1;
    npts = 0;
    scpy(ch_hdr, "Loading chart...", 26);
    ch_sub[0] = 0;
    cmd[p++] = 'C'; cmd[p++] = ' ';
    cmd[p++] = (range_id == 0) ? '1' : ((range_id == 1) ? '5' : 'M');
    cmd[p++] = ' ';
    while (syms[idx][i] && p < 19) cmd[p++] = syms[idx][i++];
    cmd[p++] = '\n'; cmd[p] = 0;
    tk_send(cmd);
}

static void parse_line(void) {
    rx_line[rx_pos] = 0;
    if (rx_pos < 2) return;
    if (rx_line[0] == 'Q' && rx_line[1] >= '0' && rx_line[1] < '0' + MAX_SYMS) {
        int idx = rx_line[1] - '0';
        int i = 2, k = 0;
        while (rx_line[i] && rx_line[i] != '|' && k < 9) syms[idx][k++] = rx_line[i++];
        syms[idx][k] = 0;
        if (rx_line[i] == '|') i++;
        scpy(rows[idx], rx_line + i, 27);
        if (idx + 1 > nsyms) nsyms = idx + 1;
    } else if (rx_line[0] == 'N' && rx_line[1] >= '0' && rx_line[1] <= '6') {
        nsyms = rx_line[1] - '0';
        if (sel >= nsyms && nsyms > 0) sel = nsyms - 1;
    } else if (rx_line[0] == 'H') {
        scpy(ch_hdr, rx_line + 1, 27);
    } else if (rx_line[0] == 'B') {
        scpy(ch_sub, rx_line + 1, 27);
    } else if (rx_line[0] == 'S') {
        int i = 1;
        npts = 0;
        while (rx_line[i] && npts < 32) {
            int v = (int)rx_line[i] - 35; /* encoded as chr(35 + y0..40) */
            if (v < 0) v = 0;
            if (v > 40) v = 40;
            pts[npts++] = (unsigned char)v;
            i++;
        }
    }
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 10; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (b == '\n') { parse_line(); rx_pos = 0; }
            else if (b != '\r' && rx_pos < 94) rx_line[rx_pos++] = (char)b;
        }
    }
}

static void render(void) {
    int i;
    char ibuf[16];
    dw_begin();

    dw_btn(6,   17, 50, 12, "Quotes", tab == 0 && !editing);
    dw_btn(58,  17, 44, 12, "Chart",  tab == 1 && !editing);
    dw_btn(104, 17, 36, 12, "+Add",   editing);
    dw_btn(142, 17, 38, 12, "Refr",   0);

    if (editing) {
        dw_bevel(6, 34, 174, 34, 2, 1);
        dw_text(10, 37, "Add Stock or Crypto Ticker:", 0);
        dw_bevel(10, 49, 130, 13, 1, 0);
        for (i = 0; i < sym_len && i < 10; i++) ibuf[i] = sym_in[i];
        ibuf[i] = '_'; ibuf[i + 1] = 0;
        dw_text(13, 52, ibuf, 0);
        dw_btn(144, 49, 32, 13, "Add", 1);
        dw_text(10, 75, "Ex: AAPL, NVDA, SPY, DOGE-USD", 3);
        dw_text(10, 87, "BTC-USD, ETH-USD, SOL-USD", 3);
        dl_flush();
        return;
    }

    if (tab == 0) {
        for (i = 0; i < nsyms && i < MAX_SYMS; i++) {
            int y = 33 + i * 12;
            int hi = (i == sel);
            dw_rect(6, y, 174, 11, hi ? 3 : ((i & 1) ? 2 : 1));
            dw_text(9, y + 2, rows[i][0] ? rows[i] : syms[i], hi ? 1 : 0);
        }
        if (!nsyms) dw_text(10, 50, "Fetching live market data...", 3);
        dw_btn(6,   108, 60, 12, "Chart", 1);
        dw_btn(69,  108, 42, 12, "Del",   0);
        dw_text(115, 110, "Click row", 3);
    } else {
        dw_text(8, 32, ch_hdr[0] ? ch_hdr : "Market Chart", 0);
        dw_text(8, 42, ch_sub, 3);
        dw_bevel(8, 53, 166, 46, 1, 0);
        /* Horizontal mid grid line */
        dw_line(10, 76, 171, 76, 2);
        if (npts >= 2) {
            for (i = 0; i < npts - 1; i++) {
                int x0 = 12 + (i * 156) / (npts - 1);
                int x1 = 12 + ((i + 1) * 156) / (npts - 1);
                int y0 = 96 - (int)pts[i];
                int y1 = 96 - (int)pts[i + 1];
                dw_line(x0, y0, x1, y1, 3);
                dw_line(x0, y0 + 1, x1, y1 + 1, 0);
            }
        } else {
            dw_text(38, 72, "Loading sparkline...", 3);
        }
        dw_btn(8,   104, 34, 13, "1D", range_id == 0);
        dw_btn(45,  104, 34, 13, "5D", range_id == 1);
        dw_btn(82,  104, 34, 13, "1M", range_id == 2);
        dw_btn(122, 104, 54, 13, "List", 0);
    }
    dl_flush();
}

int main(void) {
    tab = 0; editing = 0; range_id = 1; nsyms = 0; sel = 0; npts = 0; sym_len = 0; rx_pos = 0;
    ch_hdr[0] = 0; ch_sub[0] = 0; sym_in[0] = 0;
    tk_open();
    tk_send("L\n");

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        poll_net();
        if (k) {
            if (editing) {
                if (k == UOS_KEY_ESC) editing = 0;
                else if (k == UOS_KEY_ENTER) {
                    editing = 0;
                    if (sym_len > 0) {
                        char cmd[18]; int p = 0, i = 0;
                        cmd[p++] = 'A'; cmd[p++] = ' ';
                        while (sym_in[i] && p < 15) cmd[p++] = sym_in[i++];
                        cmd[p++] = '\n'; cmd[p] = 0;
                        tk_send(cmd);
                        sym_len = 0; sym_in[0] = 0;
                    }
                } else if (k == UOS_KEY_BKSP) {
                    if (sym_len > 0) sym_in[--sym_len] = 0;
                } else if (k >= 33 && k < 127 && sym_len < 10) {
                    char c = (char)k;
                    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
                    sym_in[sym_len++] = c; sym_in[sym_len] = 0;
                }
            } else {
                if (k == UOS_KEY_UP && sel > 0) sel--;
                else if (k == UOS_KEY_DOWN && sel + 1 < nsyms) sel++;
                else if (k == UOS_KEY_ENTER && tab == 0) req_chart(sel);
                else if (k == 'r' || k == 'R') tk_send("L\n");
                else if (k == 'a' || k == 'A') { editing = 1; sym_len = 0; sym_in[0] = 0; }
                else if (k == UOS_KEY_ESC && tab == 1) tab = 0;
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 57) { editing = 0; tab = 0; }
                else if (mx < 103) { editing = 0; req_chart(sel); }
                else if (mx < 141) { editing = (unsigned char)!editing; }
                else { editing = 0; tk_send("L\n"); }
            } else if (editing && my >= 49 && my < 62 && mx >= 142) {
                editing = 0;
                if (sym_len > 0) {
                    char cmd[18]; int p = 0, i = 0;
                    cmd[p++] = 'A'; cmd[p++] = ' ';
                    while (sym_in[i] && p < 15) cmd[p++] = sym_in[i++];
                    cmd[p++] = '\n'; cmd[p] = 0;
                    tk_send(cmd);
                    sym_len = 0; sym_in[0] = 0;
                }
            } else if (!editing && tab == 0) {
                if (my >= 33 && my < 33 + nsyms * 12) {
                    int row = (my - 33) / 12;
                    if (row == sel) req_chart(row);
                    else sel = row;
                } else if (my >= 108 && my < 120) {
                    if (mx < 68) req_chart(sel);
                    else if (mx < 112 && sel < nsyms) {
                        char cmd[18]; int p = 0, i = 0;
                        cmd[p++] = 'X'; cmd[p++] = ' ';
                        while (syms[sel][i] && p < 15) cmd[p++] = syms[sel][i++];
                        cmd[p++] = '\n'; cmd[p] = 0;
                        tk_send(cmd);
                    }
                }
            } else if (!editing && tab == 1 && my >= 104 && my < 117) {
                if (mx < 44) { range_id = 0; req_chart(sel); }
                else if (mx < 81) { range_id = 1; req_chart(sel); }
                else if (mx < 118) { range_id = 2; req_chart(sel); }
                else tab = 0;
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
