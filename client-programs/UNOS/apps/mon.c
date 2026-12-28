/*
 * UNOS Live System & Coprocessor Monitor v2 (MON.UAP, kind=5, compiled w/ vmcc)
 * Live sparkline graphs of UART/dirty-row frame activity & ESP8266 Arena usage,
 * 1.79 Mbps fast-mode + PA7 FSync + DOR0 telemetry, UMX1/APU stats, and quick actions.
 */
#include "unos_app.h"

#define HIST_N 32

static unsigned char h_dirty[HIST_N], h_arena[HIST_N];
static unsigned short prev_dirty, prev_frames;
static unsigned char h_pos, init_ok;

static void scpy(char *d, const char *s, int cap) {
    int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0;
}
static void scat(char *d, const char *s) {
    int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 29) d[i++] = s[j++]; d[i] = 0;
}
static void scati(char *d, int v) { char nb[10]; fmt_int(nb, v); scat(d, nb); }
static int u16(const unsigned char *p) { return (int)p[0] | ((int)p[1] << 8); }

static void draw_spark(int x, int y, int w, int h, const unsigned char *arr, int c) {
    int i;
    dw_bevel(x, y, w, h, 1, 0);
    for (i = 0; i < HIST_N; i++) {
        int idx = (h_pos + i) & 31;
        int v = (int)arr[idx];
        int bh = (v * (h - 3)) / 100;
        if (bh > h - 3) bh = h - 3;
        if (bh > 0) dw_rect(x + 2 + i * 2, y + h - 2 - bh, 2, bh, c);
    }
}

static void chain(const char *app) {
    int i = 0; while (app[i] && i < 9) { input.buf[i] = (unsigned char)app[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, i);
}

int main(void) {
    for (;;) {
        int fr, unfs_kb, frames, rpkts, rconn, rur, arena, drows, dor0, flg, wcnt;
        int dd, df, pct_d, pct_a;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1];
        char ln[30];

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 106 && my < 120) {
                if (mx < 48) {
                    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1); /* Ping chime */
                    scpy((char *)input.buf, "Monitor OK: 0 DOR0", 19);
                    host_io(MBOX_BL6_PREF, 1, 22, 18); /* Toast */
                } else if (mx < 92) chain("NETMENU");
                else if (mx < 136) chain("DISKUTIL");
                else chain("LIVE");
            }
        }

        host_io(MBOX_SYSINFO, 0, 0, 18);
        fr      = u16(input.buf + 0);
        unfs_kb = u16(input.buf + 2);
        frames  = u16(input.buf + 4);
        rpkts   = u16(input.buf + 6);
        rconn   = (int)input.buf[8];
        rur     = (int)input.buf[9];
        arena   = u16(input.buf + 10);
        drows   = u16(input.buf + 12);
        dor0    = u16(input.buf + 14);
        flg     = (int)input.buf[16];
        wcnt    = (int)input.buf[17];

        if (!init_ok) { prev_dirty = (unsigned short)drows; prev_frames = (unsigned short)frames; init_ok = 1; }
        dd = (drows - (int)prev_dirty) & 65535;
        df = (frames - (int)prev_frames) & 65535;
        if (df > 0) {
            prev_dirty = (unsigned short)drows;
            prev_frames = (unsigned short)frames;
            pct_d = (dd * 100) / (df * 216);
            if (pct_d > 100) pct_d = 100;
            pct_a = (arena * 100) / 20480;
            if (pct_a > 100) pct_a = 100;
            h_dirty[h_pos] = (unsigned char)pct_d;
            h_arena[h_pos] = (unsigned char)pct_a;
            h_pos = (unsigned char)((h_pos + 1) & 31);
        }

        dw_begin();
        dw_rect(6, 17, 174, 12, 3);
        ln[0] = 0;
        scat(ln, (flg & 16) ? "3.58M " : ((flg & 1) ? "1.79M " : "358k  "));
        scat(ln, (flg & 2) ? "PA7:OK " : "PA7:-- ");
        scat(ln, "DOR:"); scati(ln, dor0);
        dw_text(8, 19, ln, 1);

        /* Two live 32-sample sparklines side by side */
        dw_text(8,  32, "Delta/UART", 0);
        dw_text(96, 32, "ESP Arena", 0);
        draw_spark(8,  41, 80, 26, h_dirty, 3);
        draw_spark(96, 41, 80, 26, h_arena, 0);

        ln[0] = 0; scat(ln, "AVR:"); scati(ln, fr); scat(ln, "B  ESP:"); scati(ln, arena >> 10); scat(ln, "K");
        dw_text(8, 71, ln, 0);

        ln[0] = 0; scat(ln, "UMX:"); scat(ln, rconn ? "ON " : "OFF ");
        scat(ln, "P:"); scati(ln, rpkts); scat(ln, " UR:"); scati(ln, rur);
        dw_text(8, 82, ln, rconn ? 3 : 0);

        ln[0] = 0; scat(ln, "U:/"); scati(ln, unfs_kb); scat(ln, "K  Wins:"); scati(ln, wcnt);
        scat(ln, (flg & 4) ? " APU" : "");
        dw_text(8, 93, ln, 0);

        dw_btn(6,   106, 42, 13, "Ping", 0);
        dw_btn(50,  106, 42, 13, "Net",  0);
        dw_btn(94,  106, 42, 13, "Disk", 0);
        dw_btn(138, 106, 42, 13, "Live", 1);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
