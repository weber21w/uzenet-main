/*
 * UNOS Embedded Lichess.org Client (LICHESS.UAP, kind=5, compiled w/ vmcc)
 *
 * Connects over UMX1 Stream 4 ("lichess") to UNOS Hub's Lichess.org bridge:
 *   - Play vs Lichess Stockfish AI (Levels 1..8, real Lichess Board API)
 *   - Play vs Real Lichess Online Humans (10+5 Rapid seek)
 *   - Watch Live Lichess TV (top-rated grandmaster games in real time)
 *   - Solve Lichess Daily Puzzle
 *   - Instant Local AI fallback
 *
 * 178x108 desktop window with 96x96 graphical chessboard, pixel-art chess pieces,
 * legal move highlights, live clocks, and full Mouse + Keyboard + Joypad control.
 */
#include "fujinet_app.h"

#define BX 12
#define BY 18
#define SQ 12

/* Cached 132-byte Lichess state snapshot */
static unsigned char st[132];
#define st_mode  st[0]
#define st_stat  st[1]
#define st_flags st[2]
#define last_fr  st[3]
#define last_to  st[4]
#define sel_sq   st[5]
#define legal_m  (st + 12)
#define brd      (st + 20)
#define top_nm   ((const char *)(st + 84))
#define bot_nm   ((const char *)(st + 96))
#define msg_s    ((const char *)(st + 108))

/* Local UI state */
static unsigned char ai_lv, col_opt, cur_sq, kbd_vis;
static unsigned char got_pkt, poll_t, open_t;

static unsigned short rd_u16(int off) {
    return (unsigned short)((int)st[off] | ((int)st[off + 1] << 8));
}

static void fmt_clock(char *out, unsigned short sec) {
    int m = (int)(sec / 60);
    int s = (int)(sec % 60);
    if (m > 99) m = 99;
    out[0] = (char)('0' + (m / 10));
    out[1] = (char)('0' + (m % 10));
    out[2] = ':';
    out[3] = (char)('0' + (s / 10));
    out[4] = (char)('0' + (s % 10));
    out[5] = 0;
}

static void fmt_u8(char *d, int v) {
    if (v >= 10) {
        d[0] = (char)('0' + (v / 10));
        d[1] = (char)('0' + (v % 10));
        d[2] = 0;
    } else {
        d[0] = (char)('0' + v);
        d[1] = 0;
    }
}

static void send_cmd2(const char *verb, int a, int b) {
    char ln[28], n1[4], n2[4];
    ln[0] = 0;
    scat(ln, verb);
    if (a >= 0) {
        scat(ln, " ");
        fmt_u8(n1, a);
        scat(ln, n1);
    }
    if (b >= 0) {
        scat(ln, " ");
        fmt_u8(n2, b);
        scat(ln, n2);
    }
    scat(ln, "\n");
    fn_send(ln);
}

static void send_start(const char *verb, int lv) {
    char ln[24], n1[4], cs[2];
    ln[0] = 0;
    scat(ln, verb);
    if (lv > 0) {
        scat(ln, " ");
        fmt_u8(n1, lv);
        scat(ln, n1);
    }
    scat(ln, " ");
    cs[0] = (col_opt == 0) ? 'W' : ((col_opt == 1) ? 'B' : 'R');
    cs[1] = 0;
    scat(ln, cs);
    scat(ln, "\n");
    fn_send(ln);
}

static void init_start_board(void) {
    static const unsigned char back[8] = { 4, 2, 3, 5, 6, 3, 2, 4 };
    int i;
    for (i = 0; i < 132; i++) st[i] = 0;
    for (i = 0; i < 8; i++) {
        brd[i] = (unsigned char)(back[i] | 8);
        brd[8 + i] = 9;
        brd[48 + i] = 1;
        brd[56 + i] = back[i];
    }
    last_fr = 255; last_to = 255; sel_sq = 255;
    scpy((char *)(st + 108), "Connecting...", 23);
}

static void apply_pkt(void) {
    int i;
    if (rx_len < 132) return;
    got_pkt = 1;
    for (i = 0; i < 132; i++) st[i] = rx[i];
}

static void draw_frame(int sx, int sy, int c) {
    dw_rect(sx, sy, SQ, 1, c);
    dw_rect(sx, sy + SQ - 1, SQ, 1, c);
    dw_rect(sx, sy, 1, SQ, c);
    dw_rect(sx + SQ - 1, sy, 1, SQ, c);
}

