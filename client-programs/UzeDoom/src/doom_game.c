/*
 * doom_game.c - Deterministic ATmega644 Doom gameplay (BSP sector height, wall-slide
 *               collision, live doors & lifts, 32 pickups, 5 weapons, 3 smart bots,
 *               projectiles, walk-bob, muzzle/damage/pickup flashes) + ESP8266 Portal 3D!
 */
#include "doom_game.h"
#include "doom_map_types.h"
#include "doom_assets_data.h"
#include "sd_pack.h"
#include "spiram.h"
#include "coproc_link.h"
#include "doom_audio.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif

/* ==================== Fixed-Point Trig (matching uzenet_coproc.c) ==================== */
/* Quarter-wave sine [0..64] scaled to 0..256 (Q8) */
static const uint16_t SIN_Q8[65] PROGMEM = {
      0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
     98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256,
    256
};

static int16_t sin_q8(uint16_t yaw) {
    uint8_t idx = (uint8_t)(yaw >> 8); /* 0..255 */
    uint8_t q = idx >> 6;
    uint8_t a = idx & 63u;
    int16_t v;
    if (q == 0u)      v = (int16_t)pgm_read_word(&SIN_Q8[a]);
    else if (q == 1u) v = (int16_t)pgm_read_word(&SIN_Q8[64u - a]);
    else if (q == 2u) v = -(int16_t)pgm_read_word(&SIN_Q8[a]);
    else              v = -(int16_t)pgm_read_word(&SIN_Q8[64u - a]);
    return v;
}

static inline int16_t cos_q8(uint16_t yaw) {
    return sin_q8((uint16_t)(yaw + 16384u));
}

static inline int16_t abs16(int16_t v) { return (v < 0) ? (int16_t)(-v) : v; }

static uint16_t dist_approx(int16_t dx, int16_t dy) {
    uint16_t ax = (uint16_t)abs16(dx);
    uint16_t ay = (uint16_t)abs16(dy);
    return (ax > ay) ? (uint16_t)(ax + (ay >> 1)) : (uint16_t)(ay + (ax >> 1));
}

/* ==================== Game State ==================== */
#define MAX_BOTS       3u
#define MAX_PROJS      6u
#define MAX_PARTICLES  18u
#define PLAYER_EYE_Z   20    /* half-Doom units (40 Doom units) */
#define PLAYER_RADIUS  8     /* half-Doom units (16 Doom units) */
#define MAX_STEP_UP    16    /* half-Doom units (32 Doom units; absorbs 8-unit map quantization e.g. E1M1 water!) */

typedef struct {
    int32_t  x_q4, y_q4;   /* world half-Doom units in Q4 */
    int16_t  z;            /* feet Z in half-Doom units */
    uint16_t yaw;          /* 0..65535 CCW, 0 = +X East */
    int8_t   pitch_px;     /* -20..+20 Y-shear */
    uint8_t  health;
    uint8_t  armor;
    uint8_t  weapon;       /* 0=pistol, 1=shotgun, 2=chaingun, 3=rocket, 4=plasma, 5=railgun */
    uint8_t  weapon_mask;
    uint16_t ammo[4];      /* 0=bullets, 1=shells, 2=rockets, 3=cells */
    uint8_t  fire_cd;
    uint8_t  muzzle_t;
    uint8_t  anim_t;
    uint8_t  anim_max;
    uint8_t  reload_sfx;
    uint8_t  hurt_t;
    uint8_t  pickup_t;
    uint8_t  hurt_floor_t;
    uint8_t  bob_phase;
    uint8_t  bob_amp;
    uint8_t  frags;
    uint8_t  respawn_t;
} PlayerState;

typedef struct {
    int16_t  x, y, z;
    uint16_t yaw;
    uint8_t  health;
    uint8_t  state_t;
    uint8_t  fire_t;
    uint8_t  hurt_t;
    uint8_t  respawn_t;
    uint8_t  ai_dir;
    uint8_t  ai_timer;
} BotState;

typedef struct {
    uint8_t  active;
    uint8_t  kind;         /* 0=rocket, 1=plasma, 2=bot_shot */
    uint8_t  owner;        /* 0=player, 1..3=bot */
    int32_t  x_q4, y_q4;
    int16_t  z;
    int16_t  vx_q4, vy_q4;
    uint8_t  ttl;
} ProjState;

typedef struct {
    uint8_t  ttl;          /* 0 = inactive */
    uint8_t  kind;         /* 0=spark->puff, 1=smoke puff, 2=blood, 3=rail orb, 4=gib chunk */
    int16_t  x_q2, y_q2;   /* world half-Doom units in Q2 (±8191 world range!) */
    int16_t  z_q2;
    int8_t   vx_q2, vy_q2, vz_q2;
} ParticleState;

typedef struct {
    uint8_t  state;        /* 0=closed, 1=opening, 2=open_wait, 3=closing */
    int16_t  cur_z_q2;     /* current ceil_z in Q2 of int8 sector units */
    uint16_t wait_t;
} DoorState;

typedef struct {
    uint8_t  state;        /* 0=top, 1=lowering, 2=bot_wait, 3=raising, 4=stay_bottom */
    int16_t  cur_z_q2;     /* current floor_z in Q2 of int8 sector units */
    uint16_t wait_t;
} LiftState;

static UzMapHeader   g_map;
static PlayerState   g_pl;
static BotState      g_bots[MAX_BOTS];
static ProjState     g_projs[MAX_PROJS];
static ParticleState g_parts[MAX_PARTICLES];
static DoorState     g_doors[UZ_MAX_DOORS];
static LiftState     g_lifts[UZ_MAX_LIFTS];
static uint8_t       g_pickup_cd[UZ_MAX_PICKUPS]; /* in 8-tick units */

typedef struct {
    uint8_t sec;
    int8_t  fl, cl;
    uint8_t hurt;
} SecCacheEntry;
static SecCacheEntry g_sec_cache[4];
static uint8_t       g_sec_cache_next = 0u;

static void sec_cache_invalidate(void) {
    for (uint8_t i = 0; i < 4u; i++) g_sec_cache[i].sec = 0xFFu;
}

static void map_read_sec(uint8_t sec, int8_t *out_fl, int8_t *out_cl, uint8_t *out_hurt) {
    if (sec >= g_map.sector_count) sec = 0u;
    for (uint8_t i = 0; i < 4u; i++) {
        if (g_sec_cache[i].sec == sec) {
            if (out_fl)   *out_fl   = g_sec_cache[i].fl;
            if (out_cl)   *out_cl   = g_sec_cache[i].cl;
            if (out_hurt) *out_hurt = g_sec_cache[i].hurt;
            return;
        }
    }
    UzSec4 s;
    uint8_t h = 0u;
    spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_sectors + (uint32_t)sec * sizeof(UzSec4),
                      (uint8_t *)&s, sizeof(s));
    spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_sec_hurt + sec, &h, 1u);
    uint8_t slot = g_sec_cache_next++ & 3u;
    g_sec_cache[slot].sec  = sec;
    g_sec_cache[slot].fl   = s.floor_z;
    g_sec_cache[slot].cl   = s.ceil_z;
    g_sec_cache[slot].hurt = h;
    if (out_fl)   *out_fl   = s.floor_z;
    if (out_cl)   *out_cl   = s.ceil_z;
    if (out_hurt) *out_hurt = h;
}

static uint8_t     g_render_mode = 0;  /* 0=TEX, 1=TEX+OUTLINE, 2=SOLID+OUTLINE */
static uint8_t     g_uploaded_weapon = 0xFFu;
static uint8_t     g_uploaded_wframe = 0xFFu;
static uint8_t     g_weapon_single_frame = 0u;
static uint8_t     g_has_wall_tex   = 1u;
static uint8_t     g_has_sprite_tex = 1u;
static uint8_t     g_has_flats_tex  = 1u;
static uint8_t     g_has_sky_tex    = 1u;
static uint8_t     g_fail_step      = 0u;

uint8_t doom_game_last_fail_step(void) { return g_fail_step; }
static uint8_t     g_top_dirty = 1;
static uint8_t     g_bar_dirty = 1;
static uint8_t     g_last_fps = 0;
static uint16_t    g_tick_cnt = 0;
static uint16_t    g_rng = 0x1337u;
static char        g_toast[24];
static uint8_t     g_toast_t = 0;

static uint16_t rng_next(void) {
    g_rng ^= (uint16_t)(g_rng << 7);
    g_rng ^= (uint16_t)(g_rng >> 9);
    g_rng ^= (uint16_t)(g_rng << 8);
    return g_rng;
}

static void set_toast_P(const char *ps) {
    uint8_t i = 0;
    char c;
    while (i < 23u && (c = (char)pgm_read_byte(ps++)) != '\0') {
        g_toast[i++] = c;
    }
    g_toast[i] = '\0';
    g_toast_t = 90u;
    g_top_dirty = 1;
}

static uint8_t weapon_ammo_idx(uint8_t w) {
    if (w == 2u || w == 3u) return 1u; /* Shotgun & Super Shotgun -> Shells */
    if (w == 5u) return 2u;            /* Rocket Launcher -> Rockets */
    if (w == 6u || w == 7u) return 3u; /* Plasma & Railgun -> Cells */
    return 0u;                         /* Pistol & Chaingun -> Bullets (Knife = infinite) */
}

/* ==================== BSP Sector Lookup & Collision (SPI RAM Backed) ==================== */
static uint8_t point_in_sector(int16_t x, int16_t y) {
    uint16_t nid = g_map.bsp_root;
    for (uint8_t step = 0; step < 32u; step++) {
        if (nid & COPROC_PNODE9_LEAF) {
            uint16_t lidx = (uint16_t)(nid & 0x07FFu);
            if (lidx >= g_map.leaf_count) return 0u;
            uint8_t sec = 0u;
            spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_leaf_sec + lidx, &sec, 1u);
            return sec;
        }
        if (nid >= g_map.node_count) return 0u;
        UzNode9 nd;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_nodes + (uint32_t)nid * sizeof(UzNode9),
                          (uint8_t *)&nd, sizeof(nd));
        int32_t cross = (int32_t)nd.dy * ((int32_t)x - nd.x) - (int32_t)nd.dx * ((int32_t)y - nd.y);
        if (cross > 0) {
            nid = (uint16_t)(nd.c0_lo | ((uint16_t)(nd.c_hi & 0x0Fu) << 8));
        } else {
            nid = (uint16_t)(nd.c1_lo | ((uint16_t)(nd.c_hi >> 4) << 8));
        }
    }
    return 0u;
}

static int16_t sec_floor_world(uint8_t sec) {
    int8_t fl = 0;
    map_read_sec(sec, &fl, 0, 0);
    return (int16_t)((int16_t)fl << g_map.z_shift);
}

static uint8_t door_is_passable(uint8_t d) {
    if (d >= g_map.door_count) return 1u;
    UzDoorDef dd;
    spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_doors + (uint32_t)d * sizeof(UzDoorDef),
                      (uint8_t *)&dd, sizeof(dd));
    int8_t cz = (int8_t)(g_doors[d].cur_z_q2 >> 2);
    return ((int16_t)(cz - dd.floor_z) >= 6) ? 1u : 0u; /* >= 24 half-Doom = 48 Doom units clearance */
}

static uint8_t edge_is_passable(uint8_t tag, int16_t cur_z, uint8_t is_ray) {
    if (tag == 0xFFu) return 0u;
    if (tag & 0x80u) {
        uint8_t l = (uint8_t)(tag & 0x7Fu);
        if (l >= g_map.lift_count) return 1u;
        UzLiftDef ld;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_lifts + (uint32_t)l * sizeof(UzLiftDef),
                          (uint8_t *)&ld, sizeof(ld));
        int8_t fl = (int8_t)(g_lifts[l].cur_z_q2 >> 2);
        int8_t cl = 0;
        map_read_sec(ld.sector, 0, &cl, 0);
        int16_t fz = (int16_t)((int16_t)fl << g_map.z_shift);
        int16_t cz = (int16_t)((int16_t)cl << g_map.z_shift);
        if (cz - fz < (is_ray ? 14 : 22)) return 0u;
        return (is_ray || fz <= cur_z + MAX_STEP_UP) ? 1u : 0u;
    }
    return door_is_passable(tag);
}

