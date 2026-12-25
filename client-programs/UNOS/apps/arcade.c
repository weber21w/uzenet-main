/*
 * UNOS Retro Arcade Pack (ARCADE.UAP, kind=5, vmcc)
 * 4 Classic Offline Action Games:
 *   0: Blocks   (10x16 Tetris w/ 7 tetrominoes, wall-kick rotate, next preview, drop)
 *   1: Breakout (Mouse/key paddle, 4x10 bricks, angled bounces, stages & lives)
 *   2: Invaders (3x7 marching alien swarm, bunker shields, laser cannon & waves)
 *   3: Pong     (Mouse/key cyber paddle vs responsive AI, first to 7)
 */
#include "unos_app.h"

static unsigned char game, over, lives, tick, stage;
static int score, best[4];
static unsigned short rng;

/* Shared grid/state buffers (compact!) */
static unsigned char brd[160]; /* Blocks 10x16 OR Breakout 10x4 OR Invaders 7x3 */
static int px, py, bx, by, bdx, bdy, ex, ey, fire_x, fire_y, eb_x, eb_y;
static unsigned char cur_p, cur_r, nxt_p, drop_t, inv_dir, inv_t, p_sc, e_sc;

/* 7 Tetrominoes x 4 rotations packed as 16-bit 4x4 bitmasks (MSB=top-left) */
static const unsigned short tet_m[28] = {
    0x0F00, 0x2222, 0x00F0, 0x4444, /* I */
    0x6600, 0x6600, 0x6600, 0x6600, /* O */
    0x4E00, 0x4640, 0x0E40, 0x4C40, /* T */
    0x6C00, 0x4620, 0x06C0, 0x8C40, /* S */
    0xC600, 0x2640, 0x0C60, 0x4C80, /* Z */
    0x8E00, 0x6440, 0x0E20, 0x44C0, /* J */
    0x2E00, 0x4460, 0x0E80, 0xC440  /* L */
};

static int rnd(void) {
    rng = (unsigned short)(rng * 25173 + 13849);
    return (int)((rng >> 8) & 255);
}

static int tet_bit(int p, int r, int x, int y) {
    return (tet_m[(p * 4) + (r & 3)] >> (15 - (y * 4 + x))) & 1;
}

static int tet_ok(int tx, int ty, int p, int r) {
    int x, y;
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 4; x++) {
            if (!tet_bit(p, r, x, y)) continue;
            if (tx + x < 0 || tx + x >= 10 || ty + y >= 16) return 0;
            if (ty + y >= 0 && brd[(ty + y) * 10 + tx + x]) return 0;
        }
    }
    return 1;
}

static void tet_spawn(void) {
    cur_p = nxt_p; nxt_p = (unsigned char)(rnd() % 7);
    cur_r = 0; px = 3; py = 0; drop_t = 0;
    if (!tet_ok(px, py, cur_p, cur_r)) over = 1;
}

static void tet_lock(void) {
    int x, y, r, c, lines = 0;
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++)
            if (tet_bit(cur_p, cur_r, x, y) && py + y >= 0 && py + y < 16)
                brd[(py + y) * 10 + px + x] = (unsigned char)(1 + (cur_p & 1) + 1);
    for (y = 15; y >= 0; y--) {
        int full = 1;
        for (x = 0; x < 10; x++) if (!brd[y * 10 + x]) { full = 0; break; }
        if (full) {
            lines++;
            for (r = y; r > 0; r--) for (c = 0; c < 10; c++) brd[r * 10 + c] = brd[(r - 1) * 10 + c];
            for (c = 0; c < 10; c++) brd[c] = 0;
            y++;
        }
    }
    if (lines) score += lines * lines * 10;
    tet_spawn();
}

static void brk_fill(void) {
    int i;
    for (i = 0; i < 40; i++) brd[i] = (unsigned char)((i / 10 == 0) ? 3 : ((i / 10 == 3) ? 2 : 1));
    px = 78; bx = 92; by = 92; bdx = 2; bdy = -2;
}

static void inv_fill(void) {
    int i;
    for (i = 0; i < 21; i++) brd[i] = 1;
    px = 86; ex = 16; ey = 36; inv_dir = 1; inv_t = 0;
    fire_y = -1; eb_y = -1;
}

