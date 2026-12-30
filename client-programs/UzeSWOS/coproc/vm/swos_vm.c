/*
 * swos_vm.c - UzeSWOS Coprocessor Edition v2 Bytecode VM Renderer Front-End.
 *
 * Fits inside the 12,288 B UzeNet Online Coprocessor Arena (and 16,384 B standalone):
 *   - Smooth continuous Q8.8 zoom (0.60x Wide <-> 1.00x Classic <-> 1.65x Close)
 *   - Auto-Cinema camera (kickoff swoop, wide long-ball pullback, goal/card/pen close-up)
 *   - 100% vector procedural stadium & pitch (crisp at ANY zoom level)
 *   - On-the-fly 4bpp->8bpp kit recoloring into SLOT_VM_DATA + Y-sorted ROTOZOOM/SPRITE
 *   - 3D airborne ball scaling + shot streak + off-screen ball edge arrow
 *   - Weather particles (rain / snow), goal confetti, live FOV tactical radar
 *   - Broadcast ACTION REPLAY / GOAL / HT / FT / PAUSED / CAM toast banners
 */
#include "vmcc.h"
#include "../swos_vm_iface.h"
#include "swos_spr_packed.h"

#define VIEW_W            160
#define VIEW_H             96

#define COL_BLACK           0
#define COL_GRASS_DARK      1
#define COL_GRASS_LIGHT     2
#define COL_LINE_GREY       3
#define COL_STADIUM_DARK    4
#define COL_GRASS_SHADOW    5
#define COL_STAND_RED       6
#define COL_BOARD_BROWN     7
#define COL_STAND_ORANGE    8
#define COL_KEEPER_AWAY     9
#define COL_DEEP_SHADOW    10
#define COL_WHITE          11
#define COL_HOME_BLUE      12
#define COL_AWAY_RED       13
#define COL_YELLOW         14
#define COL_SKIN           15

#define WORLD_W           336
#define WORLD_H           440
#define FIELD_L            40
#define FIELD_R           295
#define FIELD_T            64
#define FIELD_B           384
#define GOAL_L            151
#define GOAL_R            184
#define GOAL_DEPTH         10
#define CENTER_X          168
#define CENTER_Y          224

#define PHASE_HALFTIME      1
#define PHASE_FULLTIME      2
#define RESTART_PENALTY     6
#define GOAL_SEQ_FLAG    0x80
#define GOAL_TEAM_FLAG   0x02

/* ==================== AVR <-> VM Mailboxes ==================== */
SwosVmFrame vm_in;
SwosVmOut   vm_out;

/* ==================== Persistent VM State ==================== */
static int g_zoom_q8;
static int g_cam_x_q8;
static int g_cam_y_q8;
static int g_swoop_t;
static int g_scale_w;
static int g_sc16;
static int g_cam_x;
static int g_cam_y;
static int g_ox;
static int g_oy;
static int g_hw;
static int g_hh;
static int g_prev_mode;
static int g_toast_t;
static int g_last_zm;

static unsigned short g_pb[56];
static unsigned short g_spr_tmp[24];
static int g_plen;
static int g_perr;

static void pb_send(unsigned short *end) {
    int n = (int)((unsigned char *)end - (unsigned char *)g_pb);
    if (n > 0) __fb_draw((unsigned char *)g_pb, n);
}

static void pb_flush(void) {
    if (g_plen > 0) {
        int e = __fb_draw((unsigned char *)g_pb, g_plen);
        if (e) g_perr = e;
        g_plen = 0;
    }
}

/* Unified 10-byte emitter for RECT (op=2) and LINE (op=3) using aligned short writes */
static void op_rl(int op_col, int a, int b, int c, int d) {
    if ((op_col & 0xFF) == 2 && (c <= 0 || d <= 0)) return;
    if (g_plen > 100) pb_flush();
    unsigned short *q = (unsigned short *)((unsigned char *)g_pb + g_plen);
    g_plen += 10;
    q[0] = op_col;
    q[1] = a;
    q[2] = b;
    q[3] = c;
    q[4] = d;
}

#define R(x,y,w,h,col)   op_rl(2 | ((col) << 8), (x), (y), (w), (h))
#define L(x0,y0,x1,y1,c) op_rl(3 | ((c) << 8), (x0), (y0), (x1), (y1))

static void op_dot(int x, int y, int sz_col) {
    int sz = sz_col >> 4;
    op_rl(2 | ((sz_col & 15) << 8), x, y, sz, sz);
}

