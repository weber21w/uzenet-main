/*
 * UNOS Windows Entertainment Pack (WEPACK.UAP, kind=5, vmcc)
 * 4 Classic Offline Mouse-Driven Desktop Games:
 *   0: SkiFree   (Mouse downhill skiing, trees, jump ramps & Snow Monster!)
 *   1: JezzBall  (Bouncing atoms, L-click wall / R-click rotate, capture >=70%!)
 *   2: PipeDream (7x5 flowing water pipe puzzle w/ preview queue & timer!)
 *   3: Blackjack (Bankroll, Hit/Stand, soft Ace 1/11, Dealer AI)
 */
#include "unos_app.h"

static unsigned char game, over, lvl, lives;
static int score, best_ski, bank;
static unsigned short rng;

/* SkiFree */
static int ski_x, ski_air, yeti_x, yeti_y;
static int ox[12], oy[12];
static unsigned char ot[12];

/* JezzBall (16x8, cell=10x10) */
static unsigned char jb[128];
static int bx[4], by[4], bdx[4], bdy[4], nballs;
static int wx0, wy0, wx1, wy1, wdir, wact, jpct;

/* Pipe Dream (7x5) */
static unsigned char pg[35], pq[4];
static int pd_x, pd_y, pd_in, pd_tm, pd_ft;
static const unsigned char pipe_m[7] = { 0x0A, 0x05, 0x06, 0x0C, 0x03, 0x09, 0x0F };

/* Blackjack */
static unsigned char ph[8], dh[8], pn, dn, bj_st;

static int rnd(void) {
    rng = (unsigned short)(rng * 25173 + 13849);
    return (int)((rng >> 8) & 255);
}

static void dw_kv(int x, int y, const char *k, int v, int c) {
    char nb[8];
    dw_text(x, y, k, 0);
    fmt_int(nb, v);
    dw_text(x + 26, y, nb, c);
}

static int jb_at(int px, int py) {
    int gx = (px - 12) / 10, gy = (py - 34) / 10;
    if (gx < 0 || gx >= 16 || gy < 0 || gy >= 8) return 1;
    return jb[gy * 16 + gx];
}

static void jb_init(void) {
    int i;
    for (i = 0; i < 128; i++) jb[i] = 0;
    nballs = (lvl < 4) ? (lvl + 1) : 4;
    for (i = 0; i < nballs; i++) {
        bx[i] = 24 + (rnd() % 120); by[i] = 44 + (rnd() % 56);
        bdx[i] = (rnd() & 1) ? 2 : -2; bdy[i] = (rnd() & 1) ? 2 : -2;
    }
    wact = 0; jpct = 0;
}

static void jb_seal(void) {
    int i, chg = 1, fill = 0;
    unsigned char vis[128];
    for (i = 0; i < 128; i++) { if (jb[i] == 2) jb[i] = 1; vis[i] = 0; }
    for (i = 0; i < nballs; i++) {
        int gx = (bx[i] - 12) / 10, gy = (by[i] - 34) / 10;
        if (gx >= 0 && gx < 16 && gy >= 0 && gy < 8) vis[gy * 16 + gx] = 1;
    }
    while (chg) {
        chg = 0;
        for (i = 0; i < 128; i++) {
            if (!vis[i] && !jb[i] &&
                (((i & 15) > 0 && vis[i - 1]) || ((i & 15) < 15 && vis[i + 1]) ||
                 (i >= 16 && vis[i - 16]) || (i < 112 && vis[i + 16]))) {
                vis[i] = 1; chg = 1;
            }
        }
    }
    for (i = 0; i < 128; i++) { if (!jb[i] && !vis[i]) jb[i] = 1; if (jb[i]) fill++; }
    jpct = (fill * 100) / 128;
    if (jpct >= 70) { lvl++; jb_init(); }
}

static int bj_val(unsigned char *h, int n) {
    int i, s = 0, a = 0;
    for (i = 0; i < n; i++) {
        int r = h[i] % 13;
        if (r == 0) { s += 11; a++; }
        else if (r >= 9) s += 10;
        else s += r + 1;
    }
    while (s > 21 && a > 0) { s -= 10; a--; }
    return s;
}

