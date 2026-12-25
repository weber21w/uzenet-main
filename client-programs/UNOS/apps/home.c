/*
 * UNOS Home Assistant Smart Home Dashboard (HOME.UAP, kind=5, compiled w/ vmcc)
 * Controls real Home Assistant entities via REST API (+ H:/HOMEASSIST.JSON)
 * or Interactive Demo House mode out of the box!
 */
#include "unos_app.h"

static unsigned char rx[200];
static char names[7][15];
static char vals[7][9];
static unsigned char kinds[7];
static unsigned char ison[7];
static char status_txt[21];
static char cfg_url[48];
static char cfg_tok[80];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo, inflight;
static unsigned char opened, pdiv, ecnt, demo_mode, cfg_mode, cfg_fld;
static unsigned char ulen, tlen;

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static int hit(int mx, int my, int x, int y, int w, int h) {
    return (mx >= x && mx < x + w && my >= y && my < y + h);
}

static void ha_open(void) {
    const char *s = "homeassist";
    int i;
    for (i = 0; i < 10; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 10);
}

static void ha_send(const char *line) {
    int n = 0, i = 0, k;
    while (line[n]) n++;
    rx_st = 1; rx_len = 0; inflight = 1;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)line[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static int ha_poll(void) {
    int t, i;
    for (t = 0; t < 16; t++) {
        int n = host_io(MBOX_NET_RECV, 64, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 1) { if (b == 0xFE) rx_st = 2; }
            else if (rx_st == 2) rx_st = (b == 0xCA) ? 3 : 1;
            else if (rx_st == 3) { rx_lo = b; rx_st = 4; }
            else if (rx_st == 4) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                if (rx_want > 198) rx_want = 198;
                rx_len = 0;
                if (!rx_want) { rx_st = 0; inflight = 0; return 1; }
                rx_st = 5;
            } else if (rx_st == 5) {
                if (rx_len < 198) rx[rx_len] = b;
                if (++rx_len >= rx_want) { rx_st = 0; inflight = 0; return 1; }
            }
        }
    }
    return 0;
}

static void handle_pkt(void) {
    int i;
    if (rx_len < 23 || rx[0] != 1) return;
    ecnt = rx[1];
    if (ecnt > 7) ecnt = 7;
    demo_mode = rx[2];
    scpy(status_txt, (const char *)(rx + 3), 20);
    for (i = 0; i < ecnt; i++) {
        int off = 23 + i * 24;
        if (off + 24 <= rx_len) {
            kinds[i] = rx[off];
            ison[i] = rx[off + 1];
            scpy(names[i], (const char *)(rx + off + 2), 14);
            scpy(vals[i], (const char *)(rx + off + 16), 8);
        }
    }
}

static void send_idx_op(char op, int idx) {
    char cmd[6];
    cmd[0] = op; cmd[1] = ' '; cmd[2] = (char)('0' + idx); cmd[3] = '\n'; cmd[4] = 0;
    ha_send(cmd);
}

static void send_cfg(void) {
    char cmd[136];
    int p = 0, i;
    if (!ulen || !tlen) return;
    cmd[p++] = 'C'; cmd[p++] = ' ';
    for (i = 0; i < ulen && p < 52; i++) cmd[p++] = cfg_url[i];
    cmd[p++] = '|';
    for (i = 0; i < tlen && p < 132; i++) cmd[p++] = cfg_tok[i];
    cmd[p++] = '\n'; cmd[p] = 0;
    cfg_mode = 0;
    scpy(status_txt, "Connecting HA...", 20);
    ha_send(cmd);
}

static void render_dash(void) {
    int i;
    dw_begin();
    dw_rect(6, 17, 174, 13, 3);
    dw_text(8, 20, "Home Auto", 1);
    dw_btn(70,  17, 32, 12, "Refr", 0);
    dw_btn(104, 17, 38, 12, demo_mode ? "Demo" : "Live", !demo_mode);
    dw_btn(144, 17, 34, 12, "Cfg",  0);

    for (i = 0; i < ecnt; i++) {
        int ry = 32 + i * 11;
        dw_bevel(6, ry, 174, 10, 2, 1);
        dw_text(9, ry + 2, names[i], 0);
        if (kinds[i] == 2) {
            dw_btn(108, ry, 14, 10, "-", 0);
            dw_text(124, ry + 2, vals[i], 0);
            dw_btn(164, ry, 14, 10, "+", 0);
        } else if (kinds[i] == 1) {
            dw_bevel(124, ry + 1, 52, 8, ison[i] ? 3 : 1, !ison[i]);
            dw_text(128, ry + 2, vals[i], ison[i] ? 1 : 0);
        } else {
            dw_text(128, ry + 2, vals[i], 3);
        }
    }
    dw_text(8, 111, status_txt, 0);
    dl_flush();
}