static void op_panel(int x, int y, int w, int h, int bg) {
    R(x, y, w, h, COL_BLACK);
    R(x + 1, y + 1, w - 2, h - 2, bg);
}

static void op_text(int x, int y, const char *s, int fg) {
    int len = 0;
    while (len < 32 && s[len]) len++;
    if (!len) return;
    if (g_plen + 15 + len > 110) pb_flush();
    unsigned char *p = (unsigned char *)g_pb + g_plen;
    g_plen += 15 + len;
    unsigned short *q = (unsigned short *)p;
    q[0] = 15 | (SLOT_FONT_4X8 << 8);
    q[1] = fg;
    q[2] = 4 | (8 << 8);
    q[3] = 4 | (32 << 8);
    q[4] = 8;
    q[5] = x;
    q[6] = y;
    p[14] = len;
    for (int i = 0; i < len; i++) p[15 + i] = s[i];
}

/* Register-resident 4-short (8-pixel) sprite kit unpacker: all 4 vars live in r8..r11! */
static void unpack_spr(const unsigned char *lut_b, const unsigned char *src, int n) {
    unsigned short *dst = g_spr_tmp;
    while (n--) {
        dst[0] = *(const unsigned short *)(lut_b + src[0]);
        dst[1] = *(const unsigned short *)(lut_b + src[1]);
        dst[2] = *(const unsigned short *)(lut_b + src[2]);
        dst[3] = *(const unsigned short *)(lut_b + src[3]);
        src += 4;
        dst += 4;
    }
}

#define SX(wx) (g_ox + __mulq((wx), g_sc16))
#define SY(wy) (g_oy + __mulq((wy), g_sc16))
static int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ==================== Data-Driven Stadium & Pitch Tables (world >> 1) ==================== */
static const unsigned char STAD_RECTS[] = {
      2,   3, 166, 217, COL_STAND_RED,
      2,  10, 166,  14, COL_STAND_ORANGE,
      2, 206, 166, 210, COL_STAND_ORANGE,
     12,  21, 156, 202, COL_DEEP_SHADOW,
     20,  23, 148,  26, COL_BOARD_BROWN,
     20, 199, 148, 202, COL_BOARD_BROWN,
     22,  23,  61,  26, COL_HOME_BLUE,
     64,  23, 103,  26, COL_AWAY_RED,
     17,  29, 151, 195, COL_GRASS_DARK,
};

static const unsigned char PITCH_LINES[] = {
     /* 0..19: Outer touchlines, goal lines & halfway */
     20,  32, 148,  32,   20, 192, 148, 192,
     20,  32,  20, 192,  148,  32, 148, 192,
     20, 112, 148, 112,
     /* 20..43: Top penalty & 6-yard boxes (y <= 108) */
     48,  32,  48,  54,  120,  32, 120,  54,   48,  54, 120,  54,
     67,  32,  67,  40,  101,  32, 101,  40,   67,  40, 101,  40,
     /* 44..67: Bottom penalty & 6-yard boxes (y >= 340) */
     48, 170,  48, 192,  120, 170, 120, 192,   48, 170, 120, 170,
     67, 184,  67, 192,  101, 184, 101, 192,   67, 184, 101, 184,
};

static const unsigned char CROWD_COLS[4] = { COL_WHITE, COL_YELLOW, COL_HOME_BLUE, COL_AWAY_RED };

