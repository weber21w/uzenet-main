/*
 * prion_vm.c - UzePrion 3D Zarch/Virus Coprocessor Engine & Multiplayer Sim.
 *
 * Compiled with custom-firmware/tools/vmcc/vmcc.py (--stack 512).
 * Targets the default 16 KiB ESP8266 Coprocessor arena (VM_CODE + VM_DATA <= 16 KiB)
 * and runs a full deterministic 3D frame + physics + AI in a single VM_STEP!
 */
#include "vmcc.h"
#include "prion_models.h"

typedef unsigned char  u8;
typedef signed char    s8;
typedef unsigned short u16;
typedef short          s16;
typedef unsigned int   u32;
typedef int            s32;

/* Coprocessor FB Draw Opcodes */
#define FB_OP_RECT      0x02
#define FB_OP_LINE      0x03
#define FB_OP_TRI_FLAT  0x04
#define FB_OP_SPRITE    0x05
#define FB_OP_CIRCLE    0x09
#define FB_OP_GRAD_RECT 0x15
#define VM_DATA_SLOT    1

/* 160x64 crisp 16-color 4bpp 1-band viewport (2x line-doubled to 160x128 = exact square 1:1 px!) */
#define VP_W  160
#define VP_H  64
#define VP_CX 80
#define VP_CY 27

/* Packed 16-bit Input Bitmask */
#define IN_LEFT    0x0001
#define IN_RIGHT   0x0002
#define IN_UP      0x0004
#define IN_DOWN    0x0008
#define IN_THRUST  0x0010
#define IN_FIRE    0x0020
#define IN_MISSILE 0x0040

#define GMODE_1P      0
#define GMODE_2P_COOP 1
#define GMODE_2P_VS   2

#define GSTATE_PLAY       0
#define GSTATE_WAVE_CLEAR 1
#define GSTATE_GAME_OVER  2
#define GSTATE_VICTORY    3

/* SFX bits returned to AVR 15.7 kHz PWM synth */
#define SFX_THRUST  0x01
#define SFX_LASER   0x02
#define SFX_MISSILE 0x04
#define SFX_EXPLODE 0x08
#define SFX_HIT     0x10
#define SFX_HURT    0x20
#define SFX_WAVE    0x40
#define SFX_BEAM    0x80

/* ==================== AVR <-> VM Shared I/O ==================== */
typedef struct {
    u16 p1_in;
    u16 p2_in;
    u8  mode;
    u8  local_seat;
    u8  cmd;       /* 0=tick+render, 1=reset+render, 2=attract demo */
    u8  flags;
    u32 seed;
} vm_in_t;

typedef struct {
    u16 score;
    u16 p2_score;
    u8  wave;
    u8  lives;
    u8  missiles;
    u8  fuel;
    u8  altitude;
    u8  infected_pct;
    u8  enemies_left;
    u8  sfx_mask;
    u8  p2_lives;
    u8  p2_fuel;
    u8  game_state;
    u8  gravity_lvl;
    u16 tick_cnt;
    u16 bonus_score;
    s16 cam_tx;
    s16 cam_tz;
} vm_out_t;

vm_in_t  g_in;
vm_out_t g_out;

/* ==================== 32x32 Wrapping World (Cached Heights!) ==================== */
#define GRID_N     32
#define GRID_MASK  31
#define TILE_SZ    24
#define WORLD_SZ   768    /* 32 * 24 */
#define WORLD_HALF 384
#define BASE_X0    14
#define BASE_Z0    14
#define BASE_SZ    4

#define MESH_F     6      /* 6x6 centered terrain quads (72 tris, symmetric -3..+3!) */
#define MESH_V     7

#define ENV_NONE       0
#define ENV_TREE       1
#define ENV_BUSH       2
#define ENV_HOUSE      3
#define ENV_RADAR      4
#define ENV_TREE_DEAD  5
#define ENV_BUSH_DEAD  6
#define ENV_HOUSE_DEAD 7

/* 32x32 compact world: 1024 B {virus:1, env:3, h4:4} (h = h4*6, 0..90) + 128 B 16x8 square-aspect minimap */
static u8 g_map[1024];
static u8 g_mmap[128];

static const s8 sin64[64] = {
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 126,
    127, 126, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-126,
   -127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};

/* Crisp 16-color PICO-8 PRION palette indices (0..15) */
#define COL_BLACK   0
#define COL_WATER0  1
#define COL_WATER1  2
#define COL_SAND    10
#define COL_GRASS0  3
#define COL_GRASS1  15
#define COL_GRASS2  11
#define COL_HILL0   4
#define COL_HILL1   9
#define COL_BASE0   5
#define COL_BASE1   6
#define COL_INF0    13
#define COL_INF1    8
#define COL_INF2    14
#define COL_WHITE   7
#define COL_YELLOW  10
#define COL_ORANGE  9
#define COL_RED     8
#define COL_CYAN    12
#define COL_MAGENTA 14

/* Fixed-point Q8.8 coordinates */
#define Q_ONE   256
#define WORLD_Q (WORLD_SZ * Q_ONE)
#define HALF_Q  (WORLD_HALF * Q_ONE)

/* Enemy kinds */
#define EK_NONE      0
#define EK_SEEDER    1
#define EK_DRONE     2
#define EK_MUTANT    3
#define EK_BOMBER    4
#define EK_FIGHTER   5
#define EK_PEST      6
#define EK_ATTRACTOR 7
#define EK_MYSTERY   8
#define EK_MINIPEST  9

typedef struct {
    s32 x, y, z;
    s16 vx, vy, vz;
    s16 ay, ax;
    u8  alive, lives, missiles, fuel;
    u8  fire_cd, miss_cd, respawn_t, invuln_t;
    u16 score;
} player_t;

#define MAX_ENEMIES 7
typedef struct {
    s32 x, y, z;
    s16 vx, vy, vz;
    s16 ay, ax;
    u8  kind, hp, state, cd;
} enemy_t;

#define MAX_SHOTS 6
/* kind: 1=P1 laser, 2=P2 laser, 3=enemy laser, 4=P1 missile, 5=P2 missile, 6=virus, 7=bomb */
typedef struct {
    s32 x, y, z;
    s16 vx, vy, vz;
    u8  kind, life, color, pad;
} shot_t;

#define MAX_PARTS 6
typedef struct {
    s32 x, y, z;
    s16 vx, vy, vz;
    u8  life, color;
} part_t;

static player_t g_pl[2];
static enemy_t  g_en[MAX_ENEMIES];
static shot_t   g_sh[MAX_SHOTS];
static part_t   g_pt[MAX_PARTS];

static u32 g_rng;
static u16 g_tick, g_state_timer, g_infectable, g_infected;
static u8  g_wave, g_ttype, g_grav, g_state;
static u8  g_sp_idx, g_sp_tmr, g_kills, g_wtotal, g_sfx, g_pt_cur;