static void start_game(int g) {
    int i;
    game = (unsigned char)g; over = 0; score = 0; stage = 1; lives = 3; tick = 0;
    for (i = 0; i < 160; i++) brd[i] = 0;
    if (g == 0) { nxt_p = (unsigned char)(rnd() % 7); tet_spawn(); }
    else if (g == 1) brk_fill();
    else if (g == 2) inv_fill();
    else { p_sc = 0; e_sc = 0; py = 64; ey = 64; bx = 92; by = 72; bdx = 3; bdy = 2; }
}

static void step_game(void) {
    int i, x, y;
    if (over) return;
    tick++;
    if (game == 0) {
        int spd = 7 - (score / 120);
        if (spd < 2) spd = 2;
        if (++drop_t >= spd) {
            drop_t = 0;
            if (tet_ok(px, py + 1, cur_p, cur_r)) py++;
            else tet_lock();
        }
    } else if (game == 1) {
        int rem = 0;
        bx += bdx; by += bdy;
        if (bx <= 8) { bx = 8; bdx = -bdx; }
        if (bx >= 174) { bx = 174; bdx = -bdx; }
        if (by <= 32) { by = 32; bdy = -bdy; }
        if (by >= 106 && by <= 112 && bdy > 0 && bx >= px - 2 && bx <= px + 30) {
            bdy = -bdy;
            bdx = (bx - (px + 14)) / 5;
            if (bdx == 0) bdx = 1;
        }
        if (by >= 36 && by < 64) {
            int col = (bx - 12) / 16, row = (by - 36) / 7;
            if (col >= 0 && col < 10 && row >= 0 && row < 4 && brd[row * 10 + col]) {
                brd[row * 10 + col] = 0; bdy = -bdy;
                score += 10;
            }
        }
        for (i = 0; i < 40; i++) if (brd[i]) rem++;
        if (rem == 0) { stage++; brk_fill(); }
        if (by > 120) {
            if (--lives == 0) over = 1;
            else { bx = px + 14; by = 96; bdx = 2; bdy = -2; }
        }
    } else if (game == 2) {
        int alive = 0, minx = 200, maxx = 0, maxy = 0;
        if (fire_y >= 0) {
            fire_y -= 6;
            if (fire_y < 32) fire_y = -1;
            else {
                for (y = 0; y < 3; y++) {
                    for (x = 0; x < 7; x++) {
                        int ax = ex + x * 18, ay = ey + y * 12;
                        if (brd[y * 7 + x] && fire_x >= ax && fire_x <= ax + 12 && fire_y >= ay && fire_y <= ay + 8) {
                            brd[y * 7 + x] = 0; fire_y = -1;
                            score += 20;
                        }
                    }
                }
            }
        }
        if (eb_y >= 0) {
            eb_y += 4;
            if (eb_y >= 108 && eb_y <= 116 && eb_x >= px && eb_x <= px + 14) {
                eb_y = -1;
                if (--lives == 0) over = 1;
            } else if (eb_y > 120) eb_y = -1;
        }
        for (y = 0; y < 3; y++) {
            for (x = 0; x < 7; x++) {
                if (brd[y * 7 + x]) {
                    int ax = ex + x * 18, ay = ey + y * 12;
                    alive++;
                    if (ax < minx) minx = ax;
                    if (ax + 12 > maxx) maxx = ax + 12;
                    if (ay + 8 > maxy) maxy = ay + 8;
                }
            }
        }
        if (alive == 0) { stage++; inv_fill(); return; }
        if (maxy >= 104) { over = 1; return; }
        if (++inv_t >= ((alive < 6) ? 2 : 4)) {
            inv_t = 0;
            if (inv_dir && maxx >= 172) { inv_dir = 0; ey += 6; }
            else if (!inv_dir && minx <= 10) { inv_dir = 1; ey += 6; }
            else ex += inv_dir ? 4 : -4;
            if (eb_y < 0 && (rnd() & 3) == 0) {
                int k = rnd() % 21;
                for (i = 0; i < 21; i++) {
                    int idx = (k + i) % 21;
                    if (brd[idx]) { eb_x = ex + (idx % 7) * 18 + 6; eb_y = ey + (idx / 7) * 12 + 8; break; }
                }
            }
        }
    } else {
        /* Pong */
        bx += bdx; by += bdy;
        if (by <= 33) { by = 33; bdy = -bdy; }
        if (by >= 116) { by = 116; bdy = -bdy; }
        if (ey + 11 < by && ey < 96) ey += 2;
        else if (ey + 11 > by && ey > 34) ey -= 2;
        if (bx <= 18 && bx >= 12 && bdx < 0 && by >= py - 2 && by <= py + 24) {
            bdx = -bdx; bdy = (by - (py + 11)) / 4;
            if (bdy == 0) bdy = 1;
        }
        if (bx >= 166 && bx <= 172 && bdx > 0 && by >= ey - 2 && by <= ey + 24) {
            bdx = -bdx; bdy = (by - (ey + 11)) / 4;
        }
        if (bx < 6) {
            e_sc++; bx = 92; by = 72; bdx = 3; bdy = (rnd() & 1) ? 2 : -2;
            if (e_sc >= 7) over = 1;
        } else if (bx > 178) {
            p_sc++; score = p_sc;
            bx = 92; by = 72; bdx = -3; bdy = (rnd() & 1) ? 2 : -2;
            if (p_sc >= 7) over = 1;
        }
    }
    if (score > best[game]) best[game] = score;
}

