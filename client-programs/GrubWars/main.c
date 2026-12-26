/*
 * GrubWars - 16-Color Hardware-Scrolling Destructible Artillery Game for Uzebox
 *
 * Powered by the UzeNet ESP8266 Coprocessor:
 *   - COPROC_CMD_PROC_GEN (0x19): 4 procedural biomes (FBM_NOISE/CAVE_CA/VORONOI/BSP_ROOMS)
 *   - COPROC_FB_FLAG_PACKED_4BPP: 16-color sky/backdrop bands streamed to 128 KiB SPI RAM
 *   - COPROC_CMD_VM_* (vmcc C bytecode): 160 MHz tactical AI + wind/gravity ballistic solver
 *   - COPROC_CMD_PHYS_BATCH (0x18): wind/gravity explosion debris particle integration
 *   - COPROC_CMD_STATE_HASH (0x0D): FNV-1a lockstep turn verification
 *   - PA7 (0x7E) + Coproc (0xA5) mux: 2P UzeNet deterministic lockstep rooms
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>

#include "videoModeGW/gw_display.h"
#include "videoModeGW/videoModeGW.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "gw_audio.h"
#include "gw_coproc.h"
#include "gw_net.h"
#include "gw_gfx.h"
#include "gw_terrain.h"
#include "gw_weapons.h"
#include "vm/gw_ai_vm_blob.h"
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"

UZENET_ROM_IDENTITY_DEFINE(gw_rom_identity, "GRUBWARS", 4UL);

/* ---- Game Constants ---- */
#define MAX_GRUBS      8u
#define MAX_PROJS      8u
#define MAX_MINES      4u
#define MAX_CRATES     3u
#define MAX_BARRELS    3u
#define MAX_PARTS      16u
#define TURN_SECS      45u
#define FPS            60u

enum {
    MODE_AI = 0,
    MODE_HOTSEAT,
    MODE_ONLINE
};

enum {
    STATE_TITLE = 0,
    STATE_NET_LOBBY,
    STATE_GEN_MAP,
    STATE_TURN_AIM,
    STATE_PICK_TARGET,
    STATE_WEAPON_MENU,
    STATE_AI_THINK,
    STATE_AI_EXEC,
    STATE_ACTION,
    STATE_RETREAT,
    STATE_TURN_END,
    STATE_GAME_OVER
};

/* ---- Entities ---- */
typedef struct {
    int32_t x_q8, y_q8;     /* Q8.8 world coords (0..320, 0..160 - int32 prevents 128px overflow!) */
    int16_t vx, vy;         /* Q8.8 velocity */
    uint8_t hp;
    uint8_t team;           /* 0=Red, 1=Blue */
    uint8_t alive;
    int8_t  facing;         /* -1 or +1 */
    uint8_t on_ground;
    int16_t fall_start_y;
    uint8_t walk_anim;
} GwGrub;

typedef struct {
    uint8_t active;
    uint8_t wpn;
    uint8_t sub_munition;   /* 1 if cluster child */
    int32_t x_q8, y_q8;
    int16_t vx, vy;
    uint16_t fuse_frames;
    int16_t tgt_x, tgt_y;   /* for Seeker Dart homing */
    uint8_t bell_played;
    uint8_t age;
} GwProj;

typedef struct {
    uint8_t active;
    uint8_t armed;
    uint8_t triggered;
    uint8_t fuse;
    int16_t x, y;
} GwMine;

typedef struct {
    uint8_t active;
    uint8_t kind;           /* 0=weapon, 1=medkit */
    int16_t x, y;
} GwCrate;

typedef struct {
    uint8_t active;
    int16_t x, y;
} GwBarrel;

typedef struct {
    uint8_t active;
    int16_t cx, cy;
    uint8_t max_r;
    uint8_t tick;
} GwBlastFx;

/* ---- Global Match State ---- */
static GwGrub   g_grubs[MAX_GRUBS];
static GwProj   g_projs[MAX_PROJS];
static GwMine   g_mines[MAX_MINES];
static GwCrate  g_crates[MAX_CRATES];
static GwBarrel g_barrels[MAX_BARRELS];
static GwBlastFx g_blast_fx;
static coproc_phys_body_t g_parts[MAX_PARTS];

static uint8_t  g_ammo[2][GW_WPN_COUNT];
static uint8_t  g_state = STATE_TITLE;
static uint8_t  g_mode = MODE_AI;
static uint8_t  g_biome = GW_BIOME_MEADOW;
static uint8_t  g_ai_diff = 1u; /* 0=Recruit, 1=Veteran, 2=Ace */
static uint32_t g_seed = 0x20261223UL;
static uint32_t g_rng = 0x13572468UL;
static uint8_t  g_menu_row = 0u;

static uint8_t  g_turn_team = 0u;
static uint8_t  g_team_cursor[2] = { 0u, 0u };
static uint8_t  g_active_grub = 0u;
static uint8_t  g_turn_num = 1u;
static uint16_t g_turn_frames = 0u;
static uint8_t  g_water_y = GW_WATER_INIT_Y;
static int8_t   g_wind = 0; /* -12..+12 */

static uint8_t  g_cur_wpn = WPN_THUMPER;
static int8_t   g_aim_deg = 30;      /* -75..+75 */
static uint8_t  g_fuse_sec = 3u;     /* 1..5 */
static uint8_t  g_charging = 0u;
static uint8_t  g_charge_pwr = 20u;  /* 20..100 */
static uint8_t  g_shots_left = 0u;   /* for Double Buck (2 shots) */
static uint8_t  g_ripper_left = 0u;  /* for Rattle Ripper (10 rounds) */
static uint8_t  g_bore_frames = 0u;  /* for Flame Bore tunnel */
static uint8_t  g_jet_fuel = 0u;     /* for Puff Pack flight */
static uint8_t  g_rope_active = 0u;  /* for Grapple Line */
static int16_t  g_rope_ax = 0, g_rope_ay = 0;
static uint8_t  g_rope_len = 24u;
static uint8_t  g_girder_vert = 0u;

static int16_t  g_pick_x = 216, g_pick_y = 110;
static uint8_t  g_free_cam = 0u;
static int16_t  g_cam_x = 136, g_cam_y = 40;
static int16_t  g_cam_target_x = 136, g_cam_target_y = 40;
static uint8_t  g_shake = 0u;
static uint16_t g_frame_cnt = 0u;
volatile uint16_t gw_game_ticks = 0u;
#define HUD_DIRTY_TOP  1u
#define HUD_DIRTY_BOT  2u
#define HUD_DIRTY_ALL  3u
static uint8_t  g_hud_dirty = HUD_DIRTY_ALL;
static uint8_t  g_panel_dirty = 1u;
static uint8_t  g_wpn_prev_sel = 0u;
static uint8_t  g_static_dirty = 2u; /* 2=static entity refresh, 0=clean */
static uint8_t  g_grub_drawn_valid = 0u;
static uint8_t  g_grub_drawn_act = 0u;
static uint8_t  g_grub_drawn_anim = 0u;
static int16_t  g_grub_drawn_x[MAX_GRUBS];
static int16_t  g_grub_drawn_y[MAX_GRUBS];
static int8_t   g_grub_drawn_face[MAX_GRUBS];
static uint8_t  g_grub_drawn_hp[MAX_GRUBS];
static int16_t  g_xhair_x = -1, g_xhair_y = -1;

static void gw_pause_av(uint8_t pause) {
    if (pause) {
        UosAudioSetEnabled(0u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        UosAudioWaitFrame();
        UosSpiWaitSafe();
        g_gw_video_active = 0u;
    } else {
        UosAudioWaitFrame();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_gw_video_active = 1u;
        if (!gw_audio_is_muted()) UosAudioSetEnabled(1u);
    }
}

static void redraw_hud(void);
static void draw_static_world_entities(uint8_t dyn_grub_mask);
static uint8_t  g_retreat_frames = 0u;
static uint8_t  g_turn_end_delay = 0u;
static uint8_t  g_winner = 255u;

/* Banner popup text */
static char     g_banner[24];
static uint8_t  g_banner_timer = 0u;

/* AI plan returned by 160 MHz ESP8266 VM */
typedef struct {
    uint8_t done;
    uint8_t weapon;
    int8_t  aim_deg;
    uint8_t power;
    uint8_t fuse;
    int8_t  facing;
    int8_t  move_dir;
    uint8_t move_steps;
    int16_t target_x;
    int16_t target_y;
    int16_t score;
    uint16_t ok_magic;
} GwAiPlan;

static GwAiPlan g_ai_plan;
static uint8_t  g_ai_step_timer = 0u;

/* Lockstep networking state */
static uint8_t  g_net_seq = 0u;
static uint8_t  g_net_synced = 0u;
static uint8_t  g_net_desync = 0u;
static uint8_t  g_net_waiting = 0u;
static uint16_t g_prev_pad = 0u;

/* Q8 cos LUT matching vm/gw_ai_vm.c exactly for deterministic physics! */
static const int16_t k_cos90[16] PROGMEM = {
    256, 255, 250, 243, 234, 222, 207, 190,
    171, 150, 128, 104,  79,  53,  27,   0
};

static int16_t iabs16(int16_t v) { return v < 0 ? -v : v; }

static int16_t fast_cos(int8_t deg) {
    int16_t a = deg < 0 ? -deg : deg;
    if (a > 90) a = 90;
    uint8_t idx = (uint8_t)((a + 3) / 6);
    if (idx > 15u) idx = 15u;
    return (int16_t)pgm_read_word(&k_cos90[idx]);
}

static int16_t fast_sin(int8_t deg) {
    int16_t a = deg < 0 ? -deg : deg;
    if (a > 90) a = 90;
    uint8_t idx = (uint8_t)((90 - a + 3) / 6);
    if (idx > 15u) idx = 15u;
    int16_t v = (int16_t)pgm_read_word(&k_cos90[idx]);
    return deg < 0 ? -v : v;
}

static uint32_t gw_rand(void) {
    uint32_t x = g_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rng = x ? x : 0x5A17C0DEUL;
    return g_rng;
}

static void set_banner_p(const char *ps, uint8_t frames) {
    uint8_t i = 0u;
    while (i < 22u) {
        char c = (char)pgm_read_byte(ps + i);
        g_banner[i] = c;
        if (!c) break;
        i++;
    }
    g_banner[22] = 0;
    g_banner_timer = frames;
    g_hud_dirty |= HUD_DIRTY_BOT;
}

static uint8_t wpn_flags(uint8_t w) { return pgm_read_byte(&k_weapons[w].flags); }
static uint8_t wpn_radius(uint8_t w) { return pgm_read_byte(&k_weapons[w].radius); }
static uint8_t wpn_damage(uint8_t w) { return pgm_read_byte(&k_weapons[w].damage); }
static uint8_t wpn_col(uint8_t w)    { return pgm_read_byte(&k_weapons[w].col); }

static void fmt_u16(char *dst, uint16_t v) {
    char tmp[6];
    uint8_t n = 0u;
    if (v == 0u) { dst[0] = '0'; dst[1] = 0; return; }
    while (v && n < 5u) { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; }
    for (uint8_t i = 0u; i < n; i++) dst[i] = tmp[n - 1u - i];
    dst[n] = 0;
}

static void update_camera(void) {
    int16_t tx = g_cam_target_x;
    int16_t ty = g_cam_target_y;
    if (tx < 0) tx = 0;
    if (tx > GW_MAX_CAM_X) tx = GW_MAX_CAM_X;
    if (ty < 0) ty = 0;
    if (ty > GW_MAX_CAM_Y) ty = GW_MAX_CAM_Y;

    if (g_cam_x < tx) {
        g_cam_x += (tx - g_cam_x > 16) ? 6 : 2;
        if (g_cam_x > tx) g_cam_x = tx;
    } else if (g_cam_x > tx) {
        g_cam_x -= (g_cam_x - tx > 16) ? 6 : 2;
        if (g_cam_x < tx) g_cam_x = tx;
    }
    if (g_cam_y < ty) {
        g_cam_y += (ty - g_cam_y > 12) ? 4 : 2;
        if (g_cam_y > ty) g_cam_y = ty;
    } else if (g_cam_y > ty) {
        g_cam_y -= (g_cam_y - ty > 12) ? 4 : 2;
        if (g_cam_y < ty) g_cam_y = ty;
    }

    int16_t sx = g_cam_x;
    int16_t sy = g_cam_y;
    if (g_shake > 0u) {
        sx += ((g_shake & 1u) ? 4 : -4);
        sy += ((g_shake & 2u) ? 2 : -2);
        g_shake--;
    }
    gw_video_set_cam(sx, sy);
}

static void center_cam_on(int16_t wx, int16_t wy) {
    g_cam_target_x = wx - 80;
    g_cam_target_y = wy - 80;
    if (g_cam_target_x < 0) g_cam_target_x = 0;
    if (g_cam_target_x > GW_MAX_CAM_X) g_cam_target_x = GW_MAX_CAM_X;
    if (g_cam_target_y < 0) g_cam_target_y = 0;
    if (g_cam_target_y > GW_MAX_CAM_Y) g_cam_target_y = GW_MAX_CAM_Y;
}

static uint16_t team_hp_sum(uint8_t team) {
    uint16_t s = 0u;
    for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
        if (g_grubs[i].alive && g_grubs[i].team == team) s += g_grubs[i].hp;
    }
    return s;
}

/* ---- Explosions, Knockback & Coprocessor Debris Particles ---- */

