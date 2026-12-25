/*
 * UNOS Brain & Board Puzzle Pack (PUZZLE.UAP, kind=5, vmcc)
 * 4 Classic Offline Strategy & Puzzle Games:
 *   0: 2048      (4x4 tile merger, keys + mouse dir pad, score & best)
 *   1: Connect 4 (7x6 drop-in board vs smart win/block AI)
 *   2: Reversi   (8x8 Othello vs corner-preferring AI w/ legal hints)
 *   3: Sudoku    (9x9 randomized solvable generator, click cell + 1..9 keypad)
 */
#include "unos_app.h"

static unsigned char game, over, winner, sel_c;
static int score, best2048;
static unsigned short rng;

static unsigned short t2048[16];
static unsigned char brd[81]; /* Conn4 (42B), Reversi (64B), Sudoku (81B) */
static unsigned char fix[81]; /* Sudoku fixed givens mask */

static const unsigned char sud_seed[9] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };

static int rnd(void) {
    rng = (unsigned short)(rng * 25173 + 13849);
    return (int)((rng >> 8) & 255);
}

/* ---- 2048 ---- */
static void add_2048(void) {
    int emp[16], n = 0, i;
    for (i = 0; i < 16; i++) if (!t2048[i]) emp[n++] = i;
    if (n) t2048[emp[rnd() % n]] = (unsigned short)((rnd() % 10 == 0) ? 4 : 2);
}

static int slide_line(unsigned short *ln) {
    int i, j = 0, mv = 0;
    unsigned short tmp[4];
    for (i = 0; i < 4; i++) tmp[i] = 0;
    for (i = 0; i < 4; i++) if (ln[i]) tmp[j++] = ln[i];
    for (i = 0; i < 3; i++) {
        if (tmp[i] && tmp[i] == tmp[i + 1]) {
            tmp[i] = (unsigned short)(tmp[i] * 2);
            score += tmp[i];
            if (score > best2048) best2048 = score;
            for (j = i + 1; j < 3; j++) tmp[j] = tmp[j + 1];
            tmp[3] = 0;
        }
    }
    for (i = 0; i < 4; i++) { if (ln[i] != tmp[i]) mv = 1; ln[i] = tmp[i]; }
    return mv;
}

static void move_2048(int dir) {
    /* dir: 0=L, 1=R, 2=U, 3=D */
    int r, c, mv = 0;
    unsigned short ln[4];
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 4; c++) {
            int idx = (dir < 2) ? (r * 4 + (dir ? (3 - c) : c)) : ((dir == 3 ? (3 - c) : c) * 4 + r);
            ln[c] = t2048[idx];
        }
        if (slide_line(ln)) mv = 1;
        for (c = 0; c < 4; c++) {
            int idx = (dir < 2) ? (r * 4 + (dir ? (3 - c) : c)) : ((dir == 3 ? (3 - c) : c) * 4 + r);
            t2048[idx] = ln[c];
        }
    }
    if (mv) add_2048();
}

/* ---- Connect 4 (7x6) ---- */
static int c4_drop(int col, int p) {
    int r;
    if (col < 0 || col >= 7 || brd[col]) return -1;
    for (r = 5; r >= 0; r--) if (!brd[r * 7 + col]) { brd[r * 7 + col] = (unsigned char)p; return r; }
    return -1;
}

static int c4_win(int p) {
    int r, c, d, k;
    const int dx[4] = { 1, 0, 1, 1 };
    const int dy[4] = { 0, 1, 1, -1 };
    for (r = 0; r < 6; r++) {
        for (c = 0; c < 7; c++) {
            if (brd[r * 7 + c] != p) continue;
            for (d = 0; d < 4; d++) {
                int ok = 1;
                for (k = 1; k < 4; k++) {
                    int nr = r + dy[d] * k, nc = c + dx[d] * k;
                    if (nr < 0 || nr >= 6 || nc < 0 || nc >= 7 || brd[nr * 7 + nc] != p) { ok = 0; break; }
                }
                if (ok) return 1;
            }
        }
    }
    return 0;
}

