/*
 * duke_game.c - Deterministic 4-player UzeDuke gameplay engine backed by
 *               ESP8266 COPROC_CMD_PORTAL_RENDER + COPROC_CMD_FB_DRAW.
 *
 * Preserves UzeDuke's Build-engine signature mechanics in full 256-color 3D:
 *   - E1L1 SE7 one-way roof/start-shaft transporter
 *   - 9 vertical doors & 2 lotag-17 toggle floor elevators (live ESP patching)
 *   - 2 bathroom/backstage mirrors (live reflected player/projectile billboards)
 *   - 7 security cameras & 5 viewscreens (live camera POV rendered on ESP!)
 *   - Jetpack flight + Portable Medipack (deterministic across 4P netplay)
 *   - Jump + automatic air-tuck / low-clearance crouch
 *   - 5 Duke weapons (Pistol, Shotgun, Ripper Chaingun, RPG, Shrinker/Railgun)
 *   - 3D bouncing gibs + wall impact sparks + full 4-seat drop-in state sync
 */
#include "duke_game.h"
#include "duke_coproc.h"
#include "duke_audio.h"
#include "duke_assets_data.h"
#include "sd_pack.h"
#include "spiram.h"
#include "../network/DukeNet.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#include <string.h>

/* ==================== Quarter-Wave Sine Table (Q8: 0..256) ==================== */
static const uint16_t SIN_Q8[65] PROGMEM = {
      0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
     98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256
};

static int16_t sin_q8(uint16_t yaw) {
    uint8_t idx = (uint8_t)(yaw >> 8);
    uint8_t q = (uint8_t)(idx >> 6);
    uint8_t o = (uint8_t)(idx & 63u);
    int16_t v;
    if (q == 0u)      v = (int16_t)pgm_read_word(&SIN_Q8[o]);
    else if (q == 1u) v = (int16_t)pgm_read_word(&SIN_Q8[64u - o]);
    else if (q == 2u) v = -(int16_t)pgm_read_word(&SIN_Q8[o]);
    else              v = -(int16_t)pgm_read_word(&SIN_Q8[64u - o]);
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

/* ==================== Deterministic Gameplay State ==================== */
#define EYE_HEIGHT       24
#define EYE_HEIGHT_LOW   14
#define PLAYER_RADIUS    7
#define PLAYER_RADIUS_AIR 4
#define MAX_PROJS        6u
#define MAX_PARTICLES    6u
#define MAX_BILLBOARDS   20u

enum { WPN_PISTOL = 0, WPN_SHOTGUN = 1, WPN_CHAINGUN = 2, WPN_ROCKET = 3, WPN_PLASMA = 4 };

typedef struct {
    int32_t  x_q4, y_q4;
    int16_t  z_q4;
    int16_t  vz_q4;
    uint16_t yaw;
    int8_t   pitch_px;
    uint8_t  active;
    uint8_t  is_bot;
    uint8_t  health;
    uint8_t  armor;
    uint8_t  weapon;
    uint8_t  weapon_mask;
    uint16_t ammo[4];       /* 0=bullets, 1=shells, 2=rockets, 3=cells */
    uint8_t  fire_cd;
    uint8_t  muzzle_t;
    uint8_t  bob_ph;
    uint8_t  pain_t;
    uint8_t  pickup_t;
    uint8_t  respawn_t;
    uint8_t  frags;
    uint8_t  jet_fuel;
    uint8_t  jet_active;
    uint8_t  med_charge;
    uint8_t  turn_hold;
    uint8_t  prev_inp;
    uint8_t  prev_aux;
    uint8_t  tp_cd;
    uint8_t  bot_timer;
    uint8_t  bot_strafe;
} DukePlayer;

typedef struct {
    int16_t x, y, z;
    int16_t vx, vy, vz;
    uint8_t active;
    uint8_t kind;   /* 0=rocket, 1=plasma */
    uint8_t owner;  /* 0..3 */
    uint8_t ttl;
} DukeProj;

typedef struct {
    int16_t x, y, z;
    int8_t  vx, vy, vz;
    uint8_t life;
    uint8_t col;
    uint8_t size;
    uint8_t kind;   /* 0=spark, 1=blood, 2=gib */
} DukeParticle;

typedef struct {
    uint8_t state;  /* 0=closed, 1=opening, 2=open, 3=closing */
    uint8_t timer;
    int8_t  cur_z;
    int8_t  open_z;
    int8_t  closed_z;
    uint8_t sector;
} DukeDoorState;

typedef struct {
    uint8_t state;  /* 0=bottom, 1=rising, 2=top, 3=lowering */
    uint8_t timer;
    int8_t  cur_z;
    int8_t  bot_z;
    int8_t  top_z;
    uint8_t sector;
    uint8_t toggle;
} DukeLiftState;

static DukeMapHeader  g_map;
static DukePlayer     g_pl[DUKE_MAX_PLAYERS];
static DukeProj       g_projs[MAX_PROJS];
static DukeDoorState  g_doors[DUKE_MAX_DOORS];
static DukeLiftState  g_lifts[DUKE_MAX_LIFTS];
static uint8_t        g_pickup_cd[DUKE_MAX_PICKUPS];
static int8_t         g_pickup_zc[DUKE_MAX_PICKUPS];
static uint16_t       g_sim_tick;
static uint16_t       g_rng = 0x1337u;
static uint8_t        g_frag_limit;
static uint8_t        g_match_over;
static uint8_t        g_match_winner;
static uint8_t        g_active_mask;

/* Local presentation-only state (not synced in network snapshot) */
static DukeParticle   g_parts[MAX_PARTICLES];
static uint8_t        g_mode;          /* 0=online, 1=bot DM, 2=solo */
static uint8_t        g_local_seat;
static uint8_t        g_render_mode;   /* 0=TEX, 1=TEX+OUT, 2=SOLID */
static uint8_t        g_has_textures;  /* 1 if ESP arena had room for TEX/FLATS/SKY */
static uint8_t        g_has_wpn_slot;  /* 1 if ESP arena had room for 8bpp weapon slot */
static uint8_t        g_uploaded_wpn = 0xFFu;
static uint8_t        g_cam_active;    /* 0=normal POV, 1..N=security camera */
static uint8_t        g_rail_t;
static uint8_t        g_top_dirty = 1u;
static uint8_t        g_bar_dirty = 1u;
static uint8_t        g_last_fps;
static char           g_toast[24];
static uint8_t        g_toast_t;
static uint8_t        g_local_pitch_prev;
static int8_t         g_local_pitch_px;
static uint8_t        g_prev_raw_btn;

/* Small 4-entry SPI RAM sector cache */
typedef struct { uint8_t valid, sec; int8_t fl, cl; uint8_t hurt; } SecCache;
static SecCache g_scache[4];
static uint8_t  g_scache_next;

extern volatile uint8_t g_vp_palette;

static void scache_invalidate(void) {
    for (uint8_t i = 0; i < 4u; i++) g_scache[i].valid = 0u;
    g_scache_next = 0u;
}

static uint16_t rng_next(void) {
    uint16_t x = g_rng;
    x ^= (uint16_t)(x << 7);
    x ^= (uint16_t)(x >> 9);
    x ^= (uint16_t)(x << 8);
    g_rng = x ? x : 0xACE1u;
    return g_rng;
}

static void set_toast_P(const char *ps) {
    uint8_t i = 0u;
    while (i < 23u) {
        char c = (char)pgm_read_byte(ps + i);
        g_toast[i++] = c;
        if (!c) break;
    }
    g_toast[23] = '\0';
    g_toast_t = 90u;
    g_top_dirty = 1u;
}

/* ==================== Map SPI RAM Helpers ==================== */
static void map_read_sec(uint8_t sec, int8_t *out_fl, int8_t *out_cl, uint8_t *out_hurt) {
    if (sec >= g_map.sector_count) {
        if (out_fl) *out_fl = 0;
        if (out_cl) *out_cl = 16;
        if (out_hurt) *out_hurt = 0u;
        return;
    }
    for (uint8_t i = 0; i < 4u; i++) {
        if (g_scache[i].valid && g_scache[i].sec == sec) {
            if (out_fl) *out_fl = g_scache[i].fl;
            if (out_cl) *out_cl = g_scache[i].cl;
            if (out_hurt) *out_hurt = g_scache[i].hurt;
            return;
        }
    }
    uint8_t s4[4];
    spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_sectors + (uint32_t)sec * 4u, s4, 4u);
    uint8_t hurt = 0u;
    spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_sec_hurt + sec, &hurt, 1u);
    uint8_t sl = g_scache_next;
    g_scache_next = (uint8_t)((sl + 1u) & 3u);
    g_scache[sl].valid = 1u;
    g_scache[sl].sec   = sec;
    g_scache[sl].fl    = (int8_t)s4[0];
    g_scache[sl].cl    = (int8_t)s4[1];
    g_scache[sl].hurt  = hurt;
    if (out_fl) *out_fl = (int8_t)s4[0];
    if (out_cl) *out_cl = (int8_t)s4[1];
    if (out_hurt) *out_hurt = hurt;
}

static uint8_t point_in_sector(int16_t x, int16_t y) {
    uint16_t nid = g_map.bsp_root;
    for (uint8_t g = 0u; g < 64u; g++) {
        if (nid & COPROC_PNODE9_LEAF) {
            uint16_t lidx = (uint16_t)(nid & 0x07FFu);
            if (lidx >= g_map.leaf_count) return 0u;
            uint8_t sec = 0u;
            spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_leaf_sec + lidx, &sec, 1u);
            return sec;
        }
        if (nid >= g_map.node_count) return 0u;
        coproc_portal_node9_t nd;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_nodes + (uint32_t)nid * 9u,
                          (uint8_t *)&nd, sizeof(nd));
        int32_t cross = (int32_t)nd.dy * ((int32_t)x - nd.x) -
                        (int32_t)nd.dx * ((int32_t)y - nd.y);
        uint16_t c0 = (uint16_t)(nd.c0_lo | ((uint16_t)(nd.c_hi & 0x0Fu) << 8));
        uint16_t c1 = (uint16_t)(nd.c1_lo | ((uint16_t)(nd.c_hi >> 4) << 8));
        nid = (cross > 0) ? c0 : c1;
    }
    return 0u;
}

static int16_t sec_floor_world(uint8_t sec) {
    for (uint8_t l = 0; l < g_map.lift_count && l < DUKE_MAX_LIFTS; l++) {
        if (g_lifts[l].sector == sec) return (int16_t)((int16_t)g_lifts[l].cur_z << g_map.z_shift);
    }
    int8_t fl = 0;
    map_read_sec(sec, &fl, 0, 0);
    return (int16_t)((int16_t)fl << g_map.z_shift);
}