static void spawn_particles(int16_t cx, int16_t cy, uint8_t count, uint8_t col_tag) {
    uint8_t spawned = 0u;
    for (uint8_t i = 0u; i < MAX_PARTS && spawned < count; i++) {
        if (g_parts[i].flags & COPROC_PHYS_BODY_ACTIVE) continue;
        uint32_t r = gw_rand();
        g_parts[i].x = (int16_t)(cx << 4);
        g_parts[i].y = (int16_t)(cy << 4);
        g_parts[i].vx = (int16_t)(((int16_t)(r & 63u) - 32) * 2);
        g_parts[i].vy = (int16_t)(-16 - (int16_t)((r >> 6) & 47u));
        g_parts[i].radius = 1u;
        g_parts[i].life = (uint8_t)(16u + ((r >> 12) & 15u));
        g_parts[i].flags = COPROC_PHYS_BODY_ACTIVE;
        g_parts[i].tag = (uint8_t)(col_tag ? col_tag : ((r & 1u) ? COL_ORANGE : COL_YELLOW));
        spawned++;
    }
}

static void explode_at(int16_t cx, int16_t cy, uint8_t radius, uint8_t max_dmg, uint8_t big_sfx) {
    gw_terrain_carve_circle(cx, cy, radius);
    gw_audio_play(big_sfx ? GW_SFX_EXPLODE_BIG : GW_SFX_EXPLODE_SM);
    g_shake = (uint8_t)(radius >= 20u ? 14u : 7u);
    g_blast_fx.active = 1u;
    g_blast_fx.cx = cx;
    g_blast_fx.cy = cy;
    g_blast_fx.max_r = radius;
    g_blast_fx.tick = 0u;
    spawn_particles(cx, cy, (uint8_t)(radius >= 20u ? 12u : 7u), 0u);
    center_cam_on(cx, cy);

    /* Damage & radial blast impulse on all grubs */
    int16_t blast_r = (int16_t)radius + 10;
    int32_t br2 = (int32_t)blast_r * blast_r;
    for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
        GwGrub *g = &g_grubs[i];
        if (!g->alive) continue;
        int16_t gx = g->x_q8 >> 8;
        int16_t gy = (g->y_q8 >> 8) - 4;
        int16_t dx = gx - cx;
        int16_t dy = gy - cy;
        int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
        if (d2 > br2) continue;

        /* Linear falloff approximation */
        uint16_t pct = (uint16_t)(256u - (uint16_t)((d2 * 220L) / (br2 + 1L)));
        uint8_t dmg = (uint8_t)(((uint16_t)max_dmg * pct) >> 8);
        if (dmg < 4u) dmg = 4u;
        if (dmg >= g->hp) {
            g->hp = 0u;
            g->alive = 0u;
            gw_audio_play(GW_SFX_HURT);
        } else {
            g->hp = (uint8_t)(g->hp - dmg);
        }
        /* Knockback launch */
        int16_t kx = (dx == 0) ? ((i & 1u) ? 240 : -240) : (int16_t)((dx * (int16_t)pct) >> 3);
        if (kx > 900) kx = 900;
        if (kx < -900) kx = -900;
        int16_t ky = (int16_t)(-380 - ((int16_t)pct * 2));
        if (ky < -1050) ky = -1050;
        g->vx += kx;
        g->vy = ky;
        g->on_ground = 0u;
        g->fall_start_y = g->y_q8 >> 8;
    }

    /* Trigger nearby explosive oil barrels (chain reaction!) */
    for (uint8_t i = 0u; i < MAX_BARRELS; i++) {
        if (!g_barrels[i].active) continue;
        int16_t dx = g_barrels[i].x - cx;
        int16_t dy = (g_barrels[i].y - 4) - cy;
        if ((int32_t)dx * dx + (int32_t)dy * dy <= br2) {
            g_barrels[i].active = 0u;
            explode_at(g_barrels[i].x, g_barrels[i].y - 4, 18u, 44u, 1u);
        }
    }

    /* Trigger nearby mines */
    for (uint8_t i = 0u; i < MAX_MINES; i++) {
        if (!g_mines[i].active) continue;
        int16_t dx = g_mines[i].x - cx;
        int16_t dy = g_mines[i].y - cy;
        if ((int32_t)dx * dx + (int32_t)dy * dy <= br2) {
            g_mines[i].triggered = 1u;
            if (g_mines[i].fuse > 20u) g_mines[i].fuse = 20u;
        }
    }
    g_hud_dirty = HUD_DIRTY_ALL;
    g_static_dirty = 2u;
}

static GwProj *alloc_proj(void) {
    for (uint8_t i = 0u; i < MAX_PROJS; i++) {
        if (!g_projs[i].active) {
            memset(&g_projs[i], 0, sizeof(GwProj));
            g_projs[i].active = 1u;
            return &g_projs[i];
        }
    }
    return NULL;
}

static void consume_ammo(uint8_t team, uint8_t wpn) {
    if (g_ammo[team][wpn] != 255u && g_ammo[team][wpn] > 0u) {
        g_ammo[team][wpn]--;
        if (g_ammo[team][wpn] == 0u) g_cur_wpn = WPN_THUMPER;
    }
}

/* ---- Firing All 16 Original-Named Arsenal Weapons ---- */
static void fire_current_weapon(uint8_t power_pct) {
    GwGrub *g = &g_grubs[g_active_grub];
    int16_t gx = g->x_q8 >> 8;
    int16_t gy = g->y_q8 >> 8;
    uint8_t w = g_cur_wpn;

    if (g_ammo[g_turn_team][w] == 0u) {
        gw_audio_play(GW_SFX_BEEP);
        return;
    }

    /* 1. Hitscan firearms: Double Buck (Shotgun) & Rattle Ripper (Uzi) */
    if (w == WPN_BUCK || w == WPN_RIPPER) {
        int16_t dx = fast_cos(g_aim_deg) * g->facing;
        int16_t dy = -fast_sin(g_aim_deg);
        if (w == WPN_RIPPER) {
            /* Add slight spread for rapid spray */
            dy += (int16_t)((gw_rand() % 33u) - 16);
        }
        int32_t rx = (int32_t)gx << 8;
        int32_t ry = (int32_t)(gy - 6) << 8;
        int16_t hx = gx, hy = gy - 6;
        uint8_t hit = 0u;
        gw_audio_play(GW_SFX_FIRE_GUN);
        for (uint8_t st = 0u; st < 120u; st++) {
            rx += dx * 2;
            ry += dy * 2;
            int16_t px = (int16_t)(rx >> 8);
            int16_t py = (int16_t)(ry >> 8);
            if (px < 1 || px >= GW_WORLD_W - 1 || py < 1 || py >= GW_WORLD_H - 1) break;
            if (st >= 2u && gw_terrain_is_solid(px, py)) { hx = px; hy = py; hit = 1u; break; }
            for (uint8_t gi = 0u; gi < MAX_GRUBS; gi++) {
                if (gi == g_active_grub || !g_grubs[gi].alive) continue;
                int16_t tx = g_grubs[gi].x_q8 >> 8;
                int16_t ty = (g_grubs[gi].y_q8 >> 8) - 5;
                if (iabs16(px - tx) <= 5 && iabs16(py - ty) <= 6) {
                    hx = px; hy = py; hit = 1u;
                    g_grubs[gi].vx += (g->facing * (w == WPN_BUCK ? 520 : 180));
                    g_grubs[gi].vy -= (w == WPN_BUCK ? 260 : 80);
                    g_grubs[gi].on_ground = 0u;
                    break;
                }
            }
            if (hit) break;
        }
        gw_overlay_mark_dirty(gx < hx ? gx : hx, (gy - 6) < hy ? (gy - 6) : hy,
                              (uint8_t)(iabs16(hx - gx) + 2), (uint8_t)(iabs16(hy - (gy - 6)) + 2));
        gw_field_line(gx, gy - 6, hx, hy, COL_YELLOW);
        if (hit) explode_at(hx, hy, wpn_radius(w), wpn_damage(w), 0u);

        if (w == WPN_BUCK) {
            if (g_shots_left == 0u) g_shots_left = 1u; /* 1 shot remaining */
            else {
                g_shots_left = 0u;
                g_retreat_frames = 150u;
                g_state = STATE_RETREAT;
            }
        } else {
            if (g_ripper_left == 0u) {
                g_ripper_left = 9u;
                g_state = STATE_ACTION;
            }
        }
        return;
    }

    /* 2. Uppercut Blast (Fire Punch) */
    if (w == WPN_UPPERCUT) {
        gw_audio_play(GW_SFX_FIRE_ROCKET);
        g->vy = -720;
        g->vx = (int16_t)(g->facing * 180);
        g->on_ground = 0u;
        int16_t px = gx + g->facing * 9;
        int16_t py = gy - 8;
        explode_at(px, py, 10u, 32u, 0u);
        for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
            if (i == g_active_grub || !g_grubs[i].alive) continue;
            int16_t ex = g_grubs[i].x_q8 >> 8;
            int16_t ey = g_grubs[i].y_q8 >> 8;
            if (iabs16(ex - px) <= 14 && iabs16(ey - py) <= 14) {
                g_grubs[i].vx = (int16_t)(g->facing * 640);
                g_grubs[i].vy = -820;
                g_grubs[i].on_ground = 0u;
            }
        }
        g_retreat_frames = 120u;
        g_state = STATE_RETREAT;
        return;
    }

    /* 3. Red Stick (Dynamite) - drop at feet with 5s fuse & retreat! */
    if (w == WPN_REDSTICK) {
        GwProj *p = alloc_proj();
        if (p) {
            consume_ammo(g_turn_team, w);
            p->wpn = w;
            p->x_q8 = g->x_q8;
            p->y_q8 = (int32_t)(gy - 3) << 8;
            p->vx = 0; p->vy = 0;
            p->fuse_frames = (uint16_t)g_fuse_sec * FPS;
            gw_audio_play(GW_SFX_BEEP);
            set_banner_p(PSTR("RUN! RED STICK!"), 90u);
            g_retreat_frames = 180u;
            g_state = STATE_RETREAT;
        }
        return;
    }

    /* 4. Snap Disc (Land Mine) */
    if (w == WPN_SNAPDISC) {
        for (uint8_t i = 0u; i < MAX_MINES; i++) {
            if (!g_mines[i].active) {
                consume_ammo(g_turn_team, w);
                g_mines[i].active = 1u;
                g_mines[i].armed = 0u;
                g_mines[i].triggered = 0u;
                g_mines[i].fuse = 90u;
                g_mines[i].x = gx + g->facing * 5;
                g_mines[i].y = gy;
                gw_audio_play(GW_SFX_CLICK);
                set_banner_p(PSTR("SNAP DISC SET!"), 70u);
                g_retreat_frames = 150u;
                g_state = STATE_RETREAT;
                break;
            }
        }
        return;
    }

    /* 5. Sky Carpet (Airstrike) */
    if (w == WPN_SKYCARPET) {
        consume_ammo(g_turn_team, w);
        gw_audio_play(GW_SFX_FIRE_ROCKET);
        set_banner_p(PSTR("INCOMING CARPET!"), 90u);
        for (uint8_t k = 0u; k < 5u; k++) {
            GwProj *p = alloc_proj();
            if (!p) break;
            p->wpn = w;
            int16_t sx = g_pick_x - 32 + (int16_t)k * 16;
            if (sx < 8) sx = 8;
            if (sx > GW_WORLD_W - 8) sx = GW_WORLD_W - 8;
            p->x_q8 = (int32_t)sx << 8;
            p->y_q8 = (int32_t)(4 + k * 4) << 8;
            p->vx = (int16_t)(g->facing * 120);
            p->vy = 160;
        }
        g_state = STATE_ACTION;
        return;
    }

    /* 6. Flame Bore (Blowtorch) */
    if (w == WPN_FLAMEBORE) {
        consume_ammo(g_turn_team, w);
        g_bore_frames = 75u;
        set_banner_p(PSTR("FLAME BORE!"), 60u);
        g_state = STATE_ACTION;
        return;
    }

    /* 7. Steel Plank (Girder) */
    if (w == WPN_STEELPLANK) {
        consume_ammo(g_turn_team, w);
        if (g_girder_vert) gw_terrain_place_girder(g_pick_x - 3, g_pick_y - 14, 6u, 28u);
        else               gw_terrain_place_girder(g_pick_x - 16, g_pick_y - 3, 32u, 6u);
        gw_audio_play(GW_SFX_CRATE);
        set_banner_p(PSTR("PLANK PLACED!"), 60u);
        g_cur_wpn = WPN_THUMPER;
        g_state = STATE_TURN_AIM;
        g_hud_dirty |= HUD_DIRTY_BOT;
        g_static_dirty = 2u;
        return;
    }

    /* 8. Grapple Line (Ninja Rope) */
    if (w == WPN_GRAPPLE) {
        int16_t dx = fast_cos(g_aim_deg) * g->facing;
        int16_t dy = -fast_sin(g_aim_deg);
        int32_t rx = (int32_t)gx << 8;
        int32_t ry = (int32_t)(gy - 6) << 8;
        for (uint8_t st = 0u; st < 72u; st++) {
            rx += dx * 2; ry += dy * 2;
            int16_t px = (int16_t)(rx >> 8);
            int16_t py = (int16_t)(ry >> 8);
            if (px < 2 || px >= GW_WORLD_W - 2 || py < 2 || py >= GW_WORLD_H - 2) break;
            if (st >= 4u && gw_terrain_is_solid(px, py)) {
                consume_ammo(g_turn_team, w);
                g_rope_active = 1u;
                g_rope_ax = px; g_rope_ay = py;
                int16_t ddx = px - gx, ddy = py - gy;
                int16_t dist = iabs16(ddx) + iabs16(ddy);
                g_rope_len = (uint8_t)(dist > 56 ? 56 : (dist < 14 ? 14 : dist));
                g->on_ground = 0u;
                gw_audio_play(GW_SFX_JUMP);
                set_banner_p(PSTR("GRAPPLE HOOKED!"), 60u);
                return;
            }
        }
        gw_audio_play(GW_SFX_BEEP);
        return;
    }

    /* 9. Puff Pack (Jetpack) */
    if (w == WPN_PUFFPACK) {
        consume_ammo(g_turn_team, w);
        g_jet_fuel = 140u;
        g->on_ground = 0u;
        set_banner_p(PSTR("PUFF PACK ON!"), 60u);
        return;
    }

    /* 10. Ballistic Projectiles: Thumper Tube, Seeker Dart, Pinecone Pop,
     *     Shrapnel Pod, Bouncy Melon, Sacred Bell! */
    GwProj *p = alloc_proj();
    if (!p) return;
    consume_ammo(g_turn_team, w);
    p->wpn = w;
    p->x_q8 = (int32_t)(gx + g->facing * 4) << 8;
    p->y_q8 = (int32_t)(gy - 6) << 8;
    int16_t spd = (int16_t)(256 + (int16_t)power_pct * 14);
    p->vx = (int16_t)(((int32_t)spd * fast_cos(g_aim_deg)) >> 8) * g->facing;
    p->vy = (int16_t)-(((int32_t)spd * fast_sin(g_aim_deg)) >> 8);
    if (wpn_flags(w) & WF_FUSE) {
        p->fuse_frames = (w == WPN_SACREDBELL) ? (3u * FPS) : ((uint16_t)g_fuse_sec * FPS);
    }
    if (w == WPN_SEEKER) {
        p->tgt_x = g_pick_x;
        p->tgt_y = g_pick_y;
    }
    gw_audio_play((wpn_flags(w) & WF_BOUNCE) ? GW_SFX_JUMP : GW_SFX_FIRE_ROCKET);
    g_state = STATE_ACTION;
    g_hud_dirty |= HUD_DIRTY_BOT;
}

