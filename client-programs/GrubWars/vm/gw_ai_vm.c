/*
 * gw_ai_vm.c - GrubWars 160 MHz ESP8266 Coprocessor VM Engine (compiled by vmcc).
 *
 * Maintains the exact 320x160 1-bit destructible terrain bitmap (6,400 bytes)
 * inside VM_DATA and runs multi-weapon wind+gravity ballistic AI trajectory
 * search directly on the ESP8266 with zero AVR CPU stall.
 */
#include "vmcc.h"

#define WORLD_W       432
#define WORLD_H       240
#define VM_MASK_W     216
#define VM_MASK_H     120
#define MASK_STRIDE   27
#define MASK_BYTES    3240
#define MAX_GRUBS     8

/* VM command opcodes written into req.cmd */
#define VM_CMD_CLEAR_MASK    1
#define VM_CMD_CARVE_CIRCLE  2
#define VM_CMD_FILL_RECT     3
#define VM_CMD_LOAD_ROW      4
#define VM_CMD_AI_THINK      5

/* Weapon IDs matching gw_weapons.h */
#define WPN_THUMPER      0   /* Bazooka */
#define WPN_SEEKER       1   /* Homing Missile */
#define WPN_PINECONE     2   /* Grenade */
#define WPN_SHRAPNEL     3   /* Cluster Bomb */
#define WPN_MELON        4   /* Banana Bomb */
#define WPN_BUCK         5   /* Shotgun */
#define WPN_RIPPER       6   /* Uzi */
#define WPN_UPPERCUT     7   /* Fire Punch */
#define WPN_REDSTICK     8   /* Dynamite */
#define WPN_SNAPDISC     9   /* Mine */
#define WPN_SKYCARPET    10  /* Airstrike */
#define WPN_FLAMEBORE    11  /* Blowtorch */
#define WPN_STEELPLANK   12  /* Girder */
#define WPN_GRAPPLE      13  /* Ninja Rope */
#define WPN_PUFFPACK     14  /* Jetpack */
#define WPN_SACREDBELL   15  /* Holy Hand Grenade */

/* Compact packed mailbox structs (all fields explicitly sized, aligned) */
struct VmGrub {
    short x;
    short y;
    unsigned char hp;
    unsigned char team;
    unsigned char alive;
    unsigned char pad;
};

struct VmReq {
    unsigned char cmd;
    unsigned char p0;         /* actor index / y_row / radius */
    unsigned char p1;         /* difficulty / w / mode */
    unsigned char p2;         /* water_y / h */
    short x;                  /* cx / x0 / wind */
    short y;                  /* cy / y0 / seed */
    unsigned short ammo_mask; /* bit i = weapon i has ammo */
    unsigned short rng_seed;
    struct VmGrub grubs[MAX_GRUBS]; /* 64 bytes */
    unsigned char row_bits[MASK_STRIDE]; /* 40 bytes for VM_CMD_LOAD_ROW */
};

struct VmResp {
    unsigned char done;
    unsigned char weapon;
    signed char   aim_deg;    /* -75..+75 elevation (+ is up) */
    unsigned char power;      /* 20..100 */
    unsigned char fuse;       /* 1..5 sec */
    signed char   facing;     /* -1 or +1 */
    signed char   move_dir;   /* -1, 0, +1 */
    unsigned char move_steps; /* 0..24 px */
    short target_x;
    short target_y;
    short score;
    unsigned short ok_magic;
};

/* Compact 16-entry cos/sin LUT placed FIRST so PROGMEM init blob is only ~36 bytes! */
static const short k_cos90[16] = {
    256, 255, 250, 243, 234, 222, 207, 190,
    171, 150, 128, 104,  79,  53,  27,   0
};

/* Globals placed in VM_DATA slot (visible to AVR via VM_STEP in/out offsets) */
struct VmReq  g_req;
struct VmResp g_resp;
unsigned char g_mask[MASK_BYTES];

