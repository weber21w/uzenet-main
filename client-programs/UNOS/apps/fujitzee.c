/*
 * UNOS FujiNet Fujitzee Client (FUJITZEE.UAP, kind=5)
 * Live multiplayer via https://fujitzee.carr-designs.com/ ("fujinet:fujitzee")
 * PLUS full offline 13-round Local AI Yahtzee mode!
 */
#include "fujinet_app.h"

static unsigned char scr, loc, pdiv, sent_t;
static unsigned char l_rnd, l_left, l_dice[5], l_keep[5];
static signed char l_my[16], l_cand[16];
static short l_ai_tot;
static char tbl[10], msg[26];

static const char cat_nm[14][3] = {
    "1s","2s","3s","4s","5s","6s","Bn",
    "3K","4K","FH","SS","LS","Yz","Ch"
};
/* Map 14 UI slots -> FujiNet score array indices (0..15) */
static const unsigned char cat_idx[14] = {
    0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14
};

static void send_path(const char *p) {
    char f[74];
    f[0] = 0; scat(f, p);
    if (tbl[0] && p[0] != 't') { scat(f, "?table="); scat(f, tbl); scat(f, "&player=uzeos"); }
    scat(f, "\n");
    fn_send(f);
}

static void calc_cands(void) {
    int c[7], i, sum = 0, mx = 0, pr = 0, tr = 0, run = 0, mrun = 0;
    for (i = 0; i < 7; i++) c[i] = 0;
    for (i = 0; i < 5; i++) { int d = l_dice[i]; if (d >= 1 && d <= 6) { c[d]++; sum += d; } }
    for (i = 1; i <= 6; i++) {
        if (c[i] > mx) mx = c[i];
        if (c[i] == 2) pr = 1;
        if (c[i] == 3) tr = 1;
        if (c[i]) { run++; if (run > mrun) mrun = run; } else run = 0;
    }
    for (i = 0; i < 16; i++) l_cand[i] = -1;
    for (i = 0; i < 6; i++) if (l_my[i] < 0) l_cand[i] = (signed char)(c[i + 1] * (i + 1));
    if (l_my[8] < 0)  l_cand[8]  = (signed char)(mx >= 3 ? sum : 0);
    if (l_my[9] < 0)  l_cand[9]  = (signed char)(mx >= 4 ? sum : 0);
    if (l_my[10] < 0) l_cand[10] = (signed char)((tr && pr) ? 25 : 0);
    if (l_my[11] < 0) l_cand[11] = (signed char)(mrun >= 4 ? 30 : 0);
    if (l_my[12] < 0) l_cand[12] = (signed char)(mrun >= 5 ? 40 : 0);
    if (l_my[13] < 0) l_cand[13] = (signed char)(mx >= 5 ? 50 : 0);
    if (l_my[14] < 0) l_cand[14] = (signed char)sum;
}

static void loc_roll(void) {
    int i;
    if (!l_left) return;
    for (i = 0; i < 5; i++) if (!l_keep[i]) l_dice[i] = (unsigned char)((rng() % 6) + 1);
    l_left--;
    calc_cands();
    scpy(msg, l_left ? "Keep dice or score!" : "Pick a category!", 25);
}

static void start_ai(void) {
    int i;
    loc = 1; scr = 2; l_rnd = 1; l_left = 3; l_ai_tot = 0;
    for (i = 0; i < 16; i++) { l_my[i] = -1; l_cand[i] = -1; }
    for (i = 0; i < 5; i++) l_keep[i] = 0;
    loc_roll();
}

static void draw_die(int x, int y, int val, int held) {
    int fg = held ? 1 : 0;
    dw_bevel(x, y, 20, 18, held ? 3 : 1, !held);
    if (val < 1 || val > 6) return;
    if (val & 1) dw_rect(x + 9, y + 8, 2, 2, fg);
    if (val >= 2) { dw_rect(x + 4, y + 4, 2, 2, fg); dw_rect(x + 14, y + 12, 2, 2, fg); }
    if (val >= 4) { dw_rect(x + 14, y + 4, 2, 2, fg); dw_rect(x + 4, y + 12, 2, 2, fg); }
    if (val == 6) { dw_rect(x + 4, y + 8, 2, 2, fg); dw_rect(x + 14, y + 8, 2, 2, fg); }
}