/* ---- Call 160 MHz ESP8266 Coprocessor VM for Tactical AI Decision ---- */
static void run_coproc_ai(void) {
    memset(&g_ai_plan, 0, sizeof(g_ai_plan));
    uint16_t ammo_mask = 0u;
    for (uint8_t w = 0u; w < GW_WPN_COUNT; w++) {
        if (g_ammo[g_turn_team][w] > 0u) ammo_mask |= (uint16_t)(1u << w);
    }

    if (g_gw_coproc.ready && g_gw_coproc.vm_ready) {
        struct {
            uint8_t cmd, p0, p1, p2;
            int16_t x, y;
            uint16_t ammo_mask;
            uint16_t rng_seed;
            struct { int16_t x, y; uint8_t hp, team, alive, pad; } grubs[MAX_GRUBS];
        } req;
        memset(&req, 0, sizeof(req));
        req.cmd = 5u; /* VM_CMD_AI_THINK */
        req.p0 = g_active_grub;
        req.p1 = g_ai_diff;
        req.p2 = g_water_y;
        req.x = (int16_t)g_wind;
        req.y = 0;
        req.ammo_mask = ammo_mask;
        req.rng_seed = (uint16_t)(gw_rand() & 0xFFFFu);
        for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
            req.grubs[i].x = g_grubs[i].x_q8 >> 8;
            req.grubs[i].y = g_grubs[i].y_q8 >> 8;
            req.grubs[i].hp = g_grubs[i].hp;
            req.grubs[i].team = g_grubs[i].team;
            req.grubs[i].alive = g_grubs[i].alive;
        }
        if (gw_coproc_vm_run_to_yield(10u, GW_VM_g_req, &req, sizeof(req),
                                      GW_VM_g_resp, &g_ai_plan, sizeof(g_ai_plan)) &&
            g_ai_plan.ok_magic == 0x6757u) {
            return;
        }
    }

    /* Clean local fallback AI if ESP8266 VM isn't attached */
    GwGrub *me = &g_grubs[g_active_grub];
    int16_t mx = me->x_q8 >> 8;
    int16_t best_ex = 216, best_ey = 120;
    int32_t best_d2 = 999999L;
    for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
        if (!g_grubs[i].alive || g_grubs[i].team == g_turn_team) continue;
        int16_t dx = (g_grubs[i].x_q8 >> 8) - mx;
        int16_t dy = (g_grubs[i].y_q8 >> 8) - (me->y_q8 >> 8);
        int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
        if (d2 < best_d2) { best_d2 = d2; best_ex = g_grubs[i].x_q8 >> 8; best_ey = g_grubs[i].y_q8 >> 8; }
    }
    g_ai_plan.done = 1u;
    g_ai_plan.weapon = WPN_THUMPER;
    g_ai_plan.facing = (best_ex >= mx) ? 1 : -1;
    g_ai_plan.aim_deg = 42;
    g_ai_plan.power = (uint8_t)(45u + (uint8_t)(iabs16(best_ex - mx) / 3));
    if (g_ai_plan.power > 95u) g_ai_plan.power = 95u;
    g_ai_plan.fuse = 3u;
    g_ai_plan.target_x = best_ex;
    g_ai_plan.target_y = best_ey;
}

/* ---- World & Turn Setup ---- */
static void start_next_turn(uint8_t switch_team) {
    uint16_t hp0 = team_hp_sum(0u);
    uint16_t hp1 = team_hp_sum(1u);
    if (hp0 == 0u || hp1 == 0u) {
        g_winner = (hp0 > hp1) ? 0u : (hp1 > hp0 ? 1u : 2u);
        g_state = STATE_GAME_OVER;
        g_panel_dirty = 1u;
        gw_audio_play(GW_SFX_WIN);
        g_hud_dirty = HUD_DIRTY_ALL;
        return;
    }

    if (switch_team) {
        g_turn_team ^= 1u;
        g_turn_num++;
        /* Sudden Death rising water after turn 12! */
        if (g_turn_num >= 13u && g_water_y > 120u) {
            g_water_y = (uint8_t)(g_water_y - 10u);
            /* Paint newly risen water rows into Bank 1 + Bank 0 */
            memset(g_gw_row_buf, (COL_WATER << 4) | COL_WATER, GW_WORLD_STRIDE);
            for (uint8_t wy = g_water_y; wy < (uint8_t)(g_water_y + 10u); wy++) {
                uint16_t row_off = (uint16_t)wy * GW_WORLD_STRIDE;
                UosSpiWrite(1u, (uint16_t)(GW_CLEAN_ADDR + row_off), g_gw_row_buf, GW_WORLD_STRIDE);
                UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + row_off), g_gw_row_buf, GW_WORLD_STRIDE);
            }
            set_banner_p(PSTR("SUDDEN DEATH! WATER!"), 90u);
        }
        /* Drop bonus crate every 3 turns (cavern-safe standable ledge!) */
        if ((g_turn_num % 3u) == 0u) {
            for (uint8_t i = 0u; i < MAX_CRATES; i++) {
                if (!g_crates[i].active) {
                    int16_t cx = (int16_t)(32 + (gw_rand() % (GW_WORLD_W - 64u)));
                    int16_t min_y = gw_terrain_is_cavern(g_biome) ? 26 : 8;
                    int16_t cy = gw_terrain_find_standable(cx, min_y, (int16_t)g_water_y - 8);
                    if (cy < (int16_t)g_water_y - 4) {
                        g_crates[i].active = 1u;
                        g_crates[i].kind = (uint8_t)(gw_rand() & 1u);
                        g_crates[i].x = cx;
                        g_crates[i].y = cy;
                        gw_audio_play(GW_SFX_CRATE);
                    }
                    break;
                }
            }
        }
    }

    /* Advance to next living grub on g_turn_team */
    uint8_t base = (uint8_t)(g_turn_team * 4u);
    for (uint8_t k = 0u; k < 4u; k++) {
        uint8_t idx = (uint8_t)(base + ((g_team_cursor[g_turn_team] + k) & 3u));
        if (g_grubs[idx].alive) {
            g_active_grub = idx;
            g_team_cursor[g_turn_team] = (uint8_t)((idx - base + 1u) & 3u);
            break;
        }
    }

    /* New deterministic balanced wind (-12..+12, applied every 4th tick => max 1/3 gravity!) */
    g_wind = (int8_t)((int16_t)(gw_rand() % 25u) - 12);
    g_turn_frames = TURN_SECS * FPS;
    g_charging = 0u;
    g_charge_pwr = 20u;
    g_shots_left = 0u;
    g_ripper_left = 0u;
    g_bore_frames = 0u;
    g_jet_fuel = 0u;
    g_rope_active = 0u;
    g_free_cam = 0u;
    if (g_ammo[g_turn_team][g_cur_wpn] == 0u) g_cur_wpn = WPN_THUMPER;

    center_cam_on((int16_t)(g_grubs[g_active_grub].x_q8 >> 8),
                  (int16_t)(g_grubs[g_active_grub].y_q8 >> 8));
    if (g_mode == MODE_AI && g_turn_team == 1u) {
        g_state = STATE_AI_THINK;
        set_banner_p(PSTR("CPU THINKING..."), 50u);
    } else {
        g_state = STATE_TURN_AIM;
        if (g_banner_timer == 0u) {
            set_banner_p(g_turn_team == 0u ? PSTR("RED TEAM TURN!") : PSTR("BLUE TEAM TURN!"), 60u);
        }
    }
    g_hud_dirty = HUD_DIRTY_ALL;
    g_static_dirty = 2u;
}

static void start_new_match(void) {
    g_rng = g_seed;
    g_water_y = GW_WATER_INIT_Y;
    g_turn_num = 1u;
    g_turn_team = 0u;
    g_team_cursor[0] = 0u;
    g_team_cursor[1] = 0u;
    g_winner = 255u;
    g_net_desync = 0u;
    memset(g_projs, 0, sizeof(g_projs));
    memset(g_mines, 0, sizeof(g_mines));
    memset(g_crates, 0, sizeof(g_crates));
    memset(g_barrels, 0, sizeof(g_barrels));
    memset(g_parts, 0, sizeof(g_parts));
    g_blast_fx.active = 0u;

    for (uint8_t t = 0u; t < 2u; t++) {
        for (uint8_t w = 0u; w < GW_WPN_COUNT; w++) {
            g_ammo[t][w] = pgm_read_byte(&k_weapons[w].init_ammo);
        }
    }

    gw_hud_clear(0u, COL_BLACK);
    gw_hud_clear(1u, COL_BLACK);
    gw_hud_text_p(0u, 14u, 8u, PSTR("GENERATING MAP..."), COL_YELLOW, COL_BLACK);
    gw_hud_text_p(1u, 14u, 8u, k_biome_names[g_biome], COL_WHITE, COL_BLACK);

    /* Pause active scanlines & audio during fast ESP8266 map generation + initial setup */
    gw_pause_av(1u);
    gw_terrain_generate(g_biome, g_seed);
    gw_gfx_init();
    g_grub_drawn_valid = 0u;
    g_grub_drawn_act = 0u;
    g_grub_drawn_anim = 0u;
    g_xhair_x = -1;
    g_xhair_y = -1;

    /* Place 8 grubs on sturdy standable ground across the 432x240 world (multi-tier cavern aware!) */
    uint8_t is_cav = gw_terrain_is_cavern(g_biome);
    for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
        GwGrub *g = &g_grubs[i];
        memset(g, 0, sizeof(GwGrub));
        g->team = (uint8_t)(i >= 4u ? 1u : 0u);
        g->hp = 100u;
        g->alive = 1u;
        g->facing = (g->team == 0u) ? 1 : -1;
        int16_t px = 60, py = 120;
        uint8_t found = 0u;
        for (uint8_t tries = 0u; tries < 28u; tries++) {
            /* Spread across full 432px width and vary vertical cavern tier per grub! */
            int16_t cand_x = (int16_t)(28 + ((uint16_t)i * 47u + (gw_rand() % 37u)) % (GW_WORLD_W - 56u));
            int16_t min_y = is_cav ? (int16_t)(24 + (int16_t)(((i + tries) % 3u) * 58u))
                                   : (int16_t)((tries >= 12u) ? 110 : 8);
            int16_t gy = gw_terrain_find_standable(cand_x, min_y, (int16_t)g_water_y - 8);
            if (gy > min_y + 4 && gy < (int16_t)g_water_y - 8) {
                px = cand_x; py = gy; found = 1u; break;
            }
        }
        if (!found) {
            /* Guarantee open headroom + solid footing even on the densest cavern seed */
            px = (int16_t)(42 + i * 48);
            py = is_cav ? 140 : 120;
            gw_terrain_carve_circle(px, py - 10, 12u);
            gw_terrain_place_girder(px - 11, py, 22u, 5u);
        }
        g->x_q8 = (int32_t)px << 8;
        g->y_q8 = (int32_t)py << 8;
        g->on_ground = 1u;
    }

    /* Place 3 explosive oil barrels on standable ledges across 432x240 */
    for (uint8_t i = 0u; i < MAX_BARRELS; i++) {
        int16_t bx = (int16_t)(68 + i * 136 + (gw_rand() % 32u));
        int16_t min_y = is_cav ? (int16_t)(30 + i * 48) : 10;
        int16_t by = gw_terrain_find_standable(bx, min_y, (int16_t)g_water_y - 8);
        if (by > 24 && by < (int16_t)g_water_y - 6) {
            g_barrels[i].active = 1u;
            g_barrels[i].x = bx;
            g_barrels[i].y = by;
        }
    }

    start_next_turn(0u);
    g_cam_x = g_cam_target_x;
    g_cam_y = g_cam_target_y;
    gw_video_set_cam(g_cam_x, g_cam_y);
    draw_static_world_entities(0u);
    gw_hud_clear(0u, COL_BLACK);
    redraw_hud();
    g_static_dirty = 0u;
    g_hud_dirty = 0u;
    gw_pause_av(0u);
}