static void draw_stadium_and_pitch(int tick, int celeb) {
    unsigned short *q = g_pb;
    int i, sc2 = g_sc16 << 1, oy = g_oy;
    int ox = g_ox, sc = g_sc16, x0, y0, x1, y1, t0, t1;

    /* Fast path: when viewport lies strictly inside the grass turf, skip stadium/crowd/boards! */
    if (g_cam_x - g_hw >= 34 && g_cam_x + g_hw <= 302 &&
        g_cam_y - g_hh >= 58 && g_cam_y + g_hh <= 390) {
        *q++ = 1 | (COL_GRASS_DARK << 8);
    } else {
        *q++ = 1 | (COL_STADIUM_DARK << 8);
        for (i = 0; i < 45; i += 5) {
            y0 = oy + __mulq(STAD_RECTS[i + 1], sc2);
            y1 = oy + __mulq(STAD_RECTS[i + 3], sc2);
            if (y1 <= 0 || y0 >= VIEW_H) continue;
            x0 = ox + __mulq(STAD_RECTS[i],     sc2);
            x1 = ox + __mulq(STAD_RECTS[i + 2], sc2);
            if (x1 > 0 && x0 < VIEW_W) {
                q[0] = 2 | (STAD_RECTS[i + 4] << 8);
                q[1] = x0; q[2] = y0; q[3] = x1 - x0; q[4] = y1 - y0;
                q += 5;
            }
        }
        pb_send(q);

        g_plen = 0;
        t0 = celeb ? 20 : 36;
        t1 = celeb ? (tick >> 1) : (tick >> 4);
        q = g_pb;
        for (int s = 0; s < 2; s++) {
            y0 = oy + __mulq(s ? 424 : 16, sc);
            if (y0 < 0 || y0 >= VIEW_H) continue;
            for (i = 16; i < 320; i += t0) {
                x0 = ox + __mulq(i, sc);
                if (x0 >= 0 && x0 < VIEW_W) {
                    if (q >= g_pb + 50) { pb_send(q); q = g_pb; }
                    q[0] = 2 | (CROWD_COLS[(i + t1 * 7) & 3] << 8);
                    q[1] = x0; q[2] = y0 - (celeb ? ((i + tick) & 1) : 0);
                    q[3] = 2; q[4] = 2; q += 5;
                }
            }
        }
        pb_send(q);

        y0 = oy + __mulq(46, sc);
        if (g_zoom_q8 >= 230 && y0 >= -8 && y0 < VIEW_H) {
            op_text(ox + __mulq(64, sc),  y0, "SWOS",   COL_YELLOW);
            op_text(ox + __mulq(144, sc), y0, "UZEBOX", COL_WHITE);
            op_text(ox + __mulq(226, sc), y0, "UZENET", COL_YELLOW);
            pb_flush();
        }
        q = g_pb;
    }

    x0 = ox + __mulq(FIELD_L, sc); x1 = ox + __mulq(FIELD_R, sc) - x0 + 1;
    t0 = g_scale_w << 4;
    i = (g_cam_y - g_hh - (FIELD_T + 16)) >> 5;
    if (i < 0) i = 0;
    t1 = (oy << 8) + ((FIELD_T + 16 + (i << 5)) * g_scale_w);
    for (; i < 10; i++) {
        y0 = t1 >> 8;
        if (y0 >= VIEW_H) break;
        y1 = (t1 + t0) >> 8;
        t1 += t0 << 1;
        if (y1 > 0) {
            if (q >= g_pb + 50) { pb_send(q); q = g_pb; }
            q[0] = 2 | (COL_GRASS_LIGHT << 8);
            q[1] = x0; q[2] = y0; q[3] = x1; q[4] = y1 - y0;
            q += 5;
        }
    }
    pb_send(q);

    q = g_pb;
    t0 = (g_cam_y - g_hh <= 112) ? 1 : 0;
    t1 = (g_cam_y + g_hh >= 336) ? 68 : 44;
    for (i = 0; i < t1; i += 4) {
        if (i == 20 && !t0) { i = 40; continue; }
        y0 = oy + __mulq(PITCH_LINES[i + 1], sc2);
        y1 = oy + __mulq(PITCH_LINES[i + 3], sc2);
        if (y1 < -2 || y0 >= VIEW_H + 2) continue;
        x0 = ox + __mulq(PITCH_LINES[i],     sc2);
        x1 = ox + __mulq(PITCH_LINES[i + 2], sc2);
        if (q >= g_pb + 50) { pb_send(q); q = g_pb; }
        q[0] = 3 | (COL_WHITE << 8);
        q[1] = x0; q[2] = y0; q[3] = x1; q[4] = y1;
        q += 5;
    }
    pb_send(q);

    q = g_pb;
    x0 = ox + __mulq(CENTER_X, sc); y0 = oy + __mulq(CENTER_Y, sc);
    t0 = __mulq(32, sc);
    if (t0 > 1 && t0 < 110 && y0 + t0 >= 0 && y0 - t0 < VIEW_H) {
        q[0] = 9 | (COL_WHITE << 8);
        q[1] = 1 | (t0 << 8);
        q[2] = x0; q[3] = y0; q += 4;
    }
    q[0] = 2 | (COL_WHITE << 8); q[1] = x0 - 1; q[2] = y0 - 1; q[3] = 2; q[4] = 2; q += 5;
    y1 = oy + __mulq(88, sc);
    if (y1 >= 0 && y1 < VIEW_H) { q[0] = 2 | (COL_WHITE << 8); q[1] = x0; q[2] = y1; q[3] = 2; q[4] = 2; q += 5; }
    y1 = oy + __mulq(360, sc);
    if (y1 >= 0 && y1 < VIEW_H) { q[0] = 2 | (COL_WHITE << 8); q[1] = x0; q[2] = y1; q[3] = 2; q[4] = 2; q += 5; }
    pb_send(q);
    g_plen = 0;
}