/* Compact table-driven 10x10 chess piece silhouettes: { (fg<<7)|x, y, (w<<4)|h } */
static const unsigned char pc_off[7] = { 0, 6, 14, 22, 31, 39, 46 };
static const unsigned char pc_dat[138] = {
    /* 1: Pawn (6) */
    4,2,0x44, 133,3,0x22, 4,6,0x42, 133,6,0x22, 2,8,0x83, 131,9,0x61,
    /* 2: Knight (8) */
    4,1,0x53, 2,3,0x43, 5,4,0x44, 2,8,0x83, 133,2,0x32, 131,4,0x21, 134,4,0x24, 131,9,0x61,
    /* 3: Bishop (8) */
    5,1,0x22, 3,3,0x64, 4,7,0x41, 2,8,0x83, 132,4,0x42, 6,4,0x11, 133,6,0x22, 131,9,0x61,
    /* 4: Rook (9) */
    2,2,0x22, 5,2,0x22, 8,2,0x22, 2,3,0x82, 3,5,0x63, 2,8,0x83, 131,4,0x61, 132,5,0x43, 131,9,0x61,
    /* 5: Queen (8) */
    2,2,0x22, 5,1,0x23, 8,2,0x22, 3,4,0x64, 2,8,0x83, 132,5,0x43, 133,3,0x22, 131,9,0x61,
    /* 6: King (7) */
    5,1,0x23, 4,2,0x41, 3,4,0x64, 2,8,0x83, 132,5,0x43, 5,5,0x21, 131,9,0x61
};

static void draw_piece(int sx, int sy, unsigned char p) {
    int pt = (p & 7) - 1;
    int blk = (p & 8) ? 1 : 0;
    int fg = blk ? 0 : 1;
    int i, e;
    if (pt < 0 || pt > 5) return;
    i = (int)pc_off[pt] * 3;
    e = (int)pc_off[pt + 1] * 3;
    while (i < e) {
        int b0 = (int)pc_dat[i];
        int b1 = (int)pc_dat[i + 1];
        int b2 = (int)pc_dat[i + 2];
        dw_rect(sx + (b0 & 15), sy + b1, (b2 >> 4) & 15, b2 & 15, (b0 & 128) ? fg : 0);
        i += 3;
    }
    if (blk) {
        dw_rect(sx + 4, sy + 9, 4, 1, 1);
        dw_rect(sx + 5, sy + 4, 2, 1, 1);
    }
}

static void draw_board(void) {
    int flip = (st_flags & 4) ? 1 : 0;
    int dr, dc;
    char ch[2];
    ch[1] = 0;

    dw_rect(BX - 1, BY - 1, 98, 98, 0);
    for (dr = 0; dr < 8; dr++) {
        int r = flip ? (7 - dr) : dr;
        ch[0] = (char)('8' - r);
        dw_text(5, BY + dr * SQ + 3, ch, 0);
        for (dc = 0; dc < 8; dc++) {
            int c = flip ? (7 - dc) : dc;
            int sq = r * 8 + c;
            int sx = BX + dc * SQ;
            int sy = BY + dr * SQ;
            int dark = (r + c) & 1;
            int bg = dark ? 2 : 1;
            int is_sel = (sq == (int)sel_sq);
            int is_last = (sq == (int)last_fr || sq == (int)last_to);
            int is_leg = (legal_m[r] & (1 << c)) ? 1 : 0;

            dw_rect(sx, sy, SQ, SQ, is_sel ? 3 : bg);
            if (is_last && !is_sel) draw_frame(sx, sy, 3);
            if (brd[sq]) draw_piece(sx, sy, brd[sq]);
            if (is_leg) {
                if (brd[sq]) {
                    dw_rect(sx + 1, sy + 1, 10, 1, 3);
                    dw_rect(sx + 1, sy + 10, 10, 1, 3);
                } else {
                    dw_rect(sx + 4, sy + 4, 4, 4, 3);
                }
            }
            if (kbd_vis && sq == (int)cur_sq) draw_frame(sx, sy, is_sel ? 1 : 0);
        }
    }
    for (dc = 0; dc < 8; dc++) {
        int c = flip ? (7 - dc) : dc;
        ch[0] = (char)('a' + c);
        dw_text(BX + dc * SQ + 4, BY + 97, ch, 0);
    }
}

static void draw_pbox(int y, const char *nm, unsigned short sec, int act, const char *puz_t) {
    char l1[11], tmp[8];
    dw_bevel(112, y, 68, 21, act ? 3 : 2, 0);
    scpy(l1, nm, 10);
    dw_text(115, y + 2, l1, act ? 1 : 0);
    if (st_mode != 4) {
        fmt_clock(tmp, sec);
        dw_text(115, y + 12, tmp, act ? 1 : 0);
    } else {
        dw_text(115, y + 12, puz_t, act ? 1 : 0);
    }
}

