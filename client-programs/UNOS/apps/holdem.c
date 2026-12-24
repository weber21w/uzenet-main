/*
 * UNOS Texas Hold'em Poker Client (HOLDEM.UAP, kind=5, vmcc)
 * Live multiplayer bridged to uzenet-texasholdem (:8092 via "fujinet:holdem")
 * PLUS built-in Local AI Hold'em fallback!
 */
#include "fujinet_app.h"

static unsigned char scr, loc, pdiv, sent_t;
static unsigned char deck[52], dpos, l_str, l_over;
static unsigned char my_c[2], ai_c[2], bd_c[5];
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
    my_c[0] = deck[dpos++]; my_c[1] = deck[dpos++];
    ai_c[0] = deck[dpos++]; ai_c[1] = deck[dpos++];
    for (i = 0; i < 5; i++) bd_c[i] = deck[dpos++];
    l_str = 0; l_over = 0;
    l_my_p -= 5; l_ai_p -= 5; l_pot = 10;
    scpy(msg, "Pre-Flop: Check or Bet", 25);
}

static int score7(unsigned char c0, unsigned char c1) {
    int rc[13], sc[4], i, mx = 0, prs = 0, hi = 0, fl = 0;
    unsigned char h[7];
    h[0] = c0; h[1] = c1;
    for (i = 0; i < 5; i++) h[2 + i] = bd_c[i];
    for (i = 0; i < 13; i++) rc[i] = 0;
    for (i = 0; i < 4; i++) sc[i] = 0;
    for (i = 0; i < 7; i++) {
        int r = h[i] % 13, s = h[i] / 13;
        rc[r]++; sc[s]++;
        if (r > hi) hi = r;
    }
    for (i = 0; i < 13; i++) { if (rc[i] > mx) mx = rc[i]; if (rc[i] == 2) prs++; }
    for (i = 0; i < 4; i++) if (sc[i] >= 5) fl = 1;
    if (mx >= 4) return 700 + hi;
    if (mx == 3 && prs >= 1) return 600 + hi;
    if (fl) return 500 + hi;
    if (mx == 3) return 400 + hi;
    if (prs >= 2) return 300 + hi;
    if (prs == 1) return 200 + hi;
    return hi;
}

static void loc_advance(int bet) {
    if (l_over) { deal_local(); return; }
    if (bet) { l_my_p -= 10; l_ai_p -= 10; l_pot += 20; }
    if (l_str == 0) { l_str = 3; scpy(msg, "Flop dealt! Check/Bet", 25); }
    else if (l_str == 3) { l_str = 4; scpy(msg, "Turn dealt! Check/Bet", 25); }
    else if (l_str == 4) { l_str = 5; scpy(msg, "River dealt! Check/Bet", 25); }
    else {
        int ms = score7(my_c[0], my_c[1]), as = score7(ai_c[0], ai_c[1]);
        l_over = 1;
        if (ms >= as) { l_my_p += l_pot; scpy(msg, "Showdown: YOU WIN POT!", 25); }
        else { l_ai_p += l_pot; scpy(msg, "Showdown: Bot wins!", 25); }
    }
}

static void draw_card(int x, int y, int big, char r, char s) {
    int w = big ? 24 : 18, h = big ? 23 : 16;
    char t[3];
    if (r == '?' || r == 0) {
        dw_bevel(x, y, w, h, 3, 1);
        dw_text(x + 4, y + (big ? 8 : 5), "??", 1);
        return;
    }
    dw_bevel(x, y, w, h, 1, 1);
    t[0] = r; t[1] = s; t[2] = 0;
    dw_text(x + (big ? 5 : 3), y + (big ? 8 : 5), t, (s == 'H' || s == 'D') ? 3 : 0);
}

static void draw_cards_str(int x, int y, int big, const char *hs, int maxc) {
    int i, step = big ? 27 : 20;
    for (i = 0; i < maxc && hs[i * 2] && hs[i * 2 + 1]; i++) {
        draw_card(x + i * step, y, big, hs[i * 2], hs[i * 2 + 1]);
    }
}

