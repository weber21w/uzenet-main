/* UNOS Klondike Solitaire (SOLITAIR.UAP, kind=5, compiled w/ vmcc)
 * Full 52-card Klondike: Stock/Waste (Draw 1 or Draw 3), 4 Foundations,
 * 7 Tableau columns, multi-card moves, right-click / click-again auto-foundation,
 * score, move counter, New Deal, and Win banner! */
#include "unos_app.h"

/* Card encoding: bits 0..3 = rank (1=A..13=K), bits 4..5 = suit (0=S,1=H,2=D,3=C), bit 6 = faceup */
#define C_RANK(c)  ((c) & 15)
#define C_SUIT(c)  (((c) >> 4) & 3)
#define C_RED(c)   (C_SUIT(c) == 1 || C_SUIT(c) == 2)
#define C_UP(c)    (((c) & 64) != 0)
#define MAKE_C(s,r,u) ((unsigned char)(((s)<<4)|(r)|((u)?64:0)))

static unsigned char stock[24], stock_n;
static unsigned char waste[24], waste_n;
static unsigned char found[4]; /* top rank 0..13 per suit 0..3 */
static unsigned char tab[7][20], tab_n[7];
/* Selection: sel_src: 0=none, 1=waste, 2=tableau */
static unsigned char sel_src, sel_col, sel_idx, draw3, won;
static short score, moves;
static unsigned short rng_s;

static const char ranks[14] = " A23456789TJQK";

static int rand_u(void) {
    rng_s = (unsigned short)(rng_s * 25173 + 13849);
    return (int)((rng_s >> 8) & 255);
}

static void new_deal(void) {
    unsigned char deck[52];
    int i, j, col, k = 0;
    for (i = 0; i < 4; i++)
        for (j = 1; j <= 13; j++) deck[k++] = MAKE_C(i, j, 0);
    for (i = 51; i > 0; i--) {
        int r = rand_u() % (i + 1);
        unsigned char t = deck[i]; deck[i] = deck[r]; deck[r] = t;
    }
    k = 0;
    for (col = 0; col < 7; col++) {
        tab_n[col] = (unsigned char)(col + 1);
        for (j = 0; j <= col; j++) {
            unsigned char c = deck[k++];
            if (j == col) c |= 64;
            tab[col][j] = c;
        }
    }
    stock_n = 24;
    for (i = 0; i < 24; i++) stock[i] = deck[k++];
    waste_n = 0;
    for (i = 0; i < 4; i++) found[i] = 0;
    sel_src = 0; score = 0; moves = 0; won = 0;
}

static void check_win(void) {
    if (found[0] == 13 && found[1] == 13 && found[2] == 13 && found[3] == 13) won = 1;
}

static void flip_top(int col) {
    if (tab_n[col] > 0 && !C_UP(tab[col][tab_n[col] - 1])) {
        tab[col][tab_n[col] - 1] |= 64;
        score += 5;
    }
}

static int try_to_found(int src, int col) {
    unsigned char c;
    int s, r;
    if (src == 1) {
        if (waste_n == 0) return 0;
        c = waste[waste_n - 1];
    } else {
        if (tab_n[col] == 0) return 0;
        c = tab[col][tab_n[col] - 1];
    }
    s = C_SUIT(c); r = C_RANK(c);
    if (found[s] + 1 != r) return 0;
    found[s] = (unsigned char)r;
    if (src == 1) waste_n--;
    else { tab_n[col]--; flip_top(col); }
    score += 10; moves++; sel_src = 0;
    check_win();
    return 1;
}

static int can_place_tab(unsigned char c, int dcol) {
    if (tab_n[dcol] == 0) return C_RANK(c) == 13;
    {
        unsigned char top = tab[dcol][tab_n[dcol] - 1];
        if (!C_UP(top)) return 0;
        return (C_RED(c) != C_RED(top)) && (C_RANK(c) + 1 == C_RANK(top));
    }
}

static void draw_stock(void) {
    int n, i;
    sel_src = 0;
    if (stock_n == 0) {
        if (waste_n == 0) return;
        for (i = 0; i < (int)waste_n; i++) stock[i] = (unsigned char)(waste[waste_n - 1 - i] & 63);
        stock_n = waste_n; waste_n = 0;
        if (score >= 15) score -= 15; else score = 0;
        moves++;
        return;
    }
    n = draw3 ? 3 : 1;
    for (i = 0; i < n && stock_n > 0; i++) {
        stock_n--;
        waste[waste_n++] = (unsigned char)(stock[stock_n] | 64);
    }
    moves++;
}