/* Division-free distance^2 from point (px,py) to segment (x0,y0)-(x1,y1) < r^2 */
static uint8_t point_hits_seg(int16_t px, int16_t py,
                              int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                              int16_t r) {
    int16_t minx = (x0 < x1 ? x0 : x1) - r;
    int16_t maxx = (x0 > x1 ? x0 : x1) + r;
    if (px < minx || px > maxx) return 0u;
    int16_t miny = (y0 < y1 ? y0 : y1) - r;
    int16_t maxy = (y0 > y1 ? y0 : y1) + r;
    if (py < miny || py > maxy) return 0u;

    int32_t vx = (int32_t)x1 - x0;
    int32_t vy = (int32_t)y1 - y0;
    int32_t wx = (int32_t)px - x0;
    int32_t wy = (int32_t)py - y0;
    int32_t len2 = vx * vx + vy * vy;
    int32_t c1 = wx * vx + wy * vy;
    int32_t r2 = (int32_t)r * r;
    if (c1 <= 0 || len2 == 0) {
        return (wx * wx + wy * wy < r2) ? 1u : 0u;
    }
    if (c1 >= len2) {
        int32_t dx = (int32_t)px - x1;
        int32_t dy = (int32_t)py - y1;
        return (dx * dx + dy * dy < r2) ? 1u : 0u;
    }
    /* Perpendicular distance^2 = (wx*vy - wy*vx)^2 / len2 < r^2  (zero division!) */
    int32_t cross = wx * vy - wy * vx;
    if (cross < 0) cross = -cross;
    /* Downshift when large to avoid 32-bit overflow in cross*cross */
    while (cross > 32767L || len2 > 65535L) {
        cross >>= 1;
        len2  >>= 2;
        if (len2 == 0) return 1u;
    }
    return (cross * cross < r2 * len2) ? 1u : 0u;
}

static uint8_t can_stand_at(int16_t x, int16_t y, int16_t cur_z, int16_t r) {
    uint8_t sec = point_in_sector(x, y);
    int8_t fl = 0, cl = 0;
    map_read_sec(sec, &fl, &cl, 0);
    int16_t fz = (int16_t)((int16_t)fl << g_map.z_shift);
    int16_t cz = (int16_t)((int16_t)cl << g_map.z_shift);
    if (fz > cur_z + MAX_STEP_UP) return 0u;
    if (cz - fz < 22) return 0u;

    int16_t xlo = (int16_t)(x - r);
    int16_t xhi = (int16_t)(x + r);
    int16_t ylo = (int16_t)(y - r);
    int16_t yhi = (int16_t)(y + r);

    /* Stream self-contained 9-byte collision edges in 32-edge (288 B) SPI RAM bursts */
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.off_col_edges;
    for (uint16_t i = 0; i < g_map.col_edge_count; i += 64u) {
        uint8_t cnt = (uint8_t)((g_map.col_edge_count - i > 64u) ? 64u : (g_map.col_edge_count - i));
        spiram_read_block(base + (uint32_t)i * sizeof(UzColEdge9),
                          g_shared_scratch, (uint16_t)cnt * sizeof(UzColEdge9));
        const UzColEdge9 *ce = (const UzColEdge9 *)g_shared_scratch;
        for (uint8_t k = 0; k < cnt; k++) {
            if ((ce[k].x0 < xlo && ce[k].x1 < xlo) || (ce[k].x0 > xhi && ce[k].x1 > xhi)) continue;
            if ((ce[k].y0 < ylo && ce[k].y1 < ylo) || (ce[k].y0 > yhi && ce[k].y1 > yhi)) continue;
            if (edge_is_passable(ce[k].door, cur_z, 0u)) continue;
            if (point_hits_seg(x, y, ce[k].x0, ce[k].y0, ce[k].x1, ce[k].y1, r)) return 0u;
        }
    }
    return 1u;
}

static void move_with_slide(int32_t *x_q4, int32_t *y_q4, int16_t z,
                            int32_t dx_q4, int32_t dy_q4, int16_t r) {
    int32_t nx_q4 = *x_q4 + dx_q4;
    int32_t ny_q4 = *y_q4 + dy_q4;
    if (can_stand_at((int16_t)(nx_q4 >> 4), (int16_t)(ny_q4 >> 4), z, r)) {
        *x_q4 = nx_q4;
        *y_q4 = ny_q4;
        return;
    }
    if (dx_q4 != 0 && can_stand_at((int16_t)(nx_q4 >> 4), (int16_t)(*y_q4 >> 4), z, r)) {
        *x_q4 = nx_q4;
    }
    if (dy_q4 != 0 && can_stand_at((int16_t)(*x_q4 >> 4), (int16_t)(ny_q4 >> 4), z, r)) {
        *y_q4 = ny_q4;
    }
}

/* ==================== Live Coprocessor + SPI RAM Sector Patching ==================== */
static void patch_sector_z(uint8_t sec, uint8_t is_ceil, int8_t new_z) {
    if (sec >= g_map.sector_count) return;
    uint32_t addr = SPIRAM_MAP_BASE + (uint32_t)g_map.off_sectors + (uint32_t)sec * sizeof(UzSec4);
    UzSec4 s;
    spiram_read_block(addr, (uint8_t *)&s, sizeof(s));
    if (is_ceil) s.ceil_z = new_z;
    else         s.floor_z = new_z;
    spiram_write_block(addr, (const uint8_t *)&s, sizeof(s));
    sec_cache_invalidate();
    coproc_link_patch_ram(UCP_SLOT_SECTORS, COPROC_BUF_PORTAL_SCENE,
                          (uint16_t)sec * sizeof(UzSec4),
                          (uint16_t)g_map.sector_count * sizeof(UzSec4),
                          &s, sizeof(s));
}

static uint8_t segs_cross(int16_t ax, int16_t ay, int16_t bx, int16_t by,
                          int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    int16_t rx = (int16_t)(bx - ax);
    int16_t ry = (int16_t)(by - ay);
    int16_t sx = (int16_t)(x1 - x0);
    int16_t sy = (int16_t)(y1 - y0);
    int32_t den = (int32_t)rx * sy - (int32_t)ry * sx;
    if (den == 0) return 0u;
    int32_t num  = (int32_t)(x0 - ax) * sy - (int32_t)(y0 - ay) * sx;
    int32_t unum = (int32_t)(x0 - ax) * ry - (int32_t)(y0 - ay) * rx;
    if (den < 0) { den = -den; num = -num; unum = -unum; }
    return (num >= 0 && num <= den && unum >= 0 && unum <= den) ? 1u : 0u;
}

static uint8_t activate_lifts_mask(uint8_t mask) {
    uint8_t any = 0u;
    for (uint8_t l = 0; l < g_map.lift_count; l++) {
        if ((mask & (1u << l)) && g_lifts[l].state == 0u) {
            g_lifts[l].state = 1u;
            any = 1u;
        }
    }
    if (any) {
        doom_audio_trigger(SFX_LIFT);
        set_toast_P(PSTR("LIFT LOWERING!"));
    }
    return any;
}

static void check_walk_lifts(int16_t ax, int16_t ay, int16_t bx, int16_t by) {
    if (g_map.lift_trig_count == 0u) return;
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.off_lift_trigs;
    for (uint8_t i = 0; i < g_map.lift_trig_count; i += 32u) {
        uint8_t rem = (uint8_t)(g_map.lift_trig_count - i);
        uint8_t cnt = (rem > 32u) ? 32u : rem;
        spiram_read_block(base + (uint32_t)i * sizeof(UzMoverTrig9),
                          g_shared_scratch, (uint16_t)cnt * sizeof(UzMoverTrig9));
        const UzMoverTrig9 *tr = (const UzMoverTrig9 *)g_shared_scratch;
        for (uint8_t k = 0; k < cnt; k++) {
            if (tr[k].id & 0x80u) continue; /* bit 7 = USE-only trigger */
            if (segs_cross(ax, ay, bx, by, tr[k].x0, tr[k].y0, tr[k].x1, tr[k].y1) ||
                point_hits_seg(bx, by, tr[k].x0, tr[k].y0, tr[k].x1, tr[k].y1, 14)) {
                activate_lifts_mask((uint8_t)(tr[k].id & 0x7Fu));
            }
        }
    }
}

static void try_use_action(void) {
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    int16_t fx = px + (cos_q8(g_pl.yaw) >> 3); /* ~32 units ahead */
    int16_t fy = py + (sin_q8(g_pl.yaw) >> 3);

    /* Check door triggers */
    uint32_t dbase = SPIRAM_MAP_BASE + (uint32_t)g_map.off_door_trigs;
    for (uint8_t i = 0; i < g_map.door_trig_count; i += 32u) {
        uint8_t rem = (uint8_t)(g_map.door_trig_count - i);
        uint8_t cnt = (rem > 32u) ? 32u : rem;
        spiram_read_block(dbase + (uint32_t)i * sizeof(UzMoverTrig9),
                          g_shared_scratch, (uint16_t)cnt * sizeof(UzMoverTrig9));
        const UzMoverTrig9 *tr = (const UzMoverTrig9 *)g_shared_scratch;
        for (uint8_t k = 0; k < cnt; k++) {
            if (point_hits_seg(px, py, tr[k].x0, tr[k].y0, tr[k].x1, tr[k].y1, 34) ||
                point_hits_seg(fx, fy, tr[k].x0, tr[k].y0, tr[k].x1, tr[k].y1, 24)) {
                uint8_t id = tr[k].id;
                if (id < g_map.door_count && g_doors[id].state != 1u) {
                    g_doors[id].state = 1u;
                    doom_audio_trigger(SFX_DOOR);
                    set_toast_P(PSTR("DOOR OPENING"));
                    return;
                }
            }
        }
    }

    /* Check lift triggers (both USE triggers and walk triggers if player presses USE) */
    uint32_t lbase = SPIRAM_MAP_BASE + (uint32_t)g_map.off_lift_trigs;
    for (uint8_t i = 0; i < g_map.lift_trig_count; i += 32u) {
        uint8_t rem = (uint8_t)(g_map.lift_trig_count - i);
        uint8_t cnt = (rem > 32u) ? 32u : rem;
        spiram_read_block(lbase + (uint32_t)i * sizeof(UzMoverTrig9),
                          g_shared_scratch, (uint16_t)cnt * sizeof(UzMoverTrig9));
        const UzMoverTrig9 *tr = (const UzMoverTrig9 *)g_shared_scratch;
        for (uint8_t k = 0; k < cnt; k++) {
            if (point_hits_seg(px, py, tr[k].x0, tr[k].y0, tr[k].x1, tr[k].y1, 38) ||
                point_hits_seg(fx, fy, tr[k].x0, tr[k].y0, tr[k].x1, tr[k].y1, 28)) {
                if (activate_lifts_mask((uint8_t)(tr[k].id & 0x7Fu))) return;
            }
        }
    }
}