static const u8 wave_tbl[10][7] = {
    { 3, 1, 0, 0, 0, 0, 0 },
    { 4, 2, 1, 0, 0, 0, 0 },
    { 4, 3, 1, 1, 0, 0, 0 },
    { 1, 3, 2, 3, 3, 1, 0 },
    { 1, 3, 2, 3, 4, 1, 0 },
    { 1, 2, 2, 3, 4, 2, 1 },
    { 2, 1, 2, 3, 5, 2, 1 },
    { 1, 1, 3, 4, 5, 2, 1 },
    { 1, 1, 3, 4, 6, 2, 2 },
    { 1, 1, 3, 4, 6, 3, 2 }
};
static const u8 base_h[3] = { 30, 22, 42 };
static const u8 grav_v[3] = { 10, 13, 16 };

#define DL_CAP 64
static u8  g_dl[DL_CAP];
static u16 g_dl_len;

static s16 g_tv_sx[64], g_tv_sy[64];
static u8  g_tv_cz[64];
static s16 g_ov_sx[16], g_ov_sy[16];
static u8  g_ov_cz[16];

static s32 g_cam_x, g_cam_y, g_cam_z, g_btx, g_btz, g_sub_z;
static s16 g_band_y0, g_band_h;

/* ==================== Math & Wrapping ==================== */
static u32 rng_next(void) {
    u32 x = g_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    if (!x) x = 0x13579BDFu;
    g_rng = x;
    return x;
}

static s32 iabs(s32 v) { return v < 0 ? -v : v; }

static s32 clamp_i(s32 v, s32 lim) {
    if (v > lim) return lim;
    if (v < -lim) return -lim;
    return v;
}

static s32 sin256(s32 a) {
    return (s32)sin64[((u32)a >> 2) & 63u] << 1;
}
#define cos256(a) sin256((a) + 64)

static s32 atan2_256(s32 y, s32 x) {
    s32 ax = iabs(x), ay = iabs(y);
    if (!ax && !ay) return 0;
    s32 ang = (ax >= ay) ? (ay * 32) / (ax + 1) : 64 - (ax * 32) / (ay + 1);
    if (x < 0) ang = 128 - ang;
    if (y < 0) ang = 256 - ang;
    return ang & 255;
}

static s32 wrap_q(s32 v) {
    if (v < 0) v += WORLD_Q;
    else if (v >= WORLD_Q) v -= WORLD_Q;
    return v;
}

static s32 dwrap_q(s32 a, s32 b) {
    s32 d = a - b;
    if (d > HALF_Q) d -= WORLD_Q;
    else if (d < -HALF_Q) d += WORLD_Q;
    return d;
}

static s16 steer_v(s16 v, s32 d, s32 acc, s32 lim) {
    return (s16)clamp_i(v + (d > 0 ? acc : -acc), lim);
}

static void move_xz(s32 *x, s16 vx, s32 *z, s16 vz) {
    *x = wrap_q(*x + vx);
    *z = wrap_q(*z + vz);
}

static u8 near3d(const s32 *a, const s32 *b, s32 r) {
    return (iabs(dwrap_q(a[0], b[0])) < r && iabs(dwrap_q(a[2], b[2])) < r && iabs(a[1] - b[1]) < r) ? 1 : 0;
}

/* ==================== Compact Display-List Emitters ==================== */
static void dl_flush(void) {
    if (g_dl_len) {
        __fb_draw(g_dl, g_dl_len);
        g_dl_len = 0;
    }
}

static u8 *dl_alloc(u16 n) {
    if (g_dl_len + n > DL_CAP) dl_flush();
    u8 *p = g_dl + g_dl_len;
    g_dl_len = (u16)(g_dl_len + n);
    return p;
}

static void dl_rect_op(u8 op, s16 x, s16 y, s16 w, s16 h, u8 col) {
    s16 by = g_band_y0, bh = g_band_h;
    s16 y0 = (s16)(y - by);
    if (op == FB_OP_LINE) {
        h = (s16)(h - by);
        if ((y0 < 0 && h < 0) || (y0 >= bh && h >= bh)) return;
    } else if (y0 + h <= 0 || y0 >= bh) {
        return;
    }
    u8 *p = dl_alloc(10);
    s16 *q = (s16 *)(p + 2);
    p[0] = op; p[1] = col;
    q[0] = x; q[1] = y0; q[2] = w; q[3] = h;
}

static void dl_tri(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 col) {
    s16 by = g_band_y0, bh = g_band_h;
    y0 = (s16)(y0 - by); y1 = (s16)(y1 - by); y2 = (s16)(y2 - by);
    if ((y0 < 0 && y1 < 0 && y2 < 0) || (y0 >= bh && y1 >= bh && y2 >= bh)) return;
    if (g_dl_len + 14 > DL_CAP) dl_flush();
    u8 *p = g_dl + g_dl_len;
    g_dl_len = (u16)(g_dl_len + 14);
    s16 *q = (s16 *)(p + 2);
    p[0] = FB_OP_TRI_FLAT; p[1] = col;
    q[0] = x0; q[1] = y0; q[2] = x1; q[3] = y1; q[4] = x2; q[5] = y2;
}

/* ==================== Compact 32x32 World Map ==================== */
static u8 is_base(s32 tx, s32 tz) {
    u32 x = (u32)tx & GRID_MASK, z = (u32)tz & GRID_MASK;
    return (x >= BASE_X0 && x < BASE_X0 + BASE_SZ && z >= BASE_Z0 && z < BASE_Z0 + BASE_SZ) ? 1 : 0;
}

static u32 map_idx(s32 tx, s32 tz) {
    return (((u32)tz & GRID_MASK) << 5) | ((u32)tx & GRID_MASK);
}

static u8 grid_get(s32 tx, s32 tz) { return g_map[map_idx(tx, tz)] >> 4; }

static void grid_set(s32 tx, s32 tz, u8 nib) {
    u32 idx = map_idx(tx, tz);
    g_map[idx] = (u8)((g_map[idx] & 15u) | (nib << 4));
}

static u8 th_tile(s32 tx, s32 tz) { return (u8)((g_map[map_idx(tx, tz)] & 15u) * 6u); }

static s32 tile_of(s32 q) { return q / (TILE_SZ * Q_ONE); }

static s32 th_q(s32 xq, s32 zq) {
    return (s32)th_tile(tile_of(wrap_q(xq)), tile_of(wrap_q(zq))) << 8;
}

static void mmap_update(s32 tx, s32 tz) {
    u32 mx = ((u32)tx & GRID_MASK) >> 1;
    u32 mz = 7u - (((u32)tz & GRID_MASK) >> 2);
    u8 m = g_map[map_idx(tx, tz)];
    u8 col = COL_WATER0;
    if (is_base(tx, tz)) col = COL_WHITE;
    else if (m & 0x80u) col = COL_RED;
    else if (m & 15u) col = COL_GRASS1;
    g_mmap[(mz << 4) | mx] = col;
}

