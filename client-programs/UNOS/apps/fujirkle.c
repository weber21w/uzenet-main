/*
 * UNOS FujiNet Fujirkle (Farkle) Client (FUJIRKLE.UAP, kind=5)
 * Live multiplayer via https://fujirkle.carr-designs.com/ ("fujinet:fujirkle")
 * PLUS full offline Local AI 6-Dice Farkle!
 */
#include "fujinet_app.h"

static unsigned char scr, loc, pdiv, sent_t;
static unsigned char l_dice[6], l_keep[6], l_lock[6], l_rnd;
static short l_turn, l_my_s, l_ai_s;
static char tbl[10], msg[26];

static void send_path(const char *p) {
    char f[74];
    f[0] = 0; scat(f, p);
    if (tbl[0] && p[0] != 't') { scat(f, "?table="); scat(f, tbl); scat(f, "&player=uzeos"); }
    scat(f, "\n");
    fn_send(f);
}

static int score_sel(int only_new) {
    int c[7], i, pts = 0;
    for (i = 0; i < 7; i++) c[i] = 0;
    for (i = 0; i < 6; i++) {
        if (only_new) { if (!l_keep[i] || l_lock[i]) continue; }
        else { if (l_lock[i]) continue; }
        if (l_dice[i] >= 1 && l_dice[i] <= 6) c[l_dice[i]]++;
    }
    for (i = 1; i <= 6; i++) {
        if (c[i] >= 3) {
            int base = (i == 1) ? 1000 : i * 100;
            pts += base * (c[i] - 2);
            c[i] = 0;
        }
    }
    pts += c[1] * 100 + c[5] * 50;
    return pts;
}

static void loc_roll(int first) {
    int i, locked = 0;
    if (!first) {
        int add = score_sel(1);
        if (add <= 0) { scpy(msg, "Keep scoring 1/5/3K!", 25); return; }
        l_turn = (short)(l_turn + add);
        for (i = 0; i < 6; i++) if (l_keep[i]) l_lock[i] = 1;
        for (i = 0; i < 6; i++) if (l_lock[i]) locked++;
        if (locked == 6) { for (i = 0; i < 6; i++) { l_lock[i] = 0; l_keep[i] = 0; } }
    } else {
        for (i = 0; i < 6; i++) { l_lock[i] = 0; l_keep[i] = 0; }
        l_turn = 0;
    }
    for (i = 0; i < 6; i++) if (!l_lock[i]) l_dice[i] = (unsigned char)((rng() % 6) + 1);
    if (score_sel(0) <= 0) {
        l_turn = 0;
        l_ai_s = (short)(l_ai_s + 200 + (rng() % 300));
        l_rnd++;
        scpy(msg, "FARKLE! Bot plays -> Roll", 25);
        for (i = 0; i < 6; i++) { l_lock[i] = 0; l_keep[i] = 0; }
    } else {
        scpy(msg, "Tap scoring dice -> Roll", 25);
    }
}

static void draw_die6(int x, int y, int val, int held, int locked) {
    int fg = held ? 1 : 0;
    dw_bevel(x, y, 24, 22, locked ? 2 : (held ? 3 : 1), !held && !locked);
    if (val < 1 || val > 6) return;
    if (val & 1) dw_rect(x + 11, y + 10, 2, 2, fg);
    if (val >= 2) { dw_rect(x + 5, y + 5, 2, 2, fg); dw_rect(x + 17, y + 15, 2, 2, fg); }
    if (val >= 4) { dw_rect(x + 17, y + 5, 2, 2, fg); dw_rect(x + 5, y + 15, 2, 2, fg); }
    if (val == 6) { dw_rect(x + 5, y + 10, 2, 2, fg); dw_rect(x + 17, y + 10, 2, 2, fg); }
}

