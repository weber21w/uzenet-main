/*
 * UNOS FujiNet 5 Card Stud Poker Client (5CARD.UAP, kind=5)
 * Live multiplayer via https://5card.carr-designs.com/ ("fujinet:5card")
 * PLUS built-in Local AI 5-Card Stud poker table!
 */
#include "fujinet_app.h"

static unsigned char scr, loc, pdiv, sent_t;
static unsigned char deck[52], dpos, l_str, l_over;
static unsigned char my_c[5], ai_c[5];
static short l_pot, l_my_p, l_ai_p;
static char tbl[10], msg[26];

static const char ranks[14] = "23456789TJQKA";
static const char suits[5]  = "CDHS";

static void send_path(const char *p) {
    char f[74];
    f[0] = 0; scat(f, p);
    if (tbl[0] && p[0] != 't') { scat(f, "?table="); scat(f, tbl); scat(f, "&player=uzeos"); }
    scat(f, "\n");
    fn_send(f);
}

static void deal_local(void) {
    int i, j;
    for (i = 0; i < 52; i++) deck[i] = (unsigned char)i;
    for (i = 51; i > 0; i--) {
        unsigned char t;
        j = rng() % (i + 1);
        t = deck[i]; deck[i] = deck[j]; deck[j] = t;
    }
    dpos = 0;
    for (i = 0; i < 5; i++) { my_c[i] = deck[dpos++]; ai_c[i] = deck[dpos++]; }
    l_str = 2; l_over = 0;
    l_my_p -= 2; l_ai_p -= 2; l_pot = 4;
    scpy(msg, "2nd St: Check or Bet $2", 25);
}

static int eval_hand(const unsigned char *h) {
    int rc[13], sc[4], i, mx = 0, prs = 0, hi = 0, fl = 0;
    for (i = 0; i < 13; i++) rc[i] = 0;
    for (i = 0; i < 4; i++) sc[i] = 0;
    for (i = 0; i < 5; i++) {
        int r = h[i] % 13, s = h[i] / 13;
        rc[r]++; sc[s]++;
        if (r > hi) hi = r;
    }
    for (i = 0; i < 13; i++) { if (rc[i] > mx) mx = rc[i]; if (rc[i] == 2) prs++; }
    for (i = 0; i < 4; i++) if (sc[i] == 5) fl = 1;
    if (mx >= 4) return 700 + hi;
    if (mx == 3 && prs == 1) return 600 + hi;
    if (fl) return 500 + hi;
    if (mx == 3) return 400 + hi;
    if (prs == 2) return 300 + hi;
    if (prs == 1) return 200 + hi;
    return hi;
}

static void loc_advance(int bet) {
    if (l_over) { deal_local(); return; }
    if (bet) { l_my_p -= 2; l_ai_p -= 2; l_pot += 4; }
    if (l_str < 5) {
        l_str++;
        scpy(msg, bet ? "FujiBot calls $2!" : "Both check -> next card", 25);
    } else {
        int ms = eval_hand(my_c), as = eval_hand(ai_c);
        l_over = 1;
        if (ms >= as) { l_my_p += l_pot; scpy(msg, "Showdown: YOU WIN POT!", 25); }
        else { l_ai_p += l_pot; scpy(msg, "Showdown: FujiBot wins!", 25); }
    }
}

static void draw_card(int x, int y, int big, char r, char s) {
    int w = big ? 24 : 15, h = big ? 26 : 11;
    char t[3];
    if (r == '?' || r == 0) {
        dw_bevel(x, y, w, h, 3, 1);
        dw_text(x + (big ? 6 : 2), y + (big ? 9 : 2), "??", 1);
        return;
    }
    dw_bevel(x, y, w, h, 1, 1);
    t[0] = r; t[1] = s; t[2] = 0;
    dw_text(x + (big ? 5 : 2), y + (big ? 9 : 2), t, (s == 'H' || s == 'D') ? 3 : 0);
}

static void draw_hand_str(int x, int y, int big, const char *hs) {
    int i, step = big ? 26 : 16;
    for (i = 0; i < 5 && hs[i * 2] && hs[i * 2 + 1]; i++) {
        draw_card(x + i * step, y, big, hs[i * 2], hs[i * 2 + 1]);
    }
}