static u8 tile_color(s32 tx, s32 tz) {
    u32 ux = (u32)tx & GRID_MASK, uz = (u32)tz & GRID_MASK;
    u8 chk = (u8)((ux ^ uz) & 1u);
    if (ux >= BASE_X0 && ux < BASE_X0 + BASE_SZ && uz >= BASE_Z0 && uz < BASE_Z0 + BASE_SZ)
        return chk ? COL_BASE1 : COL_BASE0;
    u32 row = uz << 5;
    u8 m0 = g_map[row | ux], h0 = m0 & 15u;
    u8 h1 = g_map[row | ((ux + 1u) & GRID_MASK)] & 15u;
    u8 h2 = g_map[(((uz + 1u) & GRID_MASK) << 5) | ux] & 15u;
    if (!(h0 | h1 | h2)) return ((ux + uz) & 3u) ? COL_WATER0 : COL_WATER1;
    s32 sl = (s32)h1 - (s32)h0;
    if (m0 & 0x80u) return (sl > 0) ? COL_INF1 : (chk ? COL_INF2 : COL_INF0);
    if (h0 <= 1) return COL_SAND;
    if (sl > 0)  return COL_GRASS2;
    if (sl < 0)  return COL_GRASS0;
    if (h0 > 5)  return chk ? COL_HILL1 : COL_HILL0;
    return chk ? COL_GRASS1 : COL_GRASS0;
}

static void init_world(void) {
    memset(g_map, 0, sizeof(g_map));
    memset(g_mmap, COL_WATER0, sizeof(g_mmap));
    g_infectable = 0; g_infected = 0;
    s32 amp = (g_ttype == 0) ? 24 : (g_ttype == 1 ? 18 : 34);
    u8 bh4 = (u8)(base_h[g_ttype] / 6);
    u32 seed = g_in.seed;
    s32 tz, tx;
    for (tz = 0; tz < GRID_N; tz++) {
        for (tx = 0; tx < GRID_N; tx++) {
            u8 h4, env = ENV_NONE;
            if (is_base(tx, tz)) {
                h4 = bh4;
            } else {
                s32 v = ((iabs(sin64[(tx * 4) & 63]) * amp + iabs(sin64[(tz * 4 + 11) & 63]) * 24 +
                          iabs(sin64[(tx * 6 - tz * 4) & 63]) * amp) >> 7) - 22;
                if (v <= 0) {
                    h4 = 0;
                } else {
                    h4 = (u8)((v > 88 ? 88 : v) / 6);
                    if (!h4) h4 = 1;
                    g_infectable++;
                    if (h4 > 1) {
                        u32 k = (u32)(tx * 73 + tz * 151) ^ seed;
                        k ^= k >> 7;
                        if ((k & 15u) == 1u) env = ENV_TREE;
                        else if ((k & 31u) == 7u) env = ENV_BUSH;
                        else if ((k & 63u) == 19u) env = ENV_HOUSE;
                    }
                }
            }
            if ((tx == 8 || tx == 24) && (tz == 8 || tz == 24) && h4 > 0) env = ENV_RADAR;
            g_map[(tz << 5) | tx] = (u8)(h4 | (env << 4));
            if (!(tx & 1) && !(tz & 3)) mmap_update(tx, tz);
        }
    }
    if (!g_infectable) g_infectable = 1;
}

static void infect_tile(s32 tx, s32 tz) {
    tx &= GRID_MASK; tz &= GRID_MASK;
    if (is_base(tx, tz) || !th_tile(tx, tz)) return;
    u32 idx = map_idx(tx, tz);
    if (!(g_map[idx] & 0x80u)) {
        g_map[idx] |= 0x80u;
        g_infected++;
        mmap_update(tx, tz);
    }
}

/* ==================== Particles, Shots, Players, Enemies ==================== */
static void spawn_part(const s32 *pos, s16 dy, s16 vx, s16 vy, s16 vz, u8 life, u8 col) {
    part_t *p = &g_pt[g_pt_cur];
    if (++g_pt_cur >= MAX_PARTS) g_pt_cur = 0;
    p->x = pos[0]; p->y = pos[1] + dy; p->z = pos[2];
    p->vx = vx; p->vy = vy; p->vz = vz;
    p->life = life; p->color = col;
}

static void explode_at(const s32 *pos) {
    static const u8 ec[4] = { COL_YELLOW, COL_ORANGE, COL_RED, COL_WHITE };
    g_sfx |= SFX_EXPLODE;
    s32 i;
    for (i = 0; i < 5; i++) {
        u32 r = rng_next();
        spawn_part(pos, 512,
                   (s16)(((s32)(r & 255u) - 128) * 3),
                   (s16)(180 + (((r >> 8) & 127u) * 3)),
                   (s16)(((s32)((r >> 16) & 255u) - 128) * 3),
                   (u8)(16 + (r & 15u)), ec[i & 3]);
    }
}

static void spawn_shot(const s32 *pos, s16 dy, s16 vx, s16 vy, s16 vz, u8 kind, u8 life, u8 col) {
    s32 i;
    for (i = 0; i < MAX_SHOTS; i++) {
        if (!g_sh[i].kind) {
            shot_t *s = &g_sh[i];
            s->x = pos[0]; s->y = pos[1] + dy; s->z = pos[2];
            s->vx = vx; s->vy = vy; s->vz = vz;
            s->kind = kind; s->life = life; s->color = col;
            return;
        }
    }
}

static void reset_player(u8 idx) {
    player_t *pl = &g_pl[idx];
    pl->x = (s32)((BASE_X0 + 1 + idx * 2) * TILE_SZ) * Q_ONE;
    pl->z = (s32)((BASE_Z0 + 2) * TILE_SZ) * Q_ONE;
    pl->y = (s32)(base_h[g_ttype] + 8) * Q_ONE;
    pl->vx = 0; pl->vy = 0; pl->vz = 0;
    pl->ay = idx ? 128 : 0; pl->ax = 0;
    pl->alive = 1; pl->fuel = 200;
    pl->fire_cd = 0; pl->miss_cd = 0; pl->respawn_t = 0; pl->invuln_t = 30;
}

static void spawn_enemy(u8 kind) {
    static const u8 ek_hp[10] = { 0, 1, 1, 1, 1, 2, 1, 5, 16, 1 };
    s32 i;
    for (i = 0; i < MAX_ENEMIES; i++) {
        if (!g_en[i].kind) {
            enemy_t *e = &g_en[i];
            u32 r = rng_next();
            e->x = (s32)(r % (u32)WORLD_SZ) * Q_ONE;
            e->z = (s32)((r >> 12) % (u32)WORLD_SZ) * Q_ONE;
            e->y = (s32)(95 + ((r >> 20) & 31u)) * Q_ONE;
            s16 sp = (kind == EK_BOMBER || kind == EK_MYSTERY) ? 280 : 140;
            e->vx = (r & 1u) ? sp : (s16)-sp;
            e->vz = (r & 2u) ? (s16)(sp + 60) : (s16)-(sp + 60);
            e->vy = 0; e->ay = (s16)atan2_256(e->vx, e->vz); e->ax = 0;
            e->kind = kind; e->state = 0; e->cd = 25; e->hp = ek_hp[kind];
            return;
        }
    }
}