static void step_movers(uint8_t dt) {
    /* Doors */
    for (uint8_t d = 0; d < g_map.door_count; d++) {
        DoorState *ds = &g_doors[d];
        if (ds->state == 0u) continue;
        UzDoorDef dd;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_doors + (uint32_t)d * sizeof(UzDoorDef),
                          (uint8_t *)&dd, sizeof(dd));
        int16_t closed_q2 = (int16_t)dd.closed_z * 4;
        int16_t opened_q2 = (int16_t)dd.opened_z * 4;
        int8_t old_z = (int8_t)(ds->cur_z_q2 >> 2);

        if (ds->state == 1u) {
            ds->cur_z_q2 += (int16_t)dt;
            if (ds->cur_z_q2 >= opened_q2) {
                ds->cur_z_q2 = opened_q2;
                ds->state = 2u;
                ds->wait_t = 240u;
            }
        } else if (ds->state == 2u) {
            if (ds->wait_t > dt) ds->wait_t -= dt;
            else ds->state = 3u;
        } else if (ds->state == 3u) {
            ds->cur_z_q2 -= (int16_t)dt;
            if (ds->cur_z_q2 <= closed_q2) {
                ds->cur_z_q2 = closed_q2;
                ds->state = 0u;
            }
        }
        int8_t new_z = (int8_t)(ds->cur_z_q2 >> 2);
        if (new_z != old_z && dd.sector < g_map.sector_count) {
            patch_sector_z(dd.sector, 1u, new_z);
        }
    }

    /* Lifts (honor bit 0 = STAY_BOTTOM one-shot, bit 1 = FAST lower speed!) */
    for (uint8_t l = 0; l < g_map.lift_count; l++) {
        LiftState *ls = &g_lifts[l];
        if (ls->state == 0u || ls->state == 4u) continue;
        UzLiftDef ld;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_lifts + (uint32_t)l * sizeof(UzLiftDef),
                          (uint8_t *)&ld, sizeof(ld));
        int16_t top_q2 = (int16_t)ld.top_z * 4;
        int16_t bot_q2 = (int16_t)ld.bot_z * 4;
        int16_t step_q2 = (ld.flags & 0x02u) ? (int16_t)(dt * 2) : (int16_t)dt;
        int8_t old_z = (int8_t)(ls->cur_z_q2 >> 2);

        if (ls->state == 1u) {
            ls->cur_z_q2 -= step_q2;
            if (ls->cur_z_q2 <= bot_q2) {
                ls->cur_z_q2 = bot_q2;
                if (ld.flags & 0x01u) {
                    ls->state = 4u; /* STAY_BOTTOM (e.g. E1M1 zig-zag stash ledge!) */
                } else {
                    ls->state = 2u;
                    ls->wait_t = 180u;
                }
            }
        } else if (ls->state == 2u) {
            if (ls->wait_t > dt) ls->wait_t -= dt;
            else ls->state = 3u;
        } else if (ls->state == 3u) {
            ls->cur_z_q2 += step_q2;
            if (ls->cur_z_q2 >= top_q2) {
                ls->cur_z_q2 = top_q2;
                ls->state = 0u;
            }
        }
        int8_t new_z = (int8_t)(ls->cur_z_q2 >> 2);
        if (new_z != old_z && ld.sector < g_map.sector_count) {
            patch_sector_z(ld.sector, 0u, new_z);
        }
    }
}

/* ==================== Combat, Weapons & Bots ==================== */
static void spawn_bot(uint8_t idx) {
    uint8_t nsp = g_map.dm_start_count ? g_map.dm_start_count : 1u;
    uint8_t sp = (uint8_t)((idx + 2u + (rng_next() & 3u)) % nsp);
    if (nsp > 2u && sp == 1u) sp = 2u; /* keep spawn 1 clear for player */
    UzDmStart dm;
    spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_dm_starts + (uint32_t)sp * sizeof(UzDmStart),
                      (uint8_t *)&dm, sizeof(dm));
    BotState *b = &g_bots[idx];
    b->x = dm.x;
    b->y = dm.y;
    b->yaw = (uint16_t)dm.angle8 << 8;
    b->z = sec_floor_world(point_in_sector(b->x, b->y));
    b->health = 100u;
    b->fire_t = 0;
    b->hurt_t = 0;
    b->respawn_t = 0;
    b->ai_dir = (uint8_t)(rng_next() & 3u);
    b->ai_timer = 40u;
}

static void damage_player(uint8_t dmg) {
    if (g_pl.health == 0u) return;
    uint8_t absorbed = (g_pl.armor > 0u) ? (uint8_t)(dmg >> 1) : 0u;
    if (absorbed > g_pl.armor) absorbed = g_pl.armor;
    g_pl.armor -= absorbed;
    uint8_t rem = (uint8_t)(dmg - absorbed);
    if (rem >= g_pl.health) {
        g_pl.health = 0u;
        g_pl.respawn_t = 120u;
        set_toast_P(PSTR("YOU DIED! RESPAWNING"));
        doom_audio_trigger(SFX_KILL);
    } else {
        g_pl.health -= rem;
        doom_audio_trigger(SFX_HURT);
    }
    g_pl.hurt_t = 18u;
    g_bar_dirty = 1;
}

static void spawn_blood_impact(int16_t bx, int16_t by, int16_t bz);
static void spawn_gibs(int16_t bx, int16_t by, int16_t bz);

static void damage_bot(uint8_t bi, uint8_t dmg, uint8_t force_gib) {
    BotState *b = &g_bots[bi];
    if (b->health == 0u) return;
    b->hurt_t = 14u;
    if (dmg >= b->health) {
        uint8_t gibbed = (force_gib || (uint16_t)dmg >= (uint16_t)b->health + 15u) ? 1u : 0u;
        b->health = 0u;
        b->respawn_t = 180u;
        g_pl.frags++;
        g_bar_dirty = 1;
        if (gibbed) {
            spawn_gibs(b->x, b->y, b->z);
            set_toast_P(PSTR("GIBBED! ENEMY SPLAT"));
            doom_audio_trigger(SFX_GIB);
        } else {
            spawn_blood_impact(b->x, b->y, (int16_t)(b->z + 14));
            set_toast_P(PSTR("FRAG! ENEMY DOWN"));
            doom_audio_trigger(SFX_KILL);
        }
    } else {
        b->health -= dmg;
    }
}

static void spawn_projectile(uint8_t kind, uint8_t owner,
                             int16_t x, int16_t y, int16_t z, uint16_t yaw) {
    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        if (!g_projs[i].active) {
            int16_t spd = (kind == 1u) ? 96 : (kind == 0u) ? 72 : 52; /* Q4 units/tick */
            g_projs[i].active = 1u;
            g_projs[i].kind   = kind;
            g_projs[i].owner  = owner;
            g_projs[i].x_q4   = (int32_t)x << 4;
            g_projs[i].y_q4   = (int32_t)y << 4;
            g_projs[i].z      = z;
            g_projs[i].vx_q4  = (int16_t)(((int32_t)cos_q8(yaw) * spd) >> 8);
            g_projs[i].vy_q4  = (int16_t)(((int32_t)sin_q8(yaw) * spd) >> 8);
            g_projs[i].ttl    = 90u;
            return;
        }
    }
}

static __attribute__((noinline)) void spawn_particle(int16_t x, int16_t y, int16_t z,
                           int8_t vx_q2, int8_t vy_q2, int8_t vz_q2,
                           uint8_t ttl, uint8_t kind) {
    /* Pick first free slot, or overwrite the oldest (lowest TTL) particle */
    uint8_t slot = 0u;
    uint8_t min_ttl = 255u;
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (g_parts[i].ttl == 0u) { slot = i; break; }
        if (g_parts[i].ttl < min_ttl) { min_ttl = g_parts[i].ttl; slot = i; }
    }
    ParticleState *pt = &g_parts[slot];
    pt->x_q2  = (int16_t)(x * 4);
    pt->y_q2  = (int16_t)(y * 4);
    pt->z_q2  = (int16_t)(z * 4);
    pt->vx_q2 = vx_q2;
    pt->vy_q2 = vy_q2;
    pt->vz_q2 = vz_q2;
    pt->ttl   = ttl;
    pt->kind  = kind;
}

static __attribute__((noinline)) void spawn_wall_impact(int16_t hx, int16_t hy, int16_t hz, uint8_t count) {
    /* Central rising Doom smoke puff */
    spawn_particle(hx, hy, hz, 0, 0, 2, 16u, 1u);
    /* Flying bright wall impact sparks with radial velocity + gravity */
    for (uint8_t k = 0; k < count; k++) {
        uint16_t r = rng_next();
        int8_t vx = (int8_t)((int8_t)(r & 7u) - 3);
        int8_t vy = (int8_t)((int8_t)((r >> 3) & 7u) - 3);
        int8_t vz = (int8_t)(2 + ((r >> 6) & 3u));
        uint8_t ttl = (uint8_t)(10u + ((r >> 9) & 7u));
        spawn_particle(hx, hy, hz, vx, vy, vz, ttl, 0u);
    }
}

static __attribute__((noinline)) void spawn_blood_impact(int16_t bx, int16_t by, int16_t bz) {
    for (uint8_t k = 0; k < 3u; k++) {
        uint16_t r = rng_next();
        int8_t vx = (int8_t)((int8_t)(r & 7u) - 3);
        int8_t vy = (int8_t)((int8_t)((r >> 3) & 7u) - 3);
        int8_t vz = (int8_t)(1 + ((r >> 6) & 3u));
        spawn_particle(bx, by, bz, vx, vy, vz, (uint8_t)(12u + (k * 2u)), 2u);
    }
}

static void spawn_gibs(int16_t bx, int16_t by, int16_t bz) {
    /* 6 chunky flying/bouncing Doom gibs + 3 airborne blood splatters */
    for (uint8_t k = 0; k < 6u; k++) {
        uint16_t r = rng_next();
        int8_t vx = (int8_t)((int8_t)(r & 7u) - 3) + (int8_t)((k & 1u) ? 2 : -2);
        int8_t vy = (int8_t)((int8_t)((r >> 3) & 7u) - 3) + (int8_t)((k & 2u) ? 2 : -2);
        int8_t vz = (int8_t)(4 + ((r >> 6) & 5u));
        uint8_t ttl = (uint8_t)(110u + ((r >> 9) & 31u));
        spawn_particle(bx, by, (int16_t)(bz + 12), vx, vy, vz, ttl, 4u);
    }
    spawn_blood_impact(bx, by, (int16_t)(bz + 15));
}

static void step_particles(uint8_t dt) {
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        ParticleState *pt = &g_parts[i];
        if (pt->ttl == 0u) continue;
        if (pt->ttl <= dt) { pt->ttl = 0u; continue; }
        pt->ttl -= dt;
        pt->x_q2 += (int16_t)pt->vx_q2 * dt;
        pt->y_q2 += (int16_t)pt->vy_q2 * dt;
        pt->z_q2 += (int16_t)pt->vz_q2 * dt;
        if (pt->kind == 4u) {
            /* Bouncing 3D Doom gibs: gravity + bounce off sector floor then settle! */
            if (pt->vx_q2 != 0 || pt->vy_q2 != 0 || pt->vz_q2 != 0) {
                int16_t nvz = (int16_t)pt->vz_q2 - (int16_t)dt;
                if (nvz < -10) nvz = -10;
                pt->vz_q2 = (int8_t)nvz;
                int16_t fz_q2 = (int16_t)(sec_floor_world(
                    point_in_sector((int16_t)(pt->x_q2 >> 2), (int16_t)(pt->y_q2 >> 2))) * 4);
                if (pt->z_q2 <= fz_q2) {
                    pt->z_q2 = fz_q2;
                    if (pt->vz_q2 < -2) {
                        pt->vz_q2 = (int8_t)((-pt->vz_q2) >> 1);
                        pt->vx_q2 = (int8_t)(pt->vx_q2 >> 1);
                        pt->vy_q2 = (int8_t)(pt->vy_q2 >> 1);
                    } else {
                        pt->vx_q2 = 0;
                        pt->vy_q2 = 0;
                        pt->vz_q2 = 0;
                    }
                }
            }
        } else if (pt->kind != 1u && pt->kind != 3u) {
            /* Gentle downward gravity on sparks & blood (smoke puffs & rail beam float!) */
            int16_t nvz = (int16_t)pt->vz_q2 - (int16_t)dt;
            if (nvz < -8) nvz = -8;
            pt->vz_q2 = (int8_t)nvz;
        }
    }
}