static void render(void) {
    int i;
    char ln[26], num[8];
    dw_begin();
    if (scr == 0) {
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "Texas Hold'em", 1);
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
        dw_rect(6, 17, 174, 12, 3);
        ln[0] = 0; scat(ln, "Hold'em Pot:$"); fmt_int(num, pot); scat(ln, num);
        dw_text(9, 20, ln, 1);
        dw_btn(148, 17, 31, 12, "Back", 0);

        if (loc) {
            char bh[12], mh[6], ah[6];
            int k;
            dw_text(8, 32, "Bot", 0);
            ln[0] = '$'; ln[1] = 0; fmt_int(num, (int)l_ai_p); scat(ln, num);
            dw_text(34, 32, ln, 0);
            for (k = 0; k < 2; k++) {
                ah[k * 2]     = l_over ? ranks[ai_c[k] % 13] : '?';
                ah[k * 2 + 1] = l_over ? suits[ai_c[k] / 13] : '?';
                mh[k * 2]     = ranks[my_c[k] % 13];
                mh[k * 2 + 1] = suits[my_c[k] / 13];
            }
            ah[4] = 0; mh[4] = 0;
            draw_cards_str(76, 30, 0, ah, 2);

            /* Community board */
            dw_text(8, 53, "Board:", 0);
            for (k = 0; k < 5; k++) {
                bh[k * 2]     = (k < (int)l_str) ? ranks[bd_c[k] % 13] : '?';
                bh[k * 2 + 1] = (k < (int)l_str) ? suits[bd_c[k] / 13] : '?';
            }
            bh[10] = 0;
            draw_cards_str(48, 49, 0, bh, 5);

            dw_rect(6, 68, 174, 9, 2);
            dw_text(8, 69, msg, 0);
            draw_cards_str(12, 80, 1, mh, 2);
            ln[0] = '$'; ln[1] = 0; fmt_int(num, (int)l_my_p); scat(ln, num);
            dw_text(74, 88, ln, 0);
            if (l_over) {
                dw_btn(48, 108, 86, 13, "Next Hand", 1);
            } else {
                dw_btn(6, 108, 46, 13, "Fold", 0);
                dw_btn(56, 108, 56, 13, "Check", 0);
                dw_btn(116, 108, 62, 13, "Bet $10", 1);
            }
        } else {
            int pc = (rx_len >= 94) ? (int)rx[5] : 0;
            int mc = (rx_len >= 94) ? (int)rx[6] : 0;
            /* Community cards at rx[7..17] */
            dw_text(8, 34, "Board", 0);
            if (rx[7]) draw_cards_str(46, 31, 0, (const char *)(rx + 7), 5);
            else dw_text(48, 34, "(Pre-flop)", 0);

            /* Opponents compact row */
            for (i = 1; i < pc && i < 3; i++) {
                int o = 94 + i * 28, y = 50 + (i - 1) * 9;
                int pur = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
                scpy(ln, (const char *)(rx + o), 8);
                dw_text(8, y, ln, (i == (int)rx[4]) ? 3 : 0);
                ln[0] = '$'; ln[1] = 0; fmt_int(num, pur); scat(ln, num);
                dw_text(64, y, ln, 0);
                scpy(ln, (const char *)(rx + o + 20), 8);
                dw_text(112, y, ln, 0);
            }

            dw_rect(6, 69, 174, 9, 2);
            scpy(ln, (const char *)(rx + 18), 19);
            dw_text(8, 70, ln[0] ? ln : msg, 0);

            if (pc > 0) {
                int o = 94;
                int pur = (int)rx[o + 10] | ((int)rx[o + 11] << 8);
                draw_cards_str(10, 81, 1, (const char *)(rx + o + 14), 2);
                ln[0] = '$'; ln[1] = 0; fmt_int(num, pur); scat(ln, num);
                dw_text(74, 84, ln, 0);
                scpy(ln, (const char *)(rx + o + 20), 8);
                dw_text(74, 94, ln, 3);
            }
            for (i = 0; i < mc && i < 4; i++) {
                int mo = 38 + i * 14;
                scpy(ln, (const char *)(rx + mo + 4), 6);
                dw_btn(6 + i * 44, 108, 42, 13, ln, i == mc - 1);
            }
            if (!mc) dw_text(22, 111, "Waiting for turn...", 0);
        }
    }
    dl_flush();
}

static void on_click(int mx, int my) {
    int i;
    if (scr == 0) {
        if (hit(mx, my, 112, 17, 32, 12)) { tbl[0] = 0; send_path("tables"); return; }
        if (hit(mx, my, 148, 17, 31, 12)) {
            loc = 1; scr = 1; l_my_p = 200; l_ai_p = 200; deal_local(); return;
        }
        if (rx_len >= 2 && rx[0] == 1) {
            int cnt = (int)rx[1];
            if (cnt > 6) cnt = 6;
            for (i = 0; i < cnt; i++) {
                if (hit(mx, my, 6, 43 + i * 13, 174, 12)) {
                    scpy(tbl, (const char *)(rx + 2 + i * 32), 8);
                    loc = 0; scr = 1; scpy(msg, "Joining Hold'em...", 25);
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
        int mc = (rx_len >= 94) ? (int)rx[6] : 0;
        for (i = 0; i < mc && i < 4; i++) {
            if (hit(mx, my, 6 + i * 44, 108, 42, 13)) {
                char p[16];
                p[0]='m';p[1]='o';p[2]='v';p[3]='e';p[4]='/';p[5]=0;
                scat(p, (const char *)(rx + 38 + i * 14));
                send_path(p);
                return;
            }
        }
    }
}

void main(void) {
    scr = 0; loc = 0; pdiv = 0; sent_t = 0; inflight = 0; rx_st = 0; rx_len = 0; tbl[0] = 0; rs = 79;
    scpy(msg, "Connecting Hold'em...", 25);
    fn_open("fujinet:holdem");
    for (;;) {
        int fl = (int)input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (!loc && fn_poll()) {
            if (!rx_len) scpy(msg, "Offline? Click [AI]", 25);
            else if (rx[0] == 1) { scr = 0; scpy(msg, "Select table or [AI]", 25); }
            else if (rx[0] == 2) scr = 1;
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