static void setup_wave(u8 w) {
    g_wave = w;
    memset(g_en, 0, sizeof(g_en));
    memset(g_sh, 0, sizeof(g_sh));
    g_sp_idx = 0; g_sp_tmr = 12; g_kills = 0; g_wtotal = 0;
    if (g_in.mode == GMODE_2P_VS) return;
    s32 k;
    for (k = 0; k < 7; k++) g_wtotal = (u8)(g_wtotal + wave_tbl[w - 1][k]);
}

static void reset_game(void) {
    g_rng = g_in.seed ? g_in.seed : 0x5A415243u;
    g_tick = 0; g_ttype = 0; g_grav = 0; g_state = GSTATE_PLAY; g_state_timer = 0; g_pt_cur = 0;
    memset(g_pt, 0, sizeof(g_pt));
    init_world();
    s32 i;
    for (i = 0; i < 2; i++) {
        player_t *pl = &g_pl[i];
        pl->lives = (g_in.mode == GMODE_2P_VS) ? 5 : 3;
        pl->missiles = 3; pl->score = 0;
        reset_player((u8)i);
    }
    if (g_in.mode == GMODE_1P) { g_pl[1].alive = 0; g_pl[1].lives = 0; }
    setup_wave(1);
}

static void damage_player(u8 idx) {
    player_t *pl = &g_pl[idx];
    if (!pl->alive || pl->invuln_t) return;
    explode_at(&pl->x);
    g_sfx |= SFX_HURT;
    pl->alive = 0; pl->respawn_t = 70;
    if (pl->lives) pl->lives--;
    if (g_in.mode == GMODE_2P_VS) {
        g_pl[idx ^ 1u].score += 100;
        if (!pl->lives) { g_state = GSTATE_GAME_OVER; g_state_timer = 180; }
    } else if (!g_pl[0].lives && !g_pl[0].alive && (g_in.mode == GMODE_1P || (!g_pl[1].lives && !g_pl[1].alive))) {
        g_state = GSTATE_GAME_OVER; g_state_timer = 180;
    }
}

static void hit_enemy(u8 ei, u8 dmg, u8 seat) {
    static const u16 pts[10] = { 0, 100, 300, 500, 800, 700, 400, 1000, 2000, 150 };
    enemy_t *e = &g_en[ei];
    u8 k = e->kind;
    if (!k) return;
    g_sfx |= SFX_HIT;
    if (e->hp > dmg) {
        e->hp = (u8)(e->hp - dmg);
        if (k == EK_FIGHTER) g_pl[seat].score += 200;
        return;
    }
    g_pl[seat].score += (k == EK_SEEDER && (e->state & 1u)) ? 50 : pts[k];
    explode_at(&e->x);
    e->kind = EK_NONE;
    if (k != EK_MINIPEST && ++g_kills >= g_wtotal && g_in.mode != GMODE_2P_VS) {
        u32 clean = (g_infectable > g_infected) ? (u32)(g_infectable - g_infected) : 0;
        u16 bon = (u16)((clean * 10u) / (g_infectable + 1u) * 100u);
        g_out.bonus_score = bon;
        g_pl[0].score += bon;
        if (g_in.mode == GMODE_2P_COOP) g_pl[1].score += bon;
        g_sfx |= SFX_WAVE;
        g_state = GSTATE_WAVE_CLEAR; g_state_timer = 120;
    }
}

static u8 near_pl(s32 x, s32 z) {
    if (g_in.mode == GMODE_1P || !g_pl[1].alive) return 0;
    if (!g_pl[0].alive) return 1;
    s32 d0 = iabs(dwrap_q(g_pl[0].x, x)) + iabs(dwrap_q(g_pl[0].z, z));
    s32 d1 = iabs(dwrap_q(g_pl[1].x, x)) + iabs(dwrap_q(g_pl[1].z, z));
    return (d1 < d0) ? 1 : 0;
}

static void update_player(u8 idx, u16 inp) {
    player_t *pl = &g_pl[idx];
    if (!pl->alive) {
        if (pl->lives && pl->respawn_t && --pl->respawn_t == 0) reset_player(idx);
        return;
    }
    if (pl->invuln_t) pl->invuln_t--;
    if (pl->fire_cd) pl->fire_cd--;
    if (pl->miss_cd) pl->miss_cd--;

    u8 lsfx = (idx == (g_in.local_seat & 1u)) ? 0xFF : 0;
    s32 px = pl->x, py = pl->y, pz = pl->z;
    s32 vx = pl->vx, vy = pl->vy, vz = pl->vz;
    s32 ay = pl->ay, ax = pl->ax;
    s32 mdx = (s32)((inp >> 8) & 15u); if (mdx >= 8) mdx -= 16;
    s32 mdy = (s32)((inp >> 12) & 15u); if (mdy >= 8) mdy -= 16;
    s32 gh = th_q(px, pz);

    if (py > gh + 128 || (inp & IN_THRUST)) {
        if (inp & IN_LEFT)  ay += 4;
        if (inp & IN_RIGHT) ay -= 4;
        ay = (ay - mdx * 2) & 255;
        if (inp & IN_UP)   ax -= 3;
        if (inp & IN_DOWN) ax += 3;
        ax += mdy * 2;
        if (!(inp & (IN_UP | IN_DOWN)) && !mdy) {
            if (ax > 0) ax--; else if (ax < 0) ax++;
        }
        ax = clamp_i(ax, 36);
    }

    s32 sy = sin256(ay), cy = cos256(ay), sx = sin256(ax), cx = cos256(ax);
    if ((inp & IN_THRUST) && pl->fuel) {
        vy += (30 * cx) >> 8;
        s32 ts = (42 * sx) >> 8;
        vx += (ts * sy) >> 8;
        vz += (ts * cy) >> 8;
        if (!(g_tick & 3u)) pl->fuel--;
        g_sfx |= (u8)(SFX_THRUST & lsfx);
        if (!(g_tick & 1u)) {
            u32 r = rng_next();
            spawn_part(&pl->x, -256,
                       (s16)((vx >> 1) + ((s32)(r & 63u) - 32)), (s16)(vy - 180),
                       (s16)((vz >> 1) + ((s32)((r >> 6) & 63u) - 32)), 9, (r & 1u) ? COL_YELLOW : COL_ORANGE);
        }
    }

    vx = clamp_i(vx - (vx >> 6), 920);
    vz = clamp_i(vz - (vz >> 6), 920);
    vy = clamp_i(vy - grav_v[g_grav], 600);
    px = wrap_q(px + vx); pz = wrap_q(pz + vz); py += vy;
    if (py > 220 * Q_ONE) { py = 220 * Q_ONE; if (vy > 0) vy = 0; }

    gh = th_q(px, pz);
    if (py <= gh + 256) {
        if (iabs(vy) + (iabs(vx) >> 2) + (iabs(vz) >> 2) > 540 && !pl->invuln_t) {
            pl->x = px; pl->y = py; pl->z = pz;
            damage_player(idx);
            return;
        }
        py = gh + 256; vx >>= 1; vz >>= 1; vy = 0; ax = 0;
        if (is_base(tile_of(px), tile_of(pz))) {
            pl->fuel = (u8)((pl->fuel + 4 > 200) ? 200 : pl->fuel + 4);
        }
    }

    pl->x = px; pl->y = py; pl->z = pz;
    pl->vx = (s16)vx; pl->vy = (s16)vy; pl->vz = (s16)vz;
    pl->ay = (s16)ay; pl->ax = (s16)ax;

    if ((inp & IN_FIRE) && !pl->fire_cd) {
        s32 fs = (1350 * cx) >> 8;
        spawn_shot(&pl->x, 256, (s16)(vx + ((fs * sy) >> 8)), (s16)(vy - ((850 * sx) >> 8)),
                   (s16)(vz + ((fs * cy) >> 8)), (u8)(idx ? 2 : 1), 24, idx ? COL_YELLOW : COL_WHITE);
        pl->fire_cd = 6;
        g_sfx |= (u8)(SFX_LASER & lsfx);
    }
    if ((inp & IN_MISSILE) && !pl->miss_cd && pl->missiles) {
        pl->missiles--; pl->miss_cd = 30;
        spawn_shot(&pl->x, 384, (s16)(vx + sy * 4), (s16)(vy + 120), (s16)(vz + cy * 4),
                   (u8)(idx ? 5 : 4), 100, COL_CYAN);
        g_sfx |= (u8)(SFX_MISSILE & lsfx);
    }
}