static const char st_lbl[10][10] = {
    "YOUR TURN", "CONNECT..", "THINKING", "CHECK!", "YOU WIN!",
    "YOU LOSE", "DRAW", "ABORTED", "SOLVED!", "LIVE TV"
};

static void draw_sidebar(void) {
    char tmp[14], l1[12];
    int flip, turn, idx, hi;

    if (st_mode == 0) {
        dw_rect(112, 18, 68, 11, 3);
        dw_text(118, 20, "LICHESS", 1);
        scpy(l1, msg_s, 11);
        dw_text(112, 32, l1, 0);

        scpy(tmp, "AI L", 10);
        tmp[4] = (char)('0' + ai_lv);
        tmp[5] = 0;
        dw_btn(112, 42, 42, 12, tmp, 0);
        dw_btn(155, 42, 12, 12, "-", 0);
        dw_btn(168, 42, 12, 12, "+", 0);
        dw_btn(112, 56, 68, 12, (col_opt == 0) ? "Side:White" : ((col_opt == 1) ? "Side:Black" : "Side:Rand"), 0);
        dw_btn(112, 70, 68, 12, "vs Human", 0);
        dw_btn(112, 84, 68, 12, "Live TV", 0);
        dw_btn(112, 98, 68, 12, "Daily Puz", 0);
        dw_btn(112, 112, 68, 11, "Local AI", 0);
        return;
    }

    flip = (st_flags & 4) ? 1 : 0;
    turn = (st_flags & 2) ? 1 : 0;
    draw_pbox(18, top_nm, rd_u16(flip ? 6 : 8), (st_stat == 2 || st_stat == 3) && (turn == (flip ? 0 : 1)), "PUZZLE");

    idx = 0; hi = 1;
    if (st_stat == 1) idx = 1;
    else if (st_stat >= 3 && st_stat <= 8) { idx = (int)st_stat; if (st_stat == 6 || st_stat == 7) hi = 0; }
    else if (st_mode == 3) idx = 9;
    else if (st_flags & 32) { idx = 2; hi = 0; }
    dw_rect(112, 41, 68, 10, hi ? 3 : 2);
    dw_text(115, 43, st_lbl[idx], hi ? 1 : 0);

    scpy(l1, msg_s, 11);
    dw_text(112, 53, l1, 0);
    if (msg_s[11]) {
        scpy(l1, msg_s + 11, 11);
        dw_text(112, 62, l1, 0);
    }

    draw_pbox(74, bot_nm, rd_u16(flip ? 8 : 6), (st_stat == 2 || st_stat == 3) && (turn == (flip ? 1 : 0)), "FIND BEST");
    dw_btn(112, 98, 33, 12, "Flip", 0);
    dw_btn(147, 98, 33, 12, (st_mode == 3 || st_mode == 4) ? "Sync" : ((st_stat == 1) ? "Stop" : "Rsgn"), 0);
    dw_btn(112, 112, 68, 11, "Menu", 0);
}

static void draw_all(void) {
    dw_begin();
    draw_board();
    draw_sidebar();
    dl_flush();
}

static void click_square(int sq) {
    int my_side, r, c, p;
    if (st_mode == 0 || st_mode == 3) return;
    if (st_stat != 2 && st_stat != 3) return;
    my_side = (st_flags & 1) ? 1 : 0;
    if (((st_flags >> 1) & 1) != my_side) return;
    r = sq >> 3;
    c = sq & 7;
    if (sel_sq < 64 && (legal_m[r] & (1 << c))) {
        send_cmd2("MOVE", (int)sel_sq, sq);
        sel_sq = 255;
        return;
    }
    p = brd[sq];
    if (p && (((p & 8) ? 1 : 0) == my_side)) {
        sel_sq = (unsigned char)sq;
        send_cmd2("SEL", sq, -1);
    } else {
        sel_sq = 255;
        for (r = 0; r < 8; r++) legal_m[r] = 0;
    }
}