static void bj_deal(void) {
    int i;
    if (bank < 25) bank = 500;
    bank -= 25; pn = 2; dn = 2; bj_st = 0;
    for (i = 0; i < 2; i++) { ph[i] = (unsigned char)(rnd() % 52); dh[i] = (unsigned char)(rnd() % 52); }
    if (bj_val(ph, 2) == 21) { bj_st = 1; bank += 62; }
}

static void ski_spawn(int i, int y) {
    ox[i] = 12 + (rnd() % 160); oy[i] = y; ot[i] = (unsigned char)(rnd() % 3);
}

static void start_game(int g) {
    int i;
    game = (unsigned char)g; over = 0; score = 0; lvl = 1; lives = 3;
    if (g == 0) {
        ski_x = 92; ski_air = 0; yeti_y = -20;
        for (i = 0; i < 12; i++) ski_spawn(i, 60 + (rnd() % 90));
    } else if (g == 1) { wdir = 0; jb_init(); }
    else if (g == 2) {
        for (i = 0; i < 35; i++) pg[i] = 0;
        pd_x = 1; pd_y = 2; pd_in = 3; pg[15] = 0x1A;
        for (i = 0; i < 4; i++) pq[i] = pipe_m[rnd() % 7];
        pd_tm = 45; pd_ft = 0;
    } else { if (bank <= 0) bank = 500; bj_deal(); }
}

static void step_game(void) {
    int i;
    if (over) return;
    if (game == 0) {
        int spd = ski_air ? 4 : 3;
        score += spd; if (score > best_ski) best_ski = score;
        if (ski_air > 0) ski_air--;
        for (i = 0; i < 12; i++) {
            oy[i] -= spd;
            if (oy[i] < 30) ski_spawn(i, 122 + (rnd() % 20));
            if (oy[i] >= 50 && oy[i] <= 62 && ski_x >= ox[i] - 5 && ski_x <= ox[i] + 9) {
                if (ot[i] == 2) { ski_air = 14; score += 25; }
                else if (!ski_air) over = 1;
            }
        }
        if (score > 350) {
            if (yeti_y < 0) { yeti_x = 14; yeti_y = 36; }
            yeti_x += (yeti_x < ski_x) ? 2 : -2;
            if (yeti_y < 56) yeti_y++;
            if (yeti_y >= 52 && ski_x >= yeti_x - 6 && ski_x <= yeti_x + 6 && !ski_air) over = 1;
        }
    } else if (game == 1) {
        if (wact) {
            int done = 1, dx = !wdir, dy = wdir;
            if (wx0 >= 0 && wy0 >= 0 && !jb[wy0 * 16 + wx0]) { jb[wy0 * 16 + wx0] = 2; wx0 -= dx; wy0 -= dy; done = 0; }
            if (wx1 < 16 && wy1 < 8 && !jb[wy1 * 16 + wx1]) { jb[wy1 * 16 + wx1] = 2; wx1 += dx; wy1 += dy; done = 0; }
            if (done) { wact = 0; jb_seal(); }
        }
        for (i = 0; i < nballs; i++) {
            int nx = bx[i] + bdx[i], ny = by[i] + bdy[i], c;
            if (jb_at(nx, by[i]) == 1) { bdx[i] = -bdx[i]; nx = bx[i]; }
            if (jb_at(nx, ny) == 1) { bdy[i] = -bdy[i]; ny = by[i]; }
            bx[i] = nx; by[i] = ny;
            c = jb_at(nx, ny);
            if (c == 2) {
                int k;
                for (k = 0; k < 128; k++) if (jb[k] == 2) jb[k] = 0;
                wact = 0; if (--lives == 0) over = 1;
            }
        }
    } else if (game == 2) {
        if (pd_tm > 0) { pd_tm--; return; }
        if (++pd_ft >= 8) {
            int m = pg[pd_y * 7 + pd_x] & 15, out_d = -1, d, nx, ny, opp;
            const int ddx[4] = { 0, 1, 0, -1 }, ddy[4] = { -1, 0, 1, 0 };
            pd_ft = 0;
            if (m == 15) out_d = pd_in ^ 2;
            else for (d = 0; d < 4; d++) if (d != pd_in && (m & (1 << d))) { out_d = d; break; }
            if (out_d < 0) { over = 1; return; }
            nx = pd_x + ddx[out_d]; ny = pd_y + ddy[out_d]; opp = out_d ^ 2;
            if (nx < 0 || nx >= 7 || ny < 0 || ny >= 5 || !(pg[ny * 7 + nx] & (1 << opp))) { over = 1; return; }
            pd_x = nx; pd_y = ny; pd_in = opp;
            pg[ny * 7 + nx] = (unsigned char)(pg[ny * 7 + nx] | 0x10);
            score += 10;
        }
    }
}