static void update_enemies(void) {
    if (g_in.mode != GMODE_2P_VS && g_sp_idx < g_wtotal) {
        if (g_sp_tmr) g_sp_tmr--;
        else {
            static const u8 km[7] = { EK_SEEDER, EK_DRONE, EK_BOMBER, EK_FIGHTER, EK_PEST, EK_ATTRACTOR, EK_MYSTERY };
            u8 acc = 0, k;
            for (k = 0; k < 7; k++) {
                u8 cnt = wave_tbl[g_wave - 1][k];
                if (g_sp_idx < acc + cnt) { spawn_enemy(km[k]); break; }
                acc = (u8)(acc + cnt);
            }
            g_sp_idx++; g_sp_tmr = 50;
        }
    }

    s32 i;
    for (i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *e = &g_en[i];
        u8 k = e->kind;
        if (!k) continue;
        s32 ex = e->x, ey = e->y, ez = e->z;
        s32 etx = tile_of(ex), etz = tile_of(ez);
        s32 gh = (s32)th_tile(etx, etz) << 8;
        player_t *tp = &g_pl[near_pl(ex, ez)];
        s32 dx = dwrap_q(tp->x, ex), dz = dwrap_q(tp->z, ez);
        s32 dist = iabs(dx) + iabs(dz);
        s32 want = -1;
        u8 do_mv = 1;

        if (k == EK_SEEDER) {
            e->ay = (s16)((e->ay + 3) & 255);
            if (e->state & 1u) {
                do_mv = 0;
                if (ey > gh + 8 * Q_ONE) e->y = ey - 160;
                if (!(g_tick & 15u)) {
                    u32 r = rng_next();
                    infect_tile(etx + (s32)((r & 3u) - 1), etz + (s32)(((r >> 2) & 3u) - 1));
                    if (++e->cd > 8) { e->state = 0; e->cd = 0; }
                }
            } else {
                want = gh + 34 * Q_ONE;
                if (!(g_tick & 31u) && gh > 0) {
                    infect_tile(etx, etz);
                    spawn_shot(&e->x, -512, 0, -120, 0, 6, 30, COL_RED);
                }
                if ((g_tick & 127u) == 64u && gh > 8 * Q_ONE) { e->state = 1; e->cd = 0; }
            }
        } else if (k == EK_DRONE || k == EK_MUTANT || k == EK_FIGHTER) {
            s16 ay = (s16)atan2_256(dx >> 8, dz >> 8);
            e->ay = ay;
            if (dist > 60 * Q_ONE && tp->alive) {
                s32 spd = (k == EK_DRONE) ? 150 : 250;
                e->vx = (s16)((sin256(ay) * spd) >> 8);
                e->vz = (s16)((cos256(ay) * spd) >> 8);
            }
            want = (tp->alive && tp->y > gh + 36 * Q_ONE) ? tp->y : gh + 36 * Q_ONE;
            if (k == EK_DRONE && !(g_tick & 63u) && (grid_get(etx, etz) & 8u)) e->kind = EK_MUTANT;
            if (e->cd) e->cd--;
            else if (tp->alive && dist < 210 * Q_ONE) {
                s32 dn = (dist >> 8) + 1;
                spawn_shot(&e->x, 0, (s16)((dx / dn) * 3), (s16)(((tp->y - ey) / dn) * 3),
                           (s16)((dz / dn) * 3), 3, 40, COL_ORANGE);
                e->cd = (k == EK_FIGHTER) ? (e->hp == 1 ? 45 : 22) : (k == EK_MUTANT ? 26 : 55);
            }
        } else if (k == EK_BOMBER || k == EK_MYSTERY) {
            want = gh + (k == EK_BOMBER ? 60 : 88) * Q_ONE;
            if (e->cd) e->cd--;
            else if (k == EK_BOMBER) { spawn_shot(&e->x, -512, 0, -90, 0, 7, 64, COL_CYAN); e->cd = 44; }
            else { spawn_enemy(EK_MINIPEST); e->cd = 140; }
        } else if (k == EK_PEST || k == EK_MINIPEST) {
            e->ay = (s16)((e->ay + 9) & 255); e->ax = (s16)((e->ax + 7) & 255);
            if (tp->alive) {
                e->vx = steer_v(e->vx, dx, 14, 320);
                e->vz = steer_v(e->vz, dz, 14, 320);
                e->vy = steer_v(e->vy, tp->y - ey, 12, 200);
            }
            ey += e->vy;
            if (ey < gh + 10 * Q_ONE) { ey = gh + 10 * Q_ONE; if (e->vy < 0) e->vy = 0; }
            e->y = ey;
            if (!(g_tick & 3u)) spawn_part(&e->x, 0, 0, 18, 0, 10, COL_BASE1);
        } else if (k == EK_ATTRACTOR) {
            e->ay = (s16)((e->ay + 4) & 255);
            want = gh + 40 * Q_ONE;
            if (tp->alive && dist < 100 * Q_ONE) {
                tp->vx += (dx < 0) ? 12 : -12; tp->vz += (dz < 0) ? 12 : -12;
                if (!(g_tick & 3u) && tp->fuel) tp->fuel--;
                g_sfx |= SFX_BEAM;
            }
        }
        if (want >= 0) e->y += (ey < want) ? 120 : -120;
        if (do_mv) move_xz(&e->x, e->vx, &e->z, e->vz);

        s32 p;
        for (p = 0; p < 2; p++) {
            player_t *pl = &g_pl[p];
            if (pl->alive && near3d(&e->x, &pl->x, 14 * Q_ONE)) {
                damage_player((u8)p); hit_enemy((u8)i, 2, (u8)p); break;
            }
        }
    }
}

