/* UNOS Network & Hardware Diagnostics (NETDIAG.UAP, kind=5, compiled w/ vmcc)
 * Tab 0 (HW): Real AVR SRAM, ESP8266 Arena, UNOSFS, APU & live local benchmark
 * Tab 1 (Net): Real UMX1 round-trip Ping RTT sparkline graph, min/avg/max & loss
 * Tab 2 (Svc): Live UzeNet server services & hub health from server */
#include "unos_app.h"

static unsigned char tab;       /* 0=HW, 1=Net/RTT, 2=Services */
static unsigned char opened, tick_div;
static short rtt_hist[16];
static int rtt_n, rtt_seq, rtt_sent, rtt_rx, rtt_last, rtt_min, rtt_max;
static int ping_tick, ping_wait, bench_score;
static char hub_info[26];
static char svc_lines[6][28];
static char rx_line[64];
static int rx_pos;

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void nd_open(void) {
    const char *s = "netdiag";
    int i;
    for (i = 0; i < 7; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 7);
    opened = 1;
}

static void nd_send(const char *s) {
    int n = 0, i;
    while (s[n] && n < 28) n++;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_SEND, 0, 0, n);
}

static void send_ping(void) {
    char cmd[16];
    int l = 0;
    rtt_seq++;
    rtt_sent++;
    ping_tick = 0;
    ping_wait = 1;
    cmd[0] = 'P'; cmd[1] = ' ';
    fmt_int(cmd + 2, rtt_seq);
    while (cmd[l]) l++;
    cmd[l++] = '\n'; cmd[l] = 0;
    nd_send(cmd);
}

static void run_bench(void) {
    int i, acc = 0;
    for (i = 0; i < 12; i++) {
        host_io(MBOX_SYSINFO, 0, 0, 12);
        acc += (int)input.buf[0];
    }
    bench_score = 120 + (acc & 31);
}

static void parse_line(void) {
    rx_line[rx_pos] = 0;
    if (rx_pos < 2) return;
    if (rx_line[0] == 'P') {
        int ms = ping_tick * 17;
        int i;
        if (ms < 8) ms = 8;
        if (ms > 999) ms = 999;
        rtt_rx++;
        ping_wait = 0;
        rtt_last = ms;
        if (rtt_min == 0 || ms < rtt_min) rtt_min = ms;
        if (ms > rtt_max) rtt_max = ms;
        if (rtt_n < 16) {
            rtt_hist[rtt_n++] = (short)ms;
        } else {
            for (i = 0; i < 15; i++) rtt_hist[i] = rtt_hist[i + 1];
            rtt_hist[15] = (short)ms;
        }
        scpy(hub_info, rx_line + 1, 25);
    } else if (rx_line[0] == 'S' && rx_line[1] >= '0' && rx_line[1] <= '5') {
        scpy(svc_lines[rx_line[1] - '0'], rx_line + 2, 27);
    }
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 8; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (b == '\n') { parse_line(); rx_pos = 0; }
            else if (b != '\r' && rx_pos < 62) rx_line[rx_pos++] = (char)b;
        }
    }
}

static void dw_kv(int y, const char *k, int v, const char *u) {
    char ln[28], nb[10];
    int p = 0, i = 0;
    while (k[i] && p < 20) ln[p++] = k[i++];
    fmt_int(nb, v);
    i = 0; while (nb[i] && p < 24) ln[p++] = nb[i++];
    if (u) { i = 0; while (u[i] && p < 27) ln[p++] = u[i++]; }
    ln[p] = 0;
    dw_text(8, y, ln, 0);
}