static int mask_get(int x, int y) {
    int mx, my;
    if (x < 0 || x >= WORLD_W || y < 0 || y >= WORLD_H) return 0;
    mx = x >> 1;
    my = y >> 1;
    return (g_mask[my * MASK_STRIDE + (mx >> 3)] >> (mx & 7)) & 1;
}

static void mask_set_m(int mx, int my, int solid) {
    int idx;
    unsigned char bit;
    if (mx < 0 || mx >= VM_MASK_W || my < 0 || my >= VM_MASK_H) return;
    idx = my * MASK_STRIDE + (mx >> 3);
    bit = (unsigned char)(1 << (mx & 7));
    if (solid) g_mask[idx] |= bit;
    else       g_mask[idx] &= (unsigned char)(~bit);
}

static void cmd_carve_circle(int cx, int cy, int r) {
    int mcx = cx >> 1;
    int mcy = cy >> 1;
    int mr = (r + 1) >> 1;
    int r2 = mr * mr;
    int dy, dx;
    for (dy = -mr; dy <= mr; dy++) {
        int py = mcy + dy;
        if (py < 0 || py >= VM_MASK_H) continue;
        for (dx = -mr; dx <= mr; dx++) {
            if (dx * dx + dy * dy <= r2) {
                mask_set_m(mcx + dx, py, 0);
            }
        }
    }
}

static void cmd_fill_rect(int x0, int y0, int w, int h) {
    int mx0 = x0 >> 1, my0 = y0 >> 1;
    int mx1 = (x0 + w + 1) >> 1, my1 = (y0 + h + 1) >> 1;
    int x, y;
    for (y = my0; y < my1; y++) {
        if (y < 0 || y >= VM_MASK_H) continue;
        for (x = mx0; x < mx1; x++) {
            mask_set_m(x, y, 1);
        }
    }
}

static int iabs(int v) { return v < 0 ? -v : v; }

/* Fast angle cos/sin in Q8 (-90..+90 deg) */
static int fast_cos(int deg) {
    int a = iabs(deg);
    int idx;
    if (a > 90) a = 90;
    idx = (a + 3) / 6;
    if (idx > 15) idx = 15;
    return k_cos90[idx];
}

static int fast_sin(int deg) {
    int a = iabs(deg);
    int idx, v;
    if (a > 90) a = 90;
    idx = (90 - a + 3) / 6;
    if (idx > 15) idx = 15;
    v = k_cos90[idx];
    return deg < 0 ? -v : v;
}

static int ray_hit_test(int x0, int y0, int x1, int y1) {
    int dx = x1 - x0;
    int dy = y1 - y0;
    int steps = iabs(dx) > iabs(dy) ? iabs(dx) : iabs(dy);
    int i;
    if (steps < 2) return 1;
    for (i = 4; i < steps - 3; i += 2) {
        int px = x0 + (dx * i) / steps;
        int py = y0 + (dy * i) / steps;
        if (mask_get(px, py)) return 0;
    }
    return 1;
}

static int sky_clear_above(int x, int y) {
    int py;
    for (py = y - 6; py >= 2; py -= 3) {
        if (mask_get(x, py)) return 0;
    }
    return 1;
}

/* Score an explosion at (ix, iy) with blast radius rad */
static int score_impact(int ix, int iy, int rad, int actor_idx, int my_team, int water_y) {
    int i;
    int total = 0;
    int r2 = (rad + 8) * (rad + 8);
    for (i = 0; i < MAX_GRUBS; i++) {
        int dx, dy, d2, dmg;
        if (!g_req.grubs[i].alive) continue;
        dx = g_req.grubs[i].x - ix;
        dy = (g_req.grubs[i].y - 4) - iy;
        d2 = dx * dx + dy * dy;
        if (d2 > r2) continue;
        dmg = (rad + 8) - ((d2 * (rad + 8)) / (r2 + 1));
        if (dmg < 4) dmg = 4;
        if (g_req.grubs[i].team != my_team) {
            total += dmg * 4;
            if (dmg * 2 >= (int)g_req.grubs[i].hp) total += 60; /* kill bonus */
            if (g_req.grubs[i].y > water_y - 26) total += 35;   /* drown knockoff */
        } else {
            /* Strongly avoid friendly fire and self-damage */
            total -= (i == actor_idx) ? (dmg * 9 + 50) : (dmg * 7 + 30);
        }
    }
    return total;
}

