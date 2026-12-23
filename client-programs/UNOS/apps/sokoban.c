/*
 * UNOS Sokoban — Written in C, compiled with vmcc (standard v1 VM ISA)
 * and rendered directly on the ESP8266 framebuffer via SYS 0x02 (__fb_draw)!
 *
 * Controls (Keyboard or Joypad):
 *   Arrows / WASD / D-Pad : Move / Push crate
 *   U / A button          : Undo last move (32-step undo stack)
 *   R / B button          : Restart current level
 *   N / P                 : Next / Previous level
 */
#include "vmcc.h"

/* UNOS GUI VM input mailbox (must stay first global -> VM_DATA offset 4) */
struct UnosGuiInput {
    short win_x;
    short win_y;
    unsigned char key;     /* ASCII or UOS_KEY_* (0x81=Up,0x82=Dn,0x83=Lt,0x84=Rt) */
    unsigned char pad;     /* bit0=U,1=D,2=L,3=R,4=Undo,5=Reset,6=Next,7=Prev */
    unsigned char flags;   /* bit0=redraw_only */
    unsigned char status;  /* out: bit0=dirty, bit1=level_cleared */
};

struct UnosGuiInput input;

/* Display-list batcher (flushed via SYS 0x02 __fb_draw directly on ESP8266) */
static unsigned char dl[128];
static unsigned short dl_pos;

static void dl_flush(void) {
    if (dl_pos) {
        __fb_draw(dl, dl_pos);
        dl_pos = 0;
    }
}

static void fb_box(int op, int c, int x, int y, int w, int h) {
    unsigned char *p;
    if (dl_pos > 114) dl_flush();
    p = dl + dl_pos;
    p[0] = (unsigned char)op;
    p[1] = (unsigned char)c;
    *(unsigned short *)(p + 2) = (unsigned short)x;
    *(unsigned short *)(p + 4) = (unsigned short)y;
    *(unsigned short *)(p + 6) = (unsigned short)w;
    *(unsigned short *)(p + 8) = (unsigned short)h;
    dl_pos = (unsigned short)(dl_pos + 10);
}

#define fb_clip(x,y,w,h)   fb_box(0x0D, 0, (x), (y), (w), (h))
#define fb_rect(x,y,w,h,c) fb_box(0x02, (c), (x), (y), (w), (h))

static void fb_text(int x, int y, const char *s, int fg) {
    int n = 0, i;
    unsigned char *p;
    while (s[n] && n < 26) n++;
    if (!n) return;
    if (dl_pos + 15 + n > 126) dl_flush();
    p = dl + dl_pos;
    p[0] = 0x0F; p[1] = 0; p[2] = (unsigned char)fg; p[3] = 0;
    p[4] = 5; p[5] = 7; p[6] = 6; p[7] = 32; p[8] = 5; p[9] = 2;
    *(unsigned short *)(p + 10) = (unsigned short)x;
    *(unsigned short *)(p + 12) = (unsigned short)y;
    p[14] = (unsigned char)n;
    p += 15;
    for (i = 0; i < n; i++) p[i] = (unsigned char)s[i];
    dl_pos = (unsigned short)(dl_pos + 15 + n);
}

/* 9x7 Sokoban grid (outer border is always wall -> inner 7x5 stored per level).
 * Tile bitflags: 1=wall, 2=goal, 4=box, 8=player */
#define GW 9
#define GH 7
#define NUM_LEVELS 6

static unsigned char grid[GW * GH];
static unsigned char p_idx;
static unsigned char level_idx;
static unsigned short moves, pushes;
static unsigned char won;
static unsigned char undo_buf[32];
static unsigned char undo_cnt;

static const signed char dstep[4] = { -GW, GW, -1, 1 };