static void render_cfg(void) {
    char udisp[26], tdisp[26];
    int us = (ulen > 23) ? (ulen - 23) : 0;
    int ts = (tlen > 23) ? (tlen - 23) : 0;
    scpy(udisp, cfg_url + us, 24);
    scpy(tdisp, cfg_tok + ts, 24);

    dw_begin();
    dw_rect(6, 17, 174, 13, 3);
    dw_text(8, 20, "HA Server Setup", 1);
    dw_btn(142, 17, 36, 12, "Back", 0);

    dw_text(8, 34, "URL (e.g. http://ip:8123):", 0);
    dw_bevel(8, 43, 170, 12, cfg_fld == 0 ? 1 : 2, 0);
    dw_text(11, 46, ulen ? udisp : "http://...", ulen ? 0 : 2);

    dw_text(8, 59, "Bearer Token (Tab=field):", 0);
    dw_bevel(8, 68, 170, 12, cfg_fld == 1 ? 1 : 2, 0);
    dw_text(11, 71, tlen ? tdisp : "Long-Lived Token", tlen ? 0 : 2);

    dw_btn(8, 86, 56, 13, "Connect", 0);
    dw_text(70, 89, "Or H:/HOMEASSIST", 3);
    dw_text(8, 108, ".JSON for long JWT tokens", 0);
    dl_flush();
}

void main(void) {
    opened = 0; pdiv = 0; ecnt = 0; demo_mode = 1; cfg_mode = 0; cfg_fld = 0;
    ulen = 0; tlen = 0; inflight = 0; rx_st = 0; rx_len = 0;
    cfg_url[0] = 0; cfg_tok[0] = 0;
    scpy(status_txt, "Loading Home Auto...", 20);
    ha_open();

    for (;;) {
        unsigned char k = input.key;
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int i;

        if (ha_poll()) handle_pkt();

        if (!inflight && !opened && g_io_aux) {
            opened = 1;
            ha_send("L\n");
        }

        if (fl & 8) {
            if (++pdiv >= 40) {
                pdiv = 0;
                if (!opened) { ha_open(); opened = 1; ha_send("L\n"); }
                else if (!inflight && !cfg_mode) ha_send("L\n");
            }
        }

        if (k && cfg_mode) {
            if (k == 27) {
                cfg_mode = 0;
            } else if (k == 9) {
                cfg_fld ^= 1;
            } else if (k == 13 || k == 10) {
                if (cfg_fld == 0) cfg_fld = 1;
                else send_cfg();
            } else if (k == 8 || k == 127) {
                if (cfg_fld == 0 && ulen > 0) cfg_url[--ulen] = 0;
                else if (cfg_fld == 1 && tlen > 0) cfg_tok[--tlen] = 0;
            } else if (k >= 32 && k <= 126) {
                if (cfg_fld == 0 && ulen < 46) { cfg_url[ulen++] = (char)k; cfg_url[ulen] = 0; }
                else if (cfg_fld == 1 && tlen < 78) { cfg_tok[tlen++] = (char)k; cfg_tok[tlen] = 0; }
            }
        }

        if ((fl & 4) && (mb & 1)) {
            if (!cfg_mode) {
                if (hit(mx, my, 70, 17, 32, 12)) ha_send("R\n");
                else if (hit(mx, my, 104, 17, 38, 12)) ha_send("M\n");
                else if (hit(mx, my, 144, 17, 34, 12)) cfg_mode = 1;
                else {
                    for (i = 0; i < ecnt; i++) {
                        int ry = 32 + i * 11;
                        if (hit(mx, my, 6, ry, 174, 10)) {
                            if (kinds[i] == 2) {
                                if (mx < 130) send_idx_op('D', i);
                                else send_idx_op('U', i);
                            } else if (kinds[i] == 1) {
                                send_idx_op('T', i);
                            }
                            break;
                        }
                    }
                }
            } else {
                if (hit(mx, my, 142, 17, 36, 12)) cfg_mode = 0;
                else if (hit(mx, my, 8, 43, 170, 12)) cfg_fld = 0;
                else if (hit(mx, my, 8, 68, 170, 12)) cfg_fld = 1;
                else if (hit(mx, my, 8, 86, 56, 13)) send_cfg();
            }
        }

        if (cfg_mode) render_cfg();
        else render_dash();

        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