static int16_t sec_ceil_world(uint8_t sec) {
    for (uint8_t d = 0; d < g_map.door_count && d < DUKE_MAX_DOORS; d++) {
        if (g_doors[d].sector == sec) return (int16_t)((int16_t)g_doors[d].cur_z << g_map.z_shift);
    }
    int8_t cl = 16;
    map_read_sec(sec, 0, &cl, 0);
    return (int16_t)((int16_t)cl << g_map.z_shift);
}

static void patch_sector_z(uint8_t sec, uint8_t is_ceil, int8_t new_z) {
    if (sec >= g_map.sector_count) return;
    uint8_t s4[4];
    uint32_t spi_ofs = SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_sectors + (uint32_t)sec * 4u;
    spiram_read_block(spi_ofs, s4, 4u);
    if (is_ceil) s4[1] = (uint8_t)new_z;
    else         s4[0] = (uint8_t)new_z;
    spiram_write_block(spi_ofs, s4, 4u);
    scache_invalidate();
    if (g_coproc_info.ready) {
        if (g_mode == 0u) DukeNetPauseForCoproc();
        duke_coproc_patch_ram(UCP_SLOT_SECTORS, COPROC_BUF_RAW,
                              (uint16_t)((uint16_t)sec * 4u),
                              (uint16_t)((uint16_t)g_map.sector_count * 4u),
                              s4, 4u);
    }
}

/* ==================== Collision & Raycast ==================== */
static uint8_t edge_is_passable(uint8_t tag, int16_t cur_z, uint8_t is_ray) {
    if (tag == 0xFFu || tag == 0xFEu) return 0u; /* Solid wall or mirror plane */
    if (tag < g_map.door_count && tag < DUKE_MAX_DOORS) {
        DukeDoorState *d = &g_doors[tag];
        return (d->cur_z >= (int8_t)(d->closed_z + 4)) ? 1u : 0u;
    }
    if ((tag & 0x80u) != 0u) {
        if (is_ray) return 1u;
        uint8_t lid = (uint8_t)(tag & 0x7Fu);
        if (lid < g_map.lift_count && lid < DUKE_MAX_LIFTS) {
            int16_t lz = (int16_t)((int16_t)g_lifts[lid].cur_z << g_map.z_shift);
            return (lz <= (int16_t)(cur_z + 18)) ? 1u : 0u;
        }
    }
    return 0u;
}

static uint8_t point_hits_seg(int16_t px, int16_t py, int16_t x0, int16_t y0,
                              int16_t x1, int16_t y1, int16_t r) {
    int16_t minx = (x0 < x1 ? x0 : x1) - r;
    int16_t maxx = (x0 > x1 ? x0 : x1) + r;
    if (px < minx || px > maxx) return 0u;
    int16_t miny = (y0 < y1 ? y0 : y1) - r;
    int16_t maxy = (y0 > y1 ? y0 : y1) + r;
    if (py < miny || py > maxy) return 0u;

    int32_t dx = (int32_t)x1 - x0;
    int32_t dy = (int32_t)y1 - y0;
    int32_t len2 = dx * dx + dy * dy;
    int32_t wx = (int32_t)px - x0;
    int32_t wy = (int32_t)py - y0;
    int32_t r2 = (int32_t)r * r;
    if (len2 <= 0) return (wx * wx + wy * wy < r2) ? 1u : 0u;

    int32_t dot = wx * dx + wy * dy;
    int32_t cx, cy;
    if (dot <= 0)        { cx = x0; cy = y0; }
    else if (dot >= len2){ cx = x1; cy = y1; }
    else {
        cx = x0 + (int32_t)((dot * dx) / len2);
        cy = y0 + (int32_t)((dot * dy) / len2);
    }
    int32_t ddx = (int32_t)px - cx;
    int32_t ddy = (int32_t)py - cy;
    return (ddx * ddx + ddy * ddy < r2) ? 1u : 0u;
}

static uint16_t col_edge_bsearch(int16_t min_x0) {
    uint16_t lo = 0u, hi = g_map.col_edge_count;
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_col_edges;
    while (lo < hi) {
        uint16_t mid = (uint16_t)((lo + hi) >> 1);
        int16_t mx = 0;
        spiram_read_block(base + (uint32_t)mid * sizeof(DukeColEdge), (uint8_t *)&mx, 2u);
        if (mx < min_x0) lo = (uint16_t)(mid + 1u);
        else             hi = mid;
    }
    return lo;
}

static __attribute__((noinline)) uint8_t can_stand_at(int16_t x, int16_t y, int16_t cur_z, int16_t r, uint8_t airborne) {
    uint8_t sec = point_in_sector(x, y);
    int16_t fl = sec_floor_world(sec);
    int16_t cl = sec_ceil_world(sec);
    int16_t need_h = airborne ? 12 : 16; /* Automatic air-tuck / low-room crouch! */
    if ((int16_t)(cl - fl) < need_h) return 0u;
    if (fl > (int16_t)(cur_z + (airborne ? 24 : 16))) return 0u;

    int16_t xlo = (int16_t)(x - r);
    int16_t xhi = (int16_t)(x + r);
    int16_t ylo = (int16_t)(y - r);
    int16_t yhi = (int16_t)(y + r);

    /* O(log N) X-band binary search + 21-edge (189 B) SPI RAM bursts into g_shared_scratch! */
    uint16_t total = g_map.col_edge_count;
    uint16_t i = col_edge_bsearch((int16_t)(xlo - 256));
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_col_edges;
    while (i < total) {
        uint8_t n = ((uint16_t)(total - i) > 21u) ? 21u : (uint8_t)(total - i);
        spiram_read_block(base + (uint32_t)i * sizeof(DukeColEdge),
                          g_shared_scratch, (uint16_t)n * sizeof(DukeColEdge));
        const DukeColEdge *ce = (const DukeColEdge *)g_shared_scratch;
        for (uint8_t k = 0u; k < n; k++) {
            if (ce[k].x0 > xhi) return 1u;
            if (ce[k].x1 < xlo) continue;
            if ((ce[k].y0 < ylo && ce[k].y1 < ylo) || (ce[k].y0 > yhi && ce[k].y1 > yhi)) continue;
            if (edge_is_passable(ce[k].tag, cur_z, 0u)) continue;
            if (point_hits_seg(x, y, ce[k].x0, ce[k].y0, ce[k].x1, ce[k].y1, r)) return 0u;
        }
        i = (uint16_t)(i + n);
    }
    return 1u;
}

static void move_with_slide(int32_t *x_q4, int32_t *y_q4, int16_t z,
                            int16_t dx_q4, int16_t dy_q4, int16_t r, uint8_t airborne) {
    int32_t nx = *x_q4 + dx_q4;
    int32_t ny = *y_q4 + dy_q4;
    if (can_stand_at((int16_t)(nx >> 4), (int16_t)(ny >> 4), z, r, airborne)) {
        *x_q4 = nx; *y_q4 = ny; return;
    }
    if (dx_q4 != 0 && can_stand_at((int16_t)(nx >> 4), (int16_t)(*y_q4 >> 4), z, r, airborne)) {
        *x_q4 = nx; return;
    }
    if (dy_q4 != 0 && can_stand_at((int16_t)(*x_q4 >> 4), (int16_t)(ny >> 4), z, r, airborne)) {
        *y_q4 = ny;
    }
}

static uint16_t raycast_wall_hit(int16_t ox, int16_t oy, int16_t dx, int16_t dy,
                                 uint16_t max_dist, int16_t *out_hx, int16_t *out_hy) {
    uint16_t best_d = max_dist;
    int16_t ex = (int16_t)(ox + ((int32_t)dx * max_dist >> 8));
    int16_t ey = (int16_t)(oy + ((int32_t)dy * max_dist >> 8));
    int16_t bx = ex, by = ey;
    int32_t rdx = (int32_t)ex - ox;
    int32_t rdy = (int32_t)ey - oy;

    int16_t rxlo = (ox < ex) ? ox : ex;
    int16_t rxhi = (ox > ex) ? ox : ex;
    int16_t rylo = (oy < ey) ? oy : ey;
    int16_t ryhi = (oy > ey) ? oy : ey;

    uint16_t total = g_map.col_edge_count;
    uint16_t i = col_edge_bsearch((int16_t)(rxlo - 256));
    uint32_t base = SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_col_edges;
    while (i < total) {
        uint8_t n = ((uint16_t)(total - i) > 21u) ? 21u : (uint8_t)(total - i);
        spiram_read_block(base + (uint32_t)i * sizeof(DukeColEdge),
                          g_shared_scratch, (uint16_t)n * sizeof(DukeColEdge));
        const DukeColEdge *ce = (const DukeColEdge *)g_shared_scratch;
        for (uint8_t k = 0u; k < n; k++) {
            if (ce[k].x0 > rxhi) goto ray_done;
            if (ce[k].x1 < rxlo) continue;
            if ((ce[k].y0 < rylo && ce[k].y1 < rylo) || (ce[k].y0 > ryhi && ce[k].y1 > ryhi)) continue;
            if (edge_is_passable(ce[k].tag, 0, 1u)) continue;
            int32_t sx = (int32_t)ce[k].x1 - ce[k].x0;
            int32_t sy = (int32_t)ce[k].y1 - ce[k].y0;
            int32_t den = rdx * sy - rdy * sx;
            if (den == 0) continue;
            int32_t qx = (int32_t)ce[k].x0 - ox;
            int32_t qy = (int32_t)ce[k].y0 - oy;
            int32_t t_num = qx * sy - qy * sx;
            int32_t u_num = qx * rdy - qy * rdx;
            if (den > 0) {
                if (t_num < 0 || t_num > den || u_num < 0 || u_num > den) continue;
            } else {
                if (t_num > 0 || t_num < den || u_num > 0 || u_num < den) continue;
            }
            uint16_t d = (uint16_t)(((int32_t)max_dist * t_num) / den);
            if (d < best_d) {
                best_d = d;
                bx = (int16_t)(ox + (rdx * t_num) / den);
                by = (int16_t)(oy + (rdy * t_num) / den);
            }
        }
        i = (uint16_t)(i + n);
    }
ray_done:
    if (out_hx) *out_hx = bx;
    if (out_hy) *out_hy = by;
    return best_d;
}

/* ==================== Particles & Combat ==================== */
static void spawn_particle(int16_t x, int16_t y, int16_t z,
                           int8_t vx, int8_t vy, int8_t vz,
                           uint8_t col, uint8_t size, uint8_t life, uint8_t kind) {
    uint8_t slot = 0u;
    uint8_t min_life = 255u;
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (g_parts[i].life == 0u) { slot = i; break; }
        if (g_parts[i].life < min_life) { min_life = g_parts[i].life; slot = i; }
    }
    g_parts[slot].x = x; g_parts[slot].y = y; g_parts[slot].z = z;
    g_parts[slot].vx = vx; g_parts[slot].vy = vy; g_parts[slot].vz = vz;
    g_parts[slot].col = col; g_parts[slot].size = size;
    g_parts[slot].life = life; g_parts[slot].kind = kind;
}