static void update_shots_parts(void) {
    s32 i;
    for (i = 0; i < MAX_SHOTS; i++) {
        shot_t *s = &g_sh[i];
        u8 k = s->kind;
        if (!k) continue;
        if (!s->life--) { s->kind = 0; continue; }
        s32 sx = s->x, sy = s->y, sz = s->z;

        if (k == 4 || k == 5) {
            s32 tx = 0, ty = 0, tz = 0; u8 ok = 0;
            if (g_in.mode == GMODE_2P_VS) {
                player_t *fp = &g_pl[(k == 4) ? 1 : 0];
                if (fp->alive) { tx = fp->x; ty = fp->y; tz = fp->z; ok = 1; }
            } else {
                s32 bd = 0x7FFFFFFF, e;
                for (e = 0; e < MAX_ENEMIES; e++) {
                    enemy_t *en = &g_en[e];
                    if (!en->kind) continue;
                    s32 d = iabs(dwrap_q(en->x, sx)) + iabs(dwrap_q(en->z, sz));
                    if (d < bd) { bd = d; tx = en->x; ty = en->y; tz = en->z; ok = 1; }
                }
            }
            if (ok) {
                s->vx = steer_v(s->vx, dwrap_q(tx, sx), 88, 1050);
                s->vz = steer_v(s->vz, dwrap_q(tz, sz), 88, 1050);
                s->vy = steer_v(s->vy, ty - sy, 68, 580);
            }
            if (!(g_tick & 1u)) spawn_part(&s->x, 0, 0, 10, 0, 9, COL_WHITE);
        } else if (k >= 6) {
            s->vy -= 14;
        }

        sx = wrap_q(sx + s->vx); sz = wrap_q(sz + s->vz); sy += s->vy;
        s->x = sx; s->y = sy; s->z = sz;
        s32 gh = th_q(sx, sz);
        if (sy <= gh) {
            s32 tx = tile_of(sx), tz = tile_of(sz);
            s->y = gh + 256;
            if (k == 6) infect_tile(tx, tz);
            else if (k == 7) {
                s32 ox, oz;
                for (oz = -1; oz <= 1; oz++) for (ox = -1; ox <= 1; ox++) infect_tile(tx + ox, tz + oz);
                explode_at(&s->x);
            } else if (k == 1 || k == 2) {
                u8 c = grid_get(tx, tz), et = c & 7u;
                if (et >= 1 && et <= 4) {
                    if (c & 8u) g_pl[k - 1u].score += 40;
                    grid_set(tx, tz, (u8)((c & 8u) | (et == 1 ? 5 : (et == 2 ? 6 : 7))));
                    explode_at(&s->x);
                }
            }
            s->kind = 0; continue;
        }

        if (k != 3 && k < 6) {
            u8 own = (k == 1 || k == 4) ? 0 : 1, dmg = (k >= 4) ? 20 : 1;
            if (g_in.mode == GMODE_2P_VS) {
                player_t *fp = &g_pl[own ^ 1u];
                if (fp->alive && near3d(&s->x, &fp->x, 16 * Q_ONE)) {
                    damage_player(own ^ 1u); s->kind = 0;
                }
            } else {
                s32 e;
                for (e = 0; e < MAX_ENEMIES; e++) {
                    enemy_t *en = &g_en[e];
                    if (en->kind && near3d(&s->x, &en->x, 18 * Q_ONE)) {
                        hit_enemy((u8)e, dmg, own); s->kind = 0; break;
                    }
                }
            }
        } else if (k == 3 || k == 7) {
            s32 p;
            for (p = 0; p < 2; p++) {
                player_t *pl = &g_pl[p];
                if (pl->alive && near3d(&s->x, &pl->x, 14 * Q_ONE)) {
                    if (pl->fuel > 40) { pl->fuel -= 40; g_sfx |= SFX_HURT; }
                    else damage_player((u8)p);
                    s->kind = 0; break;
                }
            }
        }
    }

    for (i = 0; i < MAX_PARTS; i++) {
        part_t *p = &g_pt[i];
        if (!p->life) continue;
        p->life--;
        move_xz(&p->x, p->vx, &p->z, p->vz); p->y += p->vy; p->vy -= 18;
        s32 gh = th_q(p->x, p->z);
        if (p->y < gh) { p->y = gh; p->vy = (s16)(-p->vy >> 2); }
    }
}

/* ==================== 3D Projection & Painter's Renderer ==================== */
static u8 proj(s32 rx, s32 ry, s32 rz, s16 *sx, s16 *sy, u8 *cz_out) {
    /* 20-deg downward pitch: cosp=240/256, sinp=88/256.
     * fy/fx = 75/84 matches 160x64 (2x line-doubled = 160x128) square 1:1 NTSC pixels! */
    s32 cy = (ry * 240 + rz * 88) >> 8;
    s32 cz = (rz * 240 - ry * 88) >> 8;
    if (cz < 10) { *cz_out = 0; return 0; }
    *cz_out = (cz > 255) ? 255 : (u8)cz;
    *sx = (s16)(VP_CX + (rx * 84) / cz);
    *sy = (s16)(VP_CY - (cy * 75) / cz);
    return 1;
}

static s32 g_ep[3];
static void draw_mdl(u8 mid, const s32 *pos, s16 ay, s16 ax, u8 col_ov, u8 shadow) {
    s32 dx = dwrap_q(pos[0], g_cam_x << 8) >> 8;
    s32 dz = dwrap_q(pos[2], g_cam_z << 8) >> 8;
    s32 dy = (pos[1] >> 8) - g_cam_y;
    if (dz < 12 || dz > 220 || iabs(dx) > 170) return;

    if (shadow) {
        s16 sx0, sy0; u8 sz0;
        if (proj(dx, (th_q(pos[0], pos[2]) >> 8) - g_cam_y + 1, dz, &sx0, &sy0, &sz0)) {
            s32 sr = 280 / ((s32)sz0 + 18);
            if (sr < 2) sr = 2; else if (sr > 8) sr = 8;
            s32 sry = sr >> 1;
            if (sry < 1) sry = 1;
            dl_tri((s16)(sx0 - sr), sy0, sx0, (s16)(sy0 - sry), (s16)(sx0 + sr), sy0, COL_BLACK);
            dl_tri((s16)(sx0 - sr), sy0, (s16)(sx0 + sr), sy0, sx0, (s16)(sy0 + sry), COL_BLACK);
        }
    }

    const s8 *vp = mdl_verts + (u16)mdl_voff[mid] * 3;
    const u8 *fp = mdl_faces + (u16)mdl_foff[mid] * 2;
    u8 vcnt = mdl_vcnt[mid], fcnt = mdl_fcnt[mid], i;
    s32 sy = sin256(ay), cy = cos256(ay), sx = sin256(ax), cx = cos256(ax);

    for (i = 0; i < vcnt; i++, vp += 3) {
        s32 vx = vp[0], vy = vp[1], vz = vp[2];
        if (ax) { s32 ny = (vy * cx - vz * sx) >> 8; vz = (vy * sx + vz * cx) >> 8; vy = ny; }
        if (ay) { s32 nx = (vx * cy + vz * sy) >> 8; vz = (vz * cy - vx * sy) >> 8; vx = nx; }
        proj(dx + vx, dy + vy, dz + vz, &g_ov_sx[i], &g_ov_sy[i], &g_ov_cz[i]);
    }

    for (i = 0; i < fcnt; i++, fp += 2) {
        u8 p0 = fp[0], p1 = fp[1];
        u8 a = p0 >> 4, b = p0 & 15u, c = p1 >> 4;
        if (!g_ov_cz[a] || !g_ov_cz[b] || !g_ov_cz[c]) continue;
        s16 x0 = g_ov_sx[a], y0 = g_ov_sy[a], x1 = g_ov_sx[b], y1 = g_ov_sy[b], x2 = g_ov_sx[c], y2 = g_ov_sy[c];
        if (((s32)(x1 - x0) * (s32)(y2 - y0) - (s32)(y1 - y0) * (s32)(x2 - x0)) > 0) continue;
        dl_tri(x0, y0, x1, y1, x2, y2, col_ov ? col_ov : (u8)(p1 & 15u));
    }
}