/* Simulate one ballistic shot in Q8 fixed-point matching AVR physics:
 *   gravity = +9 Q8/tick, wind = wind_val (Q8/tick when wind_scale=1) */
static int sim_ballistic(int sx, int sy, int facing, int deg, int power,
                         int wind, int use_wind, int bounce, int max_ticks,
                         int *out_x, int *out_y) {
    int x = sx << 8;
    int y = (sy - 6) << 8;
    /* Launch speed: power 20..100 -> 2.0..6.5 px/tick (512..1664 Q8) */
    int spd = 256 + power * 14;
    int vx = ((spd * fast_cos(deg)) >> 8) * facing;
    int vy = -((spd * fast_sin(deg)) >> 8);
    int t;
    int px = sx, py = sy - 6;

    for (t = 0; t < max_ticks; t++) {
        int nx, ny, hitx = 0, hity = 0;
        if (use_wind && ((t & 3) == 0)) vx += wind;
        vy += 9; /* gravity */
        nx = (x + vx) >> 8;
        ny = (y + vy) >> 8;
        if (nx < 2 || nx >= WORLD_W - 2 || ny >= WORLD_H - 2) {
            *out_x = nx; *out_y = ny;
            return 0;
        }
        if (t >= 3 && ny >= 0 && mask_get(nx, ny)) {
            if (!bounce) {
                *out_x = nx; *out_y = ny;
                return 1;
            }
            if (mask_get(nx, py)) hitx = 1;
            if (mask_get(px, ny)) hity = 1;
            if (hitx) vx = -(vx * 6) / 10;
            if (hity || !hitx) vy = -(vy * 5) / 10;
            continue;
        }
        x += vx;
        y += vy;
        px = nx;
        py = ny;
    }
    *out_x = px;
    *out_y = py;
    return bounce ? 1 : 0;
}

static unsigned int next_rng(unsigned int *s) {
    unsigned int x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x5A3Cu;
    return *s;
}