static void on_click(int mx, int my) {
    kbd_vis = 0;
    /* Board click */
    if (hit(mx, my, BX, BY, 96, 96)) {
        int dc = (mx - BX) / SQ;
        int dr = (my - BY) / SQ;
        int flip = (st_flags & 4) ? 1 : 0;
        int r = flip ? (7 - dr) : dr;
        int c = flip ? (7 - dc) : dc;
        if (r >= 0 && r < 8 && c >= 0 && c < 8) {
            cur_sq = (unsigned char)(r * 8 + c);
            click_square((int)cur_sq);
        }
        return;
    }
    if (st_mode == 0) {
        if (hit(mx, my, 112, 42, 42, 12)) { send_start("AI", (int)ai_lv); }
        else if (hit(mx, my, 155, 42, 12, 12)) { if (ai_lv > 1) ai_lv--; }
        else if (hit(mx, my, 168, 42, 12, 12)) { if (ai_lv < 8) ai_lv++; }
        else if (hit(mx, my, 112, 56, 68, 12)) { col_opt = (unsigned char)((col_opt + 1) % 3); }
        else if (hit(mx, my, 112, 70, 68, 12)) { send_start("HUMAN", 0); }
        else if (hit(mx, my, 112, 84, 68, 12)) { fn_send("TV\n"); }
        else if (hit(mx, my, 112, 98, 68, 12)) { fn_send("PUZZLE\n"); }
        else if (hit(mx, my, 112, 112, 68, 11)) { send_start("LOCAL", (int)ai_lv); }
    } else {
        if (hit(mx, my, 112, 98, 33, 12)) { fn_send("FLIP\n"); }
        else if (hit(mx, my, 147, 98, 33, 12)) {
            if (st_mode == 3) fn_send("TV\n");
            else if (st_mode == 4) fn_send("PUZZLE\n");
            else if (st_stat == 1) fn_send("MENU\n");
            else fn_send("RESIGN\n");
        } else if (hit(mx, my, 112, 112, 68, 11)) {
            fn_send("MENU\n");
        }
    }
}

static void on_key_pad(unsigned char k, unsigned char p) {
    int flip = (st_flags & 4) ? 1 : 0;
    int dr = 0, dc = 0;
    if (k == UOS_KEY_UP || (p & 1)) dr = flip ? 1 : -1;
    else if (k == UOS_KEY_DOWN || (p & 2)) dr = flip ? -1 : 1;
    else if (k == UOS_KEY_LEFT || (p & 4)) dc = flip ? 1 : -1;
    else if (k == UOS_KEY_RIGHT || (p & 8)) dc = flip ? -1 : 1;

    if (dr || dc) {
        int r = ((int)cur_sq >> 3) + dr;
        int c = ((int)cur_sq & 7) + dc;
        if (r < 0) r = 0;
        if (r > 7) r = 7;
        if (c < 0) c = 0;
        if (c > 7) c = 7;
        cur_sq = (unsigned char)(r * 8 + c);
        kbd_vis = 1;
        return;
    }
    if (k >= 'A' && k <= 'Z') k = (unsigned char)(k + 32);
    if (k == UOS_KEY_ENTER || k == ' ' || (p & 16)) {
        if (st_mode == 0) send_start("AI", (int)ai_lv);
        else { kbd_vis = 1; click_square((int)cur_sq); }
    } else if (k == 'f') { fn_send("FLIP\n"); }
    else if (k == 'm' || (p & 32)) { if (st_mode) fn_send("MENU\n"); }
    else if (k == 'r') { if (st_mode == 1 || st_mode == 2 || st_mode == 5) fn_send("RESIGN\n"); }
    else if (k == 't') { fn_send("TV\n"); }
    else if (k == 'p') { fn_send("PUZZLE\n"); }
}

int main(void) {
    ai_lv = 1;
    col_opt = 0;
    cur_sq = 52; /* e2 */
    kbd_vis = 0;
    got_pkt = 0;
    poll_t = 0;
    open_t = 0;
    init_start_board();
    fn_open("lichess");

    for (;;) {
        unsigned char k = input.key;
        unsigned char p = input.pad;
        unsigned char fl = input.flags;
        unsigned char mb = input.ctl[2];
        int mx = (int)input.ctl[0];
        int my = (int)input.ctl[1];

        if (fn_poll()) apply_pkt();
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        else if (k || p) on_key_pad(k, p);
        if (fl & 8) {
            if (!got_pkt) {
                open_t++;
                if (open_t == 6 && !inflight) {
                    fn_send("POLL\n");
                } else if (open_t >= 20) {
                    open_t = 0;
                    fn_open("lichess");
                    inflight = 0;
                }
            } else if (!inflight && st_mode != 0 && (st_stat == 1 || st_stat == 2 || st_stat == 3)) {
                poll_t++;
                if (poll_t >= 6) {
                    poll_t = 0;
                    fn_send("POLL\n");
                }
            } else if (inflight) {
                poll_t++;
                if (poll_t >= 35) {
                    poll_t = 0;
                    inflight = 0;
                }
            }
        }
        draw_all();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