/* ---- Physics Tick (Grubs, Projectiles, Mines, Crates, Coproc Particles) ---- */
static uint8_t step_physics(void) {
    uint8_t any_moving = 0u;

    /* 1. Active Flame Bore (Blowtorch) tunneling */
    if (g_bore_frames > 0u) {
        GwGrub *g = &g_grubs[g_active_grub];
        if (g->alive && (g_bore_frames & 3u) == 0u) {
            int16_t nx = (g->x_q8 >> 8) + g->facing * 3;
            int16_t ny = (g->y_q8 >> 8) - 4;
            if (g_aim_deg > 18) ny -= 2;
            else if (g_aim_deg < -18) ny += 2;
            gw_terrain_carve_circle(nx, ny, 7u);
            g->x_q8 = (int32_t)nx << 8;
            g->y_q8 = (int32_t)(ny + 4) << 8;
            gw_audio_play(GW_SFX_DRILL);
            spawn_particles(nx + g->facing * 4, ny, 2u, COL_ORANGE);
            center_cam_on(nx, ny);
        }
        g_bore_frames--;
        any_moving = 1u;
        if (g_bore_frames == 0u) {
            g_retreat_frames = 120u;
            g_state = STATE_RETREAT;
        }
    }

    /* 2. Active Rattle Ripper (Uzi) rapid-fire burst */
    if (g_ripper_left > 0u) {
        if ((g_frame_cnt & 3u) == 0u) {
            g_ripper_left--;
            fire_current_weapon(100u);
            if (g_ripper_left == 0u) {
                g_retreat_frames = 120u;
                g_state = STATE_RETREAT;
            }
        }
        any_moving = 1u;
    }

    /* 3. Grubs gravity, knockback, slopes, fall damage, water drowning, crates */
    for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
        GwGrub *g = &g_grubs[i];
        if (!g->alive) continue;

        /* Grapple Line swing physics on active grub */
        if (i == g_active_grub && g_rope_active) {
            g->vy += 7;
            g->x_q8 += g->vx;
            g->y_q8 += g->vy;
            int16_t gx = g->x_q8 >> 8;
            int16_t gy = g->y_q8 >> 8;
            int16_t dx = gx - g_rope_ax;
            int16_t dy = gy - g_rope_ay;
            int16_t dist = iabs16(dx) + iabs16(dy);
            if (dist > (int16_t)g_rope_len && dist > 1) {
                int16_t pull = dist - (int16_t)g_rope_len;
                g->x_q8 -= (int16_t)(((int32_t)dx * pull * 200L) / dist);
                g->y_q8 -= (int16_t)(((int32_t)dy * pull * 200L) / dist);
                g->vx = (int16_t)((g->vx * 15) >> 4);
                g->vy = (int16_t)((g->vy * 14) >> 4);
            }
            if (gy >= (int16_t)g_water_y) g_rope_active = 0u;
            center_cam_on(gx, gy);
            continue;
        }

        if (!g->on_ground || g->vx != 0 || g->vy != 0) {
            any_moving = 1u;
            if (!(i == g_active_grub && g_jet_fuel > 0u)) {
                g->vy += 12; /* gravity */
                if (g->vy > 1100) g->vy = 1100;
            }
            int16_t nx = (g->x_q8 + g->vx) >> 8;
            int16_t ny = (g->y_q8 + g->vy) >> 8;

            if (nx < 3 || nx >= GW_WORLD_W - 3 || ny >= (int16_t)g_water_y) {
                /* Splash! Drowned! */
                g->alive = 0u;
                g->hp = 0u;
                gw_audio_play(GW_SFX_SPLASH);
                spawn_particles(nx < 4 ? 4 : (nx >= GW_WORLD_W - 4 ? GW_WORLD_W - 4 : nx),
                                (int16_t)g_water_y - 2, 10u, COL_WHITE);
                set_banner_p(PSTR("SPLASH! GRUB LOST!"), 80u);
                g_hud_dirty = HUD_DIRTY_ALL;
                g_static_dirty = 2u;
                continue;
            }

            /* Horizontal collision */
            if (!gw_terrain_is_solid(nx, (g->y_q8 >> 8) - 4)) {
                g->x_q8 += g->vx;
            } else {
                g->vx = (int16_t)-(g->vx >> 2);
            }

            /* Vertical collision */
            int16_t cx = g->x_q8 >> 8;
            if (g->vy >= 0 && gw_terrain_is_solid(cx, ny)) {
                int16_t fall_dist = ny - g->fall_start_y;
                if (fall_dist > 38 && g->vy > 520) {
                    uint8_t fdmg = (uint8_t)((fall_dist - 34) / 2);
                    if (fdmg > 35u) fdmg = 35u;
                    if (fdmg >= g->hp) { g->hp = 0u; g->alive = 0u; }
                    else g->hp = (uint8_t)(g->hp - fdmg);
                    gw_audio_play(GW_SFX_HURT);
                    g_hud_dirty |= HUD_DIRTY_TOP;
                }
                while (ny > 4 && gw_terrain_is_solid(cx, ny - 1)) ny--;
                g->y_q8 = (int32_t)ny << 8;
                g->vx = 0; g->vy = 0;
                g->on_ground = 1u;
                g_static_dirty = 2u;
            } else if (g->vy < 0 && gw_terrain_is_solid(cx, ny - 9)) {
                g->vy = 0;
            } else {
                g->y_q8 += g->vy;
                g->on_ground = 0u;
            }
        } else if (i == g_active_grub || ((g_frame_cnt & 7u) == i) || g_static_dirty) {
            /* Check if terrain beneath grub was destroyed (active grub every frame, others round-robin or after blast!) */
            int16_t cx = g->x_q8 >> 8;
            int16_t cy = g->y_q8 >> 8;
            if (cy >= (int16_t)g_water_y) {
                g->alive = 0u; g->hp = 0u;
                gw_audio_play(GW_SFX_SPLASH);
                g_hud_dirty |= HUD_DIRTY_TOP;
                g_static_dirty = 2u;
            } else if (!gw_terrain_is_solid(cx, cy)) {
                g->on_ground = 0u;
                g->fall_start_y = cy;
                any_moving = 1u;
            }
        }

        /* Crate pickup */
        int16_t gx = g->x_q8 >> 8;
        int16_t gy = g->y_q8 >> 8;
        for (uint8_t c = 0u; c < MAX_CRATES; c++) {
            if (!g_crates[c].active) continue;
            if (iabs16(gx - g_crates[c].x) <= 7 && iabs16(gy - g_crates[c].y) <= 9) {
                g_crates[c].active = 0u;
                gw_audio_play(GW_SFX_CRATE);
                if (g_crates[c].kind) {
                    g->hp = (uint8_t)(g->hp + 25u > 100u ? 100u : g->hp + 25u);
                    set_banner_p(PSTR("+25 HP MEDKIT!"), 75u);
                } else {
                    uint8_t rw = (uint8_t)(1u + (gw_rand() % (GW_WPN_COUNT - 1u)));
                    if (g_ammo[g->team][rw] < 250u) g_ammo[g->team][rw]++;
                    set_banner_p(k_weapons[rw].name, 75u);
                }
                g_hud_dirty = HUD_DIRTY_ALL;
                g_static_dirty = 2u;
            }
        }
    }

    /* 4. Projectiles (rockets, homing, bouncing grenades, clusters, sacred bell!) */
    for (uint8_t i = 0u; i < MAX_PROJS; i++) {
        GwProj *p = &g_projs[i];
        if (!p->active) continue;
        any_moving = 1u;

        uint8_t fl = wpn_flags(p->wpn);
        if ((fl & WF_WIND) && ((p->age & 3u) == 0u)) p->vx += g_wind;
        p->vy += 9; /* gravity matches vm/gw_ai_vm.c! */
        p->age++;

        /* Seeker Dart (Homing Missile) locks onto target after 24 frames! */
        if (p->wpn == WPN_SEEKER && p->age >= 24u) {
            int16_t tx = p->tgt_x - (p->x_q8 >> 8);
            int16_t ty = p->tgt_y - (p->y_q8 >> 8);
            p->vx += (tx > 0) ? 28 : -28;
            p->vy += (ty > 0) ? 28 : -28;
            if (p->vx > 1100) p->vx = 1100;
            if (p->vx < -1100) p->vx = -1100;
            if (p->vy > 1100) p->vy = 1100;
            if (p->vy < -1100) p->vy = -1100;
        }

        int16_t ox = p->x_q8 >> 8;
        int16_t oy = p->y_q8 >> 8;
        int16_t nx = (p->x_q8 + p->vx) >> 8;
        int16_t ny = (p->y_q8 + p->vy) >> 8;

        if (i == 0u || p->wpn != WPN_SKYCARPET) center_cam_on(nx, ny);

        if (nx < 1 || nx >= GW_WORLD_W - 1 || ny >= (int16_t)g_water_y) {
            p->active = 0u;
            if (ny >= (int16_t)g_water_y) {
                gw_audio_play(GW_SFX_SPLASH);
                spawn_particles(nx, (int16_t)g_water_y - 2, 6u, COL_WHITE);
            }
            continue;
        }

        /* Fuse countdown for bouncing bombs / dynamite / sacred bell */
        if (fl & WF_FUSE) {
            if (p->wpn == WPN_SACREDBELL && p->fuse_frames == 36u && !p->bell_played) {
                p->bell_played = 1u;
                gw_audio_play(GW_SFX_BELL);
                set_banner_p(PSTR("DING-DONG!"), 50u);
            }
            if (p->fuse_frames > 0u) p->fuse_frames--;
            if (p->fuse_frames == 0u) {
                p->active = 0u;
                explode_at(ox, oy, wpn_radius(p->wpn), wpn_damage(p->wpn),
                           (uint8_t)(p->wpn == WPN_REDSTICK || p->wpn == WPN_SACREDBELL || p->wpn == WPN_MELON));
                /* Split into 5 cluster bomblets! */
                if ((fl & WF_CLUSTER) && !p->sub_munition) {
                    for (uint8_t k = 0u; k < 5u; k++) {
                        GwProj *c = alloc_proj();
                        if (!c) break;
                        c->wpn = p->wpn;
                        c->sub_munition = 1u;
                        c->x_q8 = (int32_t)ox << 8;
                        c->y_q8 = (int32_t)(oy - 4) << 8;
                        c->vx = (int16_t)(((int16_t)k - 2) * 260);
                        c->vy = (int16_t)(-620 - (int16_t)(k & 1u) * 180);
                        c->fuse_frames = 55u + (uint16_t)k * 8u;
                    }
                }
                continue;
            }
        }

        /* Terrain & direct grub hit detection */
        uint8_t hit_terr = (p->age >= 3u && ny >= 0 && gw_terrain_is_solid(nx, ny));
        uint8_t hit_grub = 0u;
        if (!(fl & WF_BOUNCE) && !(fl & WF_FUSE) && p->age >= 4u) {
            for (uint8_t gi = 0u; gi < MAX_GRUBS; gi++) {
                if (!g_grubs[gi].alive) continue;
                int16_t gx = g_grubs[gi].x_q8 >> 8;
                int16_t gy = (g_grubs[gi].y_q8 >> 8) - 5;
                if (iabs16(nx - gx) <= 5 && iabs16(ny - gy) <= 6) { hit_grub = 1u; break; }
            }
        }

        if (hit_terr || hit_grub) {
            if ((fl & WF_BOUNCE) || p->wpn == WPN_REDSTICK) {
                uint8_t bx = gw_terrain_is_solid(nx, oy);
                uint8_t by = gw_terrain_is_solid(ox, ny);
                int16_t rest = (p->wpn == WPN_MELON) ? 8 : (p->wpn == WPN_REDSTICK ? 0 : 6);
                if (bx) p->vx = (int16_t)(-(p->vx * rest) / 10);
                if (by || !bx) p->vy = (int16_t)(-(p->vy * rest) / 10);
                if (p->wpn == WPN_REDSTICK) { p->vx = 0; p->vy = 0; }
                else if (iabs16(p->vy) > 90) gw_audio_play(GW_SFX_BOUNCE);
            } else {
                p->active = 0u;
                uint8_t rad = p->sub_munition ? (uint8_t)(wpn_radius(p->wpn) - 3u) : wpn_radius(p->wpn);
                uint8_t dmg = p->sub_munition ? (uint8_t)(wpn_damage(p->wpn) - 10u) : wpn_damage(p->wpn);
                explode_at(nx, ny, rad, dmg, (uint8_t)(rad >= 18u));
            }
        } else {
            p->x_q8 += p->vx;
            p->y_q8 += p->vy;
        }
    }

    /* 5. Snap Disc (Proximity Mines) */
    for (uint8_t i = 0u; i < MAX_MINES; i++) {
        GwMine *m = &g_mines[i];
        if (!m->active) continue;
        if (!m->armed) {
            if (m->fuse > 0u) m->fuse--;
            else m->armed = 1u;
        } else if (!m->triggered) {
            for (uint8_t gi = 0u; gi < MAX_GRUBS; gi++) {
                if (!g_grubs[gi].alive) continue;
                int16_t gx = g_grubs[gi].x_q8 >> 8;
                int16_t gy = g_grubs[gi].y_q8 >> 8;
                if (iabs16(gx - m->x) <= 12 && iabs16(gy - m->y) <= 10) {
                    m->triggered = 1u;
                    m->fuse = 60u;
                    gw_audio_play(GW_SFX_BEEP);
                    break;
                }
            }
        } else {
            any_moving = 1u;
            if ((m->fuse & 15u) == 0u) gw_audio_play(GW_SFX_BEEP);
            if (m->fuse > 0u) m->fuse--;
            if (m->fuse == 0u) {
                m->active = 0u;
                explode_at(m->x, m->y - 2, wpn_radius(WPN_SNAPDISC), wpn_damage(WPN_SNAPDISC), 0u);
            }
        }
    }

    /* 6. Explosion Debris Particles (batched via ESP8266 COPROC_CMD_PHYS_BATCH!) */
    uint8_t alive_p = 0u;
    for (uint8_t i = 0u; i < MAX_PARTS; i++) {
        if (g_parts[i].flags & COPROC_PHYS_BODY_ACTIVE) alive_p++;
    }
    if (alive_p > 0u) {
        uint8_t coproc_ok = 0u;
        if (g_gw_coproc.ready && (g_frame_cnt & 3u) == 0u) {
            coproc_cmd_phys_batch_t cfg;
            memset(&cfg, 0, sizeof(cfg));
            cfg.slot = 0xFFu;
            cfg.grid_slot = 0xFFu;
            cfg.drag = 248u;
            cfg.flags = COPROC_PHYS_FLAG_DEC_LIFE | COPROC_PHYS_FLAG_RETURN_BODIES;
            cfg.gx = (int16_t)(g_wind >> 2);
            cfg.gy = 5;
            cfg.substeps = 1u;
            coproc_ok = gw_coproc_phys_batch(&cfg, g_parts, MAX_PARTS);
        }
        if (!coproc_ok) {
            for (uint8_t i = 0u; i < MAX_PARTS; i++) {
                if (!(g_parts[i].flags & COPROC_PHYS_BODY_ACTIVE)) continue;
                g_parts[i].vx += (int16_t)(g_wind >> 2);
                g_parts[i].vy += 5;
                g_parts[i].x += g_parts[i].vx;
                g_parts[i].y += g_parts[i].vy;
                if (g_parts[i].life <= 1u) g_parts[i].flags &= (uint8_t)~COPROC_PHYS_BODY_ACTIVE;
                else g_parts[i].life--;
            }
        }
    }

    if (g_blast_fx.active) {
        g_blast_fx.tick++;
        if (g_blast_fx.tick >= 14u) g_blast_fx.active = 0u;
        any_moving = 1u;
    }

    return any_moving;
}