static void draw_suit_px(int x, int y, int suit) {
    int col = (suit == 1 || suit == 2) ? 3 : 0;
    if (suit == 0) { /* Spade */
        dw_rect(x + 2, y, 1, 1, col);
        dw_rect(x + 1, y + 1, 3, 1, col);
        dw_rect(x, y + 2, 5, 2, col);
        dw_rect(x + 2, y + 4, 1, 1, col);
        dw_rect(x + 1, y + 5, 3, 1, col);
    } else if (suit == 1) { /* Heart */
        dw_rect(x, y + 1, 2, 2, col);
        dw_rect(x + 3, y + 1, 2, 2, col);
        dw_rect(x + 1, y + 2, 3, 2, col);
        dw_rect(x + 2, y + 4, 1, 1, col);
    } else if (suit == 2) { /* Diamond */
        dw_rect(x + 2, y, 1, 5, col);
        dw_rect(x + 1, y + 1, 3, 3, col);
        dw_rect(x, y + 2, 5, 1, col);
    } else { /* Club */
        dw_rect(x + 1, y, 3, 2, col);
        dw_rect(x, y + 2, 5, 2, col);
        dw_rect(x + 2, y + 4, 1, 1, col);
        dw_rect(x + 1, y + 5, 3, 1, col);
    }
}

static void draw_card(int x, int y, int h, unsigned char c, int sel) {
    char rb[2];
    int fg = C_RED(c) ? 3 : 0;
    dw_rect(x, y, 22, h, sel ? 2 : 1);
    dw_rect(x, y, 22, 1, 0);
    dw_rect(x, y + h - 1, 22, 1, 0);
    dw_rect(x, y, 1, h, 0);
    dw_rect(x + 21, y, 1, h, 0);
    if (sel) {
        dw_rect(x + 1, y + 1, 20, 1, 3);
        dw_rect(x + 1, y + 1, 1, h - 2, 3);
    }
    rb[0] = ranks[C_RANK(c)]; rb[1] = 0;
    dw_text(x + 3, y + 2, rb, fg);
    draw_suit_px(x + 13, y + 3, C_SUIT(c));
}

static void draw_back(int x, int y, int h) {
    dw_rect(x, y, 22, h, 3);
    dw_rect(x, y, 22, 1, 0);
    dw_rect(x, y + h - 1, 22, 1, 0);
    dw_rect(x, y, 1, h, 0);
    dw_rect(x + 21, y, 1, h, 0);
    if (h >= 10) dw_rect(x + 3, y + 3, 16, h - 6, 2);
}

static void render(void) {
    int i, col, j;
    char tb[12];
    dw_begin();
    /* Table felt background (color 2) */
    dw_rect(4, 16, 178, 108, 2);

    /* Top row: Stock (7,18), Waste (32,18), 4 Foundations (62..137), Buttons (162) */
    if (stock_n > 0) draw_back(7, 18, 22);
    else {
        dw_bevel(7, 18, 22, 22, 2, 0);
        dw_text(15, 26, "O", 1);
    }
    if (waste_n > 0) draw_card(32, 18, 22, waste[waste_n - 1], sel_src == 1);
    else dw_bevel(32, 18, 22, 22, 2, 0);

    for (i = 0; i < 4; i++) {
        int fx = 60 + i * 24;
        if (found[i] > 0) draw_card(fx, 18, 22, MAKE_C(i, found[i], 1), 0);
        else {
            dw_bevel(fx, 18, 22, 22, 2, 0);
            draw_suit_px(fx + 8, 26, i);
        }
    }

    /* Right controls: New & Draw 1/3 */
    dw_btn(158, 18, 22, 11, "Nw", 0);
    dw_btn(158, 30, 22, 11, draw3 ? "D3" : "D1", draw3);

    /* 7 Tableau columns (x = 7 + col*25, y = 44..) */
    for (col = 0; col < 7; col++) {
        int tx = 7 + col * 25;
        int n = (int)tab_n[col];
        int cy = 44;
        if (n == 0) {
            dw_bevel(tx, cy, 22, 22, 2, 0);
        } else {
            /* Adaptive step so deep stacks stay inside y<114 */
            int up_step = (n > 8) ? 7 : 9;
            for (j = 0; j < n; j++) {
                int last = (j == n - 1);
                unsigned char c = tab[col][j];
                int h = last ? 20 : (C_UP(c) ? up_step + 2 : 5);
                if (cy + h > 115) cy = 115 - h;
                if (!C_UP(c)) {
                    draw_back(tx, cy, last ? 20 : 5);
                    cy += 4;
                } else {
                    int sel = (sel_src == 2 && sel_col == col && j >= (int)sel_idx);
                    draw_card(tx, cy, h, c, sel);
                    cy += up_step;
                }
            }
        }
    }

    /* Bottom status bar */
    dw_rect(4, 115, 178, 9, 1);
    dw_text(7, 116, "Sc:", 0);
    fmt_int(tb, (int)score); dw_text(25, 116, tb, 3);
    dw_text(62, 116, "Mv:", 0);
    fmt_int(tb, (int)moves); dw_text(80, 116, tb, 0);
    dw_text(112, 116, won ? "YOU WIN!!" : "RClk:Auto", won ? 3 : 0);
    dl_flush();
}