/* 6 verified-solvable 7x5 inner layouts (auto-framed by 9x7 border walls) */
static const char levels[NUM_LEVELS][35] = {
    /* Level 1: Warmup (2 crates, opt 3) */
    "       "
    " .$@$. "
    "       "
    "  ###  "
    "       ",
    /* Level 2: Twin Bay (2 crates, opt 20) */
    "  .#.  "
    "   #   "
    " $ @ $ "
    "       "
    "  ###  ",
    /* Level 3: Corner Push (3 crates, opt 17) */
    " . #   "
    " $   $ "
    " . @ . "
    "   $   "
    "   #   ",
    /* Level 4: Corridor (3 crates, opt 19) */
    " . . . "
    "  $ $  "
    " # @ # "
    "   $   "
    "       ",
    /* Level 5: Crossroad (4 crates, opt 10) */
    "   .   "
    "  #$#  "
    ".$ @ $."
    "  #$#  "
    "   .   ",
    /* Level 6: Vault (4 crates, opt 21) */
    " .   . "
    "  $ $  "
    "   @   "
    "  $ $  "
    " .   . "
};

static void load_level(int idx) {
    int x, y, k = 0;
    const char *src;
    if (idx < 0) idx = NUM_LEVELS - 1;
    if (idx >= NUM_LEVELS) idx = 0;
    level_idx = (unsigned char)idx;
    moves = 0; pushes = 0; won = 0; undo_cnt = 0;
    src = levels[idx];
    for (y = 0; y < GH; y++) {
        for (x = 0; x < GW; x++) {
            int gi = y * GW + x;
            unsigned char t = 1;
            if (x > 0 && x < GW - 1 && y > 0 && y < GH - 1) {
                char c = src[k++];
                t = 0;
                if (c == '#') t = 1;
                else if (c == '.') t = 2;
                else if (c == '$') t = 4;
                else if (c == '*') t = 6;
                else if (c == '@') { t = 8; p_idx = (unsigned char)gi; }
            }
            grid[gi] = t;
        }
    }
}

static int try_move(int dir) {
    int step = dstep[dir];
    int pi = p_idx;
    int ni = pi + step;
    int pushed = 0, i;
    if (won || (grid[ni] & 1)) return 0;
    if (grid[ni] & 4) {
        int bi = ni + step;
        if (grid[bi] & 5) return 0;
        grid[ni] &= (unsigned char)~4;
        grid[bi] |= 4;
        pushes++;
        pushed = 4;
    }
    grid[pi] &= (unsigned char)~8;
    grid[ni] |= 8;
    p_idx = (unsigned char)ni;
    moves++;
    if (undo_cnt == 32) {
        for (i = 0; i < 31; i++) undo_buf[i] = undo_buf[i + 1];
        undo_cnt = 31;
    }
    undo_buf[undo_cnt++] = (unsigned char)(dir | pushed);
    won = 1;
    for (i = 0; i < GW * GH; i++) {
        if ((grid[i] & 6) == 2) { won = 0; break; }
    }
    return 1;
}

static int do_undo(void) {
    unsigned char rec;
    int step, pi, oi;
    if (!undo_cnt) return 0;
    rec = undo_buf[--undo_cnt];
    step = dstep[rec & 3];
    pi = p_idx;
    oi = pi - step;
    grid[pi] &= (unsigned char)~8;
    grid[oi] |= 8;
    if (rec & 4) {
        int bi = pi + step;
        grid[bi] &= (unsigned char)~4;
        grid[pi] |= 4;
        if (pushes) pushes--;
    }
    p_idx = (unsigned char)oi;
    if (moves) moves--;
    won = 0;
    return 1;
}

static void put_2d(char *dst, int v) {
    int tens = 0;
    if (v > 99) v = 99;
    while (v >= 10) { v -= 10; tens++; }
    dst[0] = (char)('0' + tens);
    dst[1] = (char)('0' + v);
}