static void spawn_gibs(int16_t x, int16_t y, int16_t z) {
    for (uint8_t i = 0u; i < 6u; i++) {
        uint16_t r = rng_next();
        int8_t vx = (int8_t)(((int8_t)(r & 15u)) - 7);
        int8_t vy = (int8_t)(((int8_t)((r >> 4) & 15u)) - 7);
        int8_t vz = (int8_t)(5 + ((r >> 8) & 7u));
        spawn_particle(x, y, (int16_t)(z + 12), vx, vy, vz,
                       (i & 1u) ? RGB332(6, 0, 0) : RGB332(7, 2, 0), 4u, 28u, 2u);
    }
}

static void spawn_player(uint8_t pi) {
    DukePlayer *p = &g_pl[pi];
    int16_t sx = g_map.spawn_x;
    int16_t sy = g_map.spawn_y;
    uint16_t syaw = g_map.spawn_yaw;
    if (g_map.dm_start_count > 0u) {
        uint8_t idx = (uint8_t)((pi + (g_sim_tick >> 3)) % g_map.dm_start_count);
        DukeDmStart ds;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_dm_starts + (uint32_t)idx * sizeof(ds),
                          (uint8_t *)&ds, sizeof(ds));
        sx = ds.x; sy = ds.y; syaw = (uint16_t)((uint16_t)ds.angle8 << 8);
    }
    uint8_t sec = point_in_sector(sx, sy);
    int16_t fl = sec_floor_world(sec);
    p->x_q4 = (int32_t)sx << 4;
    p->y_q4 = (int32_t)sy << 4;
    p->z_q4 = (int16_t)(fl << 4);
    p->vz_q4 = 0;
    p->yaw = syaw;
    p->pitch_px = 0;
    p->health = 100u;
    p->armor = 50u;
    p->weapon = WPN_SHOTGUN;
    /* All 5 weapons unlocked with generous Duke ammo + full Jetpack & Medipack on E1L1! */
    p->weapon_mask = 0x1Fu;
    p->ammo[0] = 100u; /* bullets */
    p->ammo[1] = 32u;  /* shells */
    p->ammo[2] = 16u;  /* rockets */
    p->ammo[3] = 40u;  /* cells */
    p->fire_cd = 0u;
    p->muzzle_t = 0u;
    p->pain_t = 0u;
    p->pickup_t = 0u;
    p->respawn_t = 0u;
    p->jet_fuel = (g_map.flags & 1u) ? 100u : 50u;
    p->jet_active = 0u;
    p->med_charge = 100u;
    p->tp_cd = 0u;
}

static void damage_player(uint8_t victim, uint8_t attacker, uint8_t dmg, uint8_t force_gib) {
    DukePlayer *v = &g_pl[victim];
    if (!v->active || v->respawn_t > 0u || g_match_over) return;
    uint8_t absorb = (uint8_t)(dmg >> 1);
    if (absorb > v->armor) absorb = v->armor;
    v->armor = (uint8_t)(v->armor - absorb);
    uint8_t hp_dmg = (uint8_t)(dmg - absorb);
    v->pain_t = 10u;

    if (hp_dmg >= v->health) {
        v->health = 0u;
        v->respawn_t = 45u; /* 1.5s respawn */
        v->jet_active = 0u;
        if (victim == g_local_seat) g_cam_active = 0u;
        if (attacker < DUKE_MAX_PLAYERS && attacker != victim) {
            g_pl[attacker].frags++;
            if (attacker == g_local_seat) {
                set_toast_P(PSTR("FRAG! HAIL TO THE KING!"));
                duke_audio_trigger(force_gib ? SFX_GIB : SFX_KILL);
            }
            if (g_frag_limit > 0u && g_pl[attacker].frags >= g_frag_limit) {
                g_match_over = 1u;
                g_match_winner = attacker;
            }
        }
        if (victim == g_local_seat) {
            duke_audio_trigger(SFX_HURT);
            set_toast_P(PSTR("ELIMINATED - RESPAWNING"));
        }
        spawn_gibs((int16_t)(v->x_q4 >> 4), (int16_t)(v->y_q4 >> 4), (int16_t)(v->z_q4 >> 4));
    } else {
        v->health = (uint8_t)(v->health - hp_dmg);
        if (victim == g_local_seat) duke_audio_trigger(SFX_HURT);
    }
    if (victim == g_local_seat || attacker == g_local_seat) g_bar_dirty = 1u;
}

static void fire_hitscan(uint8_t shooter, uint16_t yaw, uint8_t dmg, uint8_t is_rail) {
    DukePlayer *p = &g_pl[shooter];
    int16_t ox = (int16_t)(p->x_q4 >> 4);
    int16_t oy = (int16_t)(p->y_q4 >> 4);
    int16_t oz = (int16_t)((p->z_q4 >> 4) + EYE_HEIGHT);
    int16_t dx = cos_q8(yaw);
    int16_t dy = sin_q8(yaw);
    int16_t hx = ox, hy = oy;
    uint16_t wall_d = raycast_wall_hit(ox, oy, dx, dy, 640u, &hx, &hy);

    uint8_t hit_p = 0xFFu;
    uint16_t best_d = wall_d;
    for (uint8_t i = 0; i < DUKE_MAX_PLAYERS; i++) {
        if (i == shooter || !g_pl[i].active || g_pl[i].respawn_t > 0u) continue;
        int16_t tx = (int16_t)((g_pl[i].x_q4 >> 4) - ox);
        int16_t ty = (int16_t)((g_pl[i].y_q4 >> 4) - oy);
        int32_t fwd = ((int32_t)tx * dx + (int32_t)ty * dy) >> 8;
        if (fwd <= 4 || (uint16_t)fwd >= best_d) continue;
        int32_t lat = ((int32_t)tx * dy - (int32_t)ty * dx) >> 8;
        if (lat < 0) lat = -lat;
        if (lat <= 14) {
            best_d = (uint16_t)fwd;
            hit_p = i;
        }
    }

    if (hit_p != 0xFFu) {
        damage_player(hit_p, shooter, dmg, is_rail);
        spawn_particle((int16_t)(g_pl[hit_p].x_q4 >> 4), (int16_t)(g_pl[hit_p].y_q4 >> 4),
                       (int16_t)((g_pl[hit_p].z_q4 >> 4) + 16), 0, 0, 3,
                       RGB332(7, 0, 0), 3u, 12u, 1u);
    } else if (wall_d < 640u) {
        spawn_particle(hx, hy, oz, 0, 0, 2,
                       is_rail ? RGB332(2, 7, 3) : RGB332(7, 6, 1), 3u, 10u, 0u);
    }
}

static void spawn_proj(uint8_t owner, uint8_t kind) {
    DukePlayer *p = &g_pl[owner];
    uint8_t slot = 0xFFu;
    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        if (!g_projs[i].active) { slot = i; break; }
    }
    if (slot == 0xFFu) slot = 0u;
    int16_t dx = cos_q8(p->yaw);
    int16_t dy = sin_q8(p->yaw);
    int16_t spd = (kind == 0u) ? 14 : 18;
    g_projs[slot].active = 1u;
    g_projs[slot].kind   = kind;
    g_projs[slot].owner  = owner;
    g_projs[slot].x      = (int16_t)((p->x_q4 >> 4) + ((dx * 10) >> 8));
    g_projs[slot].y      = (int16_t)((p->y_q4 >> 4) + ((dy * 10) >> 8));
    g_projs[slot].z      = (int16_t)((p->z_q4 >> 4) + 18);
    g_projs[slot].vx     = (int16_t)((dx * spd) >> 8);
    g_projs[slot].vy     = (int16_t)((dy * spd) >> 8);
    g_projs[slot].vz     = (int16_t)(p->pitch_px >> 2);
    g_projs[slot].ttl    = 90u;
}

static void fire_weapon(uint8_t pi) {
    DukePlayer *p = &g_pl[pi];
    if (p->fire_cd > 0u || p->respawn_t > 0u) return;
    uint8_t w = p->weapon;
    uint8_t ai = (w == WPN_PISTOL || w == WPN_CHAINGUN) ? 0u :
                 (w == WPN_SHOTGUN) ? 1u : (w == WPN_ROCKET) ? 2u : 3u;
    if (w != WPN_PISTOL && p->ammo[ai] == 0u) {
        p->weapon = WPN_PISTOL;
        w = WPN_PISTOL;
        if (pi == g_local_seat) g_bar_dirty = 1u;
    }
    if (w != WPN_PISTOL && p->ammo[ai] > 0u) p->ammo[ai]--;
    p->muzzle_t = 3u;

    if (w == WPN_PISTOL) {
        p->fire_cd = 7u;
        fire_hitscan(pi, p->yaw, 16u, 0u);
        if (pi == g_local_seat) duke_audio_trigger(SFX_PISTOL);
    } else if (w == WPN_SHOTGUN) {
        p->fire_cd = 15u;
        for (int8_t s = -2; s <= 2; s++) {
            fire_hitscan(pi, (uint16_t)(p->yaw + (int16_t)s * 340), 12u, 0u);
        }
        if (pi == g_local_seat) duke_audio_trigger(SFX_SHOTGUN);
    } else if (w == WPN_CHAINGUN) {
        p->fire_cd = 3u;
        int16_t jitter = (int16_t)(((int16_t)(rng_next() & 7u) - 3) * 160);
        fire_hitscan(pi, (uint16_t)(p->yaw + jitter), 14u, 0u);
        if (pi == g_local_seat) duke_audio_trigger(SFX_CHAINGUN);
    } else if (w == WPN_ROCKET) {
        p->fire_cd = 18u;
        spawn_proj(pi, 0u);
        if (pi == g_local_seat) duke_audio_trigger(SFX_ROCKET);
    } else {
        /* WPN_PLASMA / Shrinker Railgun */
        p->fire_cd = 16u;
        fire_hitscan(pi, p->yaw, 55u, 1u);
        if (pi == g_local_seat) {
            g_rail_t = 5u;
            duke_audio_trigger(SFX_RAIL);
        }
    }
    if (pi == g_local_seat) g_bar_dirty = 1u;
}