static void draw_goal(int bottom, int front) {
    int ly = SY(bottom ? FIELD_B : FIELD_T);
    if (ly < -20 || ly >= VIEW_H + 20) return;
    int x0 = SX(GOAL_L), x1 = SX(GOAL_R);
    if (x1 < -4 || x0 >= VIEW_W + 4) return;
    if (front) {
        int pw = g_zoom_q8 > 320 ? 2 : 1;
        R(x0, ly - bottom, pw, 2, COL_WHITE);
        R(x1, ly - bottom, pw, 2, COL_WHITE);
        if (!bottom) L(x0, ly - 1, x1, ly - 1, COL_WHITE);
        return;
    }
    int by = SY(bottom ? (FIELD_B + GOAL_DEPTH) : (FIELD_T - GOAL_DEPTH));
    if (vm_in.goal_net_timer && ((vm_in.goal_net_end & 1) == bottom)) {
        if (!(vm_in.goal_net_end & GOAL_SEQ_FLAG) || vm_in.goal_net_timer > 42)
            by += (vm_in.goal_net_timer & 2) ? 2 : -2;
    }
    L(x0, by, x1, by, COL_WHITE);
    L(x0, ly, x0, by, COL_WHITE);
    L(x1, ly, x1, by, COL_WHITE);
    L(x0 + 1, (ly + by) >> 1, x1 - 1, (ly + by) >> 1, COL_LINE_GREY);
    int st = __mulq(6, g_sc16);
    if (st < 4) st = 4;
    for (int nx = x0 + st; nx < x1; nx += st) L(nx, ly, nx, by, COL_LINE_GREY);
}

/* ==================== Auto-Cinema Zoom & Camera ==================== */
static void update_camera_and_zoom(void) {
    int zm = vm_in.zoom_mode & 3;
    if (zm != g_last_zm) { g_last_zm = zm; g_toast_t = 24; }
    if (g_toast_t > 0) g_toast_t--;

    int snap = (vm_in.flags & SWOS_VMF_SNAP_CAM) || (g_prev_mode != SWOS_VM_MODE_MATCH);
    if (snap) {
        g_cam_x_q8 = vm_in.ball_x << 8;
        g_cam_y_q8 = vm_in.ball_y << 8;
        if (vm_in.flags & SWOS_VMF_REPLAY) g_zoom_q8 = 376;
        else if (zm == SWOS_ZOOM_AUTO) { g_zoom_q8 = 160; g_swoop_t = 28; }
    }

    int tz = 256;
    if (vm_in.flags & SWOS_VMF_REPLAY) tz = 376;
    else if (zm == SWOS_ZOOM_WIDE)     tz = 164;
    else if (zm == SWOS_ZOOM_CLOSE)    tz = 388;
    else if (zm == SWOS_ZOOM_AUTO) {
        int vx = vm_in.ball_vx < 0 ? -vm_in.ball_vx : vm_in.ball_vx;
        int vy = vm_in.ball_vy < 0 ? -vm_in.ball_vy : vm_in.ball_vy;
        if (vm_in.goal_net_end & GOAL_SEQ_FLAG) tz = 384;
        else if (vm_in.ref_state >= 3 || vm_in.card_type) tz = 368;
        else if (vm_in.restart_type == RESTART_PENALTY) tz = 352;
        else if (g_swoop_t > 0) g_swoop_t--;
        else if (vx + vy >= 7 || vm_in.ball_z >= 5) tz = 204;
        else if (vm_in.match_phase == PHASE_HALFTIME || vm_in.match_phase == PHASE_FULLTIME) tz = 180;
    }

    if (snap && zm != SWOS_ZOOM_AUTO) g_zoom_q8 = tz;
    else {
        int dz = tz - g_zoom_q8;
        int st = dz >> 2;
        if (!st && dz) st = dz > 0 ? 1 : -1;
        g_zoom_q8 += st;
    }
    g_zoom_q8 = clamp_i(g_zoom_q8, 154, 422);
    g_scale_w = (g_zoom_q8 * 3) >> 2;
    g_sc16 = g_scale_w << 8;

    int fx = vm_in.ball_x, fy = vm_in.ball_y;
    if (vm_in.ref_state >= 2 && vm_in.card_type) { fx = vm_in.ref_x; fy = vm_in.ref_y; }
    else if (!(vm_in.flags & SWOS_VMF_REPLAY)) { fx += vm_in.ball_vx * 5; fy += vm_in.ball_vy * 6; }

    g_hw = (VIEW_W * 128) / g_scale_w;
    g_hh = (VIEW_H * 128) / g_scale_w;
    fx = (g_hw >= WORLD_W / 2) ? CENTER_X : clamp_i(fx, g_hw, WORLD_W - g_hw);
    fy = (g_hh >= WORLD_H / 2) ? CENTER_Y : clamp_i(fy, g_hh, WORLD_H - g_hh);

    if (snap) { g_cam_x_q8 = fx << 8; g_cam_y_q8 = fy << 8; }
    else {
        g_cam_x_q8 += ((fx << 8) - g_cam_x_q8) >> 2;
        g_cam_y_q8 += ((fy << 8) - g_cam_y_q8) >> 2;
    }
    g_cam_x = g_cam_x_q8 >> 8;
    g_cam_y = g_cam_y_q8 >> 8;
    g_ox = 80 - ((g_cam_x * g_scale_w) >> 8);
    g_oy = 48 - ((g_cam_y * g_scale_w) >> 8);
}