/* Exact 2D raycast against solid walls + closed doors; returns hit distance in half-Doom units */
static uint16_t raycast_wall_hit(int16_t px, int16_t py, int16_t dx, int16_t dy,
                                 uint16_t max_d, int16_t *out_x, int16_t *out_y) {
    uint16_t best_d = max_d;
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.off_col_edges;
    for (uint16_t i = 0; i < g_map.col_edge_count; i += 64u) {
        uint8_t cnt = (uint8_t)((g_map.col_edge_count - i > 64u) ? 64u : (g_map.col_edge_count - i));
        spiram_read_block(base + (uint32_t)i * sizeof(UzColEdge9),
                          g_shared_scratch, (uint16_t)cnt * sizeof(UzColEdge9));
        const UzColEdge9 *ce = (const UzColEdge9 *)g_shared_scratch;
        for (uint8_t k = 0; k < cnt; k++) {
            if (edge_is_passable(ce[k].door, 0, 1u)) continue;
            int32_t sx = (int32_t)ce[k].x1 - ce[k].x0;
            int32_t sy = (int32_t)ce[k].y1 - ce[k].y0;
            int32_t den = (int32_t)dx * sy - (int32_t)dy * sx;
            if (den == 0) continue;
            int32_t rx = (int32_t)ce[k].x0 - px;
            int32_t ry = (int32_t)ce[k].y0 - py;
            int32_t t_num = rx * sy - ry * sx;
            int32_t u_num = rx * dy - ry * dx;
            if (den < 0) { den = -den; t_num = -t_num; u_num = -u_num; }
            if (u_num < 0 || u_num > den || t_num <= 0) continue;

            uint32_t t_w;
            if (den >= 256L) {
                t_w = (uint32_t)t_num / (uint32_t)(den >> 8);
            } else if (t_num < 8000000L) {
                t_w = ((uint32_t)t_num << 8) / (uint32_t)den;
            } else {
                t_w = ((uint32_t)t_num / (uint32_t)den) << 8;
            }
            if (t_w >= 4u && t_w < best_d) {
                best_d = (uint16_t)t_w;
            }
        }
    }
    if (best_d < max_d) {
        int32_t pull = (best_d > 6u) ? (int32_t)(best_d - 5u) : 1;
        *out_x = (int16_t)(px + (((int32_t)dx * pull) >> 8));
        *out_y = (int16_t)(py + (((int32_t)dy * pull) >> 8));
    }
    return best_d;
}

/* Fast pellet hit check against bots using a shared wall distance (avoids 3x-6x SPI raycasts!) */
static void fire_hitscan_pellet(uint16_t yaw, uint8_t dmg, uint8_t spread,
                                uint16_t wall_d, int16_t hx, int16_t hy, uint8_t sparks) {
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    int16_t cy = cos_q8(yaw);
    int16_t sy = sin_q8(yaw);

    int8_t best = -1;
    uint16_t best_d = wall_d;
    for (uint8_t i = 0; i < MAX_BOTS; i++) {
        if (g_bots[i].health == 0u) continue;
        int16_t dx = g_bots[i].x - px;
        int16_t dy = g_bots[i].y - py;
        int32_t fwd = ((int32_t)dx * cy + (int32_t)dy * sy) >> 8;
        if (fwd < 6 || fwd >= (int32_t)best_d) continue;
        int32_t lat = abs16((int16_t)(((int32_t)dx * sy - (int32_t)dy * cy) >> 8));
        int32_t cone = (int32_t)12 + ((fwd * spread) >> 6);
        if (lat <= cone) {
            best_d = (uint16_t)fwd;
            best = (int8_t)i;
        }
    }
    if (best >= 0) {
        damage_bot((uint8_t)best, dmg, 0u);
        spawn_blood_impact(g_bots[best].x, g_bots[best].y, (int16_t)(g_bots[best].z + 14));
    } else if (sparks > 0u && wall_d < 480u) {
        int16_t hz = (int16_t)(g_pl.z + PLAYER_EYE_Z + ((int16_t)g_pl.pitch_px >> 1));
        spawn_wall_impact(hx, hy, hz, sparks);
    }
}

static void fire_hitscan_ray(uint16_t yaw, uint8_t dmg, uint8_t spread, uint8_t sparks) {
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    int16_t cy = cos_q8(yaw);
    int16_t sy = sin_q8(yaw);

    int16_t hx = px, hy = py;
    uint16_t wall_d = raycast_wall_hit(px, py, cy, sy, 480u, &hx, &hy);
    fire_hitscan_pellet(yaw, dmg, spread, wall_d, hx, hy, sparks);
}

static __attribute__((noinline)) void fire_railgun(void) {
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    int16_t cy = cos_q8(g_pl.yaw);
    int16_t sy = sin_q8(g_pl.yaw);

    int16_t hx = px, hy = py;
    uint16_t wall_d = raycast_wall_hit(px, py, cy, sy, 520u, &hx, &hy);
    int16_t hz = (int16_t)(g_pl.z + PLAYER_EYE_Z - 2 + ((int16_t)g_pl.pitch_px >> 1));

    /* Piercing particle beam: instant-gibs EVERY bot along the rail path! */
    for (uint8_t i = 0; i < MAX_BOTS; i++) {
        if (g_bots[i].health == 0u) continue;
        int16_t dx = g_bots[i].x - px;
        int16_t dy = g_bots[i].y - py;
        int32_t fwd = ((int32_t)dx * cy + (int32_t)dy * sy) >> 8;
        if (fwd < 6 || fwd >= (int32_t)wall_d) continue;
        int32_t lat = abs16((int16_t)(((int32_t)dx * sy - (int32_t)dy * cy) >> 8));
        if (lat <= 15) {
            damage_bot(i, 130u, 1u);
        }
    }

    /* 3D glowing cyan particle trail suspended along the shot path! */
    uint16_t end_d = (wall_d > 14u) ? (uint16_t)(wall_d - 6u) : wall_d;
    uint16_t start_d = 20u;
    if (end_d > start_d) {
        uint16_t span = (uint16_t)(end_d - start_d);
        for (uint8_t k = 0; k < 9u; k++) {
            uint16_t d = (uint16_t)(start_d + (((uint16_t)span * k) >> 3));
            int16_t rx = (int16_t)(px + (((int32_t)cy * d) >> 8));
            int16_t ry = (int16_t)(py + (((int32_t)sy * d) >> 8));
            /* Alternating slight spiral drift perpendicular to beam */
            int8_t sign = (k & 1u) ? 1 : -1;
            int8_t vx = (int8_t)((sign * (-sy)) >> 8);
            int8_t vy = (int8_t)((sign * cy) >> 8);
            spawn_particle(rx, ry, hz, vx, vy, 0, (uint8_t)(24u - k), 3u);
        }
    }

    /* High-energy wall impact burst */
    if (wall_d < 520u) {
        spawn_wall_impact(hx, hy, hz, 3u);
    }
}

static void fire_knife_slash(void) {
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    int16_t cy = cos_q8(g_pl.yaw);
    int16_t sy = sin_q8(g_pl.yaw);

    int8_t best = -1;
    uint16_t best_d = 40u; /* ~80 Doom units melee reach */
    for (uint8_t i = 0; i < MAX_BOTS; i++) {
        if (g_bots[i].health == 0u) continue;
        int16_t dx = g_bots[i].x - px;
        int16_t dy = g_bots[i].y - py;
        int32_t fwd = ((int32_t)dx * cy + (int32_t)dy * sy) >> 8;
        if (fwd < 4 || fwd >= (int32_t)best_d) continue;
        int32_t lat = abs16((int16_t)(((int32_t)dx * sy - (int32_t)dy * cy) >> 8));
        if (lat <= 18) {
            best_d = (uint16_t)fwd;
            best = (int8_t)i;
        }
    }
    if (best >= 0) {
        damage_bot((uint8_t)best, 45u, 0u);
        spawn_blood_impact(g_bots[best].x, g_bots[best].y, (int16_t)(g_bots[best].z + 14));
    } else {
        int16_t hx = px, hy = py;
        uint16_t wd = raycast_wall_hit(px, py, cy, sy, 36u, &hx, &hy);
        if (wd < 36u) {
            int16_t hz = (int16_t)(g_pl.z + PLAYER_EYE_Z + ((int16_t)g_pl.pitch_px >> 1));
            spawn_wall_impact(hx, hy, hz, 2u);
        }
    }
}

static void try_fire_weapon(void) {
    if (g_pl.fire_cd > 0u || g_pl.health == 0u) return;
    if (g_pl.weapon != 0u) {
        uint8_t ai = weapon_ammo_idx(g_pl.weapon);
        uint8_t cost = (g_pl.weapon == 3u) ? 2u : 1u;
        if (g_pl.ammo[ai] == 0u) {
            /* Auto-fallback to Knife if completely dry */
            g_pl.weapon = 0u;
            g_bar_dirty = 1;
        } else {
            g_pl.ammo[ai] = (g_pl.ammo[ai] >= cost) ? (uint16_t)(g_pl.ammo[ai] - cost) : 0u;
            g_bar_dirty = 1;
        }
    }

    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    g_pl.reload_sfx = 0u;
    switch (g_pl.weapon) {
        case 0u: /* Combat Knife (melee slash, infinite ammo!) */
            g_pl.fire_cd = 15u; g_pl.muzzle_t = 0u;
            doom_audio_trigger(SFX_KNIFE);
            fire_knife_slash();
            break;
        case 1u: /* Pistol */
            g_pl.fire_cd = 16u; g_pl.muzzle_t = 5u;
            doom_audio_trigger(SFX_PISTOL);
            fire_hitscan_ray(g_pl.yaw, 18u, 3u, 3u);
            break;
        case 2u: /* Pump Shotgun: 1 shared wall raycast + 3 spread pellets + 4-stage pump anim */
            g_pl.fire_cd = 32u; g_pl.muzzle_t = 7u;
            doom_audio_trigger(SFX_SHOTGUN);
            {
                int16_t px = (int16_t)(g_pl.x_q4 >> 4), py = (int16_t)(g_pl.y_q4 >> 4);
                int16_t hx = px, hy = py;
                uint16_t wd = raycast_wall_hit(px, py, cos_q8(g_pl.yaw), sin_q8(g_pl.yaw), 480u, &hx, &hy);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw - 420u), 18u, 6u, wd, hx, hy, 0u);
                fire_hitscan_pellet(g_pl.yaw,                     22u, 6u, wd, hx, hy, 3u);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw + 420u), 18u, 6u, wd, hx, hy, 0u);
            }
            break;
        case 3u: /* Double-Barreled Super Shotgun: 1 shared wall raycast + 6 wide spread pellets! */
            g_pl.fire_cd = 42u; g_pl.muzzle_t = 9u; g_pl.reload_sfx = 1u;
            doom_audio_trigger(SFX_SSG);
            {
                int16_t px = (int16_t)(g_pl.x_q4 >> 4), py = (int16_t)(g_pl.y_q4 >> 4);
                int16_t hx = px, hy = py;
                uint16_t wd = raycast_wall_hit(px, py, cos_q8(g_pl.yaw), sin_q8(g_pl.yaw), 480u, &hx, &hy);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw - 1050u), 19u, 8u, wd, hx, hy, 0u);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw - 620u),  21u, 8u, wd, hx, hy, 0u);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw - 200u),  24u, 8u, wd, hx, hy, 2u);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw + 200u),  24u, 8u, wd, hx, hy, 2u);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw + 620u),  21u, 8u, wd, hx, hy, 0u);
                fire_hitscan_pellet((uint16_t)(g_pl.yaw + 1050u), 19u, 8u, wd, hx, hy, 0u);
            }
            break;
        case 4u: /* Chaingun */
            g_pl.fire_cd = 7u; g_pl.muzzle_t = 4u;
            doom_audio_trigger(SFX_CHAINGUN);
            fire_hitscan_ray((uint16_t)(g_pl.yaw + (int16_t)((rng_next() & 255u) - 128)), 16u, 4u, 2u);
            break;
        case 5u: /* Rocket Launcher */
            g_pl.fire_cd = 36u; g_pl.muzzle_t = 8u;
            doom_audio_trigger(SFX_ROCKET);
            spawn_projectile(0u, 0u, px, py, (int16_t)(g_pl.z + 14), g_pl.yaw);
            break;
        case 6u: /* Plasma Rifle */
            g_pl.fire_cd = 8u; g_pl.muzzle_t = 4u;
            doom_audio_trigger(SFX_PLASMA);
            spawn_projectile(1u, 0u, px, py, (int16_t)(g_pl.z + 14), g_pl.yaw);
            break;
        default: /* Railgun / Particle Cannon */
            g_pl.fire_cd = 34u; g_pl.muzzle_t = 9u;
            doom_audio_trigger(SFX_RAIL);
            fire_railgun();
            break;
    }
    g_pl.anim_max = g_pl.fire_cd;
    g_pl.anim_t   = g_pl.fire_cd;
}