/* ==================== Doors, Elevators, Viewscreens, Transports ==================== */
static void try_use_action(uint8_t pi) {
    DukePlayer *p = &g_pl[pi];
    int16_t px = (int16_t)(p->x_q4 >> 4);
    int16_t py = (int16_t)(p->y_q4 >> 4);

    /* 1. Security Viewscreens (local player only, Build maps with cameras) */
    if (pi == g_local_seat && g_map.camera_count > 0u) {
        if (g_cam_active > 0u) {
            g_cam_active = (uint8_t)((g_cam_active % g_map.camera_count) + 1u);
            duke_audio_trigger(SFX_CAMERA);
            g_top_dirty = 1u;
            return;
        }
        for (uint8_t vi = 0u; vi < g_map.viewscreen_count && vi < DUKE_MAX_VIEWSCREENS; vi++) {
            DukeViewscreenCfg vs;
            spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_viewscreens + (uint32_t)vi * sizeof(vs),
                              (uint8_t *)&vs, sizeof(vs));
            if (dist_approx((int16_t)(px - vs.x), (int16_t)(py - vs.y)) <= 48u) {
                g_cam_active = 1u;
                duke_audio_trigger(SFX_CAMERA);
                g_top_dirty = 1u;
                return;
            }
        }
    }

    /* 2. Doors (proximity check on door triggers) */
    for (uint16_t ti = 0u; ti < g_map.door_trig_count; ti++) {
        DukeTrigEdge tr;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_door_trigs + (uint32_t)ti * sizeof(tr),
                          (uint8_t *)&tr, sizeof(tr));
        int16_t mx = (int16_t)((tr.x0 + tr.x1) >> 1);
        int16_t my = (int16_t)((tr.y0 + tr.y1) >> 1);
        if (dist_approx((int16_t)(px - mx), (int16_t)(py - my)) <= 52u && tr.id < g_map.door_count) {
            DukeDoorState *d = &g_doors[tr.id];
            if (d->state == 0u || d->state == 3u) {
                d->state = 1u;
                if (pi == g_local_seat) {
                    duke_audio_trigger(SFX_DOOR);
                    set_toast_P(PSTR("DOOR OPENING"));
                }
            }
            return;
        }
    }

    /* 3. Elevators / Lifts (Build lotag 17 toggle or Doom auto-return) */
    for (uint16_t ti = 0u; ti < g_map.lift_trig_count; ti++) {
        DukeTrigEdge tr;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_lift_trigs + (uint32_t)ti * sizeof(tr),
                          (uint8_t *)&tr, sizeof(tr));
        int16_t mx = (int16_t)((tr.x0 + tr.x1) >> 1);
        int16_t my = (int16_t)((tr.y0 + tr.y1) >> 1);
        if (dist_approx((int16_t)(px - mx), (int16_t)(py - my)) <= 56u && tr.id < g_map.lift_count) {
            DukeLiftState *l = &g_lifts[tr.id];
            if (l->state == 0u || l->state == 3u) l->state = 1u;
            else                                  l->state = 3u;
            if (pi == g_local_seat) {
                duke_audio_trigger(SFX_LIFT);
                set_toast_P(PSTR("ELEVATOR ACTIVATED"));
            }
            return;
        }
    }
}

static void step_movers(void) {
    /* Doors */
    for (uint8_t i = 0u; i < g_map.door_count && i < DUKE_MAX_DOORS; i++) {
        DukeDoorState *d = &g_doors[i];
        int8_t prev = d->cur_z;
        if (d->state == 1u) {
            d->cur_z = (int8_t)(d->cur_z + 2);
            if (d->cur_z >= d->open_z) { d->cur_z = d->open_z; d->state = 2u; d->timer = 120u; }
        } else if (d->state == 2u) {
            /* Build E1L1 converted doors stay open; Doom doors auto-close */
            if (!(g_map.flags & 1u)) {
                if (d->timer > 0u) d->timer--;
                else d->state = 3u;
            }
        } else if (d->state == 3u) {
            d->cur_z = (int8_t)(d->cur_z - 2);
            if (d->cur_z <= d->closed_z) { d->cur_z = d->closed_z; d->state = 0u; }
        }
        if (d->cur_z != prev) patch_sector_z(d->sector, 1u, d->cur_z);
    }

    /* Elevators / Lifts */
    for (uint8_t i = 0u; i < g_map.lift_count && i < DUKE_MAX_LIFTS; i++) {
        DukeLiftState *l = &g_lifts[i];
        int8_t prev = l->cur_z;
        if (l->state == 1u) {
            l->cur_z = (int8_t)(l->cur_z + 1);
            if (l->cur_z >= l->top_z) { l->cur_z = l->top_z; l->state = 2u; l->timer = 90u; }
        } else if (l->state == 2u) {
            if (!l->toggle) {
                if (l->timer > 0u) l->timer--;
                else l->state = 3u;
            }
        } else if (l->state == 3u) {
            l->cur_z = (int8_t)(l->cur_z - 1);
            if (l->cur_z <= l->bot_z) { l->cur_z = l->bot_z; l->state = 0u; }
        }
        if (l->cur_z != prev) patch_sector_z(l->sector, 0u, l->cur_z);
    }
}

static void check_transports(uint8_t pi) {
    if (g_map.transport_count < 2u) return;
    DukePlayer *p = &g_pl[pi];
    if (p->tp_cd > 0u) { p->tp_cd--; return; }
    int16_t px = (int16_t)(p->x_q4 >> 4);
    int16_t py = (int16_t)(p->y_q4 >> 4);
    int16_t pz = (int16_t)(p->z_q4 >> 4);

    for (uint8_t ti = 0u; ti < g_map.transport_count && ti < DUKE_MAX_TRANSPORTS; ti++) {
        DukeTransportCfg tr;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_transports + (uint32_t)ti * sizeof(tr),
                          (uint8_t *)&tr, sizeof(tr));
        if (!tr.can_enter || tr.pair >= g_map.transport_count) continue;
        if (dist_approx((int16_t)(px - tr.x), (int16_t)(py - tr.y)) <= 24u && pz <= (int16_t)(tr.z + 16)) {
            DukeTransportCfg dst;
            spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_transports + (uint32_t)tr.pair * sizeof(dst),
                              (uint8_t *)&dst, sizeof(dst));
            p->x_q4 = (int32_t)dst.x << 4;
            p->y_q4 = (int32_t)dst.y << 4;
            p->z_q4 = (int16_t)(dst.z << 4);
            p->tp_cd = 30u;
            if (pi == g_local_seat) set_toast_P(PSTR("ROOF SHAFT DROP!"));
            return;
        }
    }
}

/* ==================== Player & Bot Input Step (30 Hz) ==================== */
static void compute_bot_input(uint8_t pi, uint8_t *out_inp, uint8_t *out_aux, int8_t *out_pitch) {
    DukePlayer *b = &g_pl[pi];
    uint8_t inp = 0u, aux = 0u;
    *out_pitch = 0;

    /* Find closest living opponent */
    uint8_t tgt = 0xFFu;
    uint16_t best_d = 0xFFFFu;
    int16_t bx = (int16_t)(b->x_q4 >> 4), by = (int16_t)(b->y_q4 >> 4);
    for (uint8_t i = 0; i < DUKE_MAX_PLAYERS; i++) {
        if (i == pi || !g_pl[i].active || g_pl[i].respawn_t > 0u) continue;
        uint16_t d = dist_approx((int16_t)((g_pl[i].x_q4 >> 4) - bx),
                                 (int16_t)((g_pl[i].y_q4 >> 4) - by));
        if (d < best_d) { best_d = d; tgt = i; }
    }

    if (b->bot_timer == 0u) {
        b->bot_timer = (uint8_t)(12u + (rng_next() & 15u));
        b->bot_strafe = (uint8_t)(rng_next() & 3u);
    } else {
        b->bot_timer--;
    }

    if (tgt != 0xFFu) {
        int16_t dx = (int16_t)((g_pl[tgt].x_q4 >> 4) - bx);
        int16_t dy = (int16_t)((g_pl[tgt].y_q4 >> 4) - by);
        int16_t fx = cos_q8(b->yaw), fy = sin_q8(b->yaw);
        int32_t cross = (int32_t)fx * dy - (int32_t)fy * dx;
        int32_t dot   = (int32_t)fx * dx + (int32_t)fy * dy;
        if (cross > 1024)       inp |= DINP_LEFT;
        else if (cross < -1024) inp |= DINP_RIGHT;
        if (best_d > 72u)       inp |= DINP_FWD;
        else if (best_d < 36u)  inp |= DINP_BACK;
        if (b->bot_strafe == 1u) inp |= DINP_STRAFE_L;
        else if (b->bot_strafe == 2u) inp |= DINP_STRAFE_R;
        if (dot > 0 && abs16((int16_t)(cross >> 8)) < 48 && best_d < 320u) {
            if ((g_sim_tick & 3u) == 0u) inp |= DINP_FIRE;
        }
        if ((g_sim_tick & 31u) == 0u) inp |= DINP_USE;
    } else {
        inp |= DINP_FWD;
        if (b->bot_strafe & 1u) inp |= DINP_LEFT;
    }
    *out_inp = inp;
    *out_aux = aux;
}