/* ==================== Entities, Weather, Radar & Overlays ==================== */
static const signed char DIR_XY[16] = { 0,-1, 1,-1, 1,0, 1,1, 0,1, -1,1, -1,0, -1,-1 };
static const char * const ZOOM_STRS[4] = { "CAM:AUTO", "CAM:WIDE", "CAM:1.0X", "CAM:CLOSE" };

static unsigned char g_ord[22];
static unsigned char g_px[22];
static unsigned char g_py[22];

/* Cull, Y-sort visible players, AND emit ground shadows in ONE fused pass! */
static int cull_sort_players(void) {
    SwosVmPlayer *p = vm_in.players;
    int i, oy = g_oy, sc = g_sc16;
    int ox = g_ox, n_vis = 0, a, px, py, j;
    int sw = (4 * g_zoom_q8) >> 8; if (sw < 2) sw = 2;
    int sh = sw >> 1;
    unsigned short *q = g_pb;
    if (vm_in.ctrl0 < 22) g_py[vm_in.ctrl0] = 255;
    if (vm_in.ctrl1 < 22) g_py[vm_in.ctrl1] = 255;
    for (i = 0; i < 22; i++, p++) {
        a = p->flags;
        if (a & SWOS_VMP_SENTOFF) continue;
        py = oy + __mulq(p->y_lo | ((a & 2) << 7), sc);
        if (py < -16 || py >= VIEW_H + 12) continue;
        px = ox + __mulq(p->x_lo | ((a & 1) << 8), sc);
        if (px < -14 || px >= VIEW_W + 14) continue;
        if (q >= g_pb + 50) { pb_send(q); q = g_pb; }
        q[0] = 2 | (COL_GRASS_SHADOW << 8);
        q[1] = px - sh; q[2] = py + 1; q[3] = sw; q[4] = 1; q += 5;
        g_px[i] = px + 16;
        py += 16;
        g_py[i] = py;
        j = n_vis++;
        while (j > 0 && g_py[g_ord[j - 1]] > py) { g_ord[j] = g_ord[j - 1]; j--; }
        g_ord[j] = i;
    }
    pb_send(q);
    return n_vis;
}

static void draw_vis_players(int n_vis) {
    unsigned short *q = g_pb;
    int i, z15 = g_zoom_q8 << 7;
    unsigned int mv;
    int j, prev_key = -1;
    q[0] = 12 | (SLOT_VM_DATA << 8);
    q[1] = (int)g_spr_tmp;
    q[7] = 0; q[8] = 0; q[9] = 0;
    q[10] = g_zoom_q8; q[11] = g_zoom_q8;
    for (i = 0; i < n_vis; i++) {
        j = g_ord[i];
        mv = swosMeta[vm_in.players[j].frame];
        int kit = (vm_in.players[j].flags >> 2) & 3;
        int off = (int)(mv & 0x7FF);
        int key = (kit << 11) | off;
        if (key != prev_key) {
            prev_key = key;
            unpack_spr((const unsigned char *)swosKitLut[kit], swosSprNibbles + off, (int)((mv >> 11) & 7));
        }
        q[2] = q[4] = (int)((mv >> 16) & 15);
        q[3] = (int)((mv >> 20) & 15);
        q[5] = (int)g_px[j] - 16 + __mulq((int)((mv >> 24) & 15) - 7, z15);
        q[6] = (int)g_py[j] - 16 + __mulq((int)((mv >> 28) & 15) - 7, z15);
        q[12] = 1 | (int)((mv >> 14) & 2);
        __fb_draw((unsigned char *)q, 26);
    }
}