/* ---- HUD & Playfield Drawing ---- */
static void gw_hud_update_timer(void) {
    char tbuf[6];
    uint8_t secs = (uint8_t)(g_turn_frames / FPS);
    fmt_u16(tbuf, secs);
    gw_hud_rect(0u, 70u, 4u, 20u, 7u, COL_BLACK);
    gw_hud_text(0u, (uint8_t)(secs < 10u ? 77u : 74u), 4u, tbuf,
                secs <= 5u ? COL_RED : COL_WHITE, COL_BLACK);
}

static void redraw_hud(void) {
    uint8_t mask = g_hud_dirty;
    if (!mask) mask = HUD_DIRTY_ALL;
    /* Top HUD (24px): Red HP | Timer + Wind | Blue HP (incremental, zero blank-flash!) */
    if (mask & HUD_DIRTY_TOP) {
        gw_hud_rect(0u, 0u, 23u, 160u, 1u, COL_STEEL);

        uint16_t hp0 = team_hp_sum(0u);
        uint16_t hp1 = team_hp_sum(1u);
        uint8_t b0 = (uint8_t)((hp0 * 44u) / 400u);
        uint8_t b1 = (uint8_t)((hp1 * 44u) / 400u);
        gw_hud_text_p(0u, 2u, 3u, PSTR("RED"), COL_RED, COL_BLACK);
        gw_hud_frame(0u, 2u, 12u, 46u, 7u, COL_WHITE);
        if (b0) gw_hud_rect(0u, 3u, 13u, b0, 5u, COL_RED);
        if (b0 < 44u) gw_hud_rect(0u, (uint8_t)(3u + b0), 13u, (uint8_t)(44u - b0), 5u, COL_BLACK);

        gw_hud_text_p(0u, 132u, 3u, PSTR("BLU"), COL_BLUE, COL_BLACK);
        gw_hud_frame(0u, 110u, 12u, 46u, 7u, COL_WHITE);
        if (b1 < 44u) gw_hud_rect(0u, 111u, 13u, (uint8_t)(44u - b1), 5u, COL_BLACK);
        if (b1) gw_hud_rect(0u, (uint8_t)(155u - b1), 13u, b1, 5u, COL_BLUE);

        /* Center turn timer */
        char tbuf[6];
        uint8_t secs = (uint8_t)(g_turn_frames / FPS);
        fmt_u16(tbuf, secs);
        gw_hud_frame(0u, 66u, 2u, 28u, 11u, COL_YELLOW);
        gw_hud_rect(0u, 68u, 4u, 24u, 7u, COL_BLACK);
        gw_hud_text(0u, (uint8_t)(secs < 10u ? 76u : 74u), 4u, tbuf,
                    secs <= 5u ? COL_RED : COL_WHITE, COL_BLACK);

        /* Wind gauge under timer */
        gw_hud_frame(0u, 54u, 14u, 52u, 7u, COL_STEEL);
        gw_hud_rect(0u, 55u, 15u, 50u, 5u, COL_BLACK);
        gw_hud_rect(0u, 79u, 15u, 2u, 5u, COL_WHITE);
        if (g_wind > 0) {
            uint8_t wpx = (uint8_t)(((uint16_t)g_wind * 22u) / 12u);
            if (wpx) gw_hud_rect(0u, 81u, 15u, wpx, 5u, COL_GREEN);
        } else if (g_wind < 0) {
            uint8_t wpx = (uint8_t)(((uint16_t)(-g_wind) * 22u) / 12u);
            if (wpx) gw_hud_rect(0u, (uint8_t)(79u - wpx), 15u, wpx, 5u, COL_ORANGE);
        }
    }

    if (!(mask & HUD_DIRTY_BOT)) return;

    /* Bottom HUD (24px): Active Grub + Weapon + Ammo + Power Bar / Banner */
    gw_hud_clear(1u, COL_BLACK);
    gw_hud_rect(1u, 0u, 0u, 160u, 1u, COL_STEEL);

    if (g_banner_timer > 0u) {
        gw_hud_text(1u, 8u, 8u, g_banner, COL_YELLOW, COL_BLACK);
        return;
    }

    /* Line 1: Grub Name + Selected Weapon */
    gw_hud_text_p(1u, 2u, 3u, k_grub_names[g_active_grub],
                  g_turn_team == 0u ? COL_GRUB_PINK : COL_BLUE, COL_BLACK);
    gw_hud_text_p(1u, 42u, 3u, k_weapons[g_cur_wpn].name, COL_YELLOW, COL_BLACK);

    /* Ammo count */
    uint8_t am = g_ammo[g_turn_team][g_cur_wpn];
    if (am == 255u) {
        gw_hud_text_p(1u, 134u, 3u, PSTR("INF"), COL_GREEN, COL_BLACK);
    } else {
        char abuf[5]; abuf[0] = 'x'; fmt_u16(abuf + 1, am);
        gw_hud_text(1u, 136u, 3u, abuf, COL_WHITE, COL_BLACK);
    }

    /* Line 2: Charge Power Bar OR Controls / Fuse / Online Sync Status */
    if (g_charging) {
        gw_hud_text_p(1u, 2u, 13u, PSTR("PWR"), COL_ORANGE, COL_BLACK);
        gw_hud_frame(1u, 24u, 13u, 102u, 8u, COL_WHITE);
        uint8_t ppx = (uint8_t)(g_charge_pwr);
        uint8_t pc = ppx > 75u ? COL_RED : (ppx > 45u ? COL_ORANGE : COL_GREEN);
        gw_hud_rect(1u, 25u, 14u, ppx, 6u, pc);
    } else if (g_jet_fuel > 0u) {
        gw_hud_text_p(1u, 2u, 13u, PSTR("FUEL"), COL_BLUE, COL_BLACK);
        gw_hud_frame(1u, 30u, 13u, 100u, 8u, COL_WHITE);
        uint8_t fpx = (uint8_t)(((uint16_t)g_jet_fuel * 98u) / 140u);
        if (fpx) gw_hud_rect(1u, 31u, 14u, fpx, 6u, COL_BLUE);
    } else if (g_state == STATE_PICK_TARGET) {
        gw_hud_text_p(1u, 4u, 13u, PSTR("DPAD:MOVE A:SET X:ROT"), COL_WHITE, COL_BLACK);
    } else if (wpn_flags(g_cur_wpn) & WF_FUSE) {
        char fstr[18] = "FUSE:Xs Y:WPN L/R";
        fstr[5] = (char)('0' + g_fuse_sec);
        gw_hud_text(1u, 4u, 13u, fstr, COL_STEEL, COL_BLACK);
    } else if (g_mode == MODE_ONLINE) {
        gw_hud_text_p(1u, 4u, 13u,
                      g_net_desync ? PSTR("NET:DESYNC! Y:WPN") : PSTR("NET:LOCKSTEP OK Y:WPN"),
                      g_net_desync ? COL_RED : COL_GREEN, COL_BLACK);
    } else {
        gw_hud_text_p(1u, 4u, 13u, PSTR("A:FIRE B:HOP Y:WPN LR:CAM"), COL_STEEL, COL_BLACK);
    }
}

static void draw_weapon_cell(uint8_t i) {
    int16_t camx = (int16_t)((uint16_t)gw_cam_x_bytes << 1);
    int16_t camy = (int16_t)gw_cam_y;
    uint8_t col = (uint8_t)(i & 3u);
    uint8_t row = (uint8_t)(i >> 2);
    int16_t wx = camx + 12 + (int16_t)col * 35;
    int16_t wy = camy + 28 + (int16_t)row * 24;
    uint8_t sel = (uint8_t)(i == g_cur_wpn);
    uint8_t am = g_ammo[g_turn_team][i];
    uint8_t fill = sel ? COL_BLUE : COL_TERR_DEEP;
    uint8_t bdr  = sel ? COL_YELLOW : (am ? COL_STEEL : COL_BLACK);
    gw_field_rect(wx, wy, 32, 1, bdr);
    gw_field_rect(wx, wy + 20, 32, 1, bdr);
    gw_field_rect(wx, wy + 1, 32, 19, fill);
    gw_field_text_p(wx + 4, wy + 3, k_weapons[i].tag,
                    am ? (sel ? COL_WHITE : wpn_col(i)) : COL_BLACK, fill);
    char ab[4];
    if (am == 255u) { ab[0] = 'I'; ab[1] = 'N'; ab[2] = 'F'; ab[3] = 0; }
    else { fmt_u16(ab, am); }
    gw_field_text(wx + 6, wy + 12, ab, am ? COL_WHITE : COL_RED, fill);
}

static void draw_weapon_menu_footer(void) {
    int16_t camx = (int16_t)((uint16_t)gw_cam_x_bytes << 1);
    int16_t camy = (int16_t)gw_cam_y;
    gw_field_rect(camx + 12, camy + 126, 136, 18, COL_BLACK);
    gw_field_text_p(camx + 14, camy + 127, k_weapons[g_cur_wpn].name, COL_WHITE, COL_BLACK);
    char fstr[16] = "X:FUSE Xs A:OK";
    fstr[7] = (char)('0' + g_fuse_sec);
    gw_field_text(camx + 14, camy + 136, fstr, COL_STEEL, COL_BLACK);
}

static void draw_weapon_menu_overlay(void) {
    if (g_panel_dirty == 1u) {
        gw_panel_rect(6, 12, 148, 136, COL_BLACK, COL_YELLOW);
        gw_panel_text_p(16, 16, PSTR("ARSENAL (A:USE Y:EXIT)"), COL_YELLOW, COL_BLACK);
        for (uint8_t i = 0u; i < GW_WPN_COUNT; i++) {
            draw_weapon_cell(i);
        }
        draw_weapon_menu_footer();
    } else if (g_panel_dirty == 2u) {
        /* Ultra-fast incremental 2-cell update (1 frame!) */
        draw_weapon_cell(g_wpn_prev_sel);
        draw_weapon_cell(g_cur_wpn);
        draw_weapon_menu_footer();
    }
    g_wpn_prev_sel = g_cur_wpn;
}

static inline uint8_t boxes_overlap(int16_t ax0, int16_t ay0, int16_t ax1, int16_t ay1,
                                    int16_t bx0, int16_t by0, int16_t bx1, int16_t by1) {
    return (uint8_t)(ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0);
}

static void draw_grub_slot_atomic(uint8_t i, uint8_t want_act) {
    GwGrub *g = &g_grubs[i];
    int16_t gx = (int16_t)(g->x_q8 >> 8);
    int16_t gy = (int16_t)(g->y_q8 >> 8);
    uint8_t bit = (uint8_t)(1u << i);
    int16_t ox = -1, oy = -1;
    if (g_grub_drawn_valid & bit) {
        ox = g_grub_drawn_x[i];
        oy = g_grub_drawn_y[i];
        if (iabs16(gx - ox) > 18 || iabs16(gy - oy) > 18) {
            gw_overlay_restore_rect(ox - 8, oy - 21, 18, 22);
            ox = -1;
        }
    }
    gw_field_draw_grub_atomic(gx, gy, ox, oy, g->facing, g->team, want_act, g->hp, g->walk_anim);
    g_grub_drawn_x[i] = gx;
    g_grub_drawn_y[i] = gy;
    g_grub_drawn_face[i] = g->facing;
    g_grub_drawn_hp[i] = g->hp;
    g_grub_drawn_valid |= bit;
    if (want_act) g_grub_drawn_act |= bit;
    else          g_grub_drawn_act &= (uint8_t)~bit;
    if (g->walk_anim & 1u) g_grub_drawn_anim |= bit;
    else                   g_grub_drawn_anim &= (uint8_t)~bit;
}

static void draw_static_world_entities(uint8_t dyn_grub_mask) {
    (void)dyn_grub_mask;
    gw_overlay_set_tracking(0u);
    for (uint8_t i = 0u; i < MAX_BARRELS; i++) {
        if (g_barrels[i].active) gw_field_draw_barrel(g_barrels[i].x, g_barrels[i].y);
    }
    for (uint8_t i = 0u; i < MAX_CRATES; i++) {
        if (g_crates[i].active) gw_field_draw_crate(g_crates[i].x, g_crates[i].y, g_crates[i].kind);
    }
    for (uint8_t i = 0u; i < MAX_MINES; i++) {
        if (g_mines[i].active && !g_mines[i].triggered) {
            gw_field_draw_mine(g_mines[i].x, g_mines[i].y, g_mines[i].armed, 0u);
        }
    }
    for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
        if (!g_grubs[i].alive) continue;
        uint8_t want_act = (uint8_t)(i == g_active_grub && (g_state == STATE_TURN_AIM || g_state == STATE_RETREAT));
        draw_grub_slot_atomic(i, want_act);
    }
    gw_overlay_set_tracking(1u);
}