static __attribute__((noinline)) void step_player(uint8_t pi, uint8_t inp, uint8_t aux, int8_t pitch) {
    DukePlayer *p = &g_pl[pi];
    if (!p->active) return;

    if (p->fire_cd > 0u)  p->fire_cd--;
    if (p->muzzle_t > 0u) p->muzzle_t--;
    if (p->pain_t > 0u)   p->pain_t--;
    if (p->pickup_t > 0u) p->pickup_t--;

    if (p->respawn_t > 0u) {
        p->respawn_t--;
        if (p->respawn_t == 0u) spawn_player(pi);
        p->prev_inp = inp;
        p->prev_aux = aux;
        return;
    }

    p->pitch_px = (pitch < -16) ? -16 : (pitch > 16 ? 16 : pitch);
    uint8_t rising_inp = (uint8_t)(inp & (uint8_t)~p->prev_inp);
    uint8_t rising_aux = (uint8_t)(aux & (uint8_t)~p->prev_aux);

    /* Exit security camera on FIRE */
    if (pi == g_local_seat && g_cam_active > 0u && (rising_inp & DINP_FIRE)) {
        g_cam_active = 0u;
        duke_audio_trigger(SFX_CAMERA);
        g_top_dirty = 1u;
        p->prev_inp = inp;
        p->prev_aux = aux;
        return;
    }

    /* Turning (progressive acceleration + deterministic 4-bit SNES Mouse delta!) */
    if (inp & (DINP_LEFT | DINP_RIGHT)) {
        if (p->turn_hold < 12u) p->turn_hold++;
        uint16_t step = (p->turn_hold < 3u) ? 480u : (p->turn_hold < 7u) ? 900u : 1380u;
        if (inp & DINP_LEFT)  p->yaw = (uint16_t)(p->yaw + step);
        if (inp & DINP_RIGHT) p->yaw = (uint16_t)(p->yaw - step);
    } else {
        p->turn_hold = 0u;
    }
    int8_t mdx = (int8_t)((int8_t)aux >> 4); /* signed -8..+7 */
    if (mdx != 0) p->yaw = (uint16_t)(p->yaw - (int16_t)mdx * 260);

    /* Jetpack toggle (deterministic across multiplayer!) */
    if ((rising_aux & DAUX_JET) && p->jet_fuel > 0u) {
        p->jet_active ^= 1u;
        if (pi == g_local_seat) {
            duke_audio_trigger(SFX_JETPACK);
            set_toast_P(p->jet_active ? PSTR("JETPACK ENGAGED") : PSTR("JETPACK OFF"));
            g_bar_dirty = 1u;
        }
    }

    /* Portable Medipack instant heal */
    if ((rising_aux & DAUX_MED) && p->med_charge > 0u && p->health < 100u) {
        uint8_t need = (uint8_t)(100u - p->health);
        uint8_t give = (need < p->med_charge) ? need : p->med_charge;
        p->health = (uint8_t)(p->health + give);
        p->med_charge = (uint8_t)(p->med_charge - give);
        p->pickup_t = 6u;
        if (pi == g_local_seat) {
            duke_audio_trigger(SFX_PICKUP);
            set_toast_P(PSTR("MEDIPACK USED!"));
            g_bar_dirty = 1u;
        }
    }

    /* Weapon cycle */
    if (rising_aux & DAUX_WEAP) {
        for (uint8_t k = 1u; k <= 5u; k++) {
            uint8_t nw = (uint8_t)((p->weapon + k) % 5u);
            if (p->weapon_mask & (uint8_t)(1u << nw)) {
                p->weapon = nw;
                if (pi == g_local_seat) g_bar_dirty = 1u;
                break;
            }
        }
    }

    /* Movement vector (bots step on alternating ticks at 2x speed -> halves SPI RAM collision cost!) */
    int16_t fx = cos_q8(p->yaw), fy = sin_q8(p->yaw);
    int16_t rx = fy, ry = (int16_t)(-fx);
    int16_t mv_f = ((inp & DINP_FWD) ? 1 : 0) - ((inp & DINP_BACK) ? 1 : 0);
    int16_t mv_s = ((inp & DINP_STRAFE_R) ? 1 : 0) - ((inp & DINP_STRAFE_L) ? 1 : 0);
    uint8_t bot_skip_col = (p->is_bot && (((g_sim_tick + pi) & 1u) != 0u)) ? 1u : 0u;
    int16_t mul_f = p->is_bot ? 12 : 7;
    int16_t mul_s = p->is_bot ? 10 : 6;
    int16_t dx_q4 = bot_skip_col ? 0 : (int16_t)(((int32_t)fx * mv_f * mul_f + (int32_t)rx * mv_s * mul_s) >> 5);
    int16_t dy_q4 = bot_skip_col ? 0 : (int16_t)(((int32_t)fy * mv_f * mul_f + (int32_t)ry * mv_s * mul_s) >> 5);

    uint8_t sec = point_in_sector((int16_t)(p->x_q4 >> 4), (int16_t)(p->y_q4 >> 4));
    int16_t fl_z = sec_floor_world(sec);
    int16_t cl_z = sec_ceil_world(sec);
    uint8_t airborne = ((int16_t)(p->z_q4 >> 4) > (int16_t)(fl_z + 2) || p->jet_active) ? 1u : 0u;

    if (dx_q4 != 0 || dy_q4 != 0) {
        move_with_slide(&p->x_q4, &p->y_q4, (int16_t)(p->z_q4 >> 4),
                        dx_q4, dy_q4, airborne ? PLAYER_RADIUS_AIR : PLAYER_RADIUS, airborne);
        p->bob_ph = (uint8_t)(p->bob_ph + 20u);
    }

    /* Vertical physics: Jetpack flight OR Gravity + Jump */
    sec = point_in_sector((int16_t)(p->x_q4 >> 4), (int16_t)(p->y_q4 >> 4));
    fl_z = sec_floor_world(sec);
    cl_z = sec_ceil_world(sec);
    int16_t fl_q4 = (int16_t)(fl_z << 4);
    int16_t max_z_q4 = (int16_t)((cl_z - 16) << 4);

    if (p->jet_active && p->jet_fuel > 0u) {
        if (aux & DAUX_JUMP) p->z_q4 = (int16_t)(p->z_q4 + 48);
        else if (inp & DINP_BACK) p->z_q4 = (int16_t)(p->z_q4 - 24);
        p->vz_q4 = 0;
        if ((g_sim_tick & 7u) == 0u) {
            p->jet_fuel--;
            if (p->jet_fuel == 0u) p->jet_active = 0u;
            if (pi == g_local_seat) g_bar_dirty = 1u;
        }
    } else {
        if ((rising_aux & DAUX_JUMP) && p->z_q4 <= (int16_t)(fl_q4 + 16)) {
            p->vz_q4 = 120; /* High Duke jump for crates & outside theater window! */
        }
        p->z_q4 = (int16_t)(p->z_q4 + p->vz_q4);
        if (p->z_q4 > fl_q4) {
            p->vz_q4 = (int16_t)(p->vz_q4 - 18);
            if (p->vz_q4 < -160) p->vz_q4 = -160;
        } else {
            p->z_q4 = fl_q4;
            p->vz_q4 = 0;
        }
    }
    if (p->z_q4 > max_z_q4 && max_z_q4 > fl_q4) { p->z_q4 = max_z_q4; p->vz_q4 = 0; }
    if (p->z_q4 < fl_q4) p->z_q4 = fl_q4;

    /* SE7 shaft transporter */
    check_transports(pi);

    /* USE & FIRE */
    if (rising_inp & DINP_USE) try_use_action(pi);
    if (inp & DINP_FIRE)       fire_weapon(pi);

    p->prev_inp = inp;
    p->prev_aux = aux;
}

static void step_projectiles(void) {
    for (uint8_t i = 0u; i < MAX_PROJS; i++) {
        DukeProj *pr = &g_projs[i];
        if (!pr->active) continue;
        if (pr->ttl == 0u) { pr->active = 0u; continue; }
        pr->ttl--;
        int16_t nx = (int16_t)(pr->x + pr->vx);
        int16_t ny = (int16_t)(pr->y + pr->vy);
        int16_t nz = (int16_t)(pr->z + pr->vz);

        uint8_t hit = !can_stand_at(nx, ny, nz, 3, 1u);
        for (uint8_t pi = 0u; pi < DUKE_MAX_PLAYERS && !hit; pi++) {
            if (pi == pr->owner || !g_pl[pi].active || g_pl[pi].respawn_t > 0u) continue;
            if (dist_approx((int16_t)(nx - (int16_t)(g_pl[pi].x_q4 >> 4)),
                            (int16_t)(ny - (int16_t)(g_pl[pi].y_q4 >> 4))) <= 14u) {
                hit = 1u;
            }
        }
        if (hit) {
            /* Rocket splash damage (radius 48) */
            for (uint8_t pi = 0u; pi < DUKE_MAX_PLAYERS; pi++) {
                if (!g_pl[pi].active || g_pl[pi].respawn_t > 0u) continue;
                uint16_t d = dist_approx((int16_t)(nx - (int16_t)(g_pl[pi].x_q4 >> 4)),
                                         (int16_t)(ny - (int16_t)(g_pl[pi].y_q4 >> 4)));
                if (d <= 48u) {
                    uint8_t dmg = (uint8_t)(72u - d);
                    damage_player(pi, pr->owner, dmg, (d < 22u) ? 1u : 0u);
                }
            }
            duke_audio_trigger(SFX_EXPLODE);
            spawn_particle(nx, ny, nz, 0, 0, 2, RGB332(7, 5, 0), 8u, 14u, 0u);
            pr->active = 0u;
        } else {
            pr->x = nx; pr->y = ny; pr->z = nz;
        }
    }
}

static void step_pickups(void) {
    uint8_t dec = ((g_sim_tick & 7u) == 0u) ? 1u : 0u;
    for (uint8_t i = 0u; i < g_map.pickup_count && i < DUKE_MAX_PICKUPS; i++) {
        if (g_pickup_cd[i] > 0u) {
            if (dec) g_pickup_cd[i]--;
            continue;
        }
        DukePickupCfg pk;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_pickups + (uint32_t)i * sizeof(pk),
                          (uint8_t *)&pk, sizeof(pk));
        for (uint8_t pi = 0u; pi < DUKE_MAX_PLAYERS; pi++) {
            DukePlayer *p = &g_pl[pi];
            if (!p->active || p->respawn_t > 0u) continue;
            if (dist_approx((int16_t)((p->x_q4 >> 4) - pk.x),
                            (int16_t)((p->y_q4 >> 4) - pk.y)) > 20u) continue;
            uint8_t took = 1u;
            switch (pk.kind) {
                case PICKUP_SHOTGUN:  p->weapon_mask |= 2u; p->ammo[1] += 12u; break;
                case PICKUP_CHAINGUN: p->weapon_mask |= 4u; p->ammo[0] += 40u; break;
                case PICKUP_ROCKET:   p->weapon_mask |= 8u; p->ammo[2] += 6u;  break;
                case PICKUP_PLASMA:
                case PICKUP_RAIL:     p->weapon_mask |= 16u; p->ammo[3] += 16u; break;
                case PICKUP_SHELLS:   p->ammo[1] += 12u; break;
                case PICKUP_BULLETS:  p->ammo[0] += 30u; break;
                case PICKUP_ROCKETS:  p->ammo[2] += 5u;  break;
                case PICKUP_CELLS:    p->ammo[3] += 15u; break;
                case PICKUP_STIM:
                case PICKUP_MEDI:
                    if (p->health >= 100u) took = 0u;
                    else p->health = (p->health + 25u > 100u) ? 100u : (uint8_t)(p->health + 25u);
                    break;
                case PICKUP_ARMOR:
                case PICKUP_MEGA:
                    if (p->armor >= 100u) took = 0u;
                    else p->armor = (p->armor + 50u > 100u) ? 100u : (uint8_t)(p->armor + 50u);
                    break;
                case PICKUP_JETPACK:  p->jet_fuel = 100u; break;
                case PICKUP_MEDIPACK: p->med_charge = 100u; break;
                default: took = 0u; break;
            }
            if (took) {
                g_pickup_cd[i] = 90u; /* ~24s respawn */
                p->pickup_t = 3u;
                if (pi == g_local_seat) {
                    duke_audio_trigger(SFX_PICKUP);
                    if (pk.kind == PICKUP_JETPACK)       set_toast_P(PSTR("JETPACK REFILLED!"));
                    else if (pk.kind == PICKUP_MEDIPACK) set_toast_P(PSTR("MEDIPACK REFILLED!"));
                    else                                 set_toast_P(PSTR("ITEM ACQUIRED!"));
                    g_bar_dirty = 1u;
                }
                break;
            }
        }
    }
}