static void step_projectiles(uint8_t dt) {
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        ProjState *pr = &g_projs[i];
        if (!pr->active) continue;
        if (pr->ttl <= dt) { pr->active = 0u; continue; }
        pr->ttl -= dt;

        int32_t nx_q4 = pr->x_q4 + (int32_t)pr->vx_q4 * dt;
        int32_t ny_q4 = pr->y_q4 + (int32_t)pr->vy_q4 * dt;
        int16_t nx = (int16_t)(nx_q4 >> 4);
        int16_t ny = (int16_t)(ny_q4 >> 4);

        uint8_t hit = !can_stand_at(nx, ny, (int16_t)(pr->z - 12), 3);
        if (!hit && pr->owner == 0u) {
            for (uint8_t b = 0; b < MAX_BOTS; b++) {
                if (g_bots[b].health == 0u) continue;
                if (dist_approx((int16_t)(nx - g_bots[b].x), (int16_t)(ny - g_bots[b].y)) < 16u) {
                    damage_bot(b, (pr->kind == 0u) ? 85u : 28u, (pr->kind == 0u) ? 1u : 0u);
                    hit = 1u;
                    break;
                }
            }
        } else if (!hit && pr->owner > 0u) {
            if (dist_approx((int16_t)(nx - px), (int16_t)(ny - py)) < 14u) {
                damage_player(12u);
                hit = 1u;
            }
        }

        if (hit) {
            spawn_wall_impact((int16_t)(pr->x_q4 >> 4), (int16_t)(pr->y_q4 >> 4), pr->z,
                              (pr->kind == 0u) ? 5u : 2u);
            if (pr->kind == 0u) {
                doom_audio_trigger(SFX_EXPLODE);
                for (uint8_t b = 0; b < MAX_BOTS; b++) {
                    if (g_bots[b].health == 0u) continue;
                    if (dist_approx((int16_t)(nx - g_bots[b].x), (int16_t)(ny - g_bots[b].y)) < 44u) {
                        damage_bot(b, 45u, 1u);
                    }
                }
            }
            pr->active = 0u;
        } else {
            pr->x_q4 = nx_q4;
            pr->y_q4 = ny_q4;
        }
    }
}

static void step_bots(uint8_t dt) {
    static uint8_t bot_rr = 0u;
    static uint8_t bot_dt_acc[MAX_BOTS] = {0, 0, 0};
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);

    /* Update cheap timers for all bots every frame; round-robin heavy collision 1 bot/frame! */
    for (uint8_t i = 0; i < MAX_BOTS; i++) {
        BotState *b = &g_bots[i];
        if (b->hurt_t > dt) b->hurt_t -= dt; else b->hurt_t = 0u;
        if (b->fire_t > dt) b->fire_t -= dt; else b->fire_t = 0u;
        if (b->health == 0u) {
            if (b->respawn_t > dt) b->respawn_t -= dt;
            else spawn_bot(i);
            bot_dt_acc[i] = 0u;
            continue;
        }
        uint16_t acc = (uint16_t)bot_dt_acc[i] + dt;
        bot_dt_acc[i] = (acc > 12u) ? 12u : (uint8_t)acc;
    }

    static uint8_t bot_skip = 0u;
    if (++bot_skip & 1u) return; /* Throttle heavy bot SPI collision to every 2nd frame -> +FPS! */

    uint8_t i = bot_rr;
    bot_rr = (uint8_t)((bot_rr + 1u) % MAX_BOTS);
    BotState *b = &g_bots[i];
    if (b->health == 0u || bot_dt_acc[i] == 0u) return;

    uint8_t bdt = bot_dt_acc[i];
    bot_dt_acc[i] = 0u;

    uint16_t d = dist_approx((int16_t)(px - b->x), (int16_t)(py - b->y));
    if (b->ai_timer > bdt) b->ai_timer -= bdt;
    else {
        b->ai_timer = (uint8_t)(28u + (rng_next() & 31u));
        b->ai_dir = (uint8_t)(rng_next() & 7u);
        /* Shoot at player if within medium range */
        if (d < 220u && d > 20u && g_pl.health > 0u) {
            int16_t dx = px - b->x;
            int16_t dy = py - b->y;
            uint16_t aim = 0u;
            if (abs16(dx) >= abs16(dy)) {
                aim = (dx >= 0) ? 0u : 32768u;
                if (dy > (abs16(dx) >> 1)) aim += (dx >= 0) ? 8192u : (uint16_t)(-8192);
                else if (dy < -(abs16(dx) >> 1)) aim += (dx >= 0) ? (uint16_t)(-8192) : 8192u;
            } else {
                aim = (dy >= 0) ? 16384u : 49152u;
                if (dx > (abs16(dy) >> 1)) aim += (dy >= 0) ? (uint16_t)(-8192) : 8192u;
                else if (dx < -(abs16(dy) >> 1)) aim += (dy >= 0) ? 8192u : (uint16_t)(-8192);
            }
            b->yaw = aim;
            b->fire_t = 12u;
            spawn_projectile(2u, (uint8_t)(i + 1u), b->x, b->y, (int16_t)(b->z + 14), aim);
        }
    }

    /* Single collision check per tick; if blocked, pick a new patrol direction immediately */
    uint16_t move_ang = (uint16_t)b->ai_dir << 13;
    int16_t nx = (int16_t)(b->x + (((int32_t)cos_q8(move_ang) * (int32_t)bdt) >> 8));
    int16_t ny = (int16_t)(b->y + (((int32_t)sin_q8(move_ang) * (int32_t)bdt) >> 8));
    if (can_stand_at(nx, ny, b->z, 8)) {
        b->x = nx;
        b->y = ny;
        b->z = sec_floor_world(point_in_sector(b->x, b->y));
    } else {
        b->ai_dir = (uint8_t)((b->ai_dir + 1u + (rng_next() & 3u)) & 7u);
    }
}

static void step_pickups(uint8_t dt) {
    static uint8_t cd_acc = 0u;
    cd_acc += dt;
    uint8_t cd_dec = (uint8_t)(cd_acc >> 3);
    cd_acc &= 7u;

    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.off_pickups;
    for (uint8_t i = 0; i < g_map.pickup_count; i += 32u) {
        uint8_t rem = (uint8_t)(g_map.pickup_count - i);
        uint8_t cnt = (rem > 32u) ? 32u : rem;
        spiram_read_block(base + (uint32_t)i * sizeof(UzPickupDef),
                          g_shared_scratch, (uint16_t)cnt * sizeof(UzPickupDef));
        const UzPickupDef *pk = (const UzPickupDef *)g_shared_scratch;
        for (uint8_t k = 0; k < cnt; k++) {
            uint8_t idx = (uint8_t)(i + k);
            if (g_pickup_cd[idx] > 0u) {
                g_pickup_cd[idx] = (g_pickup_cd[idx] > cd_dec) ? (uint8_t)(g_pickup_cd[idx] - cd_dec) : 0u;
                continue;
            }
            if (dist_approx((int16_t)(px - pk[k].x), (int16_t)(py - pk[k].y)) > 18u) continue;

            uint8_t kind = pk[k].kind;
            uint8_t took = 0u;
            switch (kind) {
                case 0u:
                    g_pl.weapon_mask |= (1u << 2); g_pl.weapon = 2u;
                    g_pl.ammo[1] = (uint16_t)(g_pl.ammo[1] + 12u);
                    set_toast_P(PSTR("GOT THE SHOTGUN!")); took = 1u; break;
                case 1u:
                    g_pl.weapon_mask |= (1u << 5); g_pl.weapon = 5u;
                    g_pl.ammo[2] = (uint16_t)(g_pl.ammo[2] + 5u);
                    set_toast_P(PSTR("GOT ROCKET LAUNCHER!")); took = 1u; break;
                case 2u:
                    g_pl.weapon_mask |= (1u << 6); g_pl.weapon = 6u;
                    g_pl.ammo[3] = (uint16_t)(g_pl.ammo[3] + 40u);
                    set_toast_P(PSTR("GOT PLASMA RIFLE!")); took = 1u; break;
                case 3u:
                    g_pl.weapon_mask |= (1u << 4); g_pl.weapon = 4u;
                    g_pl.ammo[0] = (uint16_t)(g_pl.ammo[0] + 30u);
                    set_toast_P(PSTR("GOT THE CHAINGUN!")); took = 1u; break;
                case 4u: case 5u:
                    g_pl.ammo[1] = (uint16_t)(g_pl.ammo[1] + ((kind == 5u) ? 20u : 4u));
                    set_toast_P(PSTR("PICKED UP SHELLS")); took = 1u; break;
                case 6u: case 7u:
                    g_pl.ammo[2] = (uint16_t)(g_pl.ammo[2] + ((kind == 7u) ? 5u : 1u));
                    set_toast_P(PSTR("PICKED UP ROCKETS")); took = 1u; break;
                case 8u: case 9u:
                    g_pl.ammo[3] = (uint16_t)(g_pl.ammo[3] + ((kind == 9u) ? 40u : 20u));
                    set_toast_P(PSTR("PICKED UP CELLS")); took = 1u; break;
                case 10u: case 11u:
                    g_pl.ammo[0] = (uint16_t)(g_pl.ammo[0] + ((kind == 11u) ? 50u : 10u));
                    set_toast_P(PSTR("PICKED UP BULLETS")); took = 1u; break;
                case 12u: case 13u:
                    if (g_pl.health < 100u) {
                        uint16_t nh = g_pl.health + ((kind == 13u) ? 25u : 10u);
                        g_pl.health = (nh > 100u) ? 100u : (uint8_t)nh;
                        set_toast_P((kind == 13u) ? PSTR("PICKED UP MEDKIT") : PSTR("PICKED UP STIMPACK"));
                        took = 1u;
                    }
                    break;
                case 14u: case 15u:
                    if (g_pl.armor < 100u) {
                        g_pl.armor = (kind == 15u) ? 200u : 100u;
                        set_toast_P(PSTR("PICKED UP ARMOR!")); took = 1u;
                    }
                    break;
                default: break;
            }
            if (took) {
                g_pickup_cd[idx] = 112u; /* ~15s respawn */
                g_pl.pickup_t = 12u;
                g_bar_dirty = 1;
                doom_audio_trigger(SFX_PICKUP);
            }
        }
    }
}