static void render_battlefield_overlays(void) {
    uint8_t repair_bar = 0u, repair_crt = 0u, repair_min = 0u, repair_grb = 0u;
    uint8_t xhair_repair = 0u;

    if (g_static_dirty >= 2u) {
        gw_overlay_restore_all();
        if (g_xhair_x >= 0) {
            gw_overlay_restore_rect(g_xhair_x - 3, g_xhair_y - 3, 7, 7);
            g_xhair_x = -1;
        }
        /* Restore any grubs that died/drowned since last frame */
        for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
            uint8_t bit = (uint8_t)(1u << i);
            if (!g_grubs[i].alive && (g_grub_drawn_valid & bit)) {
                gw_overlay_restore_rect(g_grub_drawn_x[i] - 8, g_grub_drawn_y[i] - 21, 18, 22);
                g_grub_drawn_valid &= (uint8_t)~bit;
            }
        }
        for (uint8_t i = 0u; i < MAX_BARRELS; i++)
            if (g_barrels[i].x || g_barrels[i].y)
                gw_overlay_restore_rect(g_barrels[i].x - 4, g_barrels[i].y - 9, 9, 10);
        for (uint8_t i = 0u; i < MAX_CRATES; i++)
            if (g_crates[i].x || g_crates[i].y)
                gw_overlay_restore_rect(g_crates[i].x - 4, g_crates[i].y - 8, 9, 9);
        for (uint8_t i = 0u; i < MAX_MINES; i++)
            if (g_mines[i].x || g_mines[i].y)
                gw_overlay_restore_rect(g_mines[i].x - 3, g_mines[i].y - 4, 7, 5);
        draw_static_world_entities(0u);
        g_static_dirty = 0u;
    } else {
        /* 1. Check which static entities overlap non-grub dirty rects (projectiles, debris, blast FX) */
        for (uint8_t i = 0u; i < MAX_BARRELS; i++)
            if (g_barrels[i].active && gw_overlay_dirty_overlaps(g_barrels[i].x - 4, g_barrels[i].y - 9, 9, 10))
                repair_bar |= (uint8_t)(1u << i);
        for (uint8_t i = 0u; i < MAX_CRATES; i++)
            if (g_crates[i].active && gw_overlay_dirty_overlaps(g_crates[i].x - 4, g_crates[i].y - 8, 9, 9))
                repair_crt |= (uint8_t)(1u << i);
        for (uint8_t i = 0u; i < MAX_MINES; i++)
            if (g_mines[i].active && !g_mines[i].triggered && gw_overlay_dirty_overlaps(g_mines[i].x - 3, g_mines[i].y - 4, 7, 5))
                repair_min |= (uint8_t)(1u << i);
        for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
            if (!g_grubs[i].alive) continue;
            int16_t gx = (int16_t)(g_grubs[i].x_q8 >> 8);
            int16_t gy = (int16_t)(g_grubs[i].y_q8 >> 8);
            if (gw_overlay_dirty_overlaps(gx - 8, gy - 21, 18, 22)) repair_grb |= (uint8_t)(1u << i);
        }
        if (g_xhair_x >= 0 && gw_overlay_dirty_overlaps(g_xhair_x - 3, g_xhair_y - 3, 7, 7)) {
            xhair_repair = 1u;
        }

        /* Restore ONLY non-grub dynamic dirty rects (never erases grubs or crosshair!) */
        gw_overlay_restore_all();

        /* 2. Detect any grubs that moved, changed pose/HP/active, or died */
        uint8_t update_grb = repair_grb;
        for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
            uint8_t bit = (uint8_t)(1u << i);
            GwGrub *g = &g_grubs[i];
            if (!g->alive) {
                if (g_grub_drawn_valid & bit) {
                    gw_overlay_restore_rect(g_grub_drawn_x[i] - 8, g_grub_drawn_y[i] - 21, 18, 22);
                    g_grub_drawn_valid &= (uint8_t)~bit;
                }
                continue;
            }
            int16_t gx = (int16_t)(g->x_q8 >> 8);
            int16_t gy = (int16_t)(g->y_q8 >> 8);
            uint8_t want_act = (uint8_t)(i == g_active_grub && (g_state == STATE_TURN_AIM || g_state == STATE_RETREAT));
            uint8_t was_act = (uint8_t)((g_grub_drawn_act & bit) ? 1u : 0u);
            uint8_t was_anim = (uint8_t)((g_grub_drawn_anim & bit) ? 1u : 0u);
            if (!(g_grub_drawn_valid & bit) || gx != g_grub_drawn_x[i] || gy != g_grub_drawn_y[i] ||
                g->facing != g_grub_drawn_face[i] || g->hp != g_grub_drawn_hp[i] ||
                want_act != was_act || (uint8_t)(g->walk_anim & 1u) != was_anim) {
                update_grb |= bit;
                /* If this moving grub overlaps any barrel/crate/mine/other grub, schedule repair */
                int16_t ux0 = gx - 9, ux1 = gx + 10, uy0 = gy - 22, uy1 = gy + 2;
                if (g_grub_drawn_valid & bit) {
                    if (g_grub_drawn_x[i] - 9 < ux0) ux0 = g_grub_drawn_x[i] - 9;
                    if (g_grub_drawn_x[i] + 10 > ux1) ux1 = g_grub_drawn_x[i] + 10;
                    if (g_grub_drawn_y[i] - 22 < uy0) uy0 = g_grub_drawn_y[i] - 22;
                    if (g_grub_drawn_y[i] + 2 > uy1) uy1 = g_grub_drawn_y[i] + 2;
                }
                for (uint8_t k = 0u; k < MAX_BARRELS; k++)
                    if (g_barrels[k].active && boxes_overlap(ux0, uy0, ux1, uy1, g_barrels[k].x - 4, g_barrels[k].y - 9, g_barrels[k].x + 5, g_barrels[k].y + 1))
                        repair_bar |= (uint8_t)(1u << k);
                for (uint8_t k = 0u; k < MAX_CRATES; k++)
                    if (g_crates[k].active && boxes_overlap(ux0, uy0, ux1, uy1, g_crates[k].x - 4, g_crates[k].y - 8, g_crates[k].x + 5, g_crates[k].y + 1))
                        repair_crt |= (uint8_t)(1u << k);
                for (uint8_t k = 0u; k < MAX_MINES; k++)
                    if (g_mines[k].active && !g_mines[k].triggered && boxes_overlap(ux0, uy0, ux1, uy1, g_mines[k].x - 3, g_mines[k].y - 4, g_mines[k].x + 4, g_mines[k].y + 1))
                        repair_min |= (uint8_t)(1u << k);
                for (uint8_t k = 0u; k < MAX_GRUBS; k++) {
                    if (k == i || !g_grubs[k].alive) continue;
                    int16_t kx = (int16_t)(g_grubs[k].x_q8 >> 8);
                    int16_t ky = (int16_t)(g_grubs[k].y_q8 >> 8);
                    if (boxes_overlap(ux0, uy0, ux1, uy1, kx - 8, ky - 21, kx + 10, ky + 1))
                        update_grb |= (uint8_t)(1u << k);
                }
                if (g_xhair_x >= 0 && boxes_overlap(ux0, uy0, ux1, uy1, g_xhair_x - 3, g_xhair_y - 3, g_xhair_x + 4, g_xhair_y + 4)) {
                    xhair_repair = 1u;
                }
            }
        }

        /* 3. Single-pass atomic draw for updated grubs, then repair overlapped static props */
        if (update_grb | repair_bar | repair_crt | repair_min) {
            gw_overlay_set_tracking(0u);
            for (uint8_t i = 0u; i < MAX_GRUBS; i++) {
                if ((update_grb & (1u << i)) && g_grubs[i].alive) {
                    uint8_t want_act = (uint8_t)(i == g_active_grub && (g_state == STATE_TURN_AIM || g_state == STATE_RETREAT));
                    draw_grub_slot_atomic(i, want_act);
                }
            }
            for (uint8_t i = 0u; i < MAX_BARRELS; i++)
                if (repair_bar & (1u << i)) gw_field_draw_barrel(g_barrels[i].x, g_barrels[i].y);
            for (uint8_t i = 0u; i < MAX_CRATES; i++)
                if (repair_crt & (1u << i)) gw_field_draw_crate(g_crates[i].x, g_crates[i].y, g_crates[i].kind);
            for (uint8_t i = 0u; i < MAX_MINES; i++)
                if (repair_min & (1u << i)) gw_field_draw_mine(g_mines[i].x, g_mines[i].y, g_mines[i].armed, 0u);
            gw_overlay_set_tracking(1u);
        }
    }

    /* Gentle water crest shimmer every 8th frame (only when water is visible!) */
    if ((g_frame_cnt & 7u) == 0u &&
        g_water_y >= gw_cam_y && (uint16_t)g_water_y < (uint16_t)gw_cam_y + GW_FIELD_H) {
        gw_field_draw_water(g_water_y, (uint8_t)g_frame_cnt, (uint16_t)gw_cam_x_bytes << 1);
    }

    /* Blinking triggered mines (dynamic) */
    for (uint8_t i = 0u; i < MAX_MINES; i++) {
        if (g_mines[i].active && g_mines[i].triggered) {
            gw_field_draw_mine(g_mines[i].x, g_mines[i].y, g_mines[i].armed, (uint8_t)((g_frame_cnt >> 2) & 1u));
        }
    }

    /* Grapple Line rope */
    if (g_rope_active && g_grubs[g_active_grub].alive) {
        int16_t gx = (int16_t)(g_grubs[g_active_grub].x_q8 >> 8);
        int16_t gy = (int16_t)(g_grubs[g_active_grub].y_q8 >> 8) - 5;
        gw_overlay_mark_dirty(gx < g_rope_ax ? gx - 1 : g_rope_ax - 1,
                              gy < g_rope_ay ? gy - 1 : g_rope_ay - 1,
                              (uint8_t)(iabs16(gx - g_rope_ax) + 3),
                              (uint8_t)(iabs16(gy - g_rope_ay) + 3));
        gw_field_line(gx, gy, g_rope_ax, g_rope_ay, COL_WHITE);
    }

    /* Single-pass atomic aiming crosshair (only updates when moved or overlapped!) */
    if ((g_state == STATE_TURN_AIM || g_state == STATE_AI_EXEC) && g_grubs[g_active_grub].alive) {
        GwGrub *g = &g_grubs[g_active_grub];
        int16_t cx = (g->x_q8 >> 8) + ((fast_cos(g_aim_deg) * 16) >> 8) * g->facing;
        int16_t cy = ((g->y_q8 >> 8) - 6) - ((fast_sin(g_aim_deg) * 16) >> 8);
        if (cx != g_xhair_x || cy != g_xhair_y || xhair_repair) {
            gw_field_draw_crosshair_atomic(cx, cy, g_xhair_x, g_xhair_y);
            g_xhair_x = cx;
            g_xhair_y = cy;
        }
    } else if (g_xhair_x >= 0) {
        gw_overlay_restore_rect(g_xhair_x - 3, g_xhair_y - 3, 7, 7);
        g_xhair_x = -1;
    }

    /* Target / Girder cursor during STATE_PICK_TARGET */
    if (g_state == STATE_PICK_TARGET) {
        if (g_cur_wpn == WPN_STEELPLANK) {
            uint8_t pw = g_girder_vert ? 6u : 32u;
            uint8_t ph = g_girder_vert ? 28u : 6u;
            int16_t px = g_pick_x - (int16_t)(pw >> 1);
            int16_t py = g_pick_y - (int16_t)(ph >> 1);
            gw_overlay_mark_dirty(px - 1, py - 1, (uint8_t)(pw + 2u), (uint8_t)(ph + 2u));
            gw_field_rect(px, py, pw, ph, (g_frame_cnt & 4u) ? COL_WHITE : COL_STEEL);
        } else {
            gw_overlay_mark_dirty(g_pick_x - 5, g_pick_y - 5, 11, 11);
            gw_field_circle(g_pick_x, g_pick_y, 4u, COL_RED, 1u);
            gw_field_put_px(g_pick_x, g_pick_y, COL_YELLOW);
        }
    }

    /* Projectiles */
    for (uint8_t i = 0u; i < MAX_PROJS; i++) {
        GwProj *p = &g_projs[i];
        if (!p->active) continue;
        int16_t px = p->x_q8 >> 8;
        int16_t py = p->y_q8 >> 8;
        gw_overlay_mark_dirty(px - 3, py - 3, 7, 7);
        gw_field_rect(px - 1, py - 1, 3, 3, COL_BLACK);
        gw_field_put_px(px, py, wpn_col(p->wpn));
        if (p->wpn == WPN_SACREDBELL) {
            gw_field_put_px(px, py - 2, COL_YELLOW);
        }
    }

    /* Coprocessor PHYS_BATCH debris particles */
    for (uint8_t i = 0u; i < MAX_PARTS; i++) {
        if (!(g_parts[i].flags & COPROC_PHYS_BODY_ACTIVE)) continue;
        int16_t px = g_parts[i].x >> 4;
        int16_t py = g_parts[i].y >> 4;
        gw_overlay_mark_dirty(px, py, 2, 2);
        gw_field_rect(px, py, 2, 2, g_parts[i].tag);
    }

    /* Expanding explosion flash ring */
    if (g_blast_fx.active) {
        uint8_t r = (uint8_t)(((uint16_t)g_blast_fx.max_r * (g_blast_fx.tick + 2u)) / 14u);
        if (r < 2u) r = 2u;
        gw_overlay_mark_dirty(g_blast_fx.cx - (int16_t)r - 1, g_blast_fx.cy - (int16_t)r - 1,
                              (uint8_t)(r * 2u + 3u), (uint8_t)(r * 2u + 3u));
        uint8_t col = (g_blast_fx.tick < 4u) ? COL_WHITE : (g_blast_fx.tick < 9u ? COL_YELLOW : COL_ORANGE);
        gw_field_circle(g_blast_fx.cx, g_blast_fx.cy, r, col, (uint8_t)(g_blast_fx.tick >= 7u));
    }

    if (g_state == STATE_WEAPON_MENU) {
        if (g_panel_dirty) {
            draw_weapon_menu_overlay();
            g_panel_dirty = 0u;
        }
    } else if (g_state == STATE_GAME_OVER) {
        if (g_panel_dirty) {
            gw_panel_rect(22, 52, 116, 54, COL_BLACK, COL_YELLOW);
            gw_panel_text_p(34, 60,
                            g_winner == 0u ? PSTR("RED TEAM WINS!") :
                            (g_winner == 1u ? PSTR("BLUE TEAM WINS!") : PSTR("MUTUAL DRAW!")),
                            g_winner == 0u ? COL_RED : (g_winner == 1u ? COL_BLUE : COL_WHITE),
                            COL_BLACK);
            gw_panel_text_p(32, 76, PSTR("A: REMATCH"), COL_YELLOW, COL_BLACK);
            gw_panel_text_p(32, 88, PSTR("B: TITLE MENU"), COL_STEEL, COL_BLACK);
            g_panel_dirty = 0u;
        }
    }
}