static void tet_drop(void) {
    while (tet_ok(px, py + 1, cur_p, cur_r)) py++;
    tet_lock();
}

static void tet_rot(void) {
    int nr = (cur_r + 1) & 3;
    if (tet_ok(px, py, cur_p, nr)) cur_r = (unsigned char)nr;
    else if (tet_ok(px - 1, py, cur_p, nr)) { px--; cur_r = (unsigned char)nr; }
    else if (tet_ok(px + 1, py, cur_p, nr)) { px++; cur_r = (unsigned char)nr; }
}

static void draw_hud(void) {
    char nb[8];
    dw_text(8, 116, "S:", 2); fmt_int(nb, score); dw_text(20, 116, nb, 1);
    dw_text(74, 116, "L:", 2); fmt_int(nb, lives); dw_text(86, 116, nb, 3);
    dw_text(124, 116, "W:", 2); fmt_int(nb, stage); dw_text(136, 116, nb, 1);
}

static void render(void) {
    int x, y;
    char nb[8];
    dw_begin();
    dw_rect(4, 16, 178, 108, 0);
    dw_rect(4, 16, 178, 14, 2);
    dw_btn(6,   17, 36, 12, "Blks", game == 0);
    dw_btn(44,  17, 36, 12, "Brk",  game == 1);
    dw_btn(82,  17, 36, 12, "Inv",  game == 2);
    dw_btn(120, 17, 32, 12, "Pong", game == 3);
    dw_btn(154, 17, 26, 12, "Rst",  0);

    if (game == 0) {
        dw_bevel(40, 31, 62, 92, 0, 0);
        for (y = 0; y < 16; y++)
            for (x = 0; x < 10; x++)
                if (brd[y * 10 + x]) dw_rect(41 + x * 6, 33 + y * 5, 5, 4, brd[y * 10 + x]);
        for (y = 0; y < 4; y++)
            for (x = 0; x < 4; x++)
                if (tet_bit(cur_p, cur_r, x, y) && py + y >= 0)
                    dw_rect(41 + (px + x) * 6, 33 + (py + y) * 5, 5, 4, 1);
        dw_text(110, 34, "NEXT", 2);
        for (y = 0; y < 4; y++)
            for (x = 0; x < 4; x++)
                if (tet_bit(nxt_p, 0, x, y)) dw_rect(112 + x * 6, 46 + y * 5, 5, 4, 3);
        dw_text(110, 74, "SCR:", 2); fmt_int(nb, score); dw_text(136, 74, nb, 1);
        dw_text(110, 86, "HI:", 2);  fmt_int(nb, best[0]); dw_text(130, 86, nb, 3);
        {
            const char *tl = "<R>v"; char s2[2]; s2[1] = 0;
            for (x = 0; x < 4; x++) { s2[0] = tl[x]; dw_btn(110 + x * 18, 102, 16, 12, s2, 0); }
        }
    } else if (game == 1) {
        for (y = 0; y < 4; y++)
            for (x = 0; x < 10; x++)
                if (brd[y * 10 + x]) dw_rect(12 + x * 16, 36 + y * 7, 14, 5, brd[y * 10 + x]);
        dw_rect(px, 110, 28, 4, 1);
        dw_rect(bx - 1, by - 1, 4, 4, 3);
        draw_hud();
    } else if (game == 2) {
        for (y = 0; y < 3; y++) {
            for (x = 0; x < 7; x++) {
                if (brd[y * 7 + x]) {
                    int ax = ex + x * 18, ay = ey + y * 12;
                    dw_rect(ax, ay, 12, 6, (y == 0) ? 3 : 2);
                    dw_rect(ax + 2, ay + 2, 8, 2, 0);
                }
            }
        }
        dw_rect(px, 110, 14, 5, 1);
        dw_rect(px + 6, 107, 2, 3, 1);
        if (fire_y >= 0) dw_rect(fire_x, fire_y, 2, 5, 3);
        if (eb_y >= 0) dw_rect(eb_x, eb_y, 2, 5, 1);
        draw_hud();
    } else {
        for (y = 34; y < 120; y += 8) dw_rect(92, y, 2, 4, 2);
        dw_rect(12, py, 4, 22, 1);
        dw_rect(168, ey, 4, 22, 3);
        dw_rect(bx - 1, by - 1, 4, 4, 1);
        fmt_int(nb, p_sc); dw_text(68, 35, nb, 1);
        fmt_int(nb, e_sc); dw_text(108, 35, nb, 3);
    }

    if (over) {
        dw_bevel(46, 58, 94, 26, 2, 1);
        dw_text(60, 62, (game == 3 && p_sc >= 7) ? "YOU WIN!" : "GAME OVER", 0);
        dw_text(54, 73, "Click/Space Rst", 3);
    }
    dl_flush();
}