static void draw_players_and_ball(int tick, int celeb) {
    int i, j, a, b;
    int px, py, c, d, n_vis;
    int sc = g_scale_w;
    unsigned short *q;

    pb_flush();
    n_vis = cull_sort_players();
    draw_vis_players(n_vis);

    /* Hoisted P1 / P2 controlled player chevrons & aim dots (reuses cached g_px/g_py!) */
    d = (6 * g_zoom_q8) >> 8; if (d < 5) d = 5;
    for (i = 0; i < 2; i++) {
        j = i ? vm_in.ctrl1 : vm_in.ctrl0;
        if (j >= 22 || g_py[j] == 255) continue;
        px = (int)g_px[j] - 16;
        py = (int)g_py[j] - 16;
        b = i ? COL_KEEPER_AWAY : COL_YELLOW;
        c = (i ? vm_in.ctrl1_dir : vm_in.ctrl0_dir) & 7;
        R(px - 1, py - d - 1, 3, 1, b);
        op_dot(px, py - d, 0x10 | b);
        R(px + ((DIR_XY[c * 2] * 5 * g_zoom_q8) >> 8),
          py + ((DIR_XY[c * 2 + 1] * 5 * g_zoom_q8) >> 8), 2, 1, b);
    }

    if (vm_in.ref_state) {
        px = SX(vm_in.ref_x); py = SY(vm_in.ref_y);
        R(px - 1, py + 1, 3, 1, COL_GRASS_SHADOW);
        op_dot(px, py - 5, 0x10 | COL_SKIN);
        R(px - 1, py - 4, 3, 3, COL_BLACK);
        if (vm_in.card_type && vm_in.ref_state == 4)
            R(px - 1, py - 11, 3, 4, vm_in.card_type == 1 ? COL_YELLOW : COL_AWAY_RED);
    }

    px = SX(vm_in.ball_x); py = SY(vm_in.ball_y);
    a = (vm_in.ball_z * g_zoom_q8) >> 9;
    b = py - a;
    if (px < 2 || px >= VIEW_W - 2 || b < 2 || b >= VIEW_H - 2) {
        op_panel(clamp_i(px, 3, VIEW_W - 6) - 1, clamp_i(b, 3, VIEW_H - 6) - 1, 5, 5, COL_YELLOW);
    } else {
        c = vm_in.ball_vx < 0 ? -vm_in.ball_vx : vm_in.ball_vx;
        d = vm_in.ball_vy < 0 ? -vm_in.ball_vy : vm_in.ball_vy;
        if (c + d >= 5 && vm_in.ball_owner == 0xFF) {
            op_dot(px - ((vm_in.ball_vx * sc) >> 7), b - ((vm_in.ball_vy * sc) >> 7), 0x10 | COL_LINE_GREY);
            R(px - ((vm_in.ball_vx * sc) >> 8), b - ((vm_in.ball_vy * sc) >> 8), 2, 1, COL_WHITE);
        }
        if (a > 1) R(px, py + 1, 2, 1, COL_GRASS_SHADOW);
        if (g_zoom_q8 >= 330 || vm_in.ball_z >= 5) {
            R(px - 1, b - 1, 3, 3, COL_WHITE);
            op_dot(px + 1, b + 1, 0x10 | COL_BLACK);
        } else {
            op_dot(px, b, 0x20 | COL_WHITE);
            op_dot(px + 1, b + 1, 0x10 | COL_BLACK);
        }
    }
    pb_flush();

    draw_goal(0, 1);
    draw_goal(1, 1);

    a = vm_in.pitch_type;
    if (a <= 2) {
        q = g_pb;
        c = a ? (3 | (COL_LINE_GREY << 8)) : (2 | (COL_WHITE << 8));
        int dx = tick * (a ? 5 : 1), dy = tick * (a ? 9 : 2);
        for (i = 0; i < 10; i++) {
            px = (i * 37 + dx) & 255;
            if (px >= VIEW_W) px -= VIEW_W;
            py = (i * 29 + dy) & 127;
            if (py >= VIEW_H) py -= VIEW_H;
            q[0] = c; q[1] = px; q[2] = py;
            if (a) { q[3] = px - 1; q[4] = py + 3; }
            else   { q[3] = 1; q[4] = 1; }
            q += 5;
        }
        pb_send(q);
    }
    if (celeb) {
        q = g_pb;
        for (i = 0; i < 11; i++) {
            px = (i * 53 + tick * ((i & 1) ? 3 : -2)) & 255;
            if (px >= VIEW_W) px -= VIEW_W;
            q[0] = 2 | (CROWD_COLS[i & 3] << 8);
            q[1] = px; q[2] = (i * 19 + tick * 3) & 63;
            q[3] = 2; q[4] = 2; q += 5;
        }
        pb_send(q);
    }
}