static void render(void) {
    int i;
    char ln[24], num[8];
    dw_begin();
    if (scr == 0) {
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "Fujitzee", 1);
        dw_btn(112, 17, 32, 12, "Refr", 0);
        dw_btn(148, 17, 31, 12, "AI", 0);
        dw_text(8, 33, msg, 0);
        if (rx_len >= 2 && rx[0] == 1) {
            int cnt = (int)rx[1];
            if (cnt > 6) cnt = 6;
            for (i = 0; i < cnt; i++) {
                int o = 2 + i * 32, y = 43 + i * 13;
                dw_bevel(6, y, 174, 12, 2, 1);
                scpy(ln, (const char *)(rx + o + 8), 17);
                dw_text(10, y + 3, ln, 0);
                scpy(ln, (const char *)(rx + o + 26), 5);
                dw_text(150, y + 3, ln, 0);
            }
        }
    } else if (scr == 1) {
        int pc = (rx_len >= 74) ? (int)rx[5] : 0;
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "Fujitzee Lobby", 1);
        dw_btn(148, 17, 31, 12, "Back", 0);
        scpy(ln, (const char *)(rx + 16), 24);
        dw_text(8, 33, ln[0] ? ln : msg, 0);
        for (i = 0; i < pc && i < 4; i++) {
            int o = 74 + i * 13;
            scpy(ln, (const char *)(rx + o), 10);
            dw_bevel(8, 44 + i * 13, 170, 12, 2, 1);
            dw_text(12, 47 + i * 13, ln, 0);
            dw_text(124, 47 + i * 13, rx[o + 12] ? "READY" : "WAIT", 0);
        }
        dw_btn(54, 102, 74, 15, "Ready!", 1);
    } else {
        int rnd = loc ? (int)l_rnd : (int)rx[1];
        int left = loc ? (int)l_left : (int)rx[2];
        int my_tot = 0, up = 0;
        if (loc) {
            for (i = 0; i < 6; i++) if (l_my[i] > 0) up += l_my[i];
            l_my[6] = (signed char)(up >= 63 ? 35 : 0);
            for (i = 0; i < 15; i++) if (l_my[i] > 0) my_tot += l_my[i];
        } else if (rx_len >= 74 + 13) {
            int o = 74 + (int)rx[4] * 13;
            my_tot = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
        }
        dw_rect(6, 17, 174, 12, 3);
        ln[0] = 'R'; ln[1] = 0; fmt_int(num, rnd); scat(ln, num);
        scat(ln, " L:"); fmt_int(num, left); scat(ln, num);
        dw_text(8, 20, ln, 1);
        dw_btn(88, 17, 40, 12, "Roll", left > 0);
        dw_btn(148, 17, 31, 12, "Back", 0);

        for (i = 0; i < 5; i++) {
            int dv = loc ? (int)l_dice[i] : (int)rx[6 + i];
            int kv = loc ? (int)l_keep[i] : (int)rx[11 + i];
            draw_die(7 + i * 23, 31, dv, kv);
        }
        /* Score sidebar */
        dw_bevel(124, 31, 56, 18, 2, 0);
        ln[0] = 0; scat(ln, "U:"); fmt_int(num, my_tot); scat(ln, num);
        dw_text(127, 33, ln, 0);
        ln[0] = 0;
        if (loc) { scat(ln, "B:"); fmt_int(num, (int)l_ai_tot); scat(ln, num); }
        else if (rx[5] > 1) {
            int oi = (rx[4] == 0) ? 1 : 0;
            int o = 74 + oi * 13;
            int ot = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
            scat(ln, "O:"); fmt_int(num, ot); scat(ln, num);
        }
        dw_text(127, 41, ln, 0);

        if (!loc && rx_len >= 42) scpy(ln, (const char *)(rx + 16), 25);
        else scpy(ln, msg, 25);
        dw_text(7, 51, ln, 0);

        /* 14-slot 2-column scorecard (y=60..122, 7 rows x 9px) */
        for (i = 0; i < 14; i++) {
            int col = i / 7, row = i % 7;
            int x = 6 + col * 88, y = 60 + row * 9;
            int si = (int)cat_idx[i];
            int sv = loc ? (int)l_my[si] : (int)(signed char)rx[42 + si];
            int cv = loc ? (int)l_cand[si] : (int)(signed char)rx[58 + si];
            int open = (si != 6 && sv < 0 && cv >= 0);
            dw_rect(x, y, 85, 8, open ? (cv > 0 ? 3 : 2) : 1);
            dw_rect(x, y + 8, 85, 1, 2);
            dw_text(x + 2, y + 1, cat_nm[i], open && cv > 0 ? 1 : 0);
            if (sv >= 0) {
                fmt_int(num, sv);
                dw_text(x + 48, y + 1, num, 0);
            } else if (open) {
                ln[0] = '+'; ln[1] = 0; fmt_int(num, cv); scat(ln, num);
                dw_text(x + 42, y + 1, ln, cv > 0 ? 1 : 0);
            } else {
                dw_text(x + 54, y + 1, "-", 0);
            }
        }
    }
    dl_flush();
}