static u8 proj_world(const s32 *pos, s16 *sx, s16 *sy, u8 *cz) {
    return proj(dwrap_q(pos[0], g_cam_x << 8) >> 8, (pos[1] >> 8) - g_cam_y, dwrap_q(pos[2], g_cam_z << 8) >> 8, sx, sy, cz);
}

static void draw_dot(const s32 *pos, u8 col, u8 is_miss) {
    s16 sx, sy; u8 sz;
    if (!proj_world(pos, &sx, &sy, &sz) || sx < 0 || sx >= VP_W || sy < 0 || sy >= VP_H) return;
    if (is_miss) dl_rect_op(FB_OP_RECT, (s16)(sx - 1), (s16)(sy - 1), 3, 2, COL_CYAN);
    else         dl_rect_op(FB_OP_RECT, sx, sy, 2, 1, col);
}

static void mm_dot(const s32 *pos, u8 col) {
    dl_rect_op(FB_OP_RECT, (s16)(2 + ((tile_of(pos[0]) & GRID_MASK) >> 1)),
               (s16)(9 - ((tile_of(pos[2]) & GRID_MASK) >> 2)), 2, 1, col);
}

static void render_minimap(void) {
    if (g_band_y0 >= 12) return;
    dl_rect_op(FB_OP_RECT, 1, 1, 18, 10, COL_BASE1);
    u8 *sp = dl_alloc(16);
    s16 *q = (s16 *)(sp + 4);
    sp[0] = FB_OP_SPRITE; sp[1] = VM_DATA_SLOT; sp[2] = 0; sp[3] = 0;
    q[0] = 2; q[1] = (s16)(2 - g_band_y0); q[2] = 16; q[3] = 8; q[4] = (s16)(u16)(u32)g_mmap; q[5] = 16;

    s32 i;
    for (i = 0; i < MAX_ENEMIES; i++) {
        u8 k = g_en[i].kind;
        if (!k || k == EK_MYSTERY) continue;
        mm_dot(&g_en[i].x, (k == EK_SEEDER || k == EK_BOMBER) ? COL_CYAN : (k == EK_PEST ? COL_MAGENTA : COL_ORANGE));
    }
    for (i = 0; i < 2; i++) {
        if (g_pl[i].alive) mm_dot(&g_pl[i].x, i ? COL_YELLOW : COL_WHITE);
    }
}

static s16 g_en_dz[MAX_ENEMIES];
static s16 g_pl_dz[2];

static void draw_quad(s32 a, s32 tx, s32 tz) {
    s32 b = a + 1, c = a + 9, d = a + 8;
    if (!g_tv_cz[a] || !g_tv_cz[b] || !g_tv_cz[c] || !g_tv_cz[d]) return;
    s16 xa = g_tv_sx[a], xb = g_tv_sx[b], xc = g_tv_sx[c], xd = g_tv_sx[d];
    if ((xa < 0 && xb < 0 && xc < 0 && xd < 0) || (xa >= VP_W && xb >= VP_W && xc >= VP_W && xd >= VP_W)) return;
    s16 ya = g_tv_sy[a], yb = g_tv_sy[b], yc = g_tv_sy[c], yd = g_tv_sy[d];
    u8 col = tile_color(tx, tz);
    dl_tri(xa, ya, xb, yb, xc, yc, col);
    dl_tri(xa, ya, xc, yc, xd, yd, col);
}