int main(void) {
    rng = 0x5A3Cu;
    start_game(0);
    for (;;) {
        unsigned char fl = input.flags, k = input.key, pad = input.pad;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];

        if ((fl & 4) && (mb & 1) && my >= 16 && my < 30) {
            if (mx < 43) start_game(0);
            else if (mx < 81) start_game(1);
            else if (mx < 119) start_game(2);
            else if (mx < 153) start_game(3);
            else start_game(game);
        } else if (over && (((fl & 4) && (mb & 1)) || k == ' ' || k == 13)) {
            start_game(game);
        } else if (!over) {
            if (game == 0) {
                if ((k == UOS_KEY_LEFT || k == 'a' || (pad & 4)) && tet_ok(px - 1, py, cur_p, cur_r)) px--;
                if ((k == UOS_KEY_RIGHT || k == 'd' || (pad & 8)) && tet_ok(px + 1, py, cur_p, cur_r)) px++;
                if (k == UOS_KEY_UP || k == 'w' || (pad & 1) || ((fl & 4) && (mb & 2))) tet_rot();
                if ((k == UOS_KEY_DOWN || k == 's' || (pad & 2)) && tet_ok(px, py + 1, cur_p, cur_r)) py++;
                if (k == ' ') tet_drop();
                if ((fl & 4) && (mb & 1) && my >= 100 && my < 116 && mx >= 110) {
                    int b = (mx - 110) / 18;
                    if (b == 0 && tet_ok(px - 1, py, cur_p, cur_r)) px--;
                    else if (b == 1) tet_rot();
                    else if (b == 2 && tet_ok(px + 1, py, cur_p, cur_r)) px++;
                    else if (b == 3) tet_drop();
                }
            } else if (game == 1 || game == 2) {
                int w = (game == 1) ? 28 : 14;
                if ((fl & 4) && (mb & 5) && my >= 30) px = mx - (w >> 1);
                if (k == UOS_KEY_LEFT || k == 'a' || (pad & 4)) px -= 8;
                if (k == UOS_KEY_RIGHT || k == 'd' || (pad & 8)) px += 8;
                if (px < 8) px = 8;
                if (px > 178 - w) px = 178 - w;
                if (game == 2 && fire_y < 0 && (k == ' ' || k == UOS_KEY_UP || ((fl & 4) && (mb & 1) && my >= 30))) {
                    fire_x = px + 6; fire_y = 104;
                }
            } else {
                if ((fl & 4) && (mb & 5) && my >= 30) py = my - 11;
                if (k == UOS_KEY_UP || k == 'w' || (pad & 1)) py -= 8;
                if (k == UOS_KEY_DOWN || k == 's' || (pad & 2)) py += 8;
                if (py < 34) py = 34;
                if (py > 98) py = 98;
            }
        }
        if ((fl & 8) || !(fl & 1)) step_game();
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