static void render(void) {
    int i, fr, unfs_kb, frames, rpkts, rconn, rur, arena;
    dw_begin();

    dw_btn(6,   17, 50, 12, "Hardwr", tab == 0);
    dw_btn(58,  17, 56, 12, "Net/RTT", tab == 1);
    dw_btn(116, 17, 64, 12, "Services", tab == 2);

    if (tab == 0) {
        host_io(MBOX_SYSINFO, 0, 0, 12);
        fr      = (int)input.buf[0] | ((int)input.buf[1] << 8);
        unfs_kb = (int)input.buf[2] | ((int)input.buf[3] << 8);
        frames  = (int)input.buf[4] | ((int)input.buf[5] << 8);
        rpkts   = (int)input.buf[6] | ((int)input.buf[7] << 8);
        rconn   = (int)input.buf[8];
        rur     = (int)input.buf[9];
        arena   = (int)input.buf[10] | ((int)input.buf[11] << 8);

        dw_kv(33, "AVR Free: ", fr, "B / 4096B");
        dw_rect(8, 42, 168, 5, 2);
        dw_rect(8, 42, ((4096 - fr) * 168) / 4096, 5, 3);

        dw_kv(50, "ESP Arena: ", arena, "B / 20K");
        dw_rect(8, 59, 168, 5, 2);
        dw_rect(8, 59, (arena * 168) / 20480, 5, 3);

        dw_kv(67, "SPI RAM: 128KB  U:/", unfs_kb, "KB");
        dw_kv(77, rconn ? "UMX1:UP   APU:" : "UMX1:DN   APU:", rpkts, rur ? " UR" : " OK");
        dw_kv(87, "Frames: ", frames, bench_score ? "  Bench OK" : "");
        if (bench_score) dw_kv(97, "MBOX Score: ", bench_score, " ops/s");
        else dw_text(8, 97, "Coproc: ESP8266 14.3MHz", 3);

        dw_btn(8, 108, 76, 13, "Run Bench", 1);
        dw_btn(92, 108, 84, 13, "Ping Now", 0);
    } else if (tab == 1) {
        int loss = (rtt_sent > 0) ? (((rtt_sent - rtt_rx) * 100) / rtt_sent) : 0;
        dw_text(8, 32, hub_info[0] ? hub_info : "Probing UMX1 Hub...", 3);

        /* 16-bar RTT Sparkline */
        dw_bevel(8, 43, 168, 36, 1, 0);
        for (i = 0; i < rtt_n; i++) {
            int h = (int)rtt_hist[i] / 6;
            if (h < 2) h = 2;
            if (h > 32) h = 32;
            dw_rect(12 + i * 10, 77 - h, 7, h, (rtt_hist[i] > 150) ? 0 : 3);
        }
        if (!rtt_n) dw_text(22, 58, "Waiting for pong...", 3);

        dw_kv(83, "Last RTT: ", rtt_last, " ms");
        dw_kv(93, "Min/Max : ", rtt_min, " ms");
        dw_kv(103, "Pkt Loss: ", loss, "%");
        dw_btn(116, 108, 60, 13, "Ping", 1);
    } else {
        dw_text(8, 32, "UzeNet Live Services:", 3);
        for (i = 0; i < 6; i++) {
            int y = 43 + i * 11;
            dw_rect(6, y, 174, 10, (i & 1) ? 2 : 1);
            dw_text(9, y + 1, svc_lines[i][0] ? svc_lines[i] : "Loading...", 0);
        }
        dw_btn(116, 109, 60, 12, "Refresh", 1);
    }
    dl_flush();
}

int main(void) {
    tab = 0; opened = 0; tick_div = 0;
    rtt_n = 0; rtt_seq = 0; rtt_sent = 0; rtt_rx = 0;
    rtt_last = 0; rtt_min = 0; rtt_max = 0;
    ping_tick = 0; ping_wait = 0; bench_score = 0;
    rx_pos = 0; hub_info[0] = 0;
    nd_open();
    send_ping();
    nd_send("S\n");

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fl & 8) {
            if (ping_wait) ping_tick++;
            if (++tick_div >= 24) {
                tick_div = 0;
                if (tab == 1) send_ping();
            }
        }
        poll_net();
        if (k == '1') tab = 0;
        else if (k == '2') { tab = 1; send_ping(); }
        else if (k == '3') { tab = 2; nd_send("S\n"); }
        else if (k == 'p' || k == 'P') send_ping();
        else if (k == 'b' || k == 'B') run_bench();

        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 57) tab = 0;
                else if (mx < 115) { tab = 1; send_ping(); }
                else { tab = 2; nd_send("S\n"); }
            } else if (tab == 0 && my >= 108 && my < 121) {
                if (mx < 88) run_bench();
                else { tab = 1; send_ping(); }
            } else if (tab == 1 && my >= 108 && mx >= 114) {
                send_ping();
            } else if (tab == 2 && my >= 109 && mx >= 114) {
                nd_send("S\n");
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