static void render(void) {
    int i;
    char ln[26], num[8];
    dw_begin();
    if (scr == 0) {
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "Fujirkle", 1);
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
        int pc = (rx_len >= 47) ? (int)rx[4] : 0;
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "Fujirkle Lobby", 1);
        dw_btn(148, 17, 31, 12, "Back", 0);
        scpy(ln, (const char *)(rx + 21), 25);
        dw_text(8, 33, ln[0] ? ln : msg, 0);
        for (i = 0; i < pc && i < 4; i++) {
            int o = 47 + i * 13;
            scpy(ln, (const char *)(rx + o), 10);
            dw_bevel(8, 44 + i * 13, 170, 12, 2, 1);
            dw_text(12, 47 + i * 13, ln, 0);
            dw_text(124, 47 + i * 13, rx[o + 12] ? "READY" : "WAIT", 0);
        }
        dw_btn(54, 102, 74, 15, "Ready!", 1);
    } else {
        int rnd = loc ? (int)l_rnd : (int)rx[1];
        int ts = loc ? ((int)l_turn + score_sel(1)) : ((int)rx[7] | ((int)rx[8] << 8));
        int can_r = loc ? 1 : (int)rx[5];
        int can_b = loc ? (ts > 0) : (int)rx[6];
        dw_rect(6, 17, 174, 12, 3);
        ln[0] = 0; scat(ln, "Fujirkle R"); fmt_int(num, rnd); scat(ln, num);
        dw_text(9, 20, ln, 1);
        dw_btn(148, 17, 31, 12, "Back", 0);

        for (i = 0; i < 6; i++) {
            int dv = loc ? (int)l_dice[i] : (int)rx[9 + i];
            int kv = loc ? (int)l_keep[i] : (int)rx[15 + i];
            draw_die6(8 + i * 28, 32, dv, kv, loc ? (int)l_lock[i] : 0);
        }
        dw_bevel(6, 58, 70, 14, 2, 0);
        ln[0] = 0; scat(ln, "T:"); fmt_int(num, ts); scat(ln, num);
        dw_text(10, 62, ln, 0);
        dw_btn(80, 58, 46, 14, "Roll", can_r);
        dw_btn(130, 58, 50, 14, "Bank", can_b);

        if (!loc && rx_len >= 47) scpy(ln, (const char *)(rx + 21), 25);
        else scpy(ln, msg, 25);
        dw_text(7, 75, ln, 0);

        if (loc) {
            dw_bevel(6, 86, 174, 14, 3, 1);
            ln[0] = 0; scat(ln, "> You         "); fmt_int(num, (int)l_my_s); scat(ln, num);
            dw_text(10, 90, ln, 1);
            dw_bevel(6, 102, 174, 14, 2, 1);
            ln[0] = 0; scat(ln, "  FujiBot     "); fmt_int(num, (int)l_ai_s); scat(ln, num);
            dw_text(10, 106, ln, 0);
        } else {
            int pc = (rx_len >= 47) ? (int)rx[4] : 0;
            for (i = 0; i < pc && i < 3; i++) {
                int o = 47 + i * 13;
                int sc = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
                int act = (i == (int)rx[2]);
                dw_bevel(6, 85 + i * 12, 174, 11, act ? 3 : 2, !act);
                scpy(ln, (const char *)(rx + o), 10);
                dw_text(10, 87 + i * 12, ln, act ? 1 : 0);
                fmt_int(num, sc);
                dw_text(132, 87 + i * 12, num, act ? 1 : 0);
            }
        }
    }
    dl_flush();
}

static void on_click(int mx, int my) {
    int i;
    if (scr == 0) {
        if (hit(mx, my, 112, 17, 32, 12)) { tbl[0] = 0; send_path("tables"); return; }
        if (hit(mx, my, 148, 17, 31, 12)) {
            loc = 1; scr = 2; l_rnd = 1; l_my_s = 0; l_ai_s = 0; loc_roll(1); return;
        }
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
    for (i = 0; i < 6; i++) {
        if (hit(mx, my, 8 + i * 28, 32, 24, 22)) {
            if (loc && l_lock[i]) return;
            l_keep[i] = (unsigned char)(l_keep[i] ? 0 : 1);
            if (!loc) rx[15 + i] = l_keep[i];
            return;
        }
    }
    if (hit(mx, my, 80, 58, 46, 14)) {
        if (loc) { loc_roll(0); return; }
        {
            char p[14];
            p[0]='r';p[1]='o';p[2]='l';p[3]='l';p[4]='/';
            for (i = 0; i < 6; i++) p[5 + i] = (char)(l_keep[i] ? '1' : '0');
            p[11] = 0; send_path(p);
        }
    } else if (hit(mx, my, 130, 58, 50, 14)) {
        if (loc) {
            int add = (int)l_turn + score_sel(1);
            if (add <= 0) return;
            l_my_s = (short)(l_my_s + add);
            l_ai_s = (short)(l_ai_s + 250 + (rng() % 350));
            l_rnd++;
            loc_roll(1);
            scpy(msg, l_my_s >= 5000 ? "YOU REACHED 5000! WIN!" : "Banked! New roll!", 25);
        } else {
            char p[14];
            p[0]='b';p[1]='a';p[2]='n';p[3]='k';p[4]='/';
            for (i = 0; i < 6; i++) p[5 + i] = (char)(l_keep[i] ? '1' : '0');
            p[11] = 0; send_path(p);
        }
    }
}

void main(void) {
    scr = 0; loc = 0; pdiv = 0; sent_t = 0; inflight = 0; rx_st = 0; rx_len = 0; tbl[0] = 0; rs = 91;
    scpy(msg, "Connecting Fujirkle...", 25);
    fn_open("fujinet:fujirkle");
    for (;;) {
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (!loc && fn_poll()) {
            if (!rx_len) scpy(msg, "Offline? Click [AI]", 25);
            else if (rx[0] == 1) { scr = 0; scpy(msg, "Select table or [AI]", 25); }
            else if (rx[0] == 2) {
                int i;
                scr = (rx[1] == 0) ? 1 : 2;
                if (rx_len >= 47) scpy(msg, (const char *)(rx + 21), 25);
                else msg[0] = 0;
                for (i = 0; i < 6; i++) l_keep[i] = rx[15 + i];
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
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