/* ---- Title Screen rendered over live procedural island (dirty-driven, 60 FPS!) ---- */
static void draw_title_screen(void) {
    if (!g_panel_dirty) {
        if (GW_WATER_INIT_Y >= gw_cam_y && (uint16_t)GW_WATER_INIT_Y < (uint16_t)gw_cam_y + GW_FIELD_H) {
            gw_field_draw_water(GW_WATER_INIT_Y, (uint8_t)g_frame_cnt, (uint16_t)gw_cam_x_bytes << 1);
        }
        return;
    }
    gw_overlay_restore_all();
    if (GW_WATER_INIT_Y >= gw_cam_y && (uint16_t)GW_WATER_INIT_Y < (uint16_t)gw_cam_y + GW_FIELD_H) {
        gw_field_draw_water(GW_WATER_INIT_Y, (uint8_t)g_frame_cnt, (uint16_t)gw_cam_x_bytes << 1);
    }

    gw_panel_rect(10, 10, 140, 134, COL_BLACK, COL_YELLOW);
    gw_panel_text_p(52, 16, PSTR("GRUB WARS"), COL_YELLOW, COL_BLACK);
    gw_panel_text_p(22, 27, PSTR("16-COLOR COPROC GAME"), COL_GRUB_PINK, COL_BLACK);

    const char *mode_s = (g_mode == MODE_AI) ? PSTR("1P VS AI") :
                         (g_mode == MODE_HOTSEAT ? PSTR("2P HOTSEAT") : PSTR("2P ONLINE"));
    const char *diff_s = (g_ai_diff == 0u) ? PSTR("RECRUIT") :
                         (g_ai_diff == 1u ? PSTR("VETERAN") : PSTR("ACE"));

    gw_panel_text_p(18, 44, PSTR("MODE :"), g_menu_row == 0u ? COL_YELLOW : COL_STEEL, COL_BLACK);
    gw_panel_text_p(58, 44, mode_s, g_menu_row == 0u ? COL_WHITE : COL_GREEN, COL_BLACK);

    gw_panel_text_p(18, 58, PSTR("BIOME:"), g_menu_row == 1u ? COL_YELLOW : COL_STEEL, COL_BLACK);
    gw_panel_text_p(58, 58, k_biome_names[g_biome], g_menu_row == 1u ? COL_WHITE : COL_BLUE, COL_BLACK);

    gw_panel_text_p(18, 72, PSTR("SKILL:"), g_menu_row == 2u ? COL_YELLOW : COL_STEEL, COL_BLACK);
    gw_panel_text_p(58, 72, diff_s, g_menu_row == 2u ? COL_WHITE : COL_ORANGE, COL_BLACK);

    char sbuf[8];
    fmt_u16(sbuf, (uint16_t)(g_seed & 0xFFFFu));
    gw_panel_text_p(18, 86, PSTR("SEED :"), g_menu_row == 3u ? COL_YELLOW : COL_STEEL, COL_BLACK);
    gw_panel_text(58, 86, sbuf, g_menu_row == 3u ? COL_WHITE : COL_STEEL, COL_BLACK);

    gw_panel_text_p(32, 106, PSTR("> START BATTLE <"),
                    g_menu_row == 4u ? COL_YELLOW : COL_WHITE,
                    g_menu_row == 4u ? COL_RED : COL_BLACK);

    gw_panel_text_p(16, 126,
                    g_gw_coproc.ready ? (g_gw_coproc.pa7_mux ? PSTR("ESP:COPROC+PA7 OK") : PSTR("ESP:COPROC OK"))
                                      : PSTR("ESP:OFFLINE FALLBACK"),
                    g_gw_coproc.ready ? COL_GREEN : COL_ORANGE, COL_BLACK);
    g_panel_dirty = 0u;
}

/* ---- Active Grub Movement & Aim Input Handler (shared by Local & Lockstep!) ---- */
static void apply_turn_input(uint16_t pad, uint16_t pressed) {
    GwGrub *g = &g_grubs[g_active_grub];
    if (!g->alive) return;

    /* 2D Camera pan: L/R pans left/right, L/R + Up/Down pans vertically, SELECT re-centers! */
    if (pad & (BTN_SL | BTN_SR)) {
        g_free_cam = 1u;
        if (pad & BTN_SL) g_cam_target_x -= 4;
        if (pad & BTN_SR) g_cam_target_x += 4;
        if (pad & BTN_UP)   g_cam_target_y -= 4;
        if (pad & BTN_DOWN) g_cam_target_y += 4;
        if (g_cam_target_x < 0) g_cam_target_x = 0;
        if (g_cam_target_x > GW_MAX_CAM_X) g_cam_target_x = GW_MAX_CAM_X;
        if (g_cam_target_y < 0) g_cam_target_y = 0;
        if (g_cam_target_y > GW_MAX_CAM_Y) g_cam_target_y = GW_MAX_CAM_Y;
    }
    if (pressed & BTN_SELECT) {
        g_free_cam = 0u;
        center_cam_on((int16_t)(g->x_q8 >> 8), (int16_t)(g->y_q8 >> 8));
    }

    /* Open 16-weapon picker with Y */
    if ((pressed & BTN_Y) && !g_charging && !g_rope_active && g_jet_fuel == 0u && g_shots_left == 0u) {
        g_state = STATE_WEAPON_MENU;
        g_panel_dirty = 1u;
        gw_audio_play(GW_SFX_CLICK);
        g_hud_dirty |= HUD_DIRTY_BOT;
        return;
    }

    /* Cycle grenade fuse 1..5s with X */
    if ((pressed & BTN_X) && !g_charging) {
        g_fuse_sec = (uint8_t)((g_fuse_sec % 5u) + 1u);
        gw_audio_play(GW_SFX_CLICK);
        g_hud_dirty |= HUD_DIRTY_BOT;
    }

    /* Active Puff Pack (Jetpack) thruster flight! */
    if (g_jet_fuel > 0u) {
        if (pad & BTN_UP)    { g->vy -= 24; if (g->vy < -320) g->vy = -320; g_jet_fuel--; gw_audio_play(GW_SFX_JET); }
        if (pad & BTN_LEFT)  { g->vx = -220; g->facing = -1; g_jet_fuel--; }
        else if (pad & BTN_RIGHT) { g->vx = 220; g->facing = 1; g_jet_fuel--; }
        else { g->vx = (int16_t)(g->vx >> 1); }
        if (g_jet_fuel == 0u) { g_cur_wpn = WPN_THUMPER; g_hud_dirty |= HUD_DIRTY_BOT; }
        if (!g_free_cam) center_cam_on((int16_t)(g->x_q8 >> 8), (int16_t)(g->y_q8 >> 8));
        return;
    }

    /* Active Grapple Line (Ninja Rope) swinging! */
    if (g_rope_active) {
        if (pad & BTN_LEFT)  g->vx -= 22;
        if (pad & BTN_RIGHT) g->vx += 22;
        if ((pad & BTN_UP) && g_rope_len > 12u) g_rope_len--;
        if ((pad & BTN_DOWN) && g_rope_len < 62u) g_rope_len++;
        if (pressed & BTN_B) {
            g_rope_active = 0u;
            g->vy = -440;
            g_cur_wpn = WPN_THUMPER;
            gw_audio_play(GW_SFX_JUMP);
        }
        return;
    }

    /* Charging a projectile weapon (hold A, release to launch!) */
    if (g_charging) {
        if ((pad & BTN_A) && g_charge_pwr < 100u) {
            g_charge_pwr += 2u;
            if (g_charge_pwr > 100u) g_charge_pwr = 100u;
            /* Fast 1-rect incremental power bar update (no full HUD redraw stall!) */
            uint8_t pc = g_charge_pwr > 75u ? COL_RED : (g_charge_pwr > 45u ? COL_ORANGE : COL_GREEN);
            gw_hud_rect(1u, 25u, 14u, g_charge_pwr, 6u, pc);
        } else {
            g_charging = 0u;
            fire_current_weapon(g_charge_pwr);
            g_charge_pwr = 20u;
        }
        return;
    }

    /* Aim Up/Down (when not panning vertically with L/R) */
    if (!(pad & (BTN_SL | BTN_SR))) {
        if ((pad & BTN_UP) && g_aim_deg < 75)   g_aim_deg += 3;
        if ((pad & BTN_DOWN) && g_aim_deg > -75) g_aim_deg -= 3;
    }

    /* Walk Left/Right with symmetric 5px uphill climb + 4px downhill slope-hugging! */
    if (g->on_ground && (pad & (BTN_LEFT | BTN_RIGHT))) {
        int8_t dir = (pad & BTN_RIGHT) ? 1 : -1;
        g->facing = dir;
        int16_t gx = g->x_q8 >> 8;
        int16_t gy = g->y_q8 >> 8;
        int16_t nx = gx + dir;
        if (nx >= 6 && nx < GW_WORLD_W - 6) {
            for (int8_t step = 0; step <= 5; step++) {
                if (!gw_terrain_is_solid(nx, gy - step - 1) &&
                    !gw_terrain_is_solid(nx, gy - step - 6)) {
                    int16_t ny = gy - step;
                    /* Hug downward slopes up to 4px smoothly without losing on_ground! */
                    if (step == 0) {
                        for (int8_t drop = 0; drop < 4; drop++) {
                            if (gw_terrain_is_solid(nx, ny)) break;
                            ny++;
                        }
                    }
                    g->x_q8 = (int32_t)nx << 8;
                    g->y_q8 = (int32_t)ny << 8;
                    g->walk_anim++;
                    if (!g_free_cam) center_cam_on(nx, ny);
                    break;
                }
            }
        }
    }

    /* Jump / Backflip with B */
    if ((pressed & BTN_B) && g->on_ground) {
        g->on_ground = 0u;
        g->fall_start_y = g->y_q8 >> 8;
        if (pad & BTN_UP) {
            g->vx = (int16_t)(-g->facing * 180);
            g->vy = -660;
        } else {
            g->vx = (int16_t)(g->facing * 260);
            g->vy = -520;
        }
        gw_audio_play(GW_SFX_JUMP);
    }

    /* Fire / Activate weapon with A */
    if (pressed & BTN_A) {
        uint8_t fl = wpn_flags(g_cur_wpn);
        if (fl & WF_PICK_TARGET) {
            g_pick_x = (g->x_q8 >> 8) + g->facing * 28;
            g_pick_y = (g->y_q8 >> 8) - 16;
            if (g_pick_x < 12) g_pick_x = 12;
            if (g_pick_x > GW_WORLD_W - 12) g_pick_x = GW_WORLD_W - 12;
            g_state = STATE_PICK_TARGET;
            g_hud_dirty |= HUD_DIRTY_BOT;
        } else if (fl & WF_CHARGE) {
            g_charging = 1u;
            g_charge_pwr = 20u;
            g_hud_dirty |= HUD_DIRTY_BOT;
        } else {
            fire_current_weapon(100u);
        }
    }
}