static void render_scene(void) {
    static const u8 ek_mdl[10] = {
        0, MDL_SEEDER, MDL_DRONE, MDL_DRONE, MDL_BOMBER,
        MDL_FIGHTER, MDL_PEST, MDL_ATTRACTOR, MDL_MYSTERY, MDL_MINIPEST
    };
    s32 rz, rx, e, p;

    /* 1. Crisp 16-color 3-tier sky + ocean floor (zero dithering noise, ultra-RLE-friendly!) */
    u8 sky0 = (g_ttype == 2) ? COL_BLACK : COL_WATER0;
    u8 sky1 = (g_ttype == 2) ? COL_INF0  : ((g_ttype == 1) ? COL_WATER0 : COL_WATER1);
    u8 sky2 = (g_ttype == 2) ? COL_INF2  : ((g_ttype == 1) ? COL_WATER1 : COL_CYAN);
    dl_rect_op(FB_OP_RECT, 0,  0, VP_W, 12, sky0);
    dl_rect_op(FB_OP_RECT, 0, 12, VP_W, 12, sky1);
    dl_rect_op(FB_OP_RECT, 0, 24, VP_W,  7, sky2);
    dl_rect_op(FB_OP_RECT, 0, 31, VP_W, VP_H - 31, COL_WATER0);

    /* 2. Camera + 8x8 terrain projection + entity depths (computed ONCE on Band 0!) */
    if (g_band_y0 == 0) {
        u8 seat = (g_in.mode == GMODE_1P) ? 0 : (g_in.local_seat & 1u);
        player_t *cam_p = &g_pl[seat];
        s32 tx_q = cam_p->x, ty_q = cam_p->y, tz_q = cam_p->z;
        s32 tgh = th_q(tx_q, tz_q) >> 8;
        g_cam_x = tx_q >> 8;
        g_cam_z = wrap_q(tz_q - 74 * Q_ONE) >> 8;
        g_cam_y = (ty_q >> 8) + 32;
        if (g_cam_y < tgh + 42) g_cam_y = tgh + 42;

        s32 ctx = tile_of(tx_q), ctz = tile_of(tz_q);
        g_btx = ctx - 3; g_btz = ctz - 2;
        s32 sub_x = (tx_q >> 8) - ctx * TILE_SZ;
        g_sub_z = (tz_q >> 8) - ctz * TILE_SZ;

        for (rz = 0; rz < MESH_V; rz++) {
            s32 wz = (rz - 2) * TILE_SZ - g_sub_z + 74;
            u32 mrow = ((u32)(g_btz + rz) & GRID_MASK) << 5;
            for (rx = 0; rx < MESH_V; rx++) {
                s32 id = (rz << 3) | rx;
                s32 mh = (s32)(g_map[mrow | ((u32)(g_btx + rx) & GRID_MASK)] & 15u) * 6;
                proj((rx - 3) * TILE_SZ - sub_x, mh - g_cam_y, wz,
                     &g_tv_sx[id], &g_tv_sy[id], &g_tv_cz[id]);
            }
        }
        s32 cam_zq = g_cam_z << 8;
        for (e = 0; e < MAX_ENEMIES; e++) g_en_dz[e] = g_en[e].kind ? (s16)(dwrap_q(g_en[e].z, cam_zq) >> 8) : -999;
        for (p = 0; p < 2; p++) g_pl_dz[p] = g_pl[p].alive ? (s16)(dwrap_q(g_pl[p].z, cam_zq) >> 8) : -999;
    }

    /* 3. Back-to-front painter's pass */
    s32 btx = g_btx, btz = g_btz, sub_z = g_sub_z;
    for (rz = MESH_F - 1; rz >= 0; rz--) {
        s32 tz = btz + rz;
        for (rx = 0; rx < MESH_F; rx++) {
            s32 tx = btx + rx, i00 = (rz << 3) | rx;
            draw_quad(i00, tx, tz);

            if (rz >= 1 && rz <= MESH_F - 2 && rx >= 1 && rx <= MESH_F - 2) {
                u8 c = grid_get(tx, tz), et = c & 7u;
                if (et) {
                    static const u8 env_m[8] = { 0, MDL_TREE, MDL_BUSH, MDL_HOUSE, MDL_RADAR, MDL_TREE_DEAD, MDL_BUSH_DEAD, MDL_HOUSE };
                    u8 ov = (et == 7) ? COL_BASE0 : (((et == 1 || et == 2) && (c & 8u)) ? COL_INF2 : 0);
                    g_ep[0] = (tx & GRID_MASK) * TILE_SZ * Q_ONE;
                    g_ep[1] = (s32)th_tile(tx, tz) * Q_ONE;
                    g_ep[2] = (tz & GRID_MASK) * TILE_SZ * Q_ONE;
                    draw_mdl(env_m[et], g_ep, (et == 4) ? (s16)((g_tick * 3) & 255) : 0, 0, ov, 0);
                }
            }
        }

        s32 zlo = (rz - 2) * TILE_SZ - sub_z + 74, zhi = zlo + TILE_SZ;
        for (e = 0; e < MAX_ENEMIES; e++) {
            s32 dz = g_en_dz[e];
            if (dz >= zlo && dz < zhi) {
                enemy_t *en = &g_en[e];
                u8 ov = (en->kind == EK_MUTANT) ? COL_INF2 : ((en->kind == EK_FIGHTER && en->hp == 1) ? COL_ORANGE : 0);
                draw_mdl(ek_mdl[en->kind], &en->x, en->ay, en->ax, ov, 1);
                if (en->kind == EK_ATTRACTOR) {
                    player_t *tp = &g_pl[near_pl(en->x, en->z)];
                    if (tp->alive && near3d(&en->x, &tp->x, 100 * Q_ONE)) {
                        s16 x0, y0, x1, y1; u8 z0, z1;
                        if (proj_world(&en->x, &x0, &y0, &z0) && proj_world(&tp->x, &x1, &y1, &z1)) {
                            dl_rect_op(FB_OP_LINE, x0, y0, x1, y1, (g_tick & 1u) ? COL_WHITE : COL_CYAN);
                        }
                    }
                }
            }
        }
        for (p = 0; p < 2; p++) {
            s32 dz = g_pl_dz[p];
            if (dz >= zlo && dz < zhi) {
                player_t *pl = &g_pl[p];
                if (pl->invuln_t > 0 && pl->invuln_t < 22 && pl->lives < 3 && (g_tick & 2u)) continue;
                draw_mdl(MDL_PLAYER, &pl->x, pl->ay, pl->ax, p ? COL_YELLOW : 0, 1);
            }
        }
    }

    /* 4. Shots & Particles */
    for (e = 0; e < MAX_SHOTS; e++) {
        shot_t *sh = &g_sh[e];
        if (sh->kind) draw_dot(&sh->x, sh->color, (sh->kind == 4 || sh->kind == 5) ? 1 : 0);
    }
    for (e = 0; e < MAX_PARTS; e++) {
        part_t *pt = &g_pt[e];
        if (pt->life) draw_dot(&pt->x, pt->color, 0);
    }

    render_minimap();
    dl_flush();
}

int main(void) {
    u8 inited = 0;
    for (;;) {
        g_band_y0 = (s16)g_in.flags;
        u8 bh_rows = (u8)(g_in.local_seat >> 2);
        g_band_h = bh_rows ? (s16)(bh_rows << 2) : VP_H;
        if (g_band_y0 == 0) {
            if (!inited || g_in.cmd == 1) {
                reset_game();
                inited = 1;
            }
            g_sfx = 0; g_tick++;
            if (g_state == GSTATE_PLAY) {
                update_player(0, g_in.p1_in);
                if (g_in.mode != GMODE_1P) update_player(1, g_in.p2_in);
                update_enemies(); update_shots_parts();
            } else if (g_state == GSTATE_WAVE_CLEAR) {
                if (g_state_timer) g_state_timer--;
                else if (g_wave >= 10) { g_state = GSTATE_VICTORY; g_state_timer = 180; }
                else {
                    g_wave++;
                    if (g_wave == 3) g_grav = 1;
                    if (g_wave == 5 || g_wave == 7) { g_ttype++; g_grav = (g_wave == 7) ? 2 : 1; init_world(); }
                    reset_player(0);
                    if (g_in.mode == GMODE_2P_COOP) reset_player(1);
                    setup_wave(g_wave);
                    g_state = GSTATE_PLAY;
                }
            } else if (g_state_timer) {
                g_state_timer--;
            }
        }

        render_scene();

        if (g_band_y0 == 0) {
            u8 seat = (g_in.mode == GMODE_1P) ? 0 : (g_in.local_seat & 1u);
            player_t *ps = &g_pl[seat], *po = &g_pl[seat ^ 1u];
            g_out.score = ps->score; g_out.p2_score = po->score;
            g_out.wave = g_wave; g_out.lives = ps->lives; g_out.missiles = ps->missiles;
            g_out.fuel = (u8)(ps->fuel >> 1);
            s32 alt = ps->y >> 8;
            g_out.altitude = (u8)(alt > 255 ? 255 : alt);
            g_out.infected_pct = (u8)((g_infected * 100u) / (g_infectable ? g_infectable : 1u));
            g_out.enemies_left = (g_wtotal > g_kills) ? (u8)(g_wtotal - g_kills) : 0;
            g_out.sfx_mask = g_sfx; g_out.p2_lives = po->lives; g_out.p2_fuel = (u8)(po->fuel >> 1);
            g_out.game_state = g_state; g_out.gravity_lvl = (u8)(g_grav + 1); g_out.tick_cnt = g_tick;
        }

        __yield();
    }
    return 0;
}