static void cmd_ai_think(void) {
    int ai = (int)g_req.p0;
    int diff = (int)g_req.p1;
    int water_y = (int)g_req.p2;
    int wind = (int)g_req.x;
    unsigned short ammo = g_req.ammo_mask;
    unsigned int rng = (unsigned int)g_req.rng_seed + 1337u;
    int ax, ay, my_team;
    int best_score = -9999;
    int best_wpn = WPN_THUMPER;
    int best_deg = 42;
    int best_pow = 65;
    int best_fuse = 3;
    int best_face = 1;
    int best_tx = 216, best_ty = 120;
    int best_move_dir = 0, best_move_steps = 0;
    int i, deg, pwr, f;

    if (ai < 0 || ai >= MAX_GRUBS) ai = 0;
    ax = g_req.grubs[ai].x;
    ay = g_req.grubs[ai].y;
    my_team = g_req.grubs[ai].team;

    /* 1. Find primary enemy target for fallback / melee / direct fire */
    int near_enemy = -1;
    int near_d2 = 999999;
    for (i = 0; i < MAX_GRUBS; i++) {
        int dx, dy, d2;
        if (!g_req.grubs[i].alive || g_req.grubs[i].team == my_team) continue;
        dx = g_req.grubs[i].x - ax;
        dy = g_req.grubs[i].y - ay;
        d2 = dx * dx + dy * dy;
        if (d2 < near_d2) { near_d2 = d2; near_enemy = i; }
    }

    if (near_enemy >= 0) {
        int ex = g_req.grubs[near_enemy].x;
        int ey = g_req.grubs[near_enemy].y;
        best_face = (ex >= ax) ? 1 : -1;
        best_tx = ex;
        best_ty = ey;

        /* Close-range Uppercut Blast! */
        if ((ammo & (1 << WPN_UPPERCUT)) && iabs(ex - ax) <= 16 && iabs(ey - ay) <= 14) {
            best_score = 185;
            best_wpn = WPN_UPPERCUT;
            best_deg = 0;
            best_pow = 100;
        }

        /* Close-range Red Stick (Dynamite) if enemy very close & we have HP */
        if ((ammo & (1 << WPN_REDSTICK)) && iabs(ex - ax) <= 22 && iabs(ey - ay) <= 12 &&
            g_req.grubs[ai].hp > 45 && best_score < 160) {
            best_score = 160;
            best_wpn = WPN_REDSTICK;
            best_fuse = 4;
            best_move_dir = -best_face;
            best_move_steps = 18;
        }

        /* Direct line-of-sight Double Buck / Rattle Ripper */
        if (iabs(ex - ax) <= 95 && ray_hit_test(ax, ay - 5, ex, ey - 5)) {
            int dx = iabs(ex - ax);
            int dy = (ay - ey); /* + is enemy above */
            int aim = 0;
            if (dx > 0) {
                aim = (dy * 45) / dx;
                if (aim > 66) aim = 66;
                if (aim < -66) aim = -66;
            }
            if ((ammo & (1 << WPN_BUCK)) && best_score < 150) {
                best_score = 150;
                best_wpn = WPN_BUCK;
                best_deg = aim;
                best_pow = 100;
            } else if ((ammo & (1 << WPN_RIPPER)) && best_score < 142) {
                best_score = 142;
                best_wpn = WPN_RIPPER;
                best_deg = aim;
                best_pow = 100;
            }
        }

        /* Open-sky Sky Carpet (Airstrike) check */
        if ((ammo & (1 << WPN_SKYCARPET)) && sky_clear_above(ex, ey)) {
            int sc = score_impact(ex, ey, 22, ai, my_team, water_y);
            if (sc > best_score) {
                best_score = sc;
                best_wpn = WPN_SKYCARPET;
                best_tx = ex;
                best_ty = ey;
                best_deg = 45;
                best_pow = 80;
            }
        }
    }

    /* 2. Full wind-compensated ballistic trajectory sweep (Thumper Tube & Pinecone Pop) */
    for (f = -1; f <= 1; f += 2) {
        /* Only sweep facing direction where at least one enemy exists */
        int has_foe_dir = 0;
        for (i = 0; i < MAX_GRUBS; i++) {
            if (!g_req.grubs[i].alive || g_req.grubs[i].team == my_team) continue;
            if ((f > 0 && g_req.grubs[i].x >= ax - 16) ||
                (f < 0 && g_req.grubs[i].x <= ax + 16)) has_foe_dir = 1;
        }
        if (!has_foe_dir) continue;

        for (deg = 0; deg <= 64; deg += 16) {
            for (pwr = 34; pwr <= 94; pwr += 20) {
                int ix, iy, sc;
                /* Wind-affected rocket (Thumper Tube) */
                if (sim_ballistic(ax, ay, f, deg, pwr, wind, 1, 0, 96, &ix, &iy)) {
                    sc = score_impact(ix, iy, 16, ai, my_team, water_y);
                    if (sc > best_score) {
                        best_score = sc;
                        best_wpn = WPN_THUMPER;
                        best_deg = deg;
                        best_pow = pwr;
                        best_face = f;
                        best_tx = ix;
                        best_ty = iy;
                    }
                }
                /* Bouncing grenade (Pinecone Pop / Shrapnel Pod / Sacred Bell) */
                if (deg >= 16 && (ammo & ((1 << WPN_PINECONE) | (1 << WPN_SHRAPNEL) | (1 << WPN_SACREDBELL)))) {
                    if (sim_ballistic(ax, ay, f, deg, pwr, 0, 0, 1, 56, &ix, &iy)) {
                        sc = score_impact(ix, iy, 18, ai, my_team, water_y);
                        if (sc > best_score) {
                            best_score = sc;
                            if ((ammo & (1 << WPN_SACREDBELL)) && sc >= 140)      best_wpn = WPN_SACREDBELL;
                            else if ((ammo & (1 << WPN_SHRAPNEL)) && sc >= 100)   best_wpn = WPN_SHRAPNEL;
                            else                                                   best_wpn = WPN_PINECONE;
                            best_deg = deg;
                            best_pow = pwr;
                            best_fuse = 3;
                            best_face = f;
                            best_tx = ix;
                            best_ty = iy;
                        }
                    }
                }
            }
        }
    }

    /* 3. If ballistic shot is blocked, try Seeker Dart (Homing) or walk slightly */
    if (best_score < 30 && near_enemy >= 0) {
        if (ammo & (1 << WPN_SEEKER)) {
            best_wpn = WPN_SEEKER;
            best_deg = 66;
            best_pow = 75;
            best_tx = g_req.grubs[near_enemy].x;
            best_ty = g_req.grubs[near_enemy].y;
            best_face = (best_tx >= ax) ? 1 : -1;
            best_score = 70;
        } else {
            best_move_dir = best_face;
            best_move_steps = 14;
        }
    }

    /* 4. Difficulty calibration: Recruit has moderate aim jitter, Veteran light, Ace surgical */
    if (diff == 0) {
        int j1 = (int)(next_rng(&rng) % 19u) - 9;
        int j2 = (int)(next_rng(&rng) % 21u) - 10;
        best_deg += j1;
        best_pow += j2;
    } else if (diff == 1) {
        int j1 = (int)(next_rng(&rng) % 9u) - 4;
        int j2 = (int)(next_rng(&rng) % 11u) - 5;
        best_deg += j1;
        best_pow += j2;
    }
    if (best_deg > 75) best_deg = 75;
    if (best_deg < -75) best_deg = -75;
    if (best_pow > 100) best_pow = 100;
    if (best_pow < 20) best_pow = 20;

    g_resp.weapon = (unsigned char)best_wpn;
    g_resp.aim_deg = (signed char)best_deg;
    g_resp.power = (unsigned char)best_pow;
    g_resp.fuse = (unsigned char)best_fuse;
    g_resp.facing = (signed char)best_face;
    g_resp.move_dir = (signed char)best_move_dir;
    g_resp.move_steps = (unsigned char)best_move_steps;
    g_resp.target_x = (short)best_tx;
    g_resp.target_y = (short)best_ty;
    g_resp.score = (short)best_score;
}

int main(void) {
    for (;;) {
        g_resp.done = 0;
        g_resp.ok_magic = 0x6757u;
        if (g_req.cmd == VM_CMD_CLEAR_MASK) {
            memset(g_mask, 0, MASK_BYTES);
        } else if (g_req.cmd == VM_CMD_CARVE_CIRCLE) {
            cmd_carve_circle((int)g_req.x, (int)g_req.y, (int)g_req.p0);
        } else if (g_req.cmd == VM_CMD_FILL_RECT) {
            cmd_fill_rect((int)g_req.x, (int)g_req.y, (int)g_req.p1, (int)g_req.p2);
        } else if (g_req.cmd == VM_CMD_LOAD_ROW) {
            int row = (int)g_req.p0;
            if (row >= 0 && row < VM_MASK_H) {
                memcpy(&g_mask[row * MASK_STRIDE], g_req.row_bits, MASK_STRIDE);
            }
        } else if (g_req.cmd == VM_CMD_AI_THINK) {
            cmd_ai_think();
        }
        g_resp.done = 1;
        __yield();
    }
    return 0;
}