static void draw_mini_radar(void) {
    SwosVmPlayer *p;
    unsigned short *q = g_pb;
    int i, fl;
    int hdr, t;
    q[0] = 2 | (COL_BLACK << 8);       q[1] = 134; q[2] = 64; q[3] = 24;  q[4] = 30; q += 5;
    q[0] = 2 | (COL_DEEP_SHADOW << 8); q[1] = 135; q[2] = 65; q[3] = 22;  q[4] = 28; q += 5;
    q[0] = 3 | (COL_GRASS_LIGHT << 8); q[1] = 135; q[2] = 79; q[3] = 156; q[4] = 79; q += 5;
    int vx0 = (g_cam_x - g_hw) >> 4; if (vx0 < 0) vx0 = 0; else if (vx0 > 21) vx0 = 21; vx0 += 135;
    int vx1 = (g_cam_x + g_hw) >> 4; if (vx1 < 0) vx1 = 0; else if (vx1 > 21) vx1 = 21; vx1 += 135;
    int vy0 = (g_cam_y - g_hh) >> 4; if (vy0 < 0) vy0 = 0; else if (vy0 > 27) vy0 = 27; vy0 += 65;
    int vy1 = (g_cam_y + g_hh) >> 4; if (vy1 < 0) vy1 = 0; else if (vy1 > 27) vy1 = 27; vy1 += 65;
    hdr = 3 | (COL_LINE_GREY << 8);
    q[0] = hdr; q[1] = vx0; q[2] = vy0; q[3] = vx1; q[4] = vy0; q += 5;
    q[0] = hdr; q[1] = vx0; q[2] = vy1; q[3] = vx1; q[4] = vy1; q += 5;
    q[0] = hdr; q[1] = vx0; q[2] = vy0; q[3] = vx0; q[4] = vy1; q += 5;
    q[0] = hdr; q[1] = vx1; q[2] = vy0; q[3] = vx1; q[4] = vy1; q += 5;
    pb_send(q);

    p = vm_in.players;
    for (t = 0; t < 2; t++) {
        hdr = 2 | ((t ? COL_AWAY_RED : COL_HOME_BLUE) << 8);
        q = g_pb;
        for (i = 0; i < 11; i++, p++) {
            fl = p->flags;
            if (fl & SWOS_VMP_SENTOFF) continue;
            q[0] = hdr;
            q[1] = 135 + ((p->x_lo >> 4) | ((fl & 1) << 4));
            q[2] = 65  + ((p->y_lo >> 4) | ((fl & 2) << 3));
            q[3] = 1; q[4] = 1; q += 5;
        }
        pb_send(q);
    }
    q = g_pb;
    for (t = 0; t < 2; t++) {
        i = t ? vm_in.ctrl1 : vm_in.ctrl0;
        if (i < 22) {
            p = &vm_in.players[i];
            fl = p->flags;
            q[0] = 2 | ((t ? COL_KEEPER_AWAY : COL_YELLOW) << 8);
            q[1] = 135 + ((p->x_lo >> 4) | ((fl & 1) << 4));
            q[2] = 65  + ((p->y_lo >> 4) | ((fl & 2) << 3));
            q[3] = 1; q[4] = 1; q += 5;
        }
    }
    q[0] = 2 | (COL_WHITE << 8);
    q[1] = 135 + (vm_in.ball_x >> 4);
    q[2] = 65  + (vm_in.ball_y >> 4);
    q[3] = 2; q[4] = 2; q += 5;
    pb_send(q);
}

