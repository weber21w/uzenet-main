/*
 * UNOS FujiNet Lobby Browser (FNLOBBY.UAP, kind=5)
 * Queries https://lobby.fujinet.online/view?platform=atari via UMX1 Stream 4
 * ("fujinet:lobby") and chain-launches UNOS FujiNet games via MBOX_LAUNCH_UAP!
 */
#include "fujinet_app.h"

static unsigned char pg, online_ok, sel, pdiv, sent_init;
static char msg[26];

static const char app_names[5][9] = {
    "BSHIP", "FUJITZEE", "5CARD", "FUJIRKLE", "BARRAGE"
};
static const char off_g[5][13] = {
    "Battleship", "Fujitzee", "5 Card Stud", "Fujirkle", "FujiBarrage"
};
static const char off_s[5][13] = {
    "Local / Net", "Local / Net", "Local / Net", "Local / Net", "Local / Net"
};

static void launch_app(int id) {
    int n = 0, i;
    const char *nm;
    if (id < 1 || id > 5) { scpy(msg, "Not ported to UNOS yet", 25); return; }
    nm = app_names[id - 1];
    while (nm[n]) n++;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)nm[i];
    input.buf[n] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, n);
}

static void render(void) {
    int i, cnt, start;
    char ln[24];
    dw_begin();
    dw_rect(6, 17, 174, 13, 3);
    dw_text(9, 20, "FujiNet Lobby", 1);
    dw_btn(112, 17, 32, 12, "Refr", 0);
    dw_btn(147, 17, 32, 12, pg ? "Pg1" : "Pg2", 0);
    dw_text(8, 32, msg, 0);

    cnt = online_ok ? (int)rx[0] : 5;
    start = (int)pg * 6;
    if (start >= cnt) { pg = 0; start = 0; }

    for (i = 0; i < 6 && start + i < cnt; i++) {
        int idx = start + i;
        int y = 42 + i * 13;
        int aid;
        int hi = (idx == (int)sel);
        dw_bevel(6, y, 174, 12, hi ? 3 : 2, !hi);
        if (online_ok) {
            int o = 1 + idx * 36;
            scpy(ln, (const char *)(rx + o), 11);
            dw_text(9, y + 3, ln, hi ? 1 : 0);
            scpy(ln, (const char *)(rx + o + 14), 8);
            dw_text(78, y + 3, ln, hi ? 1 : 0);
            scpy(ln, (const char *)(rx + o + 28), 4);
            dw_text(130, y + 3, ln, hi ? 1 : 0);
            aid = (int)rx[o + 34];
        } else {
            dw_text(9, y + 3, off_g[idx], hi ? 1 : 0);
            dw_text(82, y + 3, off_s[idx], hi ? 1 : 0);
            aid = idx + 1;
        }
        dw_rect(155, y + 2, 23, 8, aid ? 3 : 1);
        dw_text(157, y + 3, aid ? "GO!" : "---", aid ? 1 : 0);
    }
    if (!cnt) dw_text(22, 66, "Loading FujiNet servers..", 0);
    dl_flush();
}

static void on_click(int mx, int my) {
    int i, cnt, start;
    if (hit(mx, my, 112, 17, 32, 12)) {
        scpy(msg, "Refreshing lobby...", 25);
        fn_send("list\n");
        return;
    }
    if (hit(mx, my, 147, 17, 32, 12)) {
        pg = (unsigned char)(pg ? 0 : 1);
        return;
    }
    cnt = online_ok ? (int)rx[0] : 5;
    start = (int)pg * 6;
    for (i = 0; i < 6 && start + i < cnt; i++) {
        int idx = start + i;
        if (hit(mx, my, 6, 42 + i * 13, 174, 12)) {
            int aid = online_ok ? (int)rx[1 + idx * 36 + 34] : (idx + 1);
            sel = (unsigned char)idx;
            launch_app(aid);
            return;
        }
    }
}

void main(void) {
    pg = 0; online_ok = 0; sel = 0; pdiv = 0; sent_init = 0; inflight = 0; rx_st = 0; rx_len = 0;
    scpy(msg, "Connecting FujiNet...", 25);
    fn_open("fujinet:lobby");
    for (;;) {
        int fl = (int)input.flags, ky = (int)input.key, pd = (int)input.pad;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fn_poll()) {
            if (rx_len > 1 && rx[0] > 0) {
                online_ok = 1;
                scpy(msg, "Click a server to play!", 25);
            } else {
                online_ok = 0;
                scpy(msg, "Offline: Built-in Games", 25);
            }
        }
        if (!sent_init && !inflight && g_io_aux) { sent_init = 1; fn_send("list\n"); }
        if (fl & 8) {
            if (++pdiv >= 18) {
                pdiv = 0;
                if (!sent_init) { sent_init = 1; fn_send("list\n"); }
            }
        }
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        if (ky || pd) {
            int cnt = online_ok ? (int)rx[0] : 5;
            if ((ky == UOS_KEY_UP || (pd & 1)) && sel > 0) sel--;
            else if ((ky == UOS_KEY_DOWN || (pd & 2)) && (int)sel + 1 < cnt) sel++;
            else if (ky == UOS_KEY_ENTER || ky == ' ' || (pd & 16)) {
                int aid = online_ok ? (int)rx[1 + (int)sel * 36 + 34] : ((int)sel + 1);
                launch_app(aid);
            }
            if ((int)sel < (int)pg * 6) pg = 0;
            if ((int)sel >= ((int)pg + 1) * 6) pg = 1;
        }
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