int main(void) {
    rng_s = 0x4C79u;
    draw3 = 0;
    new_deal();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        rng_s = (unsigned short)(rng_s + 13 + mx + my + k);
        if ((fl & 4) && (mb & 3)) {
            if ((mb & 1) && my >= 18 && my < 41) {
                if (mx >= 7 && mx < 29) {
                    draw_stock();
                } else if (mx >= 32 && mx < 54) {
                    if (waste_n > 0) {
                        if (sel_src == 1) { if (!try_to_found(1, 0)) sel_src = 0; }
                        else sel_src = 1;
                    }
                } else if (mx >= 60 && mx < 156) {
                    if (sel_src == 1) try_to_found(1, 0);
                    else if (sel_src == 2 && sel_idx == tab_n[sel_col] - 1) try_to_found(2, sel_col);
                } else if (mx >= 158 && mx < 180) {
                    if (my < 29) new_deal();
                    else { draw3 = (unsigned char)(!draw3); sel_src = 0; }
                }
            } else if ((mb & 2) && my >= 18 && my < 115) {
                /* Right-click auto-sends Waste or Tableau top card to Foundation */
                if (my < 41 && mx >= 32 && mx < 54) try_to_found(1, 0);
                else if (my >= 44 && mx >= 7 && mx < 182) {
                    int col = (mx - 7) / 25;
                    if (col >= 0 && col < 7) try_to_found(2, col);
                }
            } else if ((mb & 1) && my >= 44 && my < 115 && mx >= 7 && mx < 182) {
                int col = (mx - 7) / 25;
                if (col >= 0 && col < 7) {
                    int n = (int)tab_n[col];
                    if (sel_src == 1 && waste_n > 0 && can_place_tab(waste[waste_n - 1], col) && n < 19) {
                        tab[col][tab_n[col]++] = waste[--waste_n];
                        score += 5; moves++; sel_src = 0;
                    } else if (sel_src == 2 && sel_col != col &&
                               can_place_tab(tab[sel_col][sel_idx], col) &&
                               n + (tab_n[sel_col] - sel_idx) <= 19) {
                        int j;
                        for (j = (int)sel_idx; j < (int)tab_n[sel_col]; j++)
                            tab[col][tab_n[col]++] = tab[sel_col][j];
                        tab_n[sel_col] = sel_idx;
                        flip_top(sel_col);
                        moves++; sel_src = 0;
                    } else if (sel_src == 2 && sel_col == col && sel_idx == n - 1) {
                        if (!try_to_found(2, col)) sel_src = 0;
                    } else if (n > 0) {
                        /* Pick deepest clicked face-up card in column */
                        int up_step = (n > 8) ? 7 : 9;
                        int cy = 44, pick = -1, j;
                        for (j = 0; j < n; j++) {
                            int up = C_UP(tab[col][j]);
                            int step = up ? up_step : 4;
                            int next_y = (j == n - 1) ? 115 : cy + step;
                            if (up && my >= cy && my < next_y) pick = j;
                            cy += step;
                        }
                        if (pick < 0 && C_UP(tab[col][n - 1])) pick = n - 1;
                        if (pick >= 0) { sel_src = 2; sel_col = (unsigned char)col; sel_idx = (unsigned char)pick; }
                        else sel_src = 0;
                    } else {
                        sel_src = 0;
                    }
                }
            }
        }
        if (k == 'n' || k == 'N') new_deal();
        else if (k == ' ') draw_stock();
        else if (k == 'd' || k == 'D') draw3 = (unsigned char)(!draw3);
        else if (k == 'f' || k == 'F') {
            int c;
            if (!try_to_found(1, 0)) {
                for (c = 0; c < 7; c++) if (try_to_found(2, c)) break;
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