static void c4_ai(void) {
    int c, r, best_c = -1, p;
    const int ord[7] = { 3, 2, 4, 1, 5, 0, 6 };
    for (p = 2; p >= 1; p--) {
        for (c = 0; c < 7; c++) {
            r = c4_drop(c, p);
            if (r >= 0) {
                int w = c4_win(p);
                brd[r * 7 + c] = 0;
                if (w) { best_c = c; break; }
            }
        }
        if (best_c >= 0) break;
    }
    if (best_c < 0) for (c = 0; c < 7; c++) if (!brd[ord[c]]) { best_c = ord[c]; break; }
    if (best_c >= 0) {
        c4_drop(best_c, 2);
        if (c4_win(2)) { over = 1; winner = 2; }
    } else over = 1;
}

/* ---- Reversi (8x8) ---- */
static int rev_move(int r, int c, int p, int apply) {
    int dr, dc, tot = 0, opp = 3 - p;
    if (r < 0 || r >= 8 || c < 0 || c >= 8 || brd[r * 8 + c]) return 0;
    for (dr = -1; dr <= 1; dr++) {
        for (dc = -1; dc <= 1; dc++) {
            int nr, nc, cnt = 0;
            if (!dr && !dc) continue;
            nr = r + dr; nc = c + dc;
            while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && brd[nr * 8 + nc] == opp) {
                nr += dr; nc += dc; cnt++;
            }
            if (cnt > 0 && nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && brd[nr * 8 + nc] == p) {
                tot += cnt;
                if (apply) {
                    nr = r + dr; nc = c + dc;
                    while (cnt-- > 0) { brd[nr * 8 + nc] = (unsigned char)p; nr += dr; nc += dc; }
                }
            }
        }
    }
    if (tot && apply) brd[r * 8 + c] = (unsigned char)p;
    return tot;
}

static int rev_has(int p) {
    int r, c;
    for (r = 0; r < 8; r++) for (c = 0; c < 8; c++) if (rev_move(r, c, p, 0)) return 1;
    return 0;
}

static void rev_ai(void) {
    int r, c, br = -1, bc = -1, bs = -99;
    for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
            int fl = rev_move(r, c, 2, 0);
            if (fl) {
                int sc = fl + (((r == 0 || r == 7) && (c == 0 || c == 7)) ? 20 : 0);
                if (sc > bs) { bs = sc; br = r; bc = c; }
            }
        }
    }
    if (br >= 0) rev_move(br, bc, 2, 1);
    if (!rev_has(1) && !rev_has(2)) over = 1;
}

/* ---- 9x9 Sudoku ---- */
static void sud_init(void) {
    int r, c, i, perm[9];
    for (i = 0; i < 9; i++) perm[i] = sud_seed[i];
    for (i = 8; i > 0; i--) { int j = rnd() % (i + 1), t = perm[i]; perm[i] = perm[j]; perm[j] = t; }
    for (r = 0; r < 9; r++) {
        for (c = 0; c < 9; c++) {
            int v = perm[((r * 3) + (r / 3) + c) % 9];
            int keep = (rnd() % 100) < 42;
            brd[r * 9 + c] = (unsigned char)(keep ? v : 0);
            fix[r * 9 + c] = (unsigned char)keep;
        }
    }
    sel_c = 0;
}

static int sud_bad(int r, int c, int v) {
    int i, br = (r / 3) * 3, bc = (c / 3) * 3;
    if (!v) return 0;
    for (i = 0; i < 9; i++) {
        if (i != c && brd[r * 9 + i] == v) return 1;
        if (i != r && brd[i * 9 + c] == v) return 1;
        if ((br + i / 3) != r || (bc + i % 3) != c)
            if (brd[(br + i / 3) * 9 + bc + i % 3] == v) return 1;
    }
    return 0;
}

static void start_game(int g) {
    int i;
    game = (unsigned char)g; over = 0; winner = 0; score = 0;
    for (i = 0; i < 81; i++) { brd[i] = 0; fix[i] = 0; }
    if (g == 0) {
        for (i = 0; i < 16; i++) t2048[i] = 0;
        add_2048(); add_2048();
    } else if (g == 2) {
        brd[27] = 2; brd[28] = 1; brd[35] = 1; brd[36] = 2;
    } else if (g == 3) {
        sud_init();
    }
}