static void on_click(int mx, int my) {
    int i;
    if (scr == 0) {
        if (hit(mx, my, 112, 17, 32, 12)) { tbl[0] = 0; send_path("tables"); return; }
        if (hit(mx, my, 148, 17, 31, 12)) { start_ai(); return; }
        if (rx_len >= 2 && rx[0] == 1) {
            int cnt = (int)rx[1];
            if (cnt > 6) cnt = 6;
            for (i = 0; i < cnt; i++) {
                if (hit(mx, my, 6, 43 + i * 13, 174, 12)) {
                    scpy(tbl, (const char *)(rx + 2 + i * 32), 8);
                    loc = 0; scr = 1; rx_len = 0; scpy(msg, "Joining table...", 25);
                    send_path("state");
                    return;
                }
            }
        }
        return;
    }
    if (hit(mx, my, 148, 17, 31, 12)) {
        if (!loc && tbl[0]) send_path("leave");
        loc = 0; tbl[0] = 0; scr = 0; rx_len = 0; scpy(msg, "Select table or [AI]", 25);
        send_path("tables");
        return;
    }
    if (scr == 1) {
        if (hit(mx, my, 54, 102, 74, 15)) send_path("ready");
        return;
    }
    /* Screen 2: Play */
    if (hit(mx, my, 88, 17, 40, 12)) {
        if (loc) { loc_roll(); return; }
        {
            char p[14];
            p[0]='r';p[1]='o';p[2]='l';p[3]='l';p[4]='/';
            for (i = 0; i < 5; i++) p[5 + i] = (char)(l_keep[i] ? '1' : '0');
            p[10] = 0;
            send_path(p);
        }
        return;
    }
    for (i = 0; i < 5; i++) {
        if (hit(mx, my, 7 + i * 23, 31, 20, 18)) {
            l_keep[i] = (unsigned char)(l_keep[i] ? 0 : 1);
            if (!loc) rx[11 + i] = l_keep[i];
            return;
        }
    }
    for (i = 0; i < 14; i++) {
        int col = i / 7, row = i % 7;
        int si = (int)cat_idx[i];
        if (si == 6) continue;
        if (hit(mx, my, 6 + col * 88, 60 + row * 9, 85, 9)) {
            if (loc) {
                if (l_my[si] >= 0 || l_cand[si] < 0) return;
                l_my[si] = l_cand[si];
                l_ai_tot = (short)(l_ai_tot + 8 + (rng() % 22));
                if (l_rnd >= 13) {
                    scpy(msg, "Game Over! Click [Back]", 25);
                    l_left = 0;
                    for (si = 0; si < 16; si++) l_cand[si] = -1;
                } else {
                    l_rnd++; l_left = 3;
                    for (si = 0; si < 5; si++) l_keep[si] = 0;
                    loc_roll();
                }
            } else {
                char p[14], num[6];
                p[0]='s';p[1]='c';p[2]='o';p[3]='r';p[4]='e';p[5]='/';p[6]=0;
                fmt_int(num, si); scat(p, num);
                for (si = 0; si < 5; si++) l_keep[si] = 0;
                send_path(p);
            }
            return;
        }
    }
}

void main(void) {
    scr = 0; loc = 0; pdiv = 0; sent_t = 0; inflight = 0; rx_st = 0; rx_len = 0; tbl[0] = 0; rs = 17;
    scpy(msg, "Connecting Fujitzee...", 25);
    fn_open("fujinet:fujitzee");
    for (;;) {
        int fl = (int)input.flags, ky = (int)input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (!loc && fn_poll()) {
            if (!rx_len) scpy(msg, "Offline? Click [AI]", 25);
            else if (rx[0] == 1) { scr = 0; scpy(msg, "Select table or [AI]", 25); }
            else if (rx[0] == 2) {
                int i;
                scr = (rx[1] == 0) ? 1 : 2;
                scpy(msg, (const char *)(rx + 16), 25);
                for (i = 0; i < 5; i++) l_keep[i] = rx[11 + i];
            }
        }
        if (!loc && !sent_t && !inflight && g_io_aux) { sent_t = 1; send_path("tables"); }
        if (fl & 8) {
            rs++;
            if (!loc && ++pdiv >= 22) {
                pdiv = 0;
                if (!sent_t) { sent_t = 1; send_path("tables"); }
                else if (!inflight && scr >= 1 && tbl[0]) send_path("state");
            }
        }
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        if (ky == ' ' && scr == 2) on_click(96, 22);
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