static void step_particles(void) {
    for (uint8_t i = 0u; i < MAX_PARTICLES; i++) {
        DukeParticle *pt = &g_parts[i];
        if (pt->life == 0u) continue;
        pt->life--;
        pt->x = (int16_t)(pt->x + pt->vx);
        pt->y = (int16_t)(pt->y + pt->vy);
        pt->z = (int16_t)(pt->z + pt->vz);
        if (pt->kind == 2u) {
            pt->vz = (int8_t)(pt->vz - 2);
            int16_t fl = sec_floor_world(point_in_sector(pt->x, pt->y));
            if (pt->z < fl) { pt->z = fl; pt->vz = (int8_t)((-pt->vz) >> 1); pt->vx >>= 1; pt->vy >>= 1; }
        }
    }
}

/* ==================== Public Lifecycle API ==================== */
uint8_t duke_game_load_map(uint8_t map_idx) {
    if (!sd_pack_load_map(map_idx, &g_map)) return 0u;
    scache_invalidate();
    /* Pre-cache pickup floor heights so 3D render never walks BSP 14x per frame */
    for (uint8_t i = 0u; i < g_map.pickup_count && i < DUKE_MAX_PICKUPS; i++) {
        DukePickupCfg pk;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_pickups + (uint32_t)i * sizeof(pk),
                          (uint8_t *)&pk, sizeof(pk));
        int8_t fl = 0;
        map_read_sec(point_in_sector(pk.x, pk.y), &fl, 0, 0);
        g_pickup_zc[i] = fl;
    }
    /* Load map soundtrack into SPI RAM if music pack present */
    uint32_t mlen = 0UL;
    uint8_t mdiv = 3u;
    if (sd_pack_load_music(g_map.music_track, &mlen, &mdiv)) {
        duke_audio_music_start(mlen, mdiv);
    }
    return 1u;
}

uint8_t duke_game_upload_scene(void) {
    if (!g_coproc_info.ready || !g_coproc_info.has_portal_3d) return 0u;
    if (g_mode == 0u) DukeNetPauseForCoproc();

    if (!duke_coproc_reset_and_fb(VIEW_W, VIEW_H, 0u)) return 0u;

    /* Upload core 2.5D BSP geometry slots 0..4 from SPI RAM */
    if (!duke_coproc_upload_spiram(UCP_SLOT_VERTS, COPROC_BUF_VERTS_3D,
                                   SPIRAM_MAP_BASE + g_map.ofs_verts,
                                   (uint16_t)(g_map.vert_count * 4u))) return 0u;
    if (!duke_coproc_upload_spiram(UCP_SLOT_NODES, COPROC_BUF_PLANE_TREE,
                                   SPIRAM_MAP_BASE + g_map.ofs_nodes,
                                   (uint16_t)(g_map.node_count * 9u))) return 0u;
    if (!duke_coproc_upload_spiram(UCP_SLOT_LEAVES, COPROC_BUF_RAW,
                                   SPIRAM_MAP_BASE + g_map.ofs_leaf_ofs,
                                   (uint16_t)((g_map.leaf_count + 1u) * 2u))) return 0u;
    if (!duke_coproc_upload_spiram(UCP_SLOT_SEGS, COPROC_BUF_SEGMENTS_2D,
                                   SPIRAM_MAP_BASE + g_map.ofs_segs,
                                   (uint16_t)(g_map.seg_count * 6u))) return 0u;
    if (!duke_coproc_upload_spiram(UCP_SLOT_SECTORS, COPROC_BUF_RAW,
                                   SPIRAM_MAP_BASE + g_map.ofs_sectors,
                                   (uint16_t)(g_map.sector_count * 4u))) return 0u;

    /* Adaptive asset upload: fit full 256-color textures + flats + L.A. Night skybox + weapon
     * whenever arena_cap has room (all maps in 16 KiB; Doom DM maps even in 12 KiB online!);
     * gracefully fall back to shaded solid+outline mode if online ESP8266 arena is 12 KiB on E1L1! */
    uint32_t rem = (g_coproc_info.arena_cap > g_map.geom_arena_bytes + 64u)
                   ? (g_coproc_info.arena_cap - g_map.geom_arena_bytes - 64u) : 0UL;
    uint32_t full_need = (uint32_t)DUKE_TEX_BYTES + DUKE_FLAT_BYTES + DUKE_SKY_BYTES +
                         DUKE_PAL_BYTES + DUKE_WEAPON_8BPP;

    g_has_textures = 0u;
    g_has_wpn_slot = 0u;
    g_uploaded_wpn = 0xFFu;

    if (rem >= full_need) {
        if (duke_coproc_upload_pgm(UCP_SLOT_TEX,   COPROC_BUF_RAW, duke_wall_textures, DUKE_TEX_BYTES) &&
            duke_coproc_upload_pgm(UCP_SLOT_FLATS, COPROC_BUF_RAW, duke_flat_textures, DUKE_FLAT_BYTES) &&
            duke_coproc_upload_pgm(UCP_SLOT_SKY,   COPROC_BUF_RAW, duke_sky_texture,   DUKE_SKY_BYTES) &&
            duke_coproc_upload_pgm(UCP_SLOT_PAL,   COPROC_BUF_RAW, duke_fog_palette,   DUKE_PAL_BYTES)) {
            g_has_textures = 1u;
            g_has_wpn_slot = 1u;
        }
    } else if (rem >= (uint32_t)DUKE_PAL_BYTES + DUKE_WEAPON_8BPP) {
        if (duke_coproc_upload_pgm(UCP_SLOT_PAL, COPROC_BUF_RAW, duke_fog_palette, DUKE_PAL_BYTES)) {
            g_has_wpn_slot = 1u;
        }
    }
    return 1u;
}

void duke_game_init(uint8_t mode, uint8_t local_seat, uint8_t active_mask,
                    uint8_t bot_count, uint8_t frag_limit, uint16_t seed) {
    memset(g_pl, 0, sizeof(g_pl));
    memset(g_projs, 0, sizeof(g_projs));
    memset(g_parts, 0, sizeof(g_parts));
    memset(g_pickup_cd, 0, sizeof(g_pickup_cd));

    g_mode = mode;
    g_local_seat = local_seat & 3u;
    g_frag_limit = frag_limit;
    g_match_over = 0u;
    g_match_winner = 0u;
    g_sim_tick = 0u;
    g_rng = seed ? seed : 0x1337u;
    g_cam_active = 0u;
    g_rail_t = 0u;
    g_local_pitch_px = 0;
    g_toast[0] = '\0';
    g_toast_t = 0u;

    /* Initialize doors & lifts from SPI RAM map */
    for (uint8_t i = 0u; i < g_map.door_count && i < DUKE_MAX_DOORS; i++) {
        DukeDoorCfg dc;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_doors + (uint32_t)i * sizeof(dc),
                          (uint8_t *)&dc, sizeof(dc));
        g_doors[i].sector   = dc.sector;
        g_doors[i].closed_z = dc.closed_z;
        g_doors[i].open_z   = dc.open_z;
        g_doors[i].cur_z    = dc.closed_z;
        g_doors[i].state    = 0u;
        g_doors[i].timer    = 0u;
    }
    for (uint8_t i = 0u; i < g_map.lift_count && i < DUKE_MAX_LIFTS; i++) {
        DukeLiftCfg lc;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_lifts + (uint32_t)i * sizeof(lc),
                          (uint8_t *)&lc, sizeof(lc));
        g_lifts[i].sector = lc.sector;
        g_lifts[i].bot_z  = lc.bottom_z;
        g_lifts[i].top_z  = lc.top_z;
        g_lifts[i].cur_z  = lc.bottom_z;
        g_lifts[i].state  = 0u;
        g_lifts[i].timer  = 0u;
        g_lifts[i].toggle = (lc.flags & 1u) ? 1u : 0u;
    }

    if (mode == 0u) {
        g_active_mask = active_mask ? active_mask : 1u;
    } else if (mode == 1u) {
        uint8_t n = (uint8_t)(1u + (bot_count > 3u ? 3u : bot_count));
        g_active_mask = (uint8_t)((1u << n) - 1u);
    } else {
        g_active_mask = 1u;
    }

    for (uint8_t i = 0u; i < DUKE_MAX_PLAYERS; i++) {
        if (g_active_mask & (uint8_t)(1u << i)) {
            g_pl[i].active = 1u;
            g_pl[i].is_bot = (mode == 1u && i != g_local_seat) ? 1u : 0u;
            spawn_player(i);
        }
    }
    set_toast_P(mode == 0u ? PSTR("UZENET 4P MATCH LIVE!") :
                mode == 1u ? PSTR("COME GET SOME!") : PSTR("HOLLYWOOD EXPLORE"));
    g_top_dirty = 1u;
    g_bar_dirty = 1u;
}

void duke_game_sync_online_mask(uint8_t mask) {
    g_active_mask = mask;
    for (uint8_t i = 0u; i < DUKE_MAX_PLAYERS; i++) {
        uint8_t want = (mask & (uint8_t)(1u << i)) ? 1u : 0u;
        if (want && !g_pl[i].active) {
            g_pl[i].active = 1u;
            g_pl[i].is_bot = 0u;
            spawn_player(i);
        } else if (!want) {
            g_pl[i].active = 0u;
        }
    }
}

void duke_game_sample_local(const SnesPadState *pad, uint8_t *out_inp,
                            uint8_t *out_aux, int8_t *out_pitch) {
    uint8_t inp = 0u, aux = 0u;
    uint16_t b = pad->held;
    uint8_t k = pad->key;
    if (b & BTN_UP)    inp |= DINP_FWD;
    if (b & BTN_DOWN)  inp |= DINP_BACK;
    if (b & BTN_LEFT)  inp |= DINP_LEFT;
    if (b & BTN_RIGHT) inp |= DINP_RIGHT;
    if (b & BTN_L)     inp |= DINP_STRAFE_L;
    if (b & BTN_R)     inp |= DINP_STRAFE_R;
    if ((b & BTN_B) || (pad->mouse_btn_held & MOUSE_BTN_LEFT))  inp |= DINP_FIRE;
    if ((b & BTN_A) || (pad->mouse_btn_held & MOUSE_BTN_RIGHT)) inp |= DINP_USE;
    if (b & BTN_X)     aux |= DAUX_JUMP;
    if (b & BTN_Y)     aux |= DAUX_WEAP;
    /* Jetpack toggle: L+X combo or 'F'; Medipack heal: R+Y combo or 'H' */
    if (((b & BTN_L) && (b & BTN_X)) || k == 'f' || k == 'F') aux |= DAUX_JET;
    if (((b & BTN_R) && (b & BTN_Y)) || k == 'h' || k == 'H') aux |= DAUX_MED;

    int8_t mdx = pad->mouse_dx;
    if (mdx > 7) mdx = 7;
    else if (mdx < -7) mdx = -7;
    aux |= (uint8_t)((uint8_t)mdx << 4);

    if (pad->mouse_dy != 0) {
        int16_t np = (int16_t)g_local_pitch_px - pad->mouse_dy;
        if (np < -16) np = -16;
        else if (np > 16) np = 16;
        g_local_pitch_px = (int8_t)np;
    }

    (void)g_local_pitch_prev;
    (void)g_prev_raw_btn;
    *out_inp = inp;
    *out_aux = aux;
    *out_pitch = g_local_pitch_px;
}