static void render_match(void) {
    int rep = (vm_in.flags & SWOS_VMF_REPLAY) ? 1 : 0;
    int cel = (!rep) && ((vm_in.goal_net_end & GOAL_SEQ_FLAG) != 0);

    update_camera_and_zoom();
    draw_stadium_and_pitch(vm_in.tick, cel);
    draw_goal(0, 0);
    draw_goal(1, 0);
    draw_players_and_ball(vm_in.tick, cel);
    if ((vm_in.flags & SWOS_VMF_RADAR) && !rep && !cel) draw_mini_radar();

    int dense = (vm_in.pitch_type <= 2 || g_zoom_q8 < 185) ? 1 : 0;
    const char *msg = 0;
    int bg = COL_DEEP_SHADOW;
    if (rep) {
        op_panel(3, 3, 62, 11, COL_DEEP_SHADOW);
        if (!(vm_in.tick & 4)) R(6, 7, 3, 3, COL_AWAY_RED);
        op_text(11, 5, "ACTION REPLAY", COL_YELLOW);
        dense = 1;
    } else if (cel) {
        msg = "G O A L ! !";
        bg = (vm_in.goal_net_end & GOAL_TEAM_FLAG) ? COL_AWAY_RED : COL_HOME_BLUE;
    } else if (vm_in.match_phase == PHASE_HALFTIME) {
        msg = "HALF TIME";
    } else if (vm_in.match_phase == PHASE_FULLTIME) {
        msg = "FULL TIME";
    } else if (vm_in.flags & SWOS_VMF_PAUSED) {
        msg = "PAUSED";
    }
    if (msg) {
        op_panel(44, 36, 72, 18, bg);
        op_text(56, 41, msg, COL_YELLOW);
        dense = 1;
    }

    if (g_toast_t > 0 && !rep) {
        op_panel(3, 82, 42, 11, COL_HOME_BLUE);
        op_text(6, 84, ZOOM_STRS[vm_in.zoom_mode & 3], COL_YELLOW);
        dense = 1;
    }
    vm_out.zoom_q8  = (unsigned short)g_zoom_q8;
    vm_out.dense_ui = (unsigned char)dense;
}

static void render_ui_backdrop(void) {
    /* Live breathing-zoom stadium flyover + giant 2.0x ROTOZOOM animated players!
     * (AVR overlays crisp menu / team-select / online-lobby text panels on top.) */
    int anim = vm_in.ui_c;
    int wave = (anim & 64) ? (64 - (anim & 63)) : (anim & 63);
    g_zoom_q8 = (vm_in.mode == SWOS_VM_MODE_TITLE) ? (180 + wave * 2) : 210;
    g_scale_w = (g_zoom_q8 * 3) >> 2;
    g_sc16 = g_scale_w << 8;
    g_cam_x = CENTER_X;
    g_cam_y = CENTER_Y - 10 + (wave >> 2);
    g_hw = 160; g_hh = 96;
    g_ox = 80 - ((g_cam_x * g_scale_w) >> 8);
    g_oy = 48 - ((g_cam_y * g_scale_w) >> 8);
    draw_stadium_and_pitch(anim, 0);

    int rf = vm_in.players[0].frame;
    if (rf >= 92) rf = 0;
    int sc = (vm_in.mode == SWOS_VM_MODE_TITLE) ? 512 : 416;
    unsigned int mv = swosMeta[rf];
    int w = (int)((mv >> 16) & 15), h = (int)((mv >> 20) & 15);
    pb_flush();
    unsigned short *q = g_pb;
    q[0] = 12 | (SLOT_VM_DATA << 8); q[1] = (int)g_spr_tmp;
    q[2] = w; q[3] = h; q[4] = w;
    q[6] = 60 + ((((int)((mv >> 28) & 15) - 7) * sc) >> 9);
    q[7] = 0; q[8] = 0; q[9] = 0; q[10] = sc; q[11] = sc;
    q[12] = 1 | (int)((mv >> 14) & 2);
    for (int k = 0; k < 2; k++) {
        unpack_spr((const unsigned char *)swosKitLut[k], swosSprNibbles + (int)(mv & 0x7FF), (int)((mv >> 11) & 7));
        q[5] = (k ? 146 : 14) + ((((int)((mv >> 24) & 15) - 7) * sc) >> 9);
        __fb_draw((unsigned char *)q, 26);
    }

    vm_out.zoom_q8  = (unsigned short)g_zoom_q8;
    vm_out.dense_ui = 1;
}

int main(void) {
    g_prev_mode = 255;
    for (int i = 0; i < 22; i++) g_ord[i] = i;

    for (;;) {
        g_plen = 0;
        g_perr = 0;
        if (vm_in.mode == SWOS_VM_MODE_MATCH) render_match();
        else render_ui_backdrop();
        pb_flush();
        vm_out.err = (unsigned char)g_perr;
        g_prev_mode = vm_in.mode;
        __yield();
    }
    return 0;
}