/* ==================== Public Lifecycle ==================== */
uint8_t doom_game_upload_scene(void) {
    g_fail_step = 0u;
    if (g_map.vert_count == 0u || g_map.sector_count == 0u) { g_fail_step = 2u; return 0u; }
    if (!coproc_link_reset_and_fb(VIEW_W, VIEW_H, 0x00u)) { g_fail_step = 3u; return 0u; }

    uint16_t sz_v  = (uint16_t)(g_map.vert_count * sizeof(UzVert));
    uint16_t sz_n  = (uint16_t)(g_map.node_count * sizeof(UzNode9));
    uint16_t sz_l  = (uint16_t)((g_map.leaf_count + 1u) * 2u);
    uint16_t sz_sg = (uint16_t)(g_map.seg_count * sizeof(UzSeg6));
    uint16_t sz_sc = (uint16_t)((uint16_t)g_map.sector_count * sizeof(UzSec4));

    if (!coproc_link_upload_spiram(UCP_SLOT_VERTS,   COPROC_BUF_PORTAL_SCENE,
                                   SPIRAM_MAP_BASE + g_map.off_verts,   sz_v))  { g_fail_step = 4u; return 0u; }
    if (!coproc_link_upload_spiram(UCP_SLOT_NODES,   COPROC_BUF_PORTAL_SCENE,
                                   SPIRAM_MAP_BASE + g_map.off_nodes,   sz_n))  { g_fail_step = 5u; return 0u; }
    if (!coproc_link_upload_spiram(UCP_SLOT_LEAVES,  COPROC_BUF_PORTAL_SCENE,
                                   SPIRAM_MAP_BASE + g_map.off_leaf_ofs, sz_l)) { g_fail_step = 6u; return 0u; }
    if (!coproc_link_upload_spiram(UCP_SLOT_SEGS,    COPROC_BUF_PORTAL_SCENE,
                                   SPIRAM_MAP_BASE + g_map.off_segs,    sz_sg)) { g_fail_step = 7u; return 0u; }
    if (!coproc_link_upload_spiram(UCP_SLOT_SECTORS, COPROC_BUF_PORTAL_SCENE,
                                   SPIRAM_MAP_BASE + g_map.off_sectors, sz_sc)) { g_fail_step = 8u; return 0u; }

    /* Arena-aware art streaming: full textures/flats/sky/4-frame weapon on >=20 KiB,
     * graceful degradation (1-frame weapon, optional sky/flats/sprite-tex) down to 10-12 KiB! */
    uint32_t used = (uint32_t)sz_v + sz_n + sz_l + sz_sg + sz_sc;
    uint32_t cap  = g_coproc_info.arena_cap;
    uint32_t rem  = (cap > used) ? (cap - used) : 0UL;

    if (!sd_pack_upload_asset_to_coproc(UZ_ASSET_PAL, UCP_SLOT_PAL, COPROC_BUF_RAW)) { g_fail_step = 9u; return 0u; }
    rem = (rem > 128UL) ? (rem - 128UL) : 0UL;

    /* Weapon Slot 9: 4-frame sheet (3,072 B) if plenty of room, else 1-frame animated (768 B) */
    g_weapon_single_frame = (rem < (3072UL + 3968UL + 1536UL + 1024UL)) ? 1u : 0u;
    uint16_t wbytes = g_weapon_single_frame ? UZ_WEAPON_FRAME_BYTES : UZ_WEAPON_SHEET_BYTES;
    if (!coproc_link_upload_weapon_spiram(UCP_SLOT_WEAPON,
                                          SPIRAM_WEAPONS_BASE + (uint32_t)3u * UZ_WEAPON_PACKED_BYTES,
                                          uz_weapon_pal, wbytes)) { g_fail_step = 10u; return 0u; }
    rem = (rem > wbytes) ? (rem - wbytes) : 0UL;

    /* Textures (Slot 5): full 3,968 B (walls + sprites) or wall-only 2,048 B on 12 KiB arena,
     * or solid-color mode if even 2,048 B doesn't fit on a 10 KiB arena! */
    g_has_wall_tex   = 0u;
    g_has_sprite_tex = 0u;
    if (rem >= 3968UL) {
        if (!sd_pack_upload_asset_to_coproc(UZ_ASSET_TEX, UCP_SLOT_TEX, COPROC_BUF_RAW)) { g_fail_step = 11u; return 0u; }
        g_has_wall_tex   = 1u;
        g_has_sprite_tex = 1u;
        rem -= 3968UL;
    } else if (rem >= 2048UL) {
        if (!sd_pack_upload_asset_to_coproc_capped(UZ_ASSET_TEX, UCP_SLOT_TEX, COPROC_BUF_RAW, 2048u)) { g_fail_step = 11u; return 0u; }
        g_has_wall_tex   = 1u;
        rem -= 2048UL;
    }

    /* Flats (Slot 6, 1,536 B) & Skybox (Slot 7, 1,024 B) when remaining arena allows */
    g_has_flats_tex = 0u;
    if (rem >= 1536UL && sd_pack_upload_asset_to_coproc(UZ_ASSET_FLATS, UCP_SLOT_FLATS, COPROC_BUF_RAW)) {
        g_has_flats_tex = 1u;
        rem -= 1536UL;
    }
    g_has_sky_tex = 0u;
    if (rem >= 1024UL && sd_pack_upload_asset_to_coproc(UZ_ASSET_SKY, UCP_SLOT_SKY, COPROC_BUF_RAW)) {
        g_has_sky_tex = 1u;
    }
    g_uploaded_weapon = 3u;
    g_uploaded_wframe = 0u;
    return 1u;
}

uint8_t doom_game_load_map(uint8_t map_idx) {
    doom_audio_music_stop();
    g_fail_step = 0u;
    if (!sd_pack_load_map(map_idx, &g_map)) { g_fail_step = 1u; return 0u; }
    if (g_map.door_count > UZ_MAX_DOORS) g_map.door_count = UZ_MAX_DOORS;
    if (g_map.lift_count > UZ_MAX_LIFTS) g_map.lift_count = UZ_MAX_LIFTS;
    if (g_map.pickup_count > UZ_MAX_PICKUPS) g_map.pickup_count = UZ_MAX_PICKUPS;
    sec_cache_invalidate();
    uint32_t mus_len = 0UL;
    uint8_t  mus_div = 2u;
    uint8_t  mus_ok  = sd_pack_load_music(g_map.music_track, &mus_len, &mus_div);
    if (!doom_game_upload_scene()) return 0u;
    doom_game_init();
    if (mus_ok) doom_audio_music_start(mus_len, mus_div);
    return 1u;
}

void doom_game_init(void) {
    sec_cache_invalidate();
    for (uint8_t d = 0; d < g_map.door_count; d++) {
        UzDoorDef dd;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_doors + (uint32_t)d * sizeof(UzDoorDef),
                          (uint8_t *)&dd, sizeof(dd));
        g_doors[d].state = 0u;
        g_doors[d].cur_z_q2 = (int16_t)dd.closed_z * 4;
        g_doors[d].wait_t = 0u;
    }
    for (uint8_t l = 0; l < g_map.lift_count; l++) {
        UzLiftDef ld;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.off_lifts + (uint32_t)l * sizeof(UzLiftDef),
                          (uint8_t *)&ld, sizeof(ld));
        g_lifts[l].state = 0u;
        g_lifts[l].cur_z_q2 = (int16_t)ld.top_z * 4;
        g_lifts[l].wait_t = 0u;
    }
    for (uint8_t i = 0; i < UZ_MAX_PICKUPS; i++) g_pickup_cd[i] = 0u;
    for (uint8_t i = 0; i < MAX_PROJS; i++) g_projs[i].active = 0u;
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) g_parts[i].ttl = 0u;

    g_pl.x_q4        = (int32_t)g_map.spawn_x << 4;
    g_pl.y_q4        = (int32_t)g_map.spawn_y * 16;
    g_pl.yaw         = g_map.spawn_yaw;
    g_pl.pitch_px    = 0;
    g_pl.z           = sec_floor_world(point_in_sector(g_map.spawn_x, g_map.spawn_y));
    g_pl.health      = 100u;
    g_pl.armor       = 50u;
    g_pl.weapon      = 3u;          /* Start holding Double-Barreled Super Shotgun, all 8 weapons unlocked! */
    g_pl.weapon_mask = 0xFFu;       /* All 8: Knife, Pistol, Shotgun, SuperSG, Chaingun, Rocket, Plasma, Railgun */
    g_pl.ammo[0]     = 100u;
    g_pl.ammo[1]     = 40u;
    g_pl.ammo[2]     = 20u;
    g_pl.ammo[3]     = 100u;
    g_pl.fire_cd     = 0u;
    g_pl.muzzle_t    = 0u;
    g_pl.anim_t      = 0u;
    g_pl.anim_max    = 0u;
    g_pl.reload_sfx  = 0u;
    g_pl.hurt_t      = 0u;
    g_pl.pickup_t    = 0u;
    g_pl.hurt_floor_t = 0u;
    g_pl.bob_phase   = 0u;
    g_pl.bob_amp     = 0u;
    g_pl.frags       = 0u;
    g_pl.respawn_t   = 0u;

    for (uint8_t i = 0; i < MAX_BOTS; i++) spawn_bot(i);
    g_toast[0] = '\0';
    g_toast_t = 0u;
    g_top_dirty = 1u;
    g_bar_dirty = 1u;
}

static void cycle_weapon(void) {
    for (uint8_t step = 1u; step <= UZ_WEAPON_COUNT; step++) {
        uint8_t cand = (uint8_t)((g_pl.weapon + step) % UZ_WEAPON_COUNT);
        if (g_pl.weapon_mask & (1u << cand)) {
            g_pl.weapon = cand;
            g_bar_dirty = 1u;
            return;
        }
    }
}