void duke_game_step_30hz(const uint8_t *net_inputs_12b, const SnesPadState *local_pad) {
    g_sim_tick++;
    if (g_rail_t > 0u) g_rail_t--;
    if (g_toast_t > 0u) {
        g_toast_t--;
        if (g_toast_t == 0u) { g_toast[0] = '\0'; g_top_dirty = 1u; }
    }

    if (g_match_over) return;

    step_movers();
    for (uint8_t i = 0u; i < DUKE_MAX_PLAYERS; i++) {
        if (!g_pl[i].active) continue;
        uint8_t inp = 0u, aux = 0u;
        int8_t pitch = 0;
        if (net_inputs_12b) {
            inp   = net_inputs_12b[i * 3u + 0u];
            aux   = net_inputs_12b[i * 3u + 1u];
            pitch = (int8_t)net_inputs_12b[i * 3u + 2u];
        } else if (i == g_local_seat && local_pad) {
            duke_game_sample_local(local_pad, &inp, &aux, &pitch);
        } else if (g_pl[i].is_bot) {
            compute_bot_input(i, &inp, &aux, &pitch);
        }
        step_player(i, inp, aux, pitch);
    }
    step_projectiles();
    if ((g_sim_tick & 1u) == 0u) step_pickups();
    step_particles();
}

void duke_game_cycle_render_mode(void) {
    g_render_mode = (uint8_t)((g_render_mode + 1u) % 3u);
    g_top_dirty = 1u;
}

/* ==================== 256-Color Coprocessor Render Pipeline ==================== */
static void add_billboard(coproc_portal_sprite_t *sprs, uint8_t *cnt,
                          int16_t x, int16_t y, int16_t z,
                          uint8_t hw, uint8_t h, uint8_t mat, uint8_t solid_col) {
    if (*cnt >= MAX_BILLBOARDS) return;
    coproc_portal_sprite_t *s = &sprs[(*cnt)++];
    s->x = x; s->y = y; s->z = z;
    s->half_w = hw; s->height = h;
    s->material = g_has_textures ? mat : solid_col;
    s->flags = g_has_textures ? (COPROC_PSPR_TEXTURED | COPROC_PSPR_KEY_TRANS) : COPROC_PSPR_SOLID;
    s->tex_off = 0u;
}

static void add_mirror_reflections(coproc_portal_sprite_t *sprs, uint8_t *cnt,
                                   int16_t x, int16_t y, int16_t z,
                                   uint8_t hw, uint8_t h, uint8_t mat, uint8_t solid_col) {
    if (g_map.mirror_count == 0u) return;
    for (uint8_t mi = 0u; mi < g_map.mirror_count && mi < DUKE_MAX_MIRRORS; mi++) {
        DukeMirrorCfg mc;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_mirrors + (uint32_t)mi * sizeof(mc),
                          (uint8_t *)&mc, sizeof(mc));
        uint8_t axis = (uint8_t)(mc.axis & 0x7Fu);
        uint8_t pos_side = (mc.axis & 0x80u) ? 1u : 0u;
        int16_t plane = (axis == 0u) ? mc.y1 : mc.x1;
        int16_t v = (axis == 0u) ? y : x;
        if (pos_side ? (v < plane) : (v > plane)) continue;
        /* Only reflect entities within 180 units of mirror for crisp speed */
        if (abs16((int16_t)(v - plane)) > 180) continue;
        int16_t rx = x, ry = y;
        if (axis == 0u) ry = (int16_t)(plane + (plane - y));
        else            rx = (int16_t)(plane + (plane - x));
        add_billboard(sprs, cnt, rx, ry, z, hw, h, mat, solid_col);
    }
}

void duke_game_render_kick(uint8_t fps_now) {
    if (!g_coproc_info.ready || !g_coproc_info.has_portal_3d) return;
    if (fps_now != g_last_fps) { g_last_fps = fps_now; g_top_dirty = 1u; }

    DukePlayer *lp = &g_pl[g_local_seat];

    /* Upload active 256-color Duke weapon sprite into ESP slot 9 on weapon switch */
    if (g_has_wpn_slot && g_uploaded_wpn != lp->weapon) {
        if (duke_coproc_upload_weapon_4bpp(UCP_SLOT_WEAPON, duke_weapons_4bpp[lp->weapon],
                                           duke_weapon_pal16, DUKE_WEAPON_8BPP)) {
            g_uploaded_wpn = lp->weapon;
        }
    }

    /* Camera POV: either live Security Camera or local Duke player! */
    int16_t cam_x, cam_y, cam_z;
    uint16_t cam_yaw;
    int16_t pitch_px;

    if (g_cam_active > 0u && g_cam_active <= g_map.camera_count) {
        DukeCameraCfg cam;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_cameras +
                          (uint32_t)(g_cam_active - 1u) * sizeof(cam),
                          (uint8_t *)&cam, sizeof(cam));
        cam_x = cam.x; cam_y = cam.y; cam_z = cam.z;
        /* Gentle security-camera pan sweep! */
        cam_yaw = (uint16_t)(cam.yaw + (sin_q8((uint16_t)(g_sim_tick << 9)) * 18));
        pitch_px = -4;
    } else {
        cam_x = (int16_t)(lp->x_q4 >> 4);
        cam_y = (int16_t)(lp->y_q4 >> 4);
        uint8_t sec = point_in_sector(cam_x, cam_y);
        int16_t clearance = (int16_t)(sec_ceil_world(sec) - sec_floor_world(sec));
        int16_t eye = (clearance < 28) ? EYE_HEIGHT_LOW : EYE_HEIGHT;
        int16_t bob = (lp->respawn_t > 0u) ? -14 : (int16_t)(sin_q8((uint16_t)((uint16_t)lp->bob_ph << 8)) >> 7);
        cam_z = (int16_t)((lp->z_q4 >> 4) + eye + bob);
        cam_yaw = lp->yaw;
        pitch_px = lp->pitch_px;
    }

    /* Assemble 3D billboards: players, mirror reflections, pickups, projectiles, explosions/gibs */
    coproc_portal_sprite_t sprs[MAX_BILLBOARDS];
    uint8_t scnt = 0u;

    static const uint8_t seat_cols[4] PROGMEM = { 3u, 2u, 3u, 2u };

    for (uint8_t i = 0u; i < DUKE_MAX_PLAYERS; i++) {
        if (!g_pl[i].active || g_pl[i].respawn_t > 0u) continue;
        int16_t px = (int16_t)(g_pl[i].x_q4 >> 4);
        int16_t py = (int16_t)(g_pl[i].y_q4 >> 4);
        int16_t pz = (int16_t)(g_pl[i].z_q4 >> 4);
        uint8_t sc = pgm_read_byte(&seat_cols[i]);
        /* Draw remote players (and local player when watching through a security camera!) */
        if (i != g_local_seat || g_cam_active > 0u) {
            add_billboard(sprs, &scnt, px, py, pz, 3u, 8u, DUKE_BB_PLAYER, sc);
        }
        /* Always reflect living players (including Duke himself!) in E1L1's mirrors! */
        add_mirror_reflections(sprs, &scnt, px, py, pz, 3u, 8u, DUKE_BB_PLAYER, sc);
    }

    for (uint8_t i = 0u; i < MAX_PROJS; i++) {
        if (!g_projs[i].active) continue;
        add_billboard(sprs, &scnt, g_projs[i].x, g_projs[i].y, g_projs[i].z,
                      2u, 3u, DUKE_BB_PROJ, 3u);
        add_mirror_reflections(sprs, &scnt, g_projs[i].x, g_projs[i].y, g_projs[i].z,
                               2u, 3u, DUKE_BB_PROJ, 3u);
    }

    for (uint8_t i = 0u; i < MAX_PARTICLES; i++) {
        if (g_parts[i].life == 0u) continue;
        add_billboard(sprs, &scnt, g_parts[i].x, g_parts[i].y, g_parts[i].z,
                      1u, 2u, DUKE_BB_EXPLODE, 3u);
    }

    for (uint8_t i = 0u; i < g_map.pickup_count && i < DUKE_MAX_PICKUPS && scnt < MAX_BILLBOARDS; i++) {
        if (g_pickup_cd[i] > 0u) continue;
        DukePickupCfg pk;
        spiram_read_block(SPIRAM_MAP_BASE + (uint32_t)g_map.ofs_pickups + (uint32_t)i * sizeof(pk),
                          (uint8_t *)&pk, sizeof(pk));
        if (dist_approx((int16_t)(pk.x - cam_x), (int16_t)(pk.y - cam_y)) > 260u) continue;
        int16_t pz = (int16_t)((int16_t)g_pickup_zc[i] << g_map.z_shift);
        add_billboard(sprs, &scnt, pk.x, pk.y, pz, 2u, 3u, DUKE_BB_PICKUP, 3u);
    }

    /* Zero-cost hardware scanline palette selection for Camera / Pain / Pickup! */
    if (g_cam_active > 0u)      g_vp_palette = PAL_NIGHTVISION;
    else if (lp->pain_t > 0u)   g_vp_palette = PAL_PAIN;
    else if (lp->pickup_t > 0u) g_vp_palette = PAL_PICKUP;
    else                        g_vp_palette = PAL_GRAY;

    /* Configure COPROC_CMD_PORTAL_RENDER for 160x84 2bpp Bayer-dithered grayscale!
     * Mode 0 (TEX): Textured walls + sky + clean distance-dithered flats + cel outlines (30-40 FPS!)
     * Mode 1 (FL+): Full textured walls + textured flats + sky (20-26 FPS)
     * Mode 2 (SLD): Ultra-fast solid shaded + cel-outlined grayscale (36-48 FPS!) */
    coproc_cmd_portal_render_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    uint8_t use_tex   = (g_has_textures && g_render_mode < 2u) ? 1u : 0u;
    uint8_t tex_flats = (use_tex && g_render_mode == 1u) ? 1u : 0u;
    cmd.out_mode    = use_tex ? COPROC_PORTAL_OUT_FB_TEXTURED : COPROC_PORTAL_OUT_FB_SOLID;
    cmd.flags       = COPROC_PORTAL_FMT_COMPACT | COPROC_PORTAL_FLAG_CLEAR_FB |
                      COPROC_PORTAL_FLAG_NS_SHADE | COPROC_PORTAL_FLAG_DITHER |
                      (tex_flats ? COPROC_PORTAL_FLAG_TEX_FLATS : 0u) |
                      ((g_render_mode != 1u || !use_tex) ? COPROC_PORTAL_FLAG_OUTLINE : 0u);
    cmd.vert_slot   = UCP_SLOT_VERTS;
    cmd.node_slot   = UCP_SLOT_NODES;
    cmd.leaf_slot   = UCP_SLOT_LEAVES;
    cmd.seg_slot    = UCP_SLOT_SEGS;
    cmd.sector_slot = UCP_SLOT_SECTORS;
    cmd.aabb_slot   = 0xFFu;
    cmd.tex_slot    = use_tex   ? UCP_SLOT_TEX   : 0xFFu;
    cmd.flat_slot   = tex_flats ? UCP_SLOT_FLATS : 0xFFu;
    cmd.sky_slot    = use_tex   ? UCP_SLOT_SKY   : 0xFFu;
    /* In TEX mode, pal_slot=0xFF activates native 4x4 Bayer 2bpp dithering!
     * In SLD mode, pal_slot=UCP_SLOT_PAL gives smooth 8-band grayscale fog! */
    cmd.pal_slot    = use_tex ? 0xFFu : (g_has_wpn_slot ? UCP_SLOT_PAL : 0xFFu);
    /* 16x16 2bpp walls (w=1,h=1,bpp=1,scale2x=1); 8x8 2bpp flats (w=0,h=0,bpp=1,scale2x=1);
     * 32x32 2bpp L.A. Night skybox (w=1,h=1,bpp=1,tile2x=1) */
    cmd.tex_wh_fmt  = COPROC_PTEX_FMT(1u, 1u, 1u, 1u, 0u);
    cmd.flat_wh_fmt = COPROC_PTEX_FMT(0u, 0u, 1u, 1u, 0u);
    cmd.sky_wh_fmt  = COPROC_PTEX_FMT(1u, 1u, 1u, 1u, 0u);
    cmd.z_shift     = g_map.z_shift;
    cmd.root_node   = g_map.bsp_root;
    cmd.cam_x       = cam_x;
    cmd.cam_y       = cam_y;
    cmd.cam_z       = cam_z;
    cmd.yaw         = cam_yaw;
    cmd.pitch_px    = pitch_px;
    cmd.focal       = 80u;
    cmd.near_z      = 4u;
    cmd.vp_w        = VIEW_W;
    cmd.vp_h        = VIEW_H;
    cmd.wire_color  = 0u; /* Crisp black cel-outline! */
    cmd.sky_color   = 0u;
    cmd.sprite_count = scnt;
    cmd.light_bands = use_tex ? 0u : 8u;

    duke_coproc_portal_render(&cmd, sprs, scnt);

    /* Follow immediately with COPROC_CMD_FB_DRAW overlays (weapon, muzzle, rail beam, crosshair) */
    uint8_t ops[96];
    uint16_t olen = 0u;

    if (g_cam_active > 0u) {
        if ((g_sim_tick & 8u) == 0u) {
            coproc_fb_op_circle_t rec = { COPROC_FB_OP_CIRCLE, 3u, 0u, 3u, 10, 8 };
            memcpy(&ops[olen], &rec, sizeof(rec)); olen += sizeof(rec);
        }
    } else {
        /* Railgun / Shrinker beam */
        if (g_rail_t > 0u) {
            coproc_fb_op_line_t ln = { COPROC_FB_OP_LINE, 3u, 80, 62, 80, 42 };
            memcpy(&ops[olen], &ln, sizeof(ln)); olen += sizeof(ln);
        }
        /* Muzzle flash */
        if (lp->muzzle_t > 0u && lp->respawn_t == 0u) {
            coproc_fb_op_circle_t mf = { COPROC_FB_OP_CIRCLE, 3u, 0u, 6u, 80, 56 };
            memcpy(&ops[olen], &mf, sizeof(mf)); olen += sizeof(mf);
        }
        /* First-person Duke weapon (4-shade sprite with crisp black outline) */
        if (lp->respawn_t == 0u) {
            int16_t wx = (int16_t)((VIEW_W - DUKE_WEAPON_W) / 2u + (sin_q8((uint16_t)((uint16_t)lp->bob_ph << 8)) >> 6));
            int16_t wy = (int16_t)(VIEW_H - DUKE_WEAPON_H + (lp->muzzle_t ? 3 : 0));
            if (g_has_wpn_slot && g_uploaded_wpn == lp->weapon) {
                coproc_fb_op_sprite_t sp;
                sp.op = COPROC_FB_OP_SPRITE;
                sp.sheet_slot = UCP_SLOT_WEAPON;
                sp.flags = 1u; /* color-0 transparent; color-4 draws black outline! */
                sp.reserved = 0u;
                sp.dst_x = wx; sp.dst_y = wy;
                sp.src_w = DUKE_WEAPON_W; sp.src_h = DUKE_WEAPON_H;
                sp.src_offset = 0u; sp.sheet_stride = DUKE_WEAPON_W;
                memcpy(&ops[olen], &sp, sizeof(sp)); olen += sizeof(sp);
            } else {
                coproc_fb_op_rect_t bar = { COPROC_FB_OP_RECT, 2u, (int16_t)(wx + 10), (int16_t)(wy + 2), 8u, 22u };
                memcpy(&ops[olen], &bar, sizeof(bar)); olen += sizeof(bar);
            }
        }
        /* Crisp 2px center crosshair */
        coproc_fb_op_rect_t ch1 = { COPROC_FB_OP_RECT, 3u, 78, 42, 5u, 1u };
        coproc_fb_op_rect_t ch2 = { COPROC_FB_OP_RECT, 3u, 80, 40, 1u, 5u };
        memcpy(&ops[olen], &ch1, sizeof(ch1)); olen += sizeof(ch1);
        memcpy(&ops[olen], &ch2, sizeof(ch2)); olen += sizeof(ch2);
    }

    duke_coproc_fb_draw_begin(ops, olen);
}