static void render(void) {
    int r, c, i;
    char nb[8];
    dw_begin();
    dw_rect(4, 16, 178, 108, 1);
    dw_rect(4, 16, 178, 14, 2);
    dw_btn(6,   17, 36, 12, "2048", game == 0);
    dw_btn(44,  17, 38, 12, "Con4", game == 1);
    dw_btn(84,  17, 36, 12, "Rev",  game == 2);
    dw_btn(122, 17, 34, 12, "Sudk", game == 3);
    dw_btn(158, 17, 22, 12, "Nw",   0);

    if (game == 0) {
        dw_rect(10, 34, 96, 84, 0);
        for (r = 0; r < 4; r++) {
            for (c = 0; c < 4; c++) {
                int v = t2048[r * 4 + c];
                int col = !v ? 2 : ((v >= 64) ? 3 : 1);
                dw_bevel(12 + c * 23, 36 + r * 20, 21, 18, col, v > 0);
                if (v) { fmt_int(nb, v); dw_text(14 + c * 23, 42 + r * 20, nb, (col == 3) ? 1 : 0); }
            }
        }
        dw_text(112, 36, "SCR:", 3); fmt_int(nb, score); dw_text(138, 36, nb, 0);
        dw_text(112, 48, "HI:", 3);  fmt_int(nb, best2048); dw_text(132, 48, nb, 0);
        dw_btn(134, 68, 20, 14, "^", 0);
        dw_btn(112, 84, 20, 14, "<", 0);
        dw_btn(134, 84, 20, 14, "v", 0);
        dw_btn(156, 84, 20, 14, ">", 0);
    } else if (game == 1) {
        dw_rect(12, 34, 114, 86, 3);
        for (r = 0; r < 6; r++) {
            for (c = 0; c < 7; c++) {
                int v = brd[r * 7 + c];
                dw_rect(15 + c * 16, 37 + r * 14, 12, 11, v == 0 ? 1 : (v == 1 ? 0 : 2));
                if (v == 2) dw_rect(18 + c * 16, 40 + r * 14, 6, 5, 1);
            }
        }
        dw_text(130, 38, "YOU:Blk", 0);
        dw_text(130, 50, "AI: Wht", 3);
        dw_text(130, 68, over ? (winner == 1 ? "YOU WIN!" : (winner == 2 ? "AI WINS!" : "DRAW!")) : "Click Col", 0);
    } else if (game == 2) {
        int b_cnt = 0, w_cnt = 0;
        dw_rect(10, 33, 97, 89, 2);
        for (r = 0; r < 8; r++) {
            for (c = 0; c < 8; c++) {
                int v = brd[r * 8 + c];
                int gx = 11 + c * 12, gy = 34 + r * 11;
                dw_rect(gx, gy, 11, 10, 3);
                if (v == 1) { b_cnt++; dw_rect(gx + 2, gy + 2, 7, 6, 0); }
                else if (v == 2) { w_cnt++; dw_rect(gx + 2, gy + 2, 7, 6, 1); }
                else if (!over && rev_move(r, c, 1, 0)) dw_rect(gx + 5, gy + 4, 2, 2, 2);
            }
        }
        dw_text(112, 38, "BLK:", 0); fmt_int(nb, b_cnt); dw_text(138, 38, nb, 0);
        dw_text(112, 50, "WHT:", 3); fmt_int(nb, w_cnt); dw_text(138, 50, nb, 3);
        if (over) dw_text(112, 70, (b_cnt > w_cnt) ? "YOU WIN!" : ((b_cnt < w_cnt) ? "AI WINS!" : "TIE!"), 0);
    } else {
        /* 9x9 Sudoku */
        dw_rect(8, 32, 100, 91, 0);
        for (r = 0; r < 9; r++) {
            for (c = 0; c < 9; c++) {
                int idx = r * 9 + c, v = brd[idx];
                int gx = 9 + c * 11 + (c / 3), gy = 33 + r * 10 + (r / 3);
                int col = (idx == sel_c) ? 3 : (fix[idx] ? 2 : 1);
                dw_rect(gx, gy, 10, 9, col);
                if (v) {
                    char ch[2]; ch[0] = (char)('0' + v); ch[1] = 0;
                    dw_text(gx + 2, gy + 1, ch, sud_bad(r, c, v) ? 3 : (idx == sel_c ? 1 : 0));
                }
            }
        }
        for (i = 0; i < 9; i++) {
            char ch[2]; ch[0] = (char)('1' + i); ch[1] = 0;
            dw_btn(116 + (i % 3) * 21, 36 + (i / 3) * 18, 19, 16, ch, 0);
        }
        dw_btn(116, 92, 61, 14, "Clear", 0);
        if (over) dw_text(116, 110, "SOLVED!", 3);
    }
    dl_flush();
}

