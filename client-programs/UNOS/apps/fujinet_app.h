/*
 * fujinet_app.h — Shared FujiNet Stream 4 Binary Client Helpers for UNOS kind=5 apps
 */
#ifndef FUJINET_APP_H
#define FUJINET_APP_H

#include "unos_app.h"

static unsigned char rx[258], rx_tmp[258];
static short rx_len, rx_pos, rx_want;
static unsigned char rx_st, rx_lo, inflight, rs;

static int rng(void) { rs = (unsigned char)(rs * 73 + 41); return (int)rs; }

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void scat(char *d, const char *s) {
    int i = 0, j = 0;
    while (d[i]) i++;
    while (s[j] && i < 72) d[i++] = s[j++];
    d[i] = 0;
}

static void fn_open(const char *svc) {
    int n = 0, i;
    while (svc[n]) n++;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)svc[i];
    host_io(MBOX_NET_OPEN, 0, 0, n);
}

static void fn_send(const char *line) {
    int n = 0, i = 0, k;
    while (line[n]) n++;
    rx_st = 1; rx_pos = 0; inflight = 1;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)line[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

/* Returns 1 when a complete 0xFE 0xCA framed packet has arrived in rx[0..rx_len-1].
 * Keeps previous complete packet visible in rx[] while polling (zero UI flicker). */
static int fn_poll(void) {
    int t, i;
    for (t = 0; t < 12; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 1) { if (b == 0xFE) rx_st = 2; }
            else if (rx_st == 2) rx_st = (b == 0xCA) ? 3 : 1;
            else if (rx_st == 3) { rx_lo = b; rx_st = 4; }
            else if (rx_st == 4) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                if (rx_want > 256) rx_want = 256;
                rx_pos = 0;
                if (!rx_want) { rx_len = 0; rx_st = 0; inflight = 0; return 1; }
                rx_st = 5;
            } else if (rx_st == 5) {
                rx_tmp[rx_pos] = b;
                if (++rx_pos >= rx_want) {
                    for (t = 0; t < rx_want; t++) rx[t] = rx_tmp[t];
                    rx_len = rx_want; rx_st = 0; inflight = 0;
                    return 1;
                }
            }
        }
    }
    return 0;
}

static int hit(int mx, int my, int x, int y, int w, int h) {
    return (mx >= x && mx < x + w && my >= y && my < y + h);
}

#endif