int main(void) {
    UZENET_ROM_IDENTITY_KEEP(gw_rom_identity);
    /* Configure Uzebox RGB332 video DAC & 23LC1024 SPI-RAM sequential mode */
    DDRC = 0xFFu;
    PORTC = 0x00u;

    g_gw_video_active = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    PORTD |= _BV(PD6); /* SD CS high */
    PORTA |= _BV(PA4); /* SPI RAM CS high */
    SPCR = _BV(MSTR) | _BV(SPE);
    SPSR = _BV(SPI2X);
    SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);

    UosSpiInit();
    InitializeVideoMode();
    gw_gfx_init();
    gw_audio_init();
    UosAudioSetEnabled(0u);
    gw_net_init();

    /* Fast coproc + PA7 + vmcc AI VM init while active video & audio are paused */
    if (gw_coproc_init()) {
        (void)gw_terrain_vm_boot();
    }

    /* Generate live animated 16-color title backdrop island */
    gw_terrain_generate(g_biome, g_seed);
    gw_hud_clear(0u, COL_BLACK);
    gw_hud_clear(1u, COL_BLACK);
    gw_hud_text_p(0u, 14u, 8u, PSTR("GRUB WARS - 16 COLOR"), COL_YELLOW, COL_BLACK);
    gw_hud_text_p(1u, 8u, 8u, PSTR("DPAD:SELECT  A:START"), COL_WHITE, COL_BLACK);

    /* Enable 160x208 hardware-scrolling 16-color 4bpp video + 15.7kHz audio! */
    gw_pause_av(0u);

    for (;;) {
        UosAudioWaitFrame();
        /* Render battlefield overlays at the VERY START of VBlank (t = 0.0 ms)
         * so moving worms, HP badges, and crosshair finish 100% before active scanlines! */
        if (g_state >= STATE_TURN_AIM && g_state != STATE_WEAPON_MENU) {
            update_camera();
            render_battlefield_overlays();
        }
        UosAudioService();
        g_frame_cnt++;
        gw_game_ticks++;

        uint16_t pad = ReadJoypad(0u);
        uint16_t pressed = (uint16_t)(pad & ~g_prev_pad);
        g_prev_pad = pad;

        if (g_mode == MODE_ONLINE) {
            gw_net_pump((uint16_t)(g_frame_cnt * 17u));
        }

        if (g_banner_timer > 0u) {
            g_banner_timer--;
            if (g_banner_timer == 0u) g_hud_dirty |= HUD_DIRTY_BOT;
        }

        /* ---- State Machine ---- */
        if (g_state == STATE_TITLE) {
            draw_title_screen();

            if (pressed & BTN_UP)   { g_menu_row = (uint8_t)((g_menu_row + 4u) % 5u); g_panel_dirty = 1u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & BTN_DOWN) { g_menu_row = (uint8_t)((g_menu_row + 1u) % 5u); g_panel_dirty = 1u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & (BTN_LEFT | BTN_RIGHT)) {
                int8_t d = (pressed & BTN_RIGHT) ? 1 : -1;
                gw_audio_play(GW_SFX_CLICK);
                g_panel_dirty = 1u;
                if (g_menu_row == 0u) g_mode = (uint8_t)((g_mode + 3u + d) % 3u);
                else if (g_menu_row == 1u) {
                    g_biome = (uint8_t)((g_biome + 4u + d) & 3u);
                    gw_pause_av(1u);
                    gw_terrain_generate(g_biome, g_seed);
                    gw_pause_av(0u);
                } else if (g_menu_row == 2u) {
                    g_ai_diff = (uint8_t)((g_ai_diff + 3u + d) % 3u);
                } else if (g_menu_row == 3u) {
                    g_seed += (uint32_t)(d > 0 ? 101u : 997u);
                }
            }
            if ((pressed & (BTN_A | BTN_START)) && (g_menu_row == 4u || (pressed & BTN_START))) {
                gw_audio_play(GW_SFX_CRATE);
                if (g_mode == MODE_ONLINE) {
                    g_state = STATE_NET_LOBBY;
                    g_panel_dirty = 1u;
                    g_net_synced = 0u;
                    g_net_waiting = 0u;
                    gw_net_start_match((uint16_t)(g_frame_cnt * 17u), g_biome, (uint16_t)g_seed);
                } else {
                    start_new_match();
                }
            }
            continue;
        }

        if (g_state == STATE_NET_LOBBY) {
            gw_overlay_restore_all();
            gw_panel_rect(14, 48, 132, 62, COL_BLACK, COL_BLUE);
            gw_panel_text_p(24, 56, PSTR("UZENET PA7 LOCKSTEP"), COL_YELLOW, COL_BLACK);
            gw_panel_text(22, 72, gw_net_status_str(), COL_WHITE, COL_BLACK);
            gw_panel_text_p(26, 92, PSTR("B: CANCEL TO TITLE"), COL_STEEL, COL_BLACK);

            if (pressed & BTN_B) {
                gw_net_close((uint16_t)(g_frame_cnt * 17u));
                g_state = STATE_TITLE;
                continue;
            }
            if (gw_net_phase() == GW_NET_READY) {
                if (!g_net_waiting) {
                    GwNetPacket tx;
                    memset(&tx, 0, sizeof(tx));
                    tx.type = 0u;
                    tx.arg0 = g_biome;
                    tx.buttons = (uint16_t)(g_seed & 0xFFFFu);
                    if (gw_net_exchange_begin(&tx)) g_net_waiting = 1u;
                }
                GwNetPacket rx;
                if (gw_net_exchange_take(&rx)) {
                    g_net_waiting = 0u;
                    if (gw_net_seat() == 1u) {
                        g_biome = (uint8_t)(rx.arg0 & 3u);
                        g_seed = 0x20260000UL | (uint32_t)rx.buttons;
                    }
                    g_net_synced = 1u;
                    g_net_seq = 0u;
                    start_new_match();
                }
            }
            continue;
        }

        /* ---- In-Match States ---- */
        if (pressed & BTN_START) {
            gw_audio_mute_toggle();
            set_banner_p(gw_audio_is_muted() ? PSTR("AUDIO MUTED") : PSTR("AUDIO ON"), 50u);
        }

        if (g_state == STATE_WEAPON_MENU) {
            if (g_panel_dirty) {
                if (g_panel_dirty == 1u) gw_overlay_restore_all();
                draw_weapon_menu_overlay();
                g_panel_dirty = 0u;
            }
            if (pressed & BTN_LEFT)  { g_wpn_prev_sel = g_cur_wpn; g_cur_wpn = (uint8_t)((g_cur_wpn & 0x0Cu) | ((g_cur_wpn + 3u) & 3u)); g_panel_dirty = 2u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & BTN_RIGHT) { g_wpn_prev_sel = g_cur_wpn; g_cur_wpn = (uint8_t)((g_cur_wpn & 0x0Cu) | ((g_cur_wpn + 1u) & 3u)); g_panel_dirty = 2u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & BTN_UP)    { g_wpn_prev_sel = g_cur_wpn; g_cur_wpn = (uint8_t)((g_cur_wpn + 12u) & 15u); g_panel_dirty = 2u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & BTN_DOWN)  { g_wpn_prev_sel = g_cur_wpn; g_cur_wpn = (uint8_t)((g_cur_wpn + 4u) & 15u); g_panel_dirty = 2u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & BTN_X)     { g_fuse_sec = (uint8_t)((g_fuse_sec % 5u) + 1u); g_panel_dirty = 2u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & (BTN_A | BTN_Y | BTN_B)) {
                if (g_ammo[g_turn_team][g_cur_wpn] == 0u) g_cur_wpn = WPN_THUMPER;
                g_state = STATE_TURN_AIM;
                g_static_dirty = 2u;
                gw_audio_play(GW_SFX_CLICK);
                g_hud_dirty |= HUD_DIRTY_BOT;
            }
            if (g_hud_dirty) { redraw_hud(); g_hud_dirty = 0u; }
            continue;
        } else if (g_state == STATE_PICK_TARGET) {
            if (pad & BTN_LEFT)  g_pick_x -= 3;
            if (pad & BTN_RIGHT) g_pick_x += 3;
            if (pad & BTN_UP)    g_pick_y -= 3;
            if (pad & BTN_DOWN)  g_pick_y += 3;
            if (g_pick_x < 12) g_pick_x = 12;
            if (g_pick_x > GW_WORLD_W - 12) g_pick_x = GW_WORLD_W - 12;
            if (g_pick_y < 10) g_pick_y = 10;
            if (g_pick_y > (int16_t)g_water_y - 6) g_pick_y = (int16_t)g_water_y - 6;
            center_cam_on(g_pick_x, g_pick_y);
            if (pressed & BTN_X) { g_girder_vert ^= 1u; gw_audio_play(GW_SFX_CLICK); }
            if (pressed & BTN_B) { g_state = STATE_TURN_AIM; g_hud_dirty |= HUD_DIRTY_BOT; }
            if (pressed & BTN_A) {
                if (wpn_flags(g_cur_wpn) & WF_CHARGE) {
                    g_charging = 1u; g_charge_pwr = 20u;
                    g_state = STATE_TURN_AIM;
                } else {
                    fire_current_weapon(80u);
                }
                g_hud_dirty |= HUD_DIRTY_BOT;
            }
        } else if (g_state == STATE_TURN_AIM) {
            /* Lockstep input sync for Online mode */
            if (g_mode == MODE_ONLINE && g_net_synced) {
                if (!g_net_waiting && (g_frame_cnt & 1u) == 0u) {
                    GwNetPacket tx;
                    tx.type = 1u;
                    tx.seq = g_net_seq++;
                    tx.buttons = (g_turn_team == gw_net_seat()) ? pad : 0u;
                    tx.weapon = (uint8_t)((g_cur_wpn & 0x0Fu) | (g_fuse_sec << 4));
                    tx.arg0 = (uint8_t)(int8_t)g_aim_deg;
                    tx.arg1 = g_charge_pwr;
                    tx.hash8 = gw_terrain_state_hash8(g_rng);
                    if (gw_net_exchange_begin(&tx)) g_net_waiting = 1u;
                }
                GwNetPacket rx;
                if (gw_net_exchange_take(&rx)) {
                    g_net_waiting = 0u;
                    uint16_t eff_pad = (g_turn_team == gw_net_seat()) ? pad : rx.buttons;
                    if (g_turn_team != gw_net_seat()) {
                        g_cur_wpn = (uint8_t)(rx.weapon & 0x0Fu);
                        g_fuse_sec = (uint8_t)((rx.weapon >> 4) & 7u);
                        g_aim_deg = (int8_t)rx.arg0;
                    }
                    apply_turn_input(eff_pad, (uint16_t)(eff_pad & ~g_prev_pad));
                }
            } else {
                apply_turn_input(pad, pressed);
            }

            if (g_turn_frames > 0u) {
                g_turn_frames--;
                if ((g_turn_frames % FPS) == 0u) {
                    gw_hud_update_timer();
                    if (g_turn_frames <= 5u * FPS && g_turn_frames > 0u) gw_audio_play(GW_SFX_BEEP);
                }
            } else {
                g_state = STATE_TURN_END;
                g_turn_end_delay = 30u;
            }
        } else if (g_state == STATE_AI_THINK) {
            run_coproc_ai();
            g_cur_wpn = g_ai_plan.weapon < GW_WPN_COUNT ? g_ai_plan.weapon : WPN_THUMPER;
            g_fuse_sec = (g_ai_plan.fuse >= 1u && g_ai_plan.fuse <= 5u) ? g_ai_plan.fuse : 3u;
            g_pick_x = g_ai_plan.target_x;
            g_pick_y = g_ai_plan.target_y;
            g_grubs[g_active_grub].facing = g_ai_plan.facing >= 0 ? 1 : -1;
            g_ai_step_timer = 0u;
            set_banner_p(k_weapons[g_cur_wpn].name, 60u);
            g_state = STATE_AI_EXEC;
            g_hud_dirty |= HUD_DIRTY_BOT;
        } else if (g_state == STATE_AI_EXEC) {
            g_ai_step_timer++;
            /* Step 1: Walk if planned */
            if (g_ai_plan.move_steps > 0u && g_ai_plan.move_dir != 0) {
                apply_turn_input(g_ai_plan.move_dir > 0 ? BTN_RIGHT : BTN_LEFT, 0u);
                g_ai_plan.move_steps--;
            } else if (g_aim_deg != g_ai_plan.aim_deg) {
                /* Step 2: Smoothly rotate crosshair to AI's ballistic angle */
                if (g_aim_deg < g_ai_plan.aim_deg) {
                    g_aim_deg += 3;
                    if (g_aim_deg > g_ai_plan.aim_deg) g_aim_deg = g_ai_plan.aim_deg;
                } else {
                    g_aim_deg -= 3;
                    if (g_aim_deg < g_ai_plan.aim_deg) g_aim_deg = g_ai_plan.aim_deg;
                }
            } else if (g_ai_step_timer >= 24u) {
                /* Step 3: Launch! */
                fire_current_weapon(g_ai_plan.power);
            }
        } else if (g_state == STATE_RETREAT) {
            if (!(g_mode == MODE_AI && g_turn_team == 1u)) {
                apply_turn_input((uint16_t)(pad & (BTN_LEFT | BTN_RIGHT | BTN_B | BTN_SL | BTN_SR)),
                                 (uint16_t)(pressed & BTN_B));
            } else if (g_ai_plan.move_steps > 0u) {
                apply_turn_input(g_ai_plan.move_dir > 0 ? BTN_RIGHT : BTN_LEFT, 0u);
                g_ai_plan.move_steps--;
            }
            if (g_retreat_frames > 0u) g_retreat_frames--;
            else g_state = STATE_ACTION;
        } else if (g_state == STATE_GAME_OVER) {
            if (pressed & BTN_A) start_new_match();
            else if (pressed & BTN_B) {
                g_state = STATE_TITLE;
                g_panel_dirty = 1u;
                gw_pause_av(1u);
                gw_terrain_generate(g_biome, g_seed);
                gw_pause_av(0u);
            }
        }

        uint8_t moving = step_physics();

        if (g_state == STATE_ACTION && !moving) {
            g_state = STATE_TURN_END;
            g_turn_end_delay = 12u;
        } else if (g_state == STATE_TURN_END) {
            if (moving) g_turn_end_delay = 10u;
            else if (g_turn_end_delay > 0u) g_turn_end_delay--;
            else {
                /* Optional lockstep turn-boundary state hash verification */
                if (g_mode == MODE_ONLINE && g_net_synced && gw_net_phase() == GW_NET_READY) {
                    GwNetPacket tx;
                    memset(&tx, 0, sizeof(tx));
                    tx.type = 2u;
                    tx.hash8 = gw_terrain_state_hash8(g_rng ^ (uint32_t)team_hp_sum(0u) ^ ((uint32_t)team_hp_sum(1u) << 12));
                    if (gw_net_exchange_begin(&tx)) {
                        for (uint16_t w = 0u; w < 60u; w++) {
                            gw_net_pump((uint16_t)((g_frame_cnt + w) * 17u));
                            GwNetPacket rx;
                            if (gw_net_exchange_take(&rx)) {
                                if (rx.hash8 != tx.hash8) g_net_desync = 1u;
                                break;
                            }
                        }
                    }
                }
                start_next_turn(1u);
            }
        }

        if (g_hud_dirty) {
            redraw_hud();
            g_hud_dirty = 0u;
        }
    }
    return 0;
}