static void render_sokoban(void) {
    int wx = input.win_x;
    int wy = input.win_y;
    int x, y, gi = 0;
    char hud[20];

    fb_clip(wx + 4, wy + 16, 178, 108);
    fb_rect(wx + 4, wy + 16, 178, 108, 1);

    /* Top HUD strip */
    fb_rect(wx + 5, wy + 17, 176, 11, 0);
    hud[0] = 'L'; hud[1] = 'V'; hud[2] = (char)('1' + level_idx);
    hud[3] = '/'; hud[4] = '6'; hud[5] = ' ';
    hud[6] = 'M'; hud[7] = ':'; put_2d(hud + 8, moves);
    hud[10] = ' '; hud[11] = 'P'; hud[12] = ':'; put_2d(hud + 13, pushes);
    hud[15] = 0;
    fb_text(wx + 12, wy + 19, hud, 1);

    /* Render 9x7 puzzle board (14x11 px tiles -> 126x77 px, centered in 178px) */
    for (y = 0; y < GH; y++) {
        int ty = wy + 31 + y * 11;
        for (x = 0; x < GW; x++, gi++) {
            unsigned char t = grid[gi];
            int tx = wx + 30 + x * 14;
            if (t & 1) {
                fb_rect(tx, ty, 14, 11, 0);
                fb_rect(tx + 1, ty + 1, 12, 9, 2);
                fb_rect(tx + 1, ty + 5, 12, 1, 0);
            } else {
                fb_rect(tx, ty, 14, 11, 1);
                if (t & 2) {
                    fb_rect(tx + 4, ty + 3, 6, 5, 3);
                    fb_rect(tx + 6, ty + 4, 2, 3, 1);
                }
                if (t & 4) {
                    fb_rect(tx + 1, ty + 1, 12, 9, 0);
                    fb_rect(tx + 2, ty + 2, 10, 7, (t & 2) ? 3 : 2);
                    fb_rect(tx + 4, ty + 4, 6, 3, 0);
                }
                if (t & 8) {
                    fb_rect(tx + 3, ty + 1, 8, 9, 0);
                    fb_rect(tx + 4, ty + 2, 6, 7, 3);
                    fb_rect(tx + 5, ty + 3, 1, 2, 1);
                    fb_rect(tx + 8, ty + 3, 1, 2, 1);
                }
            }
        }
    }

    if (won) {
        fb_rect(wx + 24, wy + 60, 138, 20, 0);
        fb_rect(wx + 26, wy + 62, 134, 16, 3);
        fb_text(wx + 38, wy + 66, "LEVEL CLEARED! [N]", 1);
    }
    fb_text(wx + 12, wy + 112, "WASD/Pad U:Undo R:Rst N:Lv", 0);

    fb_clip(0, 0, 0, 0);
    dl_flush();
}

int main(void) {
    load_level(0);
    for (;;) {
        int changed = 0;
        unsigned char k = input.key;
        unsigned char p = input.pad;
        if (!(input.flags & 1)) {
            if (k == 0x81 || k == 'w' || k == 'W' || (p & 1)) changed = try_move(0);
            else if (k == 0x82 || k == 's' || k == 'S' || (p & 2)) changed = try_move(1);
            else if (k == 0x83 || k == 'a' || k == 'A' || (p & 4)) changed = try_move(2);
            else if (k == 0x84 || k == 'd' || k == 'D' || (p & 8)) changed = try_move(3);
            else if (k == 'u' || k == 'U' || (p & 16)) changed = do_undo();
            else if (k == 'r' || k == 'R' || (p & 32)) { load_level(level_idx); changed = 1; }
            else if (k == 'n' || k == 'N' || k == 13 || (p & 64)) { load_level(level_idx + 1); changed = 1; }
            else if (k == 'p' || k == 'P' || (p & 128)) { load_level(level_idx - 1); changed = 1; }
        }
        render_sokoban();
        input.key = 0;
        input.pad = 0;
        input.status = (unsigned char)(changed | (won ? 2 : 0));
        __yield();
    }
    return 0;
}