void doom_game_tick(const SnesPadState *pad, uint8_t dt) {
    if (dt == 0u) dt = 1u;
    if (dt > 4u) dt = 4u;
    g_tick_cnt += dt;

    if (g_toast_t > 0u) {
        if (g_toast_t > dt) g_toast_t -= dt;
        else { g_toast_t = 0u; g_toast[0] = '\0'; g_top_dirty = 1u; }
    }
    if (g_pl.fire_cd > dt) g_pl.fire_cd -= dt; else g_pl.fire_cd = 0u;
    if (g_pl.muzzle_t > dt) g_pl.muzzle_t -= dt; else g_pl.muzzle_t = 0u;
    if (g_pl.anim_t > dt) {
        g_pl.anim_t -= dt;
        /* Super Shotgun break-action snap click on reload close! */
        if (g_pl.reload_sfx && g_pl.anim_t <= 14u) {
            g_pl.reload_sfx = 0u;
            doom_audio_trigger(SFX_DBCLS);
        }
    } else {
        g_pl.anim_t = 0u;
    }
    if (g_pl.hurt_t > dt) g_pl.hurt_t -= dt; else g_pl.hurt_t = 0u;
    if (g_pl.pickup_t > dt) g_pl.pickup_t -= dt; else g_pl.pickup_t = 0u;

    if (g_pl.health == 0u) {
        if (g_pl.respawn_t > dt) g_pl.respawn_t -= dt;
        else {
            g_pl.x_q4 = (int32_t)g_map.spawn_x << 4;
            g_pl.y_q4 = (int32_t)g_map.spawn_y * 16;
            g_pl.yaw  = g_map.spawn_yaw;
            g_pl.z    = sec_floor_world(point_in_sector(g_map.spawn_x, g_map.spawn_y));
            g_pl.health = 100u;
            g_pl.armor  = 50u;
            g_bar_dirty = 1u;
            set_toast_P(PSTR("RESPAWNED!"));
        }
        step_movers(dt);
        step_projectiles(dt);
        return;
    }

    uint16_t h = pad->held;
    uint16_t p = pad->pressed;
    uint8_t  k = pad->key;

    /* Render mode toggle: SELECT or M */
    if ((p & BTN_SELECT) || k == 'M') {
        g_render_mode = (uint8_t)((g_render_mode + 1u) % 3u);
        g_top_dirty = 1u;
    }

    /* Weapon cycle (Y / Q) or number keys 1..6; Music toggle (X / N) */
    if ((p & BTN_Y) || k == 'Q') cycle_weapon();
    if ((p & BTN_X) || k == 'N') {
        uint8_t on = doom_audio_music_toggle();
        set_toast_P(on ? PSTR("MUSIC ON") : PSTR("MUSIC OFF"));
    }
    if (k >= '1' && k <= '8') {
        uint8_t w = (uint8_t)(k - '1');
        if (g_pl.weapon_mask & (1u << w)) { g_pl.weapon = w; g_pl.anim_t = 0u; g_bar_dirty = 1u; }
    }

    /* Turning (Left/Right + SNES Mouse DX) */
    int16_t turn = 0;
    if ((h & BTN_LEFT) || k == KEY_LEFT)   turn += (int16_t)(460 * dt);
    if ((h & BTN_RIGHT) || k == KEY_RIGHT) turn -= (int16_t)(460 * dt);
    if (pad->mouse_present && pad->mouse_dx != 0) {
        turn -= (int16_t)pad->mouse_dx * 96;
    }
    g_pl.yaw = (uint16_t)(g_pl.yaw + (uint16_t)turn);

    /* Optional mouse vertical look */
    if (pad->mouse_present && pad->mouse_dy != 0) {
        int16_t np = (int16_t)g_pl.pitch_px - (pad->mouse_dy >> 1);
        if (np < -18) np = -18;
        if (np > 18)  np = 18;
        g_pl.pitch_px = (int8_t)np;
    }

    /* Forward / Back / Strafe */
    int16_t fwd = 0, strf = 0;
    if ((h & BTN_UP) || k == 'W' || k == KEY_UP)     fwd += 1;
    if ((h & BTN_DOWN) || k == 'S' || k == KEY_DOWN) fwd -= 1;
    if ((h & BTN_L) || k == 'A')                     strf -= 1;
    if ((h & BTN_R) || k == 'D')                     strf += 1;

    int16_t cy = cos_q8(g_pl.yaw);
    int16_t sy = sin_q8(g_pl.yaw);
    int32_t spd_q4 = (int32_t)26 * dt; /* ~1.6 half-Doom units / 60Hz tick = classic Doom run! */
    int32_t dx_q4 = (((int32_t)cy * fwd + (int32_t)sy * strf) * spd_q4) >> 8;
    int32_t dy_q4 = (((int32_t)sy * fwd - (int32_t)cy * strf) * spd_q4) >> 8;

    if (fwd != 0 || strf != 0) {
        int16_t old_px = (int16_t)(g_pl.x_q4 >> 4);
        int16_t old_py = (int16_t)(g_pl.y_q4 >> 4);
        move_with_slide(&g_pl.x_q4, &g_pl.y_q4, g_pl.z, dx_q4, dy_q4, PLAYER_RADIUS);
        check_walk_lifts(old_px, old_py, (int16_t)(g_pl.x_q4 >> 4), (int16_t)(g_pl.y_q4 >> 4));
        g_pl.bob_phase = (uint8_t)(g_pl.bob_phase + dt * 9u);
        if (g_pl.bob_amp < 16u) g_pl.bob_amp += 2u;
    } else if (g_pl.bob_amp > 0u) {
        g_pl.bob_amp = (g_pl.bob_amp > 2u) ? (uint8_t)(g_pl.bob_amp - 2u) : 0u;
    }

    /* Smooth floor Z tracking + nukage damage */
    uint8_t sec = point_in_sector((int16_t)(g_pl.x_q4 >> 4), (int16_t)(g_pl.y_q4 >> 4));
    int8_t fl = 0; uint8_t hurt_f = 0u;
    map_read_sec(sec, &fl, 0, &hurt_f);
    int16_t target_z = (int16_t)((int16_t)fl << g_map.z_shift);
    if (g_pl.z < target_z) {
        g_pl.z += (int16_t)(dt * 3);
        if (g_pl.z > target_z) g_pl.z = target_z;
    } else if (g_pl.z > target_z) {
        g_pl.z -= (int16_t)(dt * 4);
        if (g_pl.z < target_z) g_pl.z = target_z;
    }
    if (hurt_f) {
        g_pl.hurt_floor_t += dt;
        if (g_pl.hurt_floor_t >= 45u) {
            g_pl.hurt_floor_t = 0u;
            damage_player(5u);
        }
    } else {
        g_pl.hurt_floor_t = 0u;
    }

    /* Use doors/lifts (A / E / Right-Mouse) */
    if ((p & BTN_A) || k == 'E' || (pad->mouse_btn_pressed & MOUSE_BTN_RIGHT)) {
        try_use_action();
    }

    /* Fire weapon (B / Space / Left-Mouse) */
    if ((h & BTN_B) || k == ' ' || (pad->mouse_btn_held & MOUSE_BTN_LEFT)) {
        try_fire_weapon();
    }

    step_movers(dt);
    step_pickups(dt);
    step_projectiles(dt);
    step_particles(dt);
    step_bots(dt);
}

/* ==================== ESP8266 256-Color Render Pipeline ==================== */
static uint8_t pickup_sprite_id(uint8_t kind) {
    if (kind <= 3u) return SPR_WEAPON;
    if (kind <= 11u) return SPR_AMMO;
    if (kind <= 13u) return SPR_MEDKIT;
    return SPR_ARMOR;
}

static __attribute__((noinline)) uint16_t append_op(uint8_t *dst, uint16_t pos, const void *src, uint8_t len) {
    const uint8_t *s = (const uint8_t *)src;
    while (len--) dst[pos++] = *s++;
    return pos;
}

