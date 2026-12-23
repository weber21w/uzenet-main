/* UNOS Embedded Snake (SNAKE.UAP, kind=5, compiled w/ vmcc) */
#include "unos_app.h"

#define SW 22
#define SH 12
#define SMAX 40

static unsigned char sx[SMAX], sy[SMAX];
static unsigned char slen, fx, fy, alive, score, best;
static signed char dx, dy;

static void place_food(unsigned char seed) {
    unsigned char s = (unsigned char)(seed * 37 + 13);
    int tries, i;
    for (tries = 0; tries < 40; tries++) {
        unsigned char x = (unsigned char)(s % SW);
        unsigned char y;
        int hit = 0;
        s = (unsigned char)(s * 53 + 17);
        y = (unsigned char)(s % SH);
        for (i = 0; i < (int)slen; i++) if (sx[i] == x && sy[i] == y) { hit = 1; break; }
        if (!hit) { fx = x; fy = y; return; }
        s = (unsigned char)(s + 7);
    }
}

static void s_reset(unsigned char seed) {
    int i;
    slen = 4; dx = 1; dy = 0; alive = 1; score = 0;
    for (i = 0; i < 4; i++) { sx[i] = (unsigned char)(6 - i); sy[i] = 6; }
    place_food(seed);
}

static void s_dir(int nx, int ny) {
    if (nx != -dx || ny != -dy) { dx = (signed char)nx; dy = (signed char)ny; }
}

static void s_step(unsigned char seed) {
    int nx, ny, i, ate, tail;
    if (!alive) return;
    nx = (int)sx[0] + dx; ny = (int)sy[0] + dy;
    if (nx < 0 || nx >= SW || ny < 0 || ny >= SH) { alive = 0; return; }
    for (i = 0; i < (int)slen; i++) if (sx[i] == (unsigned char)nx && sy[i] == (unsigned char)ny) { alive = 0; return; }
    ate = (nx == (int)fx && ny == (int)fy);
    tail = (ate && slen < SMAX) ? (int)slen : (int)slen - 1;
    for (i = tail; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
    sx[0] = (unsigned char)nx; sy[0] = (unsigned char)ny;
    if (ate) {
        if (slen < SMAX) slen++;
        score++;
        if (score > best) best = score;
        place_food(seed);
    }
}

static void render(void) {
    char b[24], n[8];
    int i, p = 0;
    dw_begin();
    b[0]='S'; b[1]='c'; b[2]=':'; fmt_int(b + 3, score);
    while (b[p]) p++;
    b[p++]=' '; b[p++]='H'; b[p++]='i'; b[p++]=':';
    fmt_int(n, best); i = 0; while (n[i]) b[p++] = n[i++]; b[p] = 0;
    dw_text(10, 20, b, 0);
    dw_btn(136, 18, 36, 12, "New", 0);
    dw_bevel(22, 32, SW * 6 + 2, SH * 6 + 2, 0, 0);
    dw_rect(24 + fx * 6, 34 + fy * 6, 4, 4, 3);
    for (i = 0; i < (int)slen; i++) dw_rect(23 + sx[i] * 6, 33 + sy[i] * 6, 5, 5, i == 0 ? 1 : 2);
    if (!alive) dw_text(60, 64, "GAME OVER", 3);
    dw_btn(24, 108, 30, 12, "<", 0);
    dw_btn(58, 108, 30, 12, "^", 0);
    dw_btn(92, 108, 30, 12, "v", 0);
    dw_btn(126, 108, 30, 12, ">", 0);
    dl_flush();
}

int main(void) {
    best = 0;
    s_reset(1);
    for (;;) {
        unsigned char k = input.key, fl = input.flags, tk = input.ctl[3];
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            if (my >= 18 && my < 30 && mx >= 136) s_reset(tk);
            else if (my >= 108 && my < 120) {
                if (mx < 56) s_dir(-1, 0);
                else if (mx < 90) s_dir(0, -1);
                else if (mx < 124) s_dir(0, 1);
                else s_dir(1, 0);
            }
        } else if (k) {
            if (k == UOS_KEY_LEFT || k == 'a' || k == 'A') s_dir(-1, 0);
            else if (k == UOS_KEY_UP || k == 'w' || k == 'W') s_dir(0, -1);
            else if (k == UOS_KEY_DOWN || k == 's' || k == 'S') s_dir(0, 1);
            else if (k == UOS_KEY_RIGHT || k == 'd' || k == 'D') s_dir(1, 0);
            else if (k == 'r' || k == 'R' || k == UOS_KEY_ENTER) s_reset(tk);
        } else if (fl & 8) {
            s_step(tk);
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | (alive ? APP_ST_WANT_TICK : 0));
        __yield();
    }
    return 0;
}