static void draw_pipe(int x, int y, int m, int fl) {
    int c = fl ? 3 : 0;
    dw_rect(x + 5, y + 5, 4, 4, c);
    if (m & 1) dw_rect(x + 5, y,     4, 6, c);
    if (m & 2) dw_rect(x + 8, y + 5, 6, 4, c);
    if (m & 4) dw_rect(x + 5, y + 8, 4, 6, c);
    if (m & 8) dw_rect(x,     y + 5, 6, 4, c);
}

static void draw_card(int x, int y, int c, int hid) {
    const char *rk = "A23456789TJQK";
    char s[2]; s[0] = rk[c % 13]; s[1] = 0;
    dw_bevel(x, y, 20, 26, hid ? 3 : 1, 1);
    if (!hid) dw_text(x + 5, y + 7, s, (c >= 26) ? 3 : 0);
}

static void render(void) {
    int i;
    dw_begin();
    dw_rect(4, 16, 178, 108, 1);
    dw_rect(4, 16, 178, 14, 2);
    dw_btn(6,   17, 34, 12, "Ski",  game == 0);
    dw_btn(42,  17, 38, 12, "Jezz", game == 1);
    dw_btn(82,  17, 38, 12, "Pipe", game == 2);
    dw_btn(122, 17, 32, 12, "BJ21", game == 3);
    dw_btn(156, 17, 24, 12, "Nw",   0);

    if (game == 0) {
        for (i = 0; i < 12; i++) dw_rect(ox[i], oy[i], 8, ot[i] == 2 ? 3 : 7, ot[i] == 2 ? 3 : 0);
        dw_rect(ski_x - 2, ski_air ? 50 : 56, 5, 7, 3);
        if (yeti_y >= 0) dw_rect(yeti_x - 4, yeti_y, 9, 10, 0);
        dw_kv(8, 114, "Dst:", score, 3);
        dw_kv(104, 114, "HI:", best_ski, 3);
    } else if (game == 1) {
        dw_rect(12, 34, 160, 80, 0);
        for (i = 0; i < 128; i++)
            if (jb[i]) dw_rect(12 + (i & 15) * 10, 34 + (i >> 4) * 10, 10, 10, (jb[i] == 1) ? 2 : 3);
        for (i = 0; i < nballs; i++) dw_rect(bx[i] - 2, by[i] - 2, 4, 4, 1);
        dw_text(8, 115, wdir ? "V" : "H", 3);
        dw_kv(22, 115, "Pct:", jpct, 3);
        dw_kv(86, 115, "Liv:", lives, 0);
    } else if (game == 2) {
        for (i = 0; i < 4; i++) {
            dw_bevel(10, 38 + i * 18, 16, 16, i == 0 ? 2 : 1, 0);
            draw_pipe(11, 39 + i * 18, pq[i], 0);
        }
        dw_rect(36, 36, 114, 77, 2);
        for (i = 0; i < 35; i++) {
            int gx = 38 + (i % 7) * 16, gy = 38 + (i / 7) * 15, v = pg[i];
            dw_rect(gx, gy, 14, 14, 1);
            if (v) draw_pipe(gx, gy, v & 15, v & 16);
        }
        dw_kv(38, 115, pd_tm ? "Tmr:" : "Scr:", pd_tm ? pd_tm : score, 3);
    } else {
        dw_kv(10, 33, "Dlr:", bj_st ? bj_val(dh, dn) : 0, 3);
        dw_kv(96, 33, "Bnk:", bank, 3);
        for (i = 0; i < dn; i++) draw_card(10 + i * 22, 42, dh[i], (i == 1 && !bj_st));
        dw_kv(10, 71, "You:", bj_val(ph, pn), 3);
        for (i = 0; i < pn; i++) draw_card(10 + i * 22, 80, ph[i], 0);
        if (!bj_st) { dw_btn(10, 109, 44, 13, "Hit", 1); dw_btn(58, 109, 52, 13, "Stand", 0); }
        else { dw_text(10, 112, (bj_st == 1) ? "WIN!" : "DONE", 3); dw_btn(96, 109, 56, 13, "Deal", 1); }
    }

    if (over && game < 3) {
        dw_bevel(46, 56, 94, 20, 2, 1);
        dw_text(56, 62, "GAME OVER!", 0);
    }
    dl_flush();
}