int main(void) {
    rng = 0x3C71u;
    start_game(0);
    for (;;) {
        unsigned char fl = input.flags, k = input.key, pad = input.pad;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int i;

        if ((fl & 4) && (mb & 1) && my >= 16 && my < 30) {
            if (mx < 43) start_game(0);
            else if (mx < 83) start_game(1);
            else if (mx < 121) start_game(2);
            else if (mx < 157) start_game(3);
            else start_game(game);
        } else if (game == 0) {
            if (k == UOS_KEY_LEFT || k == 'a' || (pad & 4)) move_2048(0);
            else if (k == UOS_KEY_RIGHT || k == 'd' || (pad & 8)) move_2048(1);
            else if (k == UOS_KEY_UP || k == 'w' || (pad & 1)) move_2048(2);
            else if (k == UOS_KEY_DOWN || k == 's' || (pad & 2)) move_2048(3);
            if ((fl & 4) && (mb & 1)) {
                if (mx >= 134 && mx < 154 && my >= 68 && my < 82) move_2048(2);
                else if (my >= 84 && my < 98) {
                    if (mx >= 112 && mx < 132) move_2048(0);
                    else if (mx >= 134 && mx < 154) move_2048(3);
                    else if (mx >= 156 && mx < 176) move_2048(1);
                }
            }
        } else if (game == 1 && !over) {
            int col = -1;
            if ((fl & 4) && (mb & 1) && mx >= 12 && mx < 126 && my >= 34) col = (mx - 15) / 16;
            if (k >= '1' && k <= '7') col = (int)(k - '1');
            if (col >= 0 && col < 7 && c4_drop(col, 1) >= 0) {
                if (c4_win(1)) { over = 1; winner = 1; }
                else c4_ai();
            }
        } else if (game == 2 && !over) {
            if ((fl & 4) && (mb & 1) && mx >= 11 && mx < 107 && my >= 34 && my < 122) {
                int c = (mx - 11) / 12, r = (my - 34) / 11;
                if (rev_move(r, c, 1, 1)) {
                    if (rev_has(2)) {
                        rev_ai();
                        while (!over && !rev_has(1) && rev_has(2)) rev_ai();
                    }
                    if (!rev_has(1) && !rev_has(2)) over = 1;
                }
            }
        } else if (game == 3) {
            int set_v = -1;
            if ((fl & 4) && (mb & 1)) {
                if (mx >= 9 && mx < 108 && my >= 33 && my < 123) {
                    int c = (mx - 9) / 11, r = (my - 33) / 10;
                    if (c < 9 && r < 9) sel_c = (unsigned char)(r * 9 + c);
                } else if (mx >= 116 && mx < 178 && my >= 36 && my < 90) {
                    int c = (mx - 116) / 21, r = (my - 36) / 18;
                    if (c < 3 && r < 3) set_v = r * 3 + c + 1;
                } else if (mx >= 116 && mx < 177 && my >= 92 && my < 106) set_v = 0;
            }
            if (k >= '1' && k <= '9') set_v = (int)(k - '0');
            else if (k == '0' || k == 8 || k == ' ') set_v = 0;
            if (set_v >= 0 && !fix[sel_c]) {
                int ok = 1;
                brd[sel_c] = (unsigned char)set_v;
                for (i = 0; i < 81; i++) if (!brd[i] || sud_bad(i / 9, i % 9, brd[i])) { ok = 0; break; }
                over = (unsigned char)ok;
            }
        }

        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