static void render(void) {
    int i;
    char ln[26], num[8];
    dw_begin();
    if (scr == 0) {
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "5 Card Stud", 1);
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
    } else {
        int pot = loc ? (int)l_pot : ((int)rx[2] | ((int)rx[3] << 8));
        int rnd = loc ? (int)l_str : (int)rx[1];
        dw_rect(6, 17, 174, 12, 3);
        ln[0] = 0; scat(ln, "Pot:$"); fmt_int(num, pot); scat(ln, num);
        scat(ln, " R"); fmt_int(num, rnd); scat(ln, num);
        dw_text(9, 20, ln, 1);
        dw_btn(148, 17, 31, 12, "Back", 0);

        if (loc) {
            char ah[12], mh[12];
            int k;
            dw_text(8, 33, "FujiBot", 0);
            ln[0] = '$'; ln[1] = 0; fmt_int(num, (int)l_ai_p); scat(ln, num);
            dw_text(54, 33, ln, 0);
            for (k = 0; k < (int)l_str; k++) {
                ah[k * 2]     = (k == 0 && !l_over) ? '?' : ranks[ai_c[k] % 13];
                ah[k * 2 + 1] = (k == 0 && !l_over) ? '?' : suits[ai_c[k] / 13];
                mh[k * 2]     = ranks[my_c[k] % 13];
                mh[k * 2 + 1] = suits[my_c[k] / 13];
            }
            ah[k * 2] = 0; mh[k * 2] = 0;
            draw_hand_str(84, 31, 0, ah);
            dw_rect(6, 65, 174, 10, 2);
            dw_text(9, 67, msg, 0);
            draw_hand_str(8, 78, 1, mh);
            ln[0] = '$'; ln[1] = 0; fmt_int(num, (int)l_my_p); scat(ln, num);
            dw_text(142, 85, ln, 0);
            if (l_over) {
                dw_btn(48, 108, 86, 13, "Next Hand", 1);
            } else {
                dw_btn(6, 108, 46, 13, "Fold", 0);
                dw_btn(56, 108, 56, 13, "Check", 0);
                dw_btn(116, 108, 62, 13, "Bet $2", 1);
            }
        } else {
            int pc = (rx_len >= 89) ? (int)rx[5] : 0;
            int mc = (rx_len >= 89) ? (int)rx[6] : 0;
            int row = 0;
            for (i = 1; i < pc && row < 3; i++, row++) {
                int o = 89 + i * 33;
                int y = 31 + row * 12;
                int pur = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
                scpy(ln, (const char *)(rx + o), 6);
                dw_text(7, y + 2, ln, (i == (int)rx[4]) ? 3 : 0);
                ln[0] = '$'; ln[1] = 0; fmt_int(num, pur); scat(ln, num);
                dw_text(48, y + 2, ln, 0);
                draw_hand_str(86, y, 0, (const char *)(rx + o + 14));
            }
            dw_rect(6, 67, 174, 9, 2);
            scpy(ln, (const char *)(rx + 7), 25);
            dw_text(8, 68, ln[0] ? ln : msg, 0);
            if (pc > 0) {
                int o = 89;
                int pur = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
                draw_hand_str(7, 79, 1, (const char *)(rx + o + 14));
                ln[0] = '$'; ln[1] = 0; fmt_int(num, pur); scat(ln, num);
                dw_text(142, 83, ln, 0);
                scpy(ln, (const char *)(rx + o + 25), 6);
                dw_text(142, 93, ln, 3);
            }
            for (i = 0; i < mc && i < 4; i++) {
                int mo = 33 + i * 14;
                scpy(ln, (const char *)(rx + mo + 4), 6);
                dw_btn(6 + i * 44, 108, 42, 13, ln, i == mc - 1);
            }
            if (!mc) dw_text(22, 111, "Waiting for players...", 0);
        }
    }
    dl_flush();
}

static void on_click(int mx, int my) {
    int i;
    if (scr == 0) {
        if (hit(mx, my, 112, 17, 32, 12)) { tbl[0] = 0; send_path("tables"); return; }
        if (hit(mx, my, 148, 17, 31, 12)) {
            loc = 1; scr = 1; l_my_p = 100; l_ai_p = 100; deal_local(); return;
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
        loc = 0; tbl[0] = 0; scr = 0; scpy(msg, "Select table or [AI]", 25);
        send_path("tables");
        return;
    }
    if (loc) {
        if (l_over) { if (hit(mx, my, 48, 108, 86, 13)) deal_local(); return; }
        if (hit(mx, my, 6, 108, 46, 13)) { l_ai_p += l_pot; l_over = 1; scpy(msg, "You folded!", 25); }
        else if (hit(mx, my, 56, 108, 56, 13)) loc_advance(0);
        else if (hit(mx, my, 116, 108, 62, 13)) loc_advance(1);
        return;
    }
    {
        int mc = (rx_len >= 89) ? (int)rx[6] : 0;
        for (i = 0; i < mc && i < 4; i++) {
            if (hit(mx, my, 6 + i * 44, 108, 42, 13)) {
                char p[16];
                p[0]='m';p[1]='o';p[2]='v';p[3]='e';p[4]='/';p[5]=0;
                scat(p, (const char *)(rx + 33 + i * 14));
                send_path(p);
                return;
            }
        }
    }
}

void main(void) {
    scr = 0; loc = 0; pdiv = 0; sent_t = 0; inflight = 0; rx_st = 0; rx_len = 0; tbl[0] = 0; rs = 53;
    scpy(msg, "Connecting 5 Card Stud...", 25);
    fn_open("fujinet:5card");
    for (;;) {
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (!loc && fn_poll()) {
            if (!rx_len) scpy(msg, "Offline? Click [AI]", 25);
            else if (rx[0] == 1) { scr = 0; scpy(msg, "Select table or [AI]", 25); }
            else if (rx[0] == 2) { scr = 1; msg[0] = 0; }
        }
        if (!loc && !sent_t && !inflight && g_io_aux) { sent_t = 1; send_path("tables"); }
        if (fl & 8) {
            rs++;
            if (!loc && ++pdiv >= 22) {
                pdiv = 0;
                if (!sent_t) { sent_t = 1; send_path("tables"); }
                else if (!inflight && scr == 1 && tbl[0]) send_path("state");
            }
        }
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