int main(void) {
    rng = 0x9E27u; bank = 500;
    start_game(0);
    for (;;) {
        unsigned char fl = input.flags, k = input.key, pad = input.pad;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2], i;

        if ((fl & 4) && (mb & 1) && my >= 16 && my < 30) {
            if (mx < 41) start_game(0);
            else if (mx < 81) start_game(1);
            else if (mx < 121) start_game(2);
            else if (mx < 155) start_game(3);
            else start_game(game);
        } else if (over && game < 3 && (((fl & 4) && (mb & 1)) || k == ' ')) {
            start_game(game);
        } else if (game == 0 && !over) {
            if ((fl & 4) && (mb & 5) && my >= 30) ski_x = mx;
            if (k == UOS_KEY_LEFT || (pad & 4)) ski_x -= 6;
            if (k == UOS_KEY_RIGHT || (pad & 8)) ski_x += 6;
            if (ski_x < 10) ski_x = 10;
            if (ski_x > 174) ski_x = 174;
        } else if (game == 1 && !over) {
            if (k == ' ' || ((fl & 4) && (mb & 2))) wdir ^= 1;
            if ((fl & 4) && (mb & 1) && !wact && mx >= 12 && mx < 172 && my >= 34 && my < 114) {
                int gx = (mx - 12) / 10, gy = (my - 34) / 10;
                if (!jb[gy * 16 + gx]) { wx0 = gx; wy0 = gy; wx1 = gx + (!wdir); wy1 = gy + wdir; wact = 1; }
            }
        } else if (game == 2 && !over) {
            if ((fl & 4) && (mb & 1) && mx >= 38 && mx < 150 && my >= 38 && my < 113) {
                int gx = (mx - 38) / 16, gy = (my - 38) / 15;
                if (!(pg[gy * 7 + gx] & 0x10)) {
                    pg[gy * 7 + gx] = pq[0];
                    for (i = 0; i < 3; i++) pq[i] = pq[i + 1];
                    pq[3] = pipe_m[rnd() % 7];
                }
            }
        } else if (game == 3 && (fl & 4) && (mb & 1) && my >= 107) {
            if (!bj_st) {
                if (mx < 54 && pn < 8) { ph[pn++] = (unsigned char)(rnd() % 52); if (bj_val(ph, pn) > 21) bj_st = 2; }
                else if (mx < 110) {
                    int pv = bj_val(ph, pn), dv;
                    while (bj_val(dh, dn) < 17 && dn < 8) dh[dn++] = (unsigned char)(rnd() % 52);
                    dv = bj_val(dh, dn);
                    if (dv > 21 || pv > dv) { bj_st = 1; bank += 50; }
                    else if (pv == dv) { bj_st = 3; bank += 25; }
                    else bj_st = 2;
                }
            } else if (mx >= 96) bj_deal();
        }

        if ((fl & 8) || !(fl & 1)) step_game();
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | ((game < 3) ? APP_ST_WANT_TICK : 0));
        __yield();
    }
    return 0;
}