void doom_game_render_kick(uint8_t fps_now) {
    if (fps_now != g_last_fps) {
        g_last_fps = fps_now;
        g_top_dirty = 1u;
    }

    /* Compute active weapon animation frame (0..3) up front so single-frame mode can upload it */
    uint8_t wframe = 0u;
    if (g_pl.anim_t > 0u && g_pl.anim_max > 0u) {
        uint8_t el = (uint8_t)(g_pl.anim_max - g_pl.anim_t);
        if (g_pl.weapon == 4u) { /* Chaingun: alternating spinning barrel frames! */
            wframe = (g_pl.muzzle_t > 0u) ? (uint8_t)(1u + ((g_tick_cnt >> 2) & 1u)) : 3u;
        } else if (g_pl.weapon == 0u) { /* Knife: quick windup -> dramatic slash arc -> follow-through */
            wframe = (el < 3u) ? 1u : (el < 10u) ? 2u : 3u;
        } else if (g_pl.weapon == 3u) { /* Super Shotgun: blast -> break-open -> shell load -> snap */
            wframe = (el < 8u) ? 1u : (el < 22u) ? 2u : (el < 36u) ? 3u : 0u;
        } else {
            uint8_t q1 = (uint8_t)(g_pl.anim_max >> 2);
            uint8_t q2 = (uint8_t)(g_pl.anim_max >> 1) + (uint8_t)(q1 >> 1);
            wframe = (el <= q1) ? 1u : (el <= q2) ? 2u : 3u;
        }
    }

    /* Swap weapon sheet into ESP8266 Slot 9 from SPI RAM (4-frame on >=20K arena, 1-frame on 16K!) */
    if (g_pl.weapon < UZ_WEAPON_COUNT) {
        if (!g_weapon_single_frame) {
            if (g_pl.weapon != g_uploaded_weapon) {
                if (coproc_link_upload_weapon_spiram(UCP_SLOT_WEAPON,
                                                     SPIRAM_WEAPONS_BASE + (uint32_t)g_pl.weapon * UZ_WEAPON_PACKED_BYTES,
                                                     uz_weapon_pal, UZ_WEAPON_SHEET_BYTES)) {
                    g_uploaded_weapon = g_pl.weapon;
                }
            }
        } else if (g_pl.weapon != g_uploaded_weapon) {
            /* Tight ESP8266 arena: upload idle frame once on weapon switch (ZERO mid-shot UART stalls!) */
            uint32_t faddr = SPIRAM_WEAPONS_BASE
                           + (uint32_t)g_pl.weapon * UZ_WEAPON_PACKED_BYTES;
            if (coproc_link_upload_weapon_spiram(UCP_SLOT_WEAPON, faddr,
                                                 uz_weapon_pal, UZ_WEAPON_FRAME_BYTES)) {
                g_uploaded_weapon = g_pl.weapon;
                g_uploaded_wframe = 0u;
            }
        }
    }

    /* Reuse g_shared_scratch[0..287] for portal sprites (288 B) and [288..479] for pickup chunks (192 B)
     * — keeps 288 B off the ATmega644 stack! */
    coproc_portal_sprite_t *sprs = (coproc_portal_sprite_t *)g_shared_scratch;
    uint8_t n_spr = 0u;
    int16_t px = (int16_t)(g_pl.x_q4 >> 4);
    int16_t py = (int16_t)(g_pl.y_q4 >> 4);

    for (uint8_t i = 0; i < MAX_BOTS && n_spr < 24u; i++) {
        if (g_bots[i].health == 0u) continue;
        sprs[n_spr].x        = g_bots[i].x;
        sprs[n_spr].y        = g_bots[i].y;
        sprs[n_spr].z        = g_bots[i].z;
        sprs[n_spr].half_w   = 2u;  /* 8 half-Doom units */
        sprs[n_spr].height   = 7u;  /* 28 half-Doom units */
        /* 4-step Freedoom marine walk stride animation + attack/hurt frames! */
        uint8_t wstep = (uint8_t)(((g_tick_cnt >> 3) + i) & 3u);
        uint8_t walk_mat = (wstep == 0u) ? SPR_MARINE_WALK1
                         : (wstep == 2u) ? SPR_MARINE_WALK2 : SPR_MARINE_IDLE;
        sprs[n_spr].material = g_bots[i].hurt_t ? SPR_MARINE_HURT
                               : (g_bots[i].fire_t ? SPR_MARINE_FIRE : walk_mat);
        sprs[n_spr].flags    = COPROC_PSPR_TEXTURED | COPROC_PSPR_KEY_TRANS;
        sprs[n_spr].tex_off  = 0u;
        n_spr++;
    }

    for (uint8_t i = 0; i < MAX_PROJS && n_spr < 24u; i++) {
        if (!g_projs[i].active) continue;
        sprs[n_spr].x        = (int16_t)(g_projs[i].x_q4 >> 4);
        sprs[n_spr].y        = (int16_t)(g_projs[i].y_q4 >> 4);
        sprs[n_spr].z        = (int16_t)(g_projs[i].z - 4);
        sprs[n_spr].half_w   = 1u;
        sprs[n_spr].height   = 2u;
        sprs[n_spr].material = SPR_PROJ;
        sprs[n_spr].flags    = COPROC_PSPR_TEXTURED | COPROC_PSPR_KEY_TRANS;
        sprs[n_spr].tex_off  = 0u;
        n_spr++;
    }

    for (uint8_t i = 0; i < MAX_PARTICLES && n_spr < 24u; i++) {
        if (g_parts[i].ttl == 0u) continue;
        uint8_t knd = g_parts[i].kind;
        uint8_t mat, hw = 1u;
        int16_t pz = (int16_t)((g_parts[i].z_q2 >> 2) - 4);
        if (knd == 3u) {
            mat = SPR_RAIL;
        } else if (knd == 4u) {
            mat = SPR_GIB;
            hw = 2u;
            pz = (int16_t)(g_parts[i].z_q2 >> 2); /* sit flush on sector floor when settled */
        } else if (knd == 2u) {
            mat = SPR_BLOOD;
        } else if (knd == 1u || (knd == 0u && g_parts[i].ttl <= 5u)) {
            mat = SPR_PUFF;
            hw = 2u;
        } else {
            mat = SPR_SPARK;
        }
        sprs[n_spr].x        = (int16_t)(g_parts[i].x_q2 >> 2);
        sprs[n_spr].y        = (int16_t)(g_parts[i].y_q2 >> 2);
        sprs[n_spr].z        = pz;
        sprs[n_spr].half_w   = hw;
        sprs[n_spr].height   = 2u;
        sprs[n_spr].material = mat;
        sprs[n_spr].flags    = COPROC_PSPR_TEXTURED | COPROC_PSPR_KEY_TRANS;
        sprs[n_spr].tex_off  = 0u;
        n_spr++;
    }

    {
        uint32_t pbase = SPIRAM_MAP_BASE + (uint32_t)g_map.off_pickups;
        uint8_t *pk_buf = g_shared_scratch + 288u; /* 288 + 32*6 = 480 <= 592 B */
        for (uint8_t i = 0; i < g_map.pickup_count && n_spr < 24u; i += 32u) {
            uint8_t rem = (uint8_t)(g_map.pickup_count - i);
            uint8_t cnt = (rem > 32u) ? 32u : rem;
            spiram_read_block(pbase + (uint32_t)i * sizeof(UzPickupDef),
                              pk_buf, (uint16_t)cnt * sizeof(UzPickupDef));
            const UzPickupDef *pk = (const UzPickupDef *)pk_buf;
            for (uint8_t k = 0; k < cnt && n_spr < 24u; k++) {
                if (g_pickup_cd[i + k] > 0u) continue;
                if (dist_approx((int16_t)(pk[k].x - px), (int16_t)(pk[k].y - py)) > 260u) continue;
                sprs[n_spr].x        = pk[k].x;
                sprs[n_spr].y        = pk[k].y;
                sprs[n_spr].z        = sec_floor_world(pk[k].sector);
                sprs[n_spr].half_w   = 2u;
                sprs[n_spr].height   = 3u;
                sprs[n_spr].material = pickup_sprite_id(pk[k].kind);
                sprs[n_spr].flags    = COPROC_PSPR_TEXTURED | COPROC_PSPR_KEY_TRANS;
                sprs[n_spr].tex_off  = 0u;
                n_spr++;
            }
        }
    }

    uint8_t spr_fl = g_has_sprite_tex ? (uint8_t)(COPROC_PSPR_TEXTURED | COPROC_PSPR_KEY_TRANS) : 0u;
    for (uint8_t i = 0; i < n_spr; i++) {
        if (!g_has_sprite_tex) {
            sprs[i].flags = 0u;
            sprs[i].material = 10u; /* Crimson 4bpp fallback */
        } else {
            sprs[i].flags = spr_fl;
        }
    }

    /* 2. Build COPROC_CMD_PORTAL_RENDER packet */
    coproc_cmd_portal_render_t cmd;
    cmd.out_mode    = (!g_has_wall_tex || g_render_mode == 2u) ? COPROC_PORTAL_OUT_FB_SOLID : COPROC_PORTAL_OUT_FB_TEXTURED;
    cmd.flags       = COPROC_PORTAL_FMT_COMPACT | COPROC_PORTAL_FLAG_CLEAR_FB |
                      COPROC_PORTAL_FLAG_NS_SHADE |
                      (g_has_flats_tex ? COPROC_PORTAL_FLAG_TEX_FLATS : 0u) |
                      ((g_render_mode != 0u) ? COPROC_PORTAL_FLAG_OUTLINE : 0u);
    cmd.vert_slot   = UCP_SLOT_VERTS;
    cmd.node_slot   = UCP_SLOT_NODES;
    cmd.leaf_slot   = UCP_SLOT_LEAVES;
    cmd.seg_slot    = UCP_SLOT_SEGS;
    cmd.sector_slot = UCP_SLOT_SECTORS;
    cmd.aabb_slot   = 0xFFu;
    cmd.tex_slot    = UCP_SLOT_TEX;
    cmd.flat_slot   = g_has_flats_tex ? UCP_SLOT_FLATS : 0xFFu;
    cmd.sky_slot    = g_has_sky_tex   ? UCP_SLOT_SKY   : 0xFFu;
    cmd.pal_slot    = UCP_SLOT_PAL;
    /* 16x16 4bpp, scale_2x=1 (32 half-Doom units = 64 classic Doom units per tile!) */
    cmd.tex_wh_fmt  = COPROC_PTEX_FMT(1u, 1u, 2u, 1u, 0u);
    cmd.flat_wh_fmt = COPROC_PTEX_FMT(1u, 1u, 2u, 1u, 0u);
    /* 64x32 4bpp cylindrical Phobos skybox, tile_2x=1 */
    cmd.sky_wh_fmt  = COPROC_PTEX_FMT(2u, 1u, 2u, 1u, 0u);
    cmd.z_shift     = g_map.z_shift;
    cmd.root_node   = g_map.bsp_root;

    int8_t bob_z = (int8_t)((sin_q8((uint16_t)g_pl.bob_phase << 8) * (int16_t)g_pl.bob_amp) >> 11);
    uint8_t vh = g_coproc_info.fb_h ? g_coproc_info.fb_h : VIEW_H;
    cmd.cam_x       = px;
    cmd.cam_y       = py;
    cmd.cam_z       = (int16_t)(g_pl.z + PLAYER_EYE_Z + bob_z);
    cmd.yaw         = g_pl.yaw;
    cmd.pitch_px    = g_pl.pitch_px;
    cmd.focal       = (vh >= 80u) ? 72u : 64u; /* Crisp 85-deg FOV on 128x80 16-color! */
    cmd.near_z      = 3u;
    cmd.vp_w        = VIEW_W;
    cmd.vp_h        = vh;
    cmd.wire_color  = 1u;  /* Dark charcoal cel outline (4bpp index 1) */
    cmd.sky_color   = 14u; /* Deep navy fallback sky (4bpp index 14) */
    cmd.max_lines   = 0u;
    cmd.sprite_count = n_spr;
    cmd.light_bands = 8u;

    coproc_link_portal_render(&cmd, sprs, n_spr);

    /* 3. Batch 2D HUD overlays into g_shared_scratch[0..143] (weapon + muzzle + crosshair + tint!) */
    uint8_t *ops = g_shared_scratch;
    uint16_t pos = 0u;

    /* Weapon walk-bob & recoil kick */
    int16_t bob_x = (int16_t)((cos_q8((uint16_t)g_pl.bob_phase << 8) * (int16_t)g_pl.bob_amp) >> 10);
    int16_t bob_y = abs16((int16_t)((sin_q8((uint16_t)g_pl.bob_phase << 8) * (int16_t)g_pl.bob_amp) >> 11));
    int16_t kick  = (g_pl.muzzle_t > 0u) ? ((g_pl.weapon == 3u || g_pl.weapon == 7u) ? 4 : 2) : 0;
    int16_t slash_x = (g_weapon_single_frame && g_pl.weapon == 0u && g_pl.anim_t > 0u)
                    ? ((g_pl.anim_t > 7u) ? -8 : 8) : 0;
    int16_t wx = (int16_t)((VIEW_W / 2) - (UZ_WEAPON_W / 2) + bob_x + slash_x);
    int16_t wtuck = (vh >= 80u) ? 2 : (vh >= 72u) ? 3 : 4;
    int16_t wy = (int16_t)(vh - UZ_WEAPON_H + wtuck + bob_y + kick);

    /* Muzzle flash burst behind weapon barrel (4bpp palette indices: 9=cyan, 12=gold, 15=white) */
    if (g_pl.muzzle_t > 0u && g_pl.weapon != 0u) {
        coproc_fb_op_circle_t mc;
        mc.op     = COPROC_FB_OP_CIRCLE;
        mc.color  = (g_pl.weapon == 6u || g_pl.weapon == 7u) ? 9u : 12u;
        mc.flags  = 0u;
        mc.radius = (g_pl.weapon == 3u || g_pl.weapon == 7u) ? 13u
                  : (g_pl.weapon == 2u || g_pl.weapon == 5u) ? 10u : 7u;
        mc.cx     = (int16_t)(wx + 16);
        mc.cy     = (int16_t)(wy + 1);
        pos = append_op(ops, pos, &mc, sizeof(mc));

        mc.color  = 15u;
        mc.radius = (uint8_t)(mc.radius >> 1);
        pos = append_op(ops, pos, &mc, sizeof(mc));
    }

    /* First-person multi-frame weapon sprite (color-0 transparent, 4bpp palette indices!) */
    {
        coproc_fb_op_sprite_t sp;
        sp.op           = COPROC_FB_OP_SPRITE;
        sp.sheet_slot   = UCP_SLOT_WEAPON;
        sp.flags        = 0x01u; /* bit 0: color-0 transparent */
        sp.reserved     = 0u;
        sp.dst_x        = wx;
        sp.dst_y        = wy;
        sp.src_w        = UZ_WEAPON_W;
        sp.src_h        = UZ_WEAPON_H;
        sp.src_offset   = g_weapon_single_frame ? 0u : ((uint16_t)wframe * UZ_WEAPON_FRAME_BYTES);
        sp.sheet_stride = UZ_WEAPON_W;
        pos = append_op(ops, pos, &sp, sizeof(sp));
    }

    /* Crisp dark-haloed tactical crosshair at center of active 160x100 viewport */
    {
        int16_t cx = VIEW_W / 2;
        int16_t cy_c = (int16_t)(vh >> 1);
        coproc_fb_op_rect_t r;
        r.op = COPROC_FB_OP_RECT;
        /* Black halo (index 0) */
        r.color = 0u;
        r.x = cx - 4; r.y = cy_c - 1; r.w = 9; r.h = 3;
        pos = append_op(ops, pos, &r, sizeof(r));
        r.x = cx - 1; r.y = cy_c - 4; r.w = 3; r.h = 9;
        pos = append_op(ops, pos, &r, sizeof(r));
        /* Bright cross: cyan (9) for Railgun, gold (12) for Super Shotgun, green (7) default */
        r.color = (g_pl.weapon == 7u) ? 9u
                : (g_pl.weapon == 3u) ? 12u : 7u;
        r.x = cx - 3; r.y = cy_c; r.w = 7; r.h = 1;
        pos = append_op(ops, pos, &r, sizeof(r));
        r.x = cx; r.y = cy_c - 3; r.w = 1; r.h = 7;
        pos = append_op(ops, pos, &r, sizeof(r));
    }

    coproc_link_fb_draw_begin(ops, pos);
}

uint8_t doom_game_render_frame(uint8_t fps_now) {
    doom_game_render_kick(fps_now);
    return coproc_link_fb_draw_wait();
}

uint8_t doom_game_poll_hud(DoomHudState *out, uint8_t *out_top_dirty, uint8_t *out_bar_dirty) {
    /* Subtle periodic Doomguy eye-glance animation */
    static uint8_t last_face = 0xFFu;
    uint8_t face;
    if (g_pl.health == 0u) face = 5u;
    else if (g_pl.hurt_t > 0u) face = 4u;
    else if (g_pl.pickup_t > 0u) face = 3u;
    else {
        uint8_t ph = (uint8_t)((g_tick_cnt >> 6) & 3u);
        face = (ph == 1u) ? 1u : (ph == 3u) ? 2u : 0u;
    }
    if (face != last_face) {
        last_face = face;
        g_bar_dirty = 1u;
    }

    uint8_t td = g_top_dirty;
    uint8_t bd = g_bar_dirty;
    g_top_dirty = 0u;
    g_bar_dirty = 0u;

    /* Hardware 16-color palette tint for instant, zero-cost damage/pickup flashes */
    uint8_t ptint = g_pl.hurt_t ? 1u : (g_pl.pickup_t ? 2u : 0u);
    doom_hud_set_palette(ptint);

    if (out_top_dirty) *out_top_dirty = td;
    if (out_bar_dirty) *out_bar_dirty = bd;
    if (!td && !bd) return 0u;

    out->health      = g_pl.health;
    out->armor       = g_pl.armor;
    out->ammo        = g_pl.ammo[weapon_ammo_idx(g_pl.weapon)];
    out->weapon      = g_pl.weapon;
    out->weapon_mask = g_pl.weapon_mask;
    out->frags       = g_pl.frags;
    out->fps         = g_last_fps;
    out->render_mode = g_render_mode;
    out->face_state  = face;
    out->pal_tint    = ptint;
    for (uint8_t i = 0; i < sizeof(out->map_code); i++)  out->map_code[i]  = g_map.code[i];
    for (uint8_t i = 0; i < sizeof(out->map_title); i++) out->map_title[i] = g_map.title[i];
    for (uint8_t i = 0; i < sizeof(out->toast); i++)     out->toast[i]     = g_toast[i];
    return 1u;
}