uint8_t duke_game_render_frame(uint8_t fps_now) {
    duke_game_render_kick(fps_now);
    return duke_coproc_fb_draw_wait();
}

/* ==================== HUD & Scoreboard Queries ==================== */
uint8_t duke_game_poll_hud(DukeHudState *out, uint8_t *out_top_dirty, uint8_t *out_bar_dirty) {
    DukePlayer *lp = &g_pl[g_local_seat];
    uint8_t ai = (lp->weapon == WPN_PISTOL || lp->weapon == WPN_CHAINGUN) ? 0u :
                 (lp->weapon == WPN_SHOTGUN) ? 1u : (lp->weapon == WPN_ROCKET) ? 2u : 3u;
    out->health      = lp->health;
    out->armor       = lp->armor;
    out->ammo        = lp->ammo[ai];
    out->weapon      = lp->weapon;
    out->weapon_mask = lp->weapon_mask;
    out->frags       = lp->frags;
    out->jet_fuel    = lp->jet_fuel;
    out->jet_active  = lp->jet_active;
    out->med_charge  = lp->med_charge;
    out->cam_active  = g_cam_active;
    out->cam_count   = g_map.camera_count;
    out->fps         = g_last_fps;
    out->render_mode = g_render_mode;
    out->online      = (g_mode == 0u) ? 1u : 0u;
    out->local_seat  = g_local_seat;
    out->active_mask = g_active_mask;
    out->joining     = (g_mode == 0u) ? DukeNetJoining() : 0u;
    out->map_code    = g_map.code;
    out->toast       = g_toast;

    uint8_t any = (uint8_t)(g_top_dirty | g_bar_dirty);
    if (out_top_dirty) *out_top_dirty = g_top_dirty;
    if (out_bar_dirty) *out_bar_dirty = g_bar_dirty;
    g_top_dirty = 0u;
    g_bar_dirty = 0u;
    return any;
}

void duke_game_get_scores(uint8_t *out_mask, uint8_t out_frags[4], uint8_t *out_over, uint8_t *out_winner) {
    if (out_mask) *out_mask = g_active_mask;
    for (uint8_t i = 0u; i < 4u; i++) out_frags[i] = g_pl[i].frags;
    if (out_over) *out_over = g_match_over;
    if (out_winner) *out_winner = g_match_winner;
}

const DukeMapHeader *duke_game_map_hdr(void) { return &g_map; }

/* ==================== MegaDoom-Style Drop-In Late-Join Snapshot ==================== */
typedef struct { uint8_t *data; uint16_t size; } DukeNetSpan;
#define DNET_SPAN(v) { (uint8_t *)(void *)&(v), sizeof(v) }
static const DukeNetSpan duke_net_spans[] PROGMEM = {
    DNET_SPAN(g_pl),
    DNET_SPAN(g_projs),
    DNET_SPAN(g_doors),
    DNET_SPAN(g_lifts),
    DNET_SPAN(g_pickup_cd),
    DNET_SPAN(g_sim_tick),
    DNET_SPAN(g_rng),
    DNET_SPAN(g_frag_limit),
    DNET_SPAN(g_match_over),
    DNET_SPAN(g_match_winner),
    DNET_SPAN(g_active_mask),
};
#undef DNET_SPAN

uint16_t DukeNetStateSize(void) {
    uint16_t sz = 0u;
    for (uint8_t i = 0u; i < (uint8_t)(sizeof(duke_net_spans) / sizeof(duke_net_spans[0])); i++) {
        sz = (uint16_t)(sz + pgm_read_word(&duke_net_spans[i].size));
    }
    return (uint16_t)((sz + 15u) & ~15u);
}

uint8_t DukeNetStateByte(uint16_t offset, uint8_t write, uint8_t value) {
    for (uint8_t i = 0u; i < (uint8_t)(sizeof(duke_net_spans) / sizeof(duke_net_spans[0])); i++) {
        uint16_t sz = pgm_read_word(&duke_net_spans[i].size);
        if (offset < sz) {
            uint8_t *p = (uint8_t *)(uintptr_t)pgm_read_word(&duke_net_spans[i].data) + offset;
            if (write) *p = value;
            return *p;
        }
        offset = (uint16_t)(offset - sz);
    }
    return 0u;
}

void DukeNetStateDone(void) {
    /* Re-sync all live door & elevator sector heights into ESP8266 arena after late-join! */
    for (uint8_t i = 0u; i < g_map.door_count && i < DUKE_MAX_DOORS; i++) {
        patch_sector_z(g_doors[i].sector, 1u, g_doors[i].cur_z);
    }
    for (uint8_t i = 0u; i < g_map.lift_count && i < DUKE_MAX_LIFTS; i++) {
        patch_sector_z(g_lifts[i].sector, 0u, g_lifts[i].cur_z);
    }
    duke_game_sync_online_mask(DukeNetMask());
    g_cam_active = 0u;
    g_top_dirty = 1u;
    g_bar_dirty = 1u;
}
