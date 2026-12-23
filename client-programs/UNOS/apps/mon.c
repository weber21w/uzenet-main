/* UNOS Embedded System Monitor (MON.UAP, kind=5, compiled w/ vmcc) */
#include "unos_app.h"

static void dw_kv(int ry, const char *pfx, int v, const char *sfx) {
    char ln[28], n[10];
    int p = 0, i = 0;
    while (pfx[i]) ln[p++] = pfx[i++];
    fmt_int(n, v);
    i = 0; while (n[i]) ln[p++] = n[i++];
    if (sfx) { i = 0; while (sfx[i]) ln[p++] = sfx[i++]; }
    ln[p] = 0;
    dw_text(10, ry, ln, 0);
}

static void dw_bar(int ry, int fill) {
    if (fill < 0) fill = 0;
    if (fill > 160) fill = 160;
    dw_rect(10, ry, 160, 6, 2);
    dw_rect(10, ry, fill, 6, 3);
}

int main(void) {
    for (;;) {
        int fr, unfs_kb, frames, rpkts, rconn, rur, arena;
        host_io(MBOX_SYSINFO, 0, 0, 12);
        fr      = (int)input.buf[0] | ((int)input.buf[1] << 8);
        unfs_kb = (int)input.buf[2] | ((int)input.buf[3] << 8);
        frames  = (int)input.buf[4] | ((int)input.buf[5] << 8);
        rpkts   = (int)input.buf[6] | ((int)input.buf[7] << 8);
        rconn   = (int)input.buf[8];
        rur     = (int)input.buf[9];
        arena   = (int)input.buf[10] | ((int)input.buf[11] << 8);

        dw_begin();
        dw_kv(20, "AVR Free: ", fr, "B");
        dw_bar(30, ((4096 - fr) * 160) / 4096);
        dw_kv(40, "ESP Arena: ", arena, "B");
        dw_bar(50, (arena * 160) / 20480);
        dw_kv(60, "UNOSFS U: ", unfs_kb, "KB");
        dw_kv(72, rconn ? "UMX1:ON  APU:" : "UMX1:OFF APU:", rpkts, 0);
        dw_kv(84, "Frames: ", frames, rur ? " (UR)" : " (OK)");
        dw_btn(10, 104, 76, 14, "Refresh", 0);
        dw_btn(94, 104, 76, 14, "Live", 1);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
