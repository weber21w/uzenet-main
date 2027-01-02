/*
 * game.c - Streets of Rage 3 (UzeSoR3) Stage 1 Complete Gameplay Engine
 *
 * Authentic SoR3 mechanics:
 *   - 4 Playable Heroes (Axel, Blaze, Skate, Dr. Zan) with distinct stats & movesets
 *   - Full 1P and 2P Local Co-op (incl. drop-in P2 via P2 START)
 *   - 3-hit Jab -> Cross -> Finisher combo with hitstop & impact sparks
 *   - Double-tap Left/Right Dash + Star-upgrading Running Blitz Attack (0..3 stars!)
 *   - Double-tap Up/Down Vertical Dodge Roll with invulnerability frames
 *   - Close-range Grab -> Knee Strikes (x2), Overhead/Back Throw (bowls down crowds!),
 *     and A-button Vault behind enemy
 *   - Recharging SoR3 Special Gauge ("OK" bar): Free Neutral & Forward Specials when OK,
 *     HP cost if triggered early!
 *   - Destructible Oil Drums & Crates -> Apple, Roast Chicken, Money Bag, Knife, Lead Pipe
 *   - Weapon swing, weapon throw, and durability
 *   - Stage 1 (Burning Warehouse -> Harbor Docks -> Inferno Boss Room) with 4 ambush waves,
 *     flashing "GO!" indicator, Galsia / Donovan / Signal AI, and Stage 1 Boss SHIVA!
 */
#include "game.h"
#include "coproc_client.h"
#include "uzenet_coop.h"
#include "sor3_pack_meta.h"
#include <avr/pgmspace.h>
#include <string.h>

/* ---- Coprocessor FB_DRAW opcodes ---- */
#define FB_OP_CLEAR        0x01u
#define FB_OP_RECT         0x02u
#define FB_OP_SPRITE       0x05u
#define FB_OP_TEXT_GRID    0x20u
#define FB_OP_TILEMAP_4BPP 0x21u

#define TM4_TRANSPARENT    (1u << 0)
#define TM4_WRAP_X         (1u << 1)
#define TM4_TILE0_SKIP     (1u << 3)
#define SPR_TRANSP_4BPP    (0x01u | 0x04u)
#define SPR_FLIP_X         0x02u

/* Palette color indices (matching extract_sor3_assets.py) */
#define COL_BG      0u
#define COL_BLACK   1u
#define COL_WHITE   2u
#define COL_SKIN    3u
#define COL_TAN     4u
#define COL_BROWN   5u
#define COL_RED     6u
#define COL_MAROON  7u
#define COL_YELLOW  8u
#define COL_ORANGE  9u
#define COL_GREEN   10u
#define COL_BLUE    11u
#define COL_NAVY    12u
#define COL_CYAN    13u
#define COL_GREY    14u
#define COL_DARKG   15u

/* ---- Hero Stats Table in PROGMEM ---- */
typedef struct {
    char    name[6];
    uint8_t spd_x;    /* Q4 subpixels/frame (16 = 1 px/frame @ 30fps) */
    uint8_t spd_y;
    uint8_t pwr;      /* base jab damage */
    uint8_t jmp_v;    /* initial jump Z velocity */
} HeroSpec;

static const HeroSpec k_heroes[4] PROGMEM = {
    { "AXEL ", 28u, 18u, 10u, 52u },
    { "BLAZE", 32u, 20u,  9u, 56u },
    { "SKATE", 38u, 22u,  8u, 58u },
    { "ZAN  ", 26u, 17u, 12u, 48u },
};

/* ---- Player States ---- */
#define PST_IDLE     0u
#define PST_WALK     1u
#define PST_DASH     2u
#define PST_ATK1     3u
#define PST_ATK2     4u
#define PST_ATK3     5u
#define PST_BLITZ    6u
#define PST_SPECIAL  7u
#define PST_JUMP     8u
#define PST_JUMPKICK 9u
#define PST_ROLL     10u
#define PST_GRAB     11u
#define PST_THROW    12u
#define PST_HURT     13u
#define PST_DOWN     14u

#define WEP_NONE     0u
#define WEP_KNIFE    1u
#define WEP_PIPE     2u

typedef struct {
    uint8_t  active;
    uint8_t  hero;        /* 0..3 */
    int16_t  x;           /* Q4 subpixels (world X = x >> 4) */
    int16_t  y;           /* Q4 subpixels (ground Y = y >> 4) */
    int16_t  z;           /* Q4 height above ground (>= 0) */
    int16_t  vx, vy, vz;
    uint8_t  facing_left;
    uint8_t  state;
    uint8_t  st_timer;
    uint8_t  combo_queued;
    uint8_t  hit_done;
    uint8_t  hp;          /* 0..100 */
    uint8_t  max_hp;
    uint8_t  lives;
    uint8_t  special_ok;  /* 0..60 (60 = OK / free special!) */
    uint8_t  stars;       /* 0..3 Blitz star level! */
    uint8_t  invuln;
    uint8_t  weapon;      /* WEP_* */
    uint8_t  wep_dur;
    int8_t   grab_idx;    /* enemy index held, or -1 */
    uint8_t  grab_hits;
    uint8_t  roll_dir;    /* 0=up, 1=down */
    /* Double-tap detection */
    uint8_t  tap_dir;     /* BTN_LEFT/RIGHT/UP/DOWN */
    uint8_t  tap_timer;
    uint8_t  anim_tick;
    uint16_t score;
} Player;

/* ---- Enemy Types & States ---- */
#define EN_NONE      0u
#define EN_GALSIA    1u
#define EN_DONOVAN   2u
#define EN_SIGNAL    3u
#define EN_SHIVA     4u

#define EST_IDLE     0u
#define EST_WALK     1u
#define EST_ATK      2u
#define EST_SPEC     3u   /* Signal slide / Donovan uppercut / Shiva Final Crash or Spin Kick */
#define EST_BACKFLIP 4u   /* Shiva evasive flip */
#define EST_GRABBED  5u
#define EST_THROWN   6u
#define EST_HURT     7u
#define EST_DOWN     8u
#define EST_DYING    9u

#define MAX_ENEMIES  5u

typedef struct {
    uint8_t active;       /* EN_* */
    int16_t x, y, z;      /* Q4 subpixels */
    int16_t vx, vy, vz;
    uint8_t facing_left;
    uint8_t state;
    uint8_t st_timer;
    uint8_t ai_timer;
    uint8_t hit_done;
    int16_t hp;
    int16_t max_hp;
    uint8_t anim_tick;
    uint8_t thrown_by;
} Enemy;

/* ---- World Props, Weapons, Pickups & Hit Sparks ---- */
#define OBJ_NONE     0u
#define OBJ_BARREL   1u
#define OBJ_CRATE    2u
#define OBJ_KNIFE    3u
#define OBJ_PIPE     4u
#define OBJ_APPLE    5u
#define OBJ_CHICKEN  6u
#define OBJ_MONEY    7u
#define OBJ_THROWN_KNIFE 8u

#define MAX_OBJS     8u
#define MAX_SPARKS   4u

typedef struct {
    uint8_t type;         /* OBJ_* */
    uint8_t drop_type;    /* what barrel/crate drops when smashed */
    int16_t x, y;         /* Q4 */
    int16_t vx;
    uint8_t hp;
    uint8_t timer;
} WorldObj;

typedef struct {
    int16_t x, y;         /* screen/world pixels */
    uint8_t life;
} Spark;

/* ---- Global Game State ---- */
static uint8_t  g_screen = SCR_TITLE;
static uint8_t  g_menu_mode = 0;   /* 0=1P SOLO, 1=2P LOCAL, 2=2P UZENET */
static uint8_t  g_two_player = 0;
static uint8_t  g_online_coop = 0;
static uint8_t  g_p1_pick = HERO_AXEL;
static uint8_t  g_p2_pick = HERO_BLAZE;
static uint8_t  g_p1_ready = 0;
static uint8_t  g_p2_ready = 0;
static uint8_t  g_paused = 0;
static uint16_t g_net_prev_p1 = 0;
static uint16_t g_net_prev_p2 = 0;
static uint16_t g_prev_hud_sig = 0xFFFFu;

static Player   g_pl[2];
static Enemy    g_en[MAX_ENEMIES];
static WorldObj g_obj[MAX_OBJS];
static Spark    g_sparks[MAX_SPARKS];

static int16_t  g_cam_x = 0;       /* world pixel X of left screen edge (0..880) */
static uint8_t  g_wave = 0;        /* 0..3 (3 = Shiva Boss Wave!) */
static uint8_t  g_wave_locked = 0;
static uint8_t  g_boss_loaded = 0;
static uint8_t  g_cur_pal = 0;
static uint8_t  g_stage_timer = 99;
static uint8_t  g_sec_ticks = 0;
static uint8_t  g_go_flash = 0;
static uint8_t  g_hitstop = 0;
static uint8_t  g_shake = 0;
static uint8_t  g_slowmo = 0;
static uint16_t g_tick = 0;
static uint8_t  g_state_timer = 0;
static uint8_t  g_hud_dirty = 1;
static int8_t   g_last_en_idx = -1; /* Last enemy hit -> shown on HUD! */
static uint8_t  g_last_en_type = 0;
static int16_t  g_last_en_hp = 0;
static int16_t  g_last_en_max = 1;
static uint16_t g_rng = 0x5E31u;

static uint8_t rng_u8(void) {
    g_rng = (uint16_t)(g_rng * 25173u + 13849u);
    return (uint8_t)(g_rng >> 8);
}

static inline int16_t iabs16(int16_t v) { return (v < 0) ? (int16_t)(-v) : v; }

static void spawn_spark(int16_t wx, int16_t wy) {
    for (uint8_t i = 0; i < MAX_SPARKS; i++) {
        if (g_sparks[i].life == 0u) {
            g_sparks[i].x = wx;
            g_sparks[i].y = wy;
            g_sparks[i].life = 6u;
            return;
        }
    }
    g_sparks[0].x = wx;
    g_sparks[0].y = wy;
    g_sparks[0].life = 6u;
}

static void spawn_obj(uint8_t type, uint8_t drop, int16_t wx, int16_t wy) {
    for (uint8_t i = 0; i < MAX_OBJS; i++) {
        if (g_obj[i].type == OBJ_NONE) {
            g_obj[i].type = type;
            g_obj[i].drop_type = drop;
            g_obj[i].x = (int16_t)(wx << 4);
            g_obj[i].y = (int16_t)(wy << 4);
            g_obj[i].vx = 0;
            g_obj[i].hp = (type == OBJ_BARREL || type == OBJ_CRATE) ? 2u : 1u;
            g_obj[i].timer = 0u;
            return;
        }
    }
}

static void spawn_enemy(uint8_t etype, int16_t wx, int16_t wy) {
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        if (g_en[i].active == EN_NONE) {
            Enemy *e = &g_en[i];
            memset(e, 0, sizeof(*e));
            e->active = etype;
            e->x = (int16_t)(wx << 4);
            e->y = (int16_t)(wy << 4);
            e->facing_left = (wx > g_cam_x + 72) ? 1u : 0u;
            e->state = EST_WALK;
            e->ai_timer = (uint8_t)(12u + (rng_u8() & 15u));
            switch (etype) {
                case EN_GALSIA:  e->max_hp = 38; break;
                case EN_DONOVAN: e->max_hp = 48; break;
                case EN_SIGNAL:  e->max_hp = 54; break;
                case EN_SHIVA:   e->max_hp = 220; break; /* Multi-bar Stage 1 Boss! */
                default:         e->max_hp = 40; break;
            }
            e->hp = e->max_hp;
            return;
        }
    }
}

static void init_player(uint8_t idx, uint8_t hero, int16_t wx, int16_t wy) {
    Player *p = &g_pl[idx];
    memset(p, 0, sizeof(*p));
    p->active = 1u;
    p->hero = hero & 3u;
    p->x = (int16_t)(wx << 4);
    p->y = (int16_t)(wy << 4);
    p->hp = 100u;
    p->max_hp = 100u;
    p->lives = 3u;
    p->special_ok = 60u;
    p->grab_idx = -1;
}

static void start_stage1(void) {
    memset(g_en, 0, sizeof(g_en));
    memset(g_obj, 0, sizeof(g_obj));
    memset(g_sparks, 0, sizeof(g_sparks));

    init_player(0u, g_p1_pick, 30, 74);
    if (g_two_player) {
        init_player(1u, g_p2_pick, 20, 84);
    } else {
        g_pl[1].active = 0u;
    }

    g_cam_x = 0;
    g_wave = 0;
    g_wave_locked = 0;
    g_boss_loaded = 0;
    g_stage_timer = 99;
    g_sec_ticks = 0;
    g_go_flash = 0;
    g_hitstop = 0;
    g_shake = 0;
    g_slowmo = 0;
    g_paused = 0;
    g_last_en_idx = -1;
    g_last_en_type = 0;
    g_hud_dirty = 1;

    /* Populate Stage 1 destructible Warehouse & Docks props! */
    spawn_obj(OBJ_BARREL, OBJ_APPLE,   155, 64);
    spawn_obj(OBJ_CRATE,  OBJ_PIPE,    210, 86);
    spawn_obj(OBJ_BARREL, OBJ_MONEY,   360, 66);
    spawn_obj(OBJ_CRATE,  OBJ_KNIFE,   430, 84);
    spawn_obj(OBJ_CRATE,  OBJ_CHICKEN, 640, 64);
    spawn_obj(OBJ_BARREL, OBJ_PIPE,    760, 84);

    /* Initial Warehouse ambush scout! */
    spawn_enemy(EN_GALSIA,  132, 68);
    spawn_enemy(EN_GALSIA,  150, 84);

    /* Prepare 12 KiB online-safe Stage 1 arena + 10-slot Flash sprite cache! */
    cp_load_stage1_assets();
    g_cur_pal = 1u; /* Burning Warehouse palette */
    cp_set_palette_idx(1u);
    cp_music_select(SONG_STAGE1, 1u);
    g_prev_hud_sig = 0xFFFFu;
    g_screen = SCR_PLAY;
}

void game_init(void) {
    g_screen = SCR_TITLE;
    g_menu_mode = 0;
    g_two_player = 0;
    g_online_coop = 0;
    g_p1_pick = HERO_AXEL;
    g_p2_pick = HERO_BLAZE;
    g_p1_ready = 0;
    g_p2_ready = 0;
    g_net_prev_p1 = 0;
    g_net_prev_p2 = 0;
    g_tick = 0;
    g_cur_pal = 0u;
    g_hud_dirty = 1;
    g_prev_hud_sig = 0xFFFFu;
    g_rng = 0x5E31u;
}

uint8_t game_is_playing(void) {
    return (g_screen == SCR_PLAY) ? 1u : 0u;
}

void game_restore_after_reconnect(void) {
    if (g_online_coop) {
        /* Browser Connect/Disconnect tore down the previous Room session -> reset cleanly */
        unet_init();
        g_online_coop = 0u;
        g_screen = SCR_TITLE;
        g_cur_pal = 0u;
    }
    if (g_screen == SCR_PLAY) {
        cp_load_stage1_assets();
        cp_set_palette_idx(g_cur_pal);
        cp_music_select(g_boss_loaded ? SONG_BOSS : SONG_STAGE1, 1u);
    } else {
        cp_set_palette_idx(0u);
        cp_music_select(SONG_TITLE, 1u);
    }
    g_hud_dirty = 1u;
    g_prev_hud_sig = 0xFFFFu;
}

uint32_t game_state_hash(void) {
    uint32_t h = 0x811C9DC5UL;
    h = (h ^ (uint32_t)(uint16_t)g_cam_x) * 16777619UL;
    h = (h ^ (uint32_t)g_rng) * 16777619UL;
    h = (h ^ (uint32_t)g_wave ^ ((uint32_t)g_screen << 8)) * 16777619UL;
    for (uint8_t i = 0u; i < 2u; i++) {
        h = (h ^ (uint32_t)(uint16_t)g_pl[i].x) * 16777619UL;
        h = (h ^ (uint32_t)(uint16_t)g_pl[i].y) * 16777619UL;
        h = (h ^ ((uint32_t)g_pl[i].hp | ((uint32_t)g_pl[i].state << 8))) * 16777619UL;
    }
    for (uint8_t i = 0u; i < MAX_ENEMIES; i++) {
        if (g_en[i].active) {
            h = (h ^ (uint32_t)(uint16_t)g_en[i].x) * 16777619UL;
            h = (h ^ (uint32_t)(uint16_t)g_en[i].hp) * 16777619UL;
        }
    }
    return h;
}

/* ---- Stage 1 Wave Spawner & Section Transitions ---- */
static uint8_t count_alive_enemies(void) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        if (g_en[i].active != EN_NONE) n++;
    }
    return n;
}

static void update_waves_and_camera(void) {
    /* Section palette switch: Warehouse (0..359) -> Docks (360..739) -> Boss Inferno (740+) */
    uint8_t want_pal = (g_cam_x >= 740) ? 3u : (g_cam_x >= 360) ? 2u : 1u;
    if (want_pal != g_cur_pal) {
        g_cur_pal = want_pal;
        cp_set_palette_idx(want_pal);
    }

    /* Wave lock X thresholds */
    static const int16_t k_wave_x[4] = { 100, 310, 560, 840 };
    if (g_wave < 4u && !g_wave_locked && g_cam_x >= k_wave_x[g_wave]) {
        g_wave_locked = 1u;
        g_go_flash = 0u;
        if (g_wave == 0u) {
            /* Wave 1: Burning Warehouse Brawl */
            spawn_enemy(EN_GALSIA,  g_cam_x + 154, 66);
            spawn_enemy(EN_DONOVAN, g_cam_x + 162, 82);
            spawn_enemy(EN_GALSIA,  g_cam_x - 14,  76);
        } else if (g_wave == 1u) {
            /* Wave 2: Warehouse Exit Ambush */
            spawn_enemy(EN_DONOVAN, g_cam_x + 156, 68);
            spawn_enemy(EN_SIGNAL,  g_cam_x + 164, 84);
            spawn_enemy(EN_GALSIA,  g_cam_x - 12,  72);
            spawn_enemy(EN_DONOVAN, g_cam_x - 18,  86);
        } else if (g_wave == 2u) {
            /* Wave 3: Harbor Docks Night Street */
            spawn_enemy(EN_SIGNAL,  g_cam_x + 154, 66);
            spawn_enemy(EN_SIGNAL,  g_cam_x + 164, 84);
            spawn_enemy(EN_DONOVAN, g_cam_x - 14,  74);
            spawn_enemy(EN_GALSIA,  g_cam_x + 158, 76);
        } else if (g_wave == 3u) {
            /* Wave 4: STAGE 1 BOSS — SHIVA!! Loaded on-demand from ESP Flash sprite cache! */
            if (!g_boss_loaded) {
                g_boss_loaded = 1u;
                cp_music_select(SONG_BOSS, 1u);
                cp_sfx_play(SFX_VOICE_YELL, 230u);
            }
            spawn_enemy(EN_SHIVA,   g_cam_x + 132, 74);
            spawn_enemy(EN_GALSIA,  g_cam_x + 154, 62);
            spawn_enemy(EN_GALSIA,  g_cam_x - 12,  86);
        }
    }

    if (g_wave_locked && count_alive_enemies() == 0u) {
        g_wave_locked = 0u;
        g_wave++;
        if (g_wave >= 4u) {
            /* BOSS SHIVA DEFEATED -> STAGE 1 CLEAR! */
            g_screen = SCR_STAGE_CLEAR;
            g_state_timer = 180u;
            g_hud_dirty = 1u;
            cp_music_select(SONG_CLEAR, 0u);
            cp_sfx_play(SFX_PICKUP_OK, 235u);
            return;
        }
        g_go_flash = 90u;
        cp_sfx_play(SFX_PICKUP_OK, 210u);
    }

    if (g_go_flash > 0u) g_go_flash--;

    /* Smooth horizontal camera tracking forward when unlocked */
    if (!g_wave_locked) {
        int16_t lead_x = 0;
        for (uint8_t i = 0; i < 2u; i++) {
            if (g_pl[i].active) {
                int16_t px = g_pl[i].x >> 4;
                if (px > lead_x) lead_x = px;
            }
        }
        int16_t target = lead_x - 64;
        if (target > g_cam_x) {
            int16_t max_cam = (g_wave < 4u) ? k_wave_x[g_wave] : (WORLD_W - (int16_t)FB_W);
            if (target > max_cam) target = max_cam;
            if (target > WORLD_W - (int16_t)FB_W) target = WORLD_W - (int16_t)FB_W;
            g_cam_x = target;
        }
    }
}

/* ---- Damage & Combat Resolution ---- */
static void add_score(Player *p, uint16_t pts) {
    p->score = (uint16_t)(p->score + pts);
    /* Star level upgrades at 1500, 4000, 8000 points! */
    uint8_t ns = (p->score >= 8000u) ? 3u : (p->score >= 4000u) ? 2u : (p->score >= 1500u) ? 1u : 0u;
    if (ns > p->stars) p->stars = ns;
    g_hud_dirty = 1u;
}

static void damage_enemy(uint8_t ei, Player *attacker, int16_t dmg, uint8_t knockdown, int16_t kb_vx, uint8_t sfx) {
    Enemy *e = &g_en[ei];
    if (e->active == EN_NONE || e->state == EST_DYING) return;

    /* Shiva boss guard/backflip chance on light frontal hits */
    if (e->active == EN_SHIVA && !knockdown && e->state == EST_WALK && (rng_u8() & 7u) == 0u) {
        e->state = EST_BACKFLIP;
        e->st_timer = 14u;
        e->vx = e->facing_left ? 28 : -28;
        e->vz = 36;
        cp_sfx_play(SFX_WHOOSH, 200u);
        return;
    }

    e->hp -= dmg;
    g_last_en_idx = (int8_t)ei;
    g_last_en_type = e->active;
    g_last_en_hp = (e->hp > 0) ? e->hp : 0;
    g_last_en_max = e->max_hp;
    g_hud_dirty = 1u;

    spawn_spark((int16_t)((e->x >> 4)), (int16_t)((e->y >> 4) - 18));
    cp_sfx_play(sfx, 235u);
    g_hitstop = knockdown ? 3u : 2u;

    if (e->hp <= 0) {
        e->hp = 0;
        e->state = EST_DYING;
        e->st_timer = (e->active == EN_SHIVA) ? 45u : 24u;
        e->vx = kb_vx ? kb_vx : (attacker->facing_left ? -34 : 34);
        e->vz = 36;
        if (e->active == EN_SHIVA) {
            g_slowmo = 28u;
            g_shake = 10u;
        }
        cp_sfx_play(SFX_ENEMY_KO, 240u);
        add_score(attacker, (e->active == EN_SHIVA) ? 2000u : 250u);
        /* Release grab if held */
        for (uint8_t pi = 0; pi < 2u; pi++) {
            if (g_pl[pi].grab_idx == (int8_t)ei) g_pl[pi].grab_idx = -1;
        }
        return;
    }

    add_score(attacker, 50u);
    if (knockdown) {
        e->state = EST_DOWN;
        e->st_timer = 26u;
        e->vx = kb_vx ? kb_vx : (attacker->facing_left ? -30 : 30);
        e->vz = 32;
        g_shake = 4u;
    } else {
        e->state = EST_HURT;
        e->st_timer = 11u;
        e->vx = attacker->facing_left ? -10 : 10;
    }
}

static void damage_player(Player *p, int16_t dmg, uint8_t knockdown, int16_t kb_vx) {
    if (!p->active || p->invuln > 0u || p->state == PST_ROLL || p->state == PST_SPECIAL) return;
    /* Release any grab */
    if (p->grab_idx >= 0) {
        g_en[p->grab_idx].state = EST_IDLE;
        p->grab_idx = -1;
    }
    spawn_spark((int16_t)(p->x >> 4), (int16_t)((p->y >> 4) - 18));
    cp_sfx_play(knockdown ? SFX_HEAVY_SMASH : SFX_PUNCH_HIT, 230u);

    if (p->hp > (uint8_t)dmg) {
        p->hp = (uint8_t)(p->hp - (uint8_t)dmg);
    } else {
        p->hp = 0u;
    }
    g_hud_dirty = 1u;

    if (p->hp == 0u) {
        if (p->lives > 1u) {
            p->lives--;
            p->hp = p->max_hp;
            p->stars = 0u;
            p->special_ok = 60u;
            p->weapon = WEP_NONE;
            p->state = PST_DOWN;
            p->st_timer = 24u;
            p->invuln = 60u;
            p->vz = 34;
            p->vx = kb_vx;
            cp_sfx_play(SFX_VOICE_YELL, 235u);
        } else {
            p->active = 0u;
            cp_sfx_play(SFX_ENEMY_KO, 240u);
        }
        return;
    }

    if (knockdown) {
        p->state = PST_DOWN;
        p->st_timer = 22u;
        p->invuln = 36u;
        p->vx = kb_vx;
        p->vz = 28;
    } else {
        p->state = PST_HURT;
        p->st_timer = 10u;
        p->invuln = 16u;
        p->vx = (kb_vx >> 1);
    }
}

/* Check attack hitbox against enemies AND destructible barrels/crates! */
static uint8_t player_check_hits(Player *p, int16_t reach_x, int16_t reach_y,
                                 int16_t dmg, uint8_t knockdown, uint8_t radial, uint8_t sfx) {
    uint8_t any_hit = 0u;
    int16_t px = p->x >> 4;
    int16_t py = p->y >> 4;

    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_en[i];
        if (e->active == EN_NONE || e->state == EST_DOWN || e->state == EST_DYING) continue;
        int16_t ex = e->x >> 4;
        int16_t ey = e->y >> 4;
        if (iabs16(ey - py) > reach_y) continue;
        int16_t dx = ex - px;
        uint8_t in_x = radial ? (iabs16(dx) <= reach_x)
                              : (p->facing_left ? (dx <= 6 && dx >= -reach_x)
                                                : (dx >= -6 && dx <= reach_x));
        if (in_x) {
            int16_t kb = (dx < 0) ? -32 : 32;
            damage_enemy(i, p, dmg, knockdown, kb, sfx);
            any_hit = 1u;
        }
    }

    /* Smash destructible Oil Drums & Crates! */
    for (uint8_t i = 0; i < MAX_OBJS; i++) {
        WorldObj *o = &g_obj[i];
        if (o->type != OBJ_BARREL && o->type != OBJ_CRATE) continue;
        int16_t ox = o->x >> 4;
        int16_t oy = o->y >> 4;
        if (iabs16(oy - py) > (int16_t)(reach_y + 4)) continue;
        int16_t dx = ox - px;
        uint8_t in_x = radial ? (iabs16(dx) <= reach_x)
                              : (p->facing_left ? (dx <= 4 && dx >= -reach_x)
                                                : (dx >= -4 && dx <= reach_x));
        if (in_x) {
            spawn_spark(ox, (int16_t)(oy - 8));
            cp_sfx_play(SFX_CRATE_BREAK, 235u);
            if (o->hp > 1u) {
                o->hp--;
            } else {
                uint8_t drop = o->drop_type;
                o->type = drop; /* Reveals Apple, Roast Chicken, Money, Knife, or Pipe! */
                o->hp = 1u;
                add_score(p, 100u);
            }
            any_hit = 1u;
        }
    }
    return any_hit;
}

/* ---- Update One Player ---- */
static void update_player(uint8_t idx, uint16_t held, uint16_t press) {
    Player *p = &g_pl[idx];
    if (!p->active) return;

    HeroSpec hs;
    memcpy_P(&hs, &k_heroes[p->hero], sizeof(hs));

    if (p->invuln > 0u) p->invuln--;
    if (p->tap_timer > 0u) p->tap_timer--;
    if (p->special_ok < 60u && (g_tick & 3u) == 0u) {
        p->special_ok++;
        if (p->special_ok == 60u) g_hud_dirty = 1u;
    }

    /* Gravity & Z height */
    if (p->z > 0 || p->vz != 0) {
        p->z += p->vz;
        p->vz -= 6;
        if (p->z <= 0) {
            p->z = 0;
            p->vz = 0;
            if (p->state == PST_JUMP || p->state == PST_JUMPKICK) {
                p->state = PST_IDLE;
                p->vx = 0;
                p->vy = 0;
            }
        }
    }

    /* Double-tap detection for SoR3 Dash (L/R) and Vertical Dodge Roll (U/D) */
    uint8_t dir_press = (uint8_t)(press & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT));
    uint8_t dbl_tap = 0u;
    if (dir_press) {
        if (dir_press == p->tap_dir && p->tap_timer > 0u) {
            dbl_tap = dir_press;
            p->tap_timer = 0u;
        } else {
            p->tap_dir = dir_press;
            p->tap_timer = 9u;
        }
    }

    /* State Machine */
    if (p->state == PST_HURT || p->state == PST_DOWN) {
        p->x += p->vx;
        p->vx = (int16_t)(p->vx - (p->vx >> 2));
        if (p->st_timer > 0u) p->st_timer--;
        else p->state = PST_IDLE;
    } else if (p->state == PST_ROLL) {
        p->y += p->roll_dir ? 28 : -28;
        p->anim_tick++;
        if (p->st_timer > 0u) p->st_timer--;
        else p->state = PST_IDLE;
    } else if (p->state == PST_ATK1 || p->state == PST_ATK2 || p->state == PST_ATK3 ||
               p->state == PST_BLITZ || p->state == PST_SPECIAL || p->state == PST_THROW) {
        if (p->state == PST_BLITZ) {
            p->x += p->facing_left ? -30 : 30;
        }
        /* Queue next combo hit on B press! */
        if ((press & BTN_B) && (p->state == PST_ATK1 || p->state == PST_ATK2)) {
            p->combo_queued = 1u;
        }
        /* Active hit frame */
        if (!p->hit_done && p->st_timer <= 6u) {
            p->hit_done = 1u;
            int16_t dmg = hs.pwr;
            int16_t rx = 24;
            uint8_t kd = 0u, rad = 0u, sfx = SFX_PUNCH_HIT;
            if (p->weapon == WEP_KNIFE) { dmg += 8; rx = 24; sfx = SFX_WEAPON_HIT; }
            else if (p->weapon == WEP_PIPE) { dmg += 12; rx = 32; kd = 1u; sfx = SFX_WEAPON_HIT; }

            if (p->state == PST_ATK2) { dmg += 3; }
            else if (p->state == PST_ATK3) { dmg += 9; kd = 1u; sfx = SFX_HEAVY_SMASH; }
            else if (p->state == PST_BLITZ) {
                dmg += (int16_t)(10 + p->stars * 5u);
                rx = 28; kd = 1u; sfx = SFX_HEAVY_SMASH;
            } else if (p->state == PST_SPECIAL) {
                dmg += 14; rx = 32; kd = 1u; rad = 1u; sfx = SFX_HEAVY_SMASH;
            }
            if (p->state != PST_THROW) {
                uint8_t hit = player_check_hits(p, rx, 11, dmg, kd, rad, sfx);
                if (hit && p->weapon != WEP_NONE && p->state <= PST_ATK3) {
                    if (p->wep_dur > 1u) p->wep_dur--;
                    else p->weapon = WEP_NONE;
                }
            }
        }
        if (p->st_timer > 0u) {
            p->st_timer--;
        } else {
            if (p->combo_queued && p->state == PST_ATK1) {
                p->state = PST_ATK2; p->st_timer = 9u; p->combo_queued = 0u; p->hit_done = 0u;
                cp_sfx_play(SFX_WHOOSH, 180u);
            } else if (p->combo_queued && p->state == PST_ATK2) {
                p->state = PST_ATK3; p->st_timer = 13u; p->combo_queued = 0u; p->hit_done = 0u;
                cp_sfx_play(SFX_VOICE_YELL, 205u);
            } else {
                p->state = PST_IDLE;
            }
        }
    } else if (p->state == PST_GRAB) {
        if (p->grab_idx < 0 || g_en[p->grab_idx].active == EN_NONE) {
            p->grab_idx = -1;
            p->state = PST_IDLE;
        } else {
            Enemy *ge = &g_en[p->grab_idx];
            ge->state = EST_GRABBED;
            ge->x = p->x + (p->facing_left ? -(14 << 4) : (14 << 4));
            ge->y = p->y;
            if (p->st_timer > 0u) p->st_timer--;
            else { ge->state = EST_IDLE; p->grab_idx = -1; p->state = PST_IDLE; }

            if (press & BTN_A) {
                /* Vault behind grabbed enemy! */
                p->x = ge->x + (p->facing_left ? -(14 << 4) : (14 << 4));
                p->facing_left ^= 1u;
                p->z = 12 << 4; p->vz = 14;
                p->st_timer = 32u;
                cp_sfx_play(SFX_WHOOSH, 195u);
            } else if (press & BTN_B) {
                uint8_t want_throw = ((held & BTN_LEFT) || (held & BTN_RIGHT) || p->grab_hits >= 2u);
                if (want_throw) {
                    /* Overhead / Back Throw -> enemy flies across screen bowling down others! */
                    uint8_t throw_left = (held & BTN_LEFT) ? 1u : (held & BTN_RIGHT) ? 0u : (uint8_t)(p->facing_left ^ 1u);
                    ge->state = EST_THROWN;
                    ge->st_timer = 22u;
                    ge->vx = throw_left ? -46 : 46;
                    ge->vz = 40;
                    ge->thrown_by = idx;
                    ge->hp -= (int16_t)(hs.pwr + 12);
                    if (ge->hp < 1) ge->hp = 1; /* lands and dies on impact! */
                    p->grab_idx = -1;
                    p->state = PST_THROW;
                    p->st_timer = 12u;
                    p->hit_done = 1u;
                    cp_sfx_play(SFX_VOICE_YELL, 230u);
                } else {
                    /* Knee Strike! */
                    p->grab_hits++;
                    p->st_timer = 28u;
                    damage_enemy((uint8_t)p->grab_idx, p, (int16_t)(hs.pwr + 2), 0u, 0, SFX_PUNCH_HIT);
                    if (g_en[p->grab_idx].state != EST_DYING) g_en[p->grab_idx].state = EST_GRABBED;
                }
            }
        }
    } else if (p->state == PST_JUMP || p->state == PST_JUMPKICK) {
        p->x += p->vx;
        p->y += p->vy;
        if (p->state == PST_JUMP && (press & BTN_B)) {
            p->state = PST_JUMPKICK;
            p->hit_done = 0u;
            cp_sfx_play(SFX_WHOOSH, 195u);
        }
        if (p->state == PST_JUMPKICK && !p->hit_done && p->z < (22 << 4)) {
            if (player_check_hits(p, 24, 11, (int16_t)(hs.pwr + 6), 1u, 0u, SFX_HEAVY_SMASH)) {
                p->hit_done = 1u;
            }
        }
    } else {
        /* IDLE / WALK / DASH */
        /* 1. Special Attack (Y button) */
        if (press & BTN_Y) {
            uint8_t fwd = ((held & BTN_LEFT) || (held & BTN_RIGHT)) ? 1u : 0u;
            if (p->special_ok >= 60u) {
                p->special_ok = 0u; /* FREE SoR3 OK Special! */
            } else if (p->hp > 14u) {
                p->hp -= 12u;
            } else {
                p->hp = 2u;
            }
            g_hud_dirty = 1u;
            p->state = fwd ? PST_BLITZ : PST_SPECIAL;
            p->st_timer = fwd ? 14u : 16u;
            p->hit_done = 0u;
            p->invuln = 14u;
            cp_sfx_play(SFX_VOICE_YELL, 240u);
        }
        /* 2. Back Attack shortcut (X or L) */
        else if (press & (BTN_X | BTN_L)) {
            p->facing_left ^= 1u;
            p->state = PST_ATK3;
            p->st_timer = 12u;
            p->hit_done = 0u;
            cp_sfx_play(SFX_WHOOSH, 200u);
        }
        /* 3. Blitz shortcut (R button) */
        else if (press & BTN_R) {
            p->state = PST_BLITZ;
            p->st_timer = 14u;
            p->hit_done = 0u;
            cp_sfx_play(SFX_VOICE_YELL, 220u);
        }
        /* 4. Jump (A button) */
        else if (press & BTN_A) {
            p->state = PST_JUMP;
            p->vz = (int16_t)hs.jmp_v;
            p->vx = (held & BTN_LEFT) ? -(int16_t)hs.spd_x : (held & BTN_RIGHT) ? (int16_t)hs.spd_x : 0;
            p->vy = (held & BTN_UP) ? -(int16_t)(hs.spd_y >> 1) : (held & BTN_DOWN) ? (int16_t)(hs.spd_y >> 1) : 0;
            cp_sfx_play(SFX_WHOOSH, 175u);
        }
        /* 5. Attack / Pickup / Running Blitz (B button) */
        else if (press & BTN_B) {
            /* Check pickup under feet first! */
            uint8_t picked = 0u;
            int16_t px = p->x >> 4, py = p->y >> 4;
            for (uint8_t i = 0; i < MAX_OBJS; i++) {
                WorldObj *o = &g_obj[i];
                if (o->type < OBJ_KNIFE || o->type > OBJ_MONEY) continue;
                if (iabs16((o->x >> 4) - px) <= 16 && iabs16((o->y >> 4) - py) <= 10) {
                    if (o->type == OBJ_APPLE) {
                        p->hp = (uint8_t)((p->hp + 35u > p->max_hp) ? p->max_hp : p->hp + 35u);
                    } else if (o->type == OBJ_CHICKEN) {
                        p->hp = p->max_hp;
                    } else if (o->type == OBJ_MONEY) {
                        add_score(p, 1000u);
                    } else if (o->type == OBJ_KNIFE) {
                        p->weapon = WEP_KNIFE; p->wep_dur = 6u;
                    } else if (o->type == OBJ_PIPE) {
                        p->weapon = WEP_PIPE; p->wep_dur = 8u;
                    }
                    o->type = OBJ_NONE;
                    cp_sfx_play(SFX_PICKUP_OK, 230u);
                    g_hud_dirty = 1u;
                    picked = 1u;
                    break;
                }
            }
            if (!picked) {
                if (p->state == PST_DASH) {
                    p->state = PST_BLITZ;
                    p->st_timer = 14u;
                    p->hit_done = 0u;
                    cp_sfx_play(SFX_VOICE_YELL, 225u);
                } else {
                    p->state = PST_ATK1;
                    p->st_timer = 8u;
                    p->combo_queued = 0u;
                    p->hit_done = 0u;
                    cp_sfx_play(SFX_WHOOSH, 180u);
                }
            }
        }
        /* 6. Vertical Dodge Roll (double-tap UP/DOWN) */
        else if (dbl_tap & (BTN_UP | BTN_DOWN)) {
            p->state = PST_ROLL;
            p->roll_dir = (dbl_tap & BTN_DOWN) ? 1u : 0u;
            p->st_timer = 10u;
            p->invuln = 12u;
            cp_sfx_play(SFX_WHOOSH, 190u);
        }
        /* 7. Dash / Walk / Idle */
        else {
            if (dbl_tap & (BTN_LEFT | BTN_RIGHT)) {
                p->state = PST_DASH;
                p->facing_left = (dbl_tap & BTN_LEFT) ? 1u : 0u;
            }
            int16_t mx = 0, my = 0;
            uint8_t is_dash = (p->state == PST_DASH);
            int16_t sx = is_dash ? (int16_t)(hs.spd_x + (hs.spd_x >> 1)) : (int16_t)hs.spd_x;
            if (held & BTN_LEFT)       { mx = -sx; p->facing_left = 1u; }
            else if (held & BTN_RIGHT) { mx =  sx; p->facing_left = 0u; }
            else if (is_dash)          { p->state = PST_IDLE; }
            if (held & BTN_UP)         my = -(int16_t)hs.spd_y;
            else if (held & BTN_DOWN)  my =  (int16_t)hs.spd_y;

            p->x += mx;
            p->y += my;
            if (mx || my) {
                if (p->state != PST_DASH) p->state = PST_WALK;
                p->anim_tick++;
                /* Close-range Grab check when walking into an enemy! */
                if (p->state == PST_WALK && p->weapon == WEP_NONE) {
                    int16_t px = p->x >> 4, py = p->y >> 4;
                    for (uint8_t ei = 0; ei < MAX_ENEMIES; ei++) {
                        Enemy *e = &g_en[ei];
                        if (e->active == EN_NONE || e->active == EN_SHIVA) continue;
                        if (e->state != EST_IDLE && e->state != EST_WALK) continue;
                        if (iabs16((e->x >> 4) - px) <= 10 && iabs16((e->y >> 4) - py) <= 6) {
                            p->state = PST_GRAB;
                            p->grab_idx = (int8_t)ei;
                            p->grab_hits = 0u;
                            p->st_timer = 45u;
                            e->state = EST_GRABBED;
                            break;
                        }
                    }
                }
            } else {
                p->state = PST_IDLE;
            }
        }
    }

    /* Clamp player to active camera screen + 2.5D walkable street lane */
    int16_t min_x = (int16_t)((g_cam_x + 12) << 4);
    int16_t max_x = (int16_t)((g_cam_x + (int16_t)FB_W - 12) << 4);
    if (p->x < min_x) p->x = min_x;
    if (p->x > max_x) p->x = max_x;
    if (p->y < (PLAY_Y_MIN << 4)) p->y = (PLAY_Y_MIN << 4);
    if (p->y > (PLAY_Y_MAX << 4)) p->y = (PLAY_Y_MAX << 4);
}

/* ---- Enemy & Boss Shiva AI ---- */
static void update_enemies(void) {
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_en[i];
        if (e->active == EN_NONE) continue;

        /* Gravity */
        if (e->z > 0 || e->vz != 0) {
            e->z += e->vz;
            e->vz -= 6;
            if (e->z <= 0) {
                e->z = 0; e->vz = 0;
                if (e->state == EST_THROWN) {
                    /* Thrown enemy hits the ground! */
                    g_shake = 5u;
                    cp_sfx_play(SFX_HEAVY_SMASH, 225u);
                    if (e->hp <= 2) {
                        e->hp = 0;
                        e->state = EST_DYING;
                        e->st_timer = 20u;
                        add_score(&g_pl[e->thrown_by & 1u], 250u);
                    } else {
                        e->state = EST_DOWN;
                        e->st_timer = 22u;
                    }
                    e->vx = 0;
                } else if (e->state == EST_BACKFLIP) {
                    e->state = EST_IDLE;
                    e->vx = 0;
                }
            }
        }

        if (e->state == EST_GRABBED) {
            continue;
        } else if (e->state == EST_THROWN) {
            e->x += e->vx;
            /* Bowling collision against other enemies! */
            int16_t ex = e->x >> 4, ey = e->y >> 4;
            for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
                if (j == i || g_en[j].active == EN_NONE || g_en[j].state >= EST_DOWN) continue;
                if (iabs16((g_en[j].x >> 4) - ex) <= 14 && iabs16((g_en[j].y >> 4) - ey) <= 10) {
                    damage_enemy(j, &g_pl[e->thrown_by & 1u], 14, 1u, e->vx, SFX_HEAVY_SMASH);
                }
            }
        } else if (e->state == EST_DYING) {
            e->x += e->vx;
            e->vx = (int16_t)(e->vx - (e->vx >> 2));
            if (e->st_timer > 0u) e->st_timer--;
            else e->active = EN_NONE;
        } else if (e->state == EST_HURT || e->state == EST_DOWN || e->state == EST_BACKFLIP) {
            e->x += e->vx;
            e->vx = (int16_t)(e->vx - (e->vx >> 2));
            if (e->st_timer > 0u) e->st_timer--;
            else { e->state = EST_IDLE; e->ai_timer = 14u; }
        } else if (e->state == EST_ATK || e->state == EST_SPEC) {
            if (e->state == EST_SPEC) {
                /* Signal slide kick OR Shiva Final Crash forward lunge! */
                int16_t dash_v = (e->active == EN_SHIVA) ? 34 : 26;
                e->x += e->facing_left ? -dash_v : dash_v;
            }
            if (!e->hit_done && e->st_timer <= 6u) {
                e->hit_done = 1u;
                int16_t ex = e->x >> 4, ey = e->y >> 4;
                int16_t dmg = (e->active == EN_SHIVA) ? 16 : (e->active == EN_SIGNAL ? 11 : 9);
                uint8_t kd = (e->state == EST_SPEC || e->active == EN_SHIVA) ? 1u : 0u;
                for (uint8_t pi = 0; pi < 2u; pi++) {
                    Player *tp = &g_pl[pi];
                    if (!tp->active) continue;
                    int16_t dx = (tp->x >> 4) - ex;
                    int16_t dy = (tp->y >> 4) - ey;
                    if (iabs16(dy) <= 10 &&
                        (e->facing_left ? (dx <= 4 && dx >= -24) : (dx >= -4 && dx <= 24))) {
                        damage_player(tp, dmg, kd, e->facing_left ? -26 : 26);
                    }
                }
            }
            if (e->st_timer > 0u) e->st_timer--;
            else { e->state = EST_IDLE; e->ai_timer = (e->active == EN_SHIVA) ? 18u : 26u; }
        } else {
            /* Pick closest active player */
            Player *tgt = NULL;
            int16_t best_d = 30000;
            for (uint8_t pi = 0; pi < 2u; pi++) {
                if (!g_pl[pi].active) continue;
                int16_t d = iabs16((g_pl[pi].x >> 4) - (e->x >> 4)) + iabs16((g_pl[pi].y >> 4) - (e->y >> 4));
                if (d < best_d) { best_d = d; tgt = &g_pl[pi]; }
            }
            if (!tgt) continue;

            int16_t dx = (tgt->x >> 4) - (e->x >> 4);
            int16_t dy = (tgt->y >> 4) - (e->y >> 4);
            e->facing_left = (dx < 0) ? 1u : 0u;

            if (e->ai_timer > 0u) e->ai_timer--;
            int16_t want_dx = (dx < 0) ? -18 : 18;
            int16_t ex_err = dx - want_dx;

            /* Attack trigger when aligned! */
            if (e->ai_timer == 0u && iabs16(dy) <= 8 && iabs16(dx) <= ((e->active == EN_SHIVA) ? 44 : 26)) {
                if ((e->active == EN_SHIVA || e->active == EN_SIGNAL) && iabs16(dx) >= 24 && (rng_u8() & 1u)) {
                    e->state = EST_SPEC;
                    e->st_timer = 15u;
                    e->hit_done = 0u;
                    cp_sfx_play(SFX_WHOOSH, 200u);
                } else if (iabs16(dx) <= 24) {
                    e->state = EST_ATK;
                    e->st_timer = (e->active == EN_SHIVA) ? 11u : 13u;
                    e->hit_done = 0u;
                    cp_sfx_play(SFX_WHOOSH, 180u);
                } else {
                    e->ai_timer = 8u;
                }
            } else {
                int16_t spd = (e->active == EN_SHIVA) ? 24 : (e->active == EN_SIGNAL ? 20 : 15);
                if (iabs16(ex_err) > 4) e->x += (ex_err < 0) ? -spd : spd;
                if (iabs16(dy) > 3)     e->y += (dy < 0) ? -(spd >> 1) : (spd >> 1);
                e->state = EST_WALK;
                e->anim_tick++;
            }
        }

        /* Clamp enemy to stage & Y lane */
        int16_t min_ex = (int16_t)((g_cam_x - 16) << 4);
        int16_t max_ex = (int16_t)((g_cam_x + (int16_t)FB_W + 16) << 4);
        if (e->x < min_ex) e->x = min_ex;
        if (e->x > max_ex) e->x = max_ex;
        if (e->y < (PLAY_Y_MIN << 4)) e->y = (PLAY_Y_MIN << 4);
        if (e->y > (PLAY_Y_MAX << 4)) e->y = (PLAY_Y_MAX << 4);
    }
}

/* ---- Top-Level Game Tick (30.00 Hz) ---- */
void game_step(uint16_t p1_held, uint16_t p1_press,
               uint16_t p2_held, uint16_t p2_press) {
    if (g_screen == SCR_TITLE) {
        g_tick++;
        if (p1_press & (BTN_DOWN | BTN_RIGHT | BTN_SELECT)) {
            g_menu_mode = (uint8_t)((g_menu_mode + 1u) % 3u);
            cp_sfx_play(SFX_PICKUP_OK, 180u);
            g_hud_dirty = 1u;
        } else if (p1_press & (BTN_UP | BTN_LEFT)) {
            g_menu_mode = (uint8_t)((g_menu_mode + 2u) % 3u);
            cp_sfx_play(SFX_PICKUP_OK, 180u);
            g_hud_dirty = 1u;
        }
        if (p2_press & BTN_START) {
            g_menu_mode = 1u;
            g_two_player = 1u;
            g_online_coop = 0u;
            g_screen = SCR_SELECT;
            g_p1_ready = 0u;
            g_p2_ready = 0u;
            cp_sfx_play(SFX_PICKUP_OK, 220u);
            g_hud_dirty = 1u;
            return;
        }
        if (p1_press & (BTN_START | BTN_B | BTN_A)) {
            if (g_menu_mode == 2u) {
                g_two_player = 1u;
                g_online_coop = 1u;
                g_screen = SCR_NET_LOBBY;
                (void)unet_begin_match();
                cp_sfx_play(SFX_PICKUP_OK, 220u);
                g_hud_dirty = 1u;
            } else {
                g_two_player = (g_menu_mode == 1u) ? 1u : 0u;
                g_online_coop = 0u;
                g_screen = SCR_SELECT;
                g_p1_ready = 0u;
                g_p2_ready = g_two_player ? 0u : 1u;
                cp_sfx_play(SFX_PICKUP_OK, 220u);
                g_hud_dirty = 1u;
            }
        }
        return;
    }

    if (g_screen == SCR_NET_LOBBY) {
        g_tick++;
        unet_tick_lobby();
        g_hud_dirty = 1u;
        uint8_t nst = unet_state();
        if (nst == UNET_ST_PLAYING) {
            /* Matched on UzeNet Room! Seed RNG identically on both consoles -> synced Select! */
            g_rng = (uint16_t)(unet_seed() ^ (unet_seed() >> 16));
            if (g_rng == 0u) g_rng = 0x5E31u;
            g_two_player = 1u;
            g_online_coop = 1u;
            g_p1_pick = HERO_AXEL;
            g_p2_pick = HERO_BLAZE;
            g_p1_ready = 0u;
            g_p2_ready = 0u;
            g_net_prev_p1 = 0u;
            g_net_prev_p2 = 0u;
            g_screen = SCR_SELECT;
            cp_sfx_play(SFX_PICKUP_OK, 230u);
            g_hud_dirty = 1u;
            return;
        }
        if ((p1_press & BTN_SELECT) ||
            (nst == UNET_ST_ERROR && (p1_press & (BTN_START | BTN_B | BTN_A)))) {
            unet_end_match();
            cp_load_title_assets();
            g_cur_pal = 0u;
            cp_set_palette_idx(0u);
            cp_music_select(SONG_TITLE, 1u);
            game_init();
        }
        return;
    }

    /* Online 2P UzeNet lockstep gate for SCR_SELECT and SCR_PLAY */
    if (g_online_coop && (g_screen == SCR_SELECT || g_screen == SCR_PLAY)) {
        if (unet_state() == UNET_ST_ERROR) {
            cp_load_title_assets();
            g_cur_pal = 0u;
            cp_set_palette_idx(0u);
            cp_music_select(SONG_TITLE, 1u);
            g_screen = SCR_NET_LOBBY;
            g_hud_dirty = 1u;
            return;
        }
        uint16_t sp1 = 0u, sp2 = 0u;
        if (!unet_exchange_step((uint16_t)(p1_held | p1_press), &sp1, &sp2)) {
            /* Waiting for partner's lockstep frame: skip sim tick cleanly! */
            return;
        }
        p1_held  = sp1;
        p1_press = (uint16_t)(sp1 & ~g_net_prev_p1);
        g_net_prev_p1 = sp1;
        p2_held  = sp2;
        p2_press = (uint16_t)(sp2 & ~g_net_prev_p2);
        g_net_prev_p2 = sp2;

        uint32_t sf = unet_sync_frame();
        if (sf > 0UL && (sf & 63UL) == 0UL) {
            unet_queue_check(sf, game_state_hash());
        }
    }

    g_tick++;

    if (g_screen == SCR_SELECT) {
        if (!g_p1_ready) {
            if (p1_press & BTN_LEFT)  { g_p1_pick = (uint8_t)((g_p1_pick + 3u) & 3u); cp_sfx_play(SFX_WHOOSH, 180u); g_hud_dirty = 1u; }
            if (p1_press & BTN_RIGHT) { g_p1_pick = (uint8_t)((g_p1_pick + 1u) & 3u); cp_sfx_play(SFX_WHOOSH, 180u); g_hud_dirty = 1u; }
            if (p1_press & (BTN_START | BTN_B | BTN_A)) {
                g_p1_ready = 1u;
                cp_sfx_play(SFX_PICKUP_OK, 230u);
                g_hud_dirty = 1u;
            }
        }
        if (g_two_player && !g_p2_ready) {
            if (p2_press & BTN_LEFT)  { g_p2_pick = (uint8_t)((g_p2_pick + 3u) & 3u); cp_sfx_play(SFX_WHOOSH, 180u); g_hud_dirty = 1u; }
            if (p2_press & BTN_RIGHT) { g_p2_pick = (uint8_t)((g_p2_pick + 1u) & 3u); cp_sfx_play(SFX_WHOOSH, 180u); g_hud_dirty = 1u; }
            if (p2_press & (BTN_START | BTN_B | BTN_A)) {
                g_p2_ready = 1u;
                cp_sfx_play(SFX_PICKUP_OK, 230u);
                g_hud_dirty = 1u;
            }
        } else if (!g_two_player && (p2_press & BTN_START)) {
            g_two_player = 1u;
            g_p2_ready = 0u;
            cp_sfx_play(SFX_PICKUP_OK, 200u);
            g_hud_dirty = 1u;
        }
        if (g_p1_ready && g_p2_ready) {
            start_stage1();
        }
        return;
    }

    if (g_screen == SCR_STAGE_CLEAR || g_screen == SCR_GAME_OVER) {
        if (g_state_timer > 0u) g_state_timer--;
        if (g_state_timer == 0u || (p1_press & (BTN_START | BTN_B))) {
            if (g_online_coop) unet_end_match();
            cp_load_title_assets();
            g_cur_pal = 0u;
            cp_set_palette_idx(0u);
            cp_music_select(SONG_TITLE, 1u);
            game_init();
        }
        return;
    }

    /* ---- SCR_PLAY ---- */
    if (!g_online_coop && (p1_press & BTN_START)) {
        g_paused ^= 1u;
        cp_sfx_play(SFX_PICKUP_OK, 180u);
        g_hud_dirty = 1u;
    }
    if (g_paused) return;

    /* Drop-in 2P Local Co-op via P2 START! */
    if (!g_online_coop && !g_pl[1].active && (p2_press & BTN_START)) {
        g_two_player = 1u;
        init_player(1u, g_p2_pick, (int16_t)(g_cam_x + 28), 80);
        g_pl[1].invuln = 45u;
        cp_sfx_play(SFX_PICKUP_OK, 230u);
        g_hud_dirty = 1u;
    }

    /* Boss KO dramatic slow-motion */
    if (g_slowmo > 0u) {
        g_slowmo--;
        if (g_slowmo & 1u) return;
    }
    if (g_shake > 0u) g_shake--;
    if (g_hitstop > 0u) { g_hitstop--; return; }

    /* Decay hit sparks */
    for (uint8_t i = 0; i < MAX_SPARKS; i++) {
        if (g_sparks[i].life > 0u) g_sparks[i].life--;
    }

    /* Stage countdown timer (30 ticks = 1 sec) */
    if (++g_sec_ticks >= 30u) {
        g_sec_ticks = 0u;
        if (g_stage_timer > 0u) { g_stage_timer--; g_hud_dirty = 1u; }
    }

    update_player(0u, p1_held, p1_press);
    if (g_pl[1].active) update_player(1u, p2_held, p2_press);
    update_enemies();
    update_waves_and_camera();

    /* Game Over check */
    if (!g_pl[0].active && !g_pl[1].active) {
        g_screen = SCR_GAME_OVER;
        g_state_timer = 150u;
        g_hud_dirty = 1u;
    }
}

/* ---- Sync HUD / Menu Strings into SLOT_HUD_TEXT ---- */
static void put_u16_dec(char *dst, uint16_t v, uint8_t digits) {
    for (uint8_t i = digits; i > 0u; i--) {
        dst[i - 1u] = (char)('0' + (v % 10u));
        v /= 10u;
    }
}

void game_sync_hud_text(void) {
    if (g_screen == SCR_PLAY) {
        uint16_t sig = (uint16_t)g_pl[0].hp ^ ((uint16_t)g_pl[0].special_ok << 3)
                     ^ ((uint16_t)g_pl[1].hp << 5) ^ ((uint16_t)g_pl[1].special_ok << 8)
                     ^ (uint16_t)g_last_en_hp ^ ((uint16_t)g_stage_timer << 4)
                     ^ ((uint16_t)g_paused << 15);
        if (sig != g_prev_hud_sig) {
            g_prev_hud_sig = sig;
            cp_mark_hud_dirty();
        }
    }
    if (!g_hud_dirty) return;
    g_hud_dirty = 0u;

    char row[32];
    if (g_screen == SCR_TITLE) {
        memset(row, ' ', 32);
        memcpy_P(row + 1, PSTR("1P SOLO"), 7);
        if (g_menu_mode == 0u) row[0] = '>';
        cp_update_hud_slot(0u, row);

        memset(row, ' ', 32);
        memcpy_P(row + 1, PSTR("2P LOCAL"), 8);
        if (g_menu_mode == 1u) row[0] = '>';
        cp_update_hud_slot(1u, row);

        memset(row, ' ', 32);
        memcpy_P(row + 1, PSTR("2P UZENET"), 9);
        if (g_menu_mode == 2u) row[0] = '>';
        cp_update_hud_slot(2u, row);

        memset(row, ' ', 32);
        memcpy_P(row + 0, PSTR("B:ATK A:JMP Y:SPC X:BCK"), 23);
        cp_update_hud_slot(3u, row);
        return;
    }

    if (g_screen == SCR_NET_LOBBY) {
        memset(row, ' ', 32);
        memcpy_P(row + 0, PSTR("UZENET 2P COOP"), 14);
        cp_update_hud_slot(0u, row);

        memset(row, ' ', 32);
        const char *st = unet_status_line();
        uint8_t slen = 0u;
        while (st[slen] && slen < 22u) { row[slen] = st[slen]; slen++; }
        cp_update_hud_slot(1u, row);

        memset(row, ' ', 32);
        if (unet_state() == UNET_ST_ERROR) {
            memcpy_P(row + 0, PSTR("PRESS B TO RETURN"), 17);
        } else {
            memcpy_P(row + 0, PSTR("SELECT: CANCEL"), 14);
        }
        cp_update_hud_slot(2u, row);
        return;
    }

    if (g_screen == SCR_SELECT) {
        memset(row, ' ', 32);
        memcpy_P(row + 0, PSTR("SELECT YOUR FIGHTER"), 19);
        cp_update_hud_slot(0u, row);

        memset(row, ' ', 32);
        memcpy_P(row + 0, PSTR("AXEL BLAZE SKATE  ZAN"), 21);
        cp_update_hud_slot(1u, row);

        memset(row, ' ', 32);
        memcpy_P(row + 0, PSTR("P1:"), 3);
        memcpy_P(row + 3, k_heroes[g_p1_pick].name, 5);
        if (g_two_player) {
            memcpy_P(row + 10, PSTR("P2:"), 3);
            memcpy_P(row + 13, k_heroes[g_p2_pick].name, 5);
        } else {
            memcpy_P(row + 10, PSTR("PRESS START"), 11);
        }
        cp_update_hud_slot(2u, row);
        return;
    }

    if (g_screen == SCR_STAGE_CLEAR || g_screen == SCR_GAME_OVER) {
        memset(row, ' ', 32);
        if (g_screen == SCR_STAGE_CLEAR) {
            memcpy_P(row + 0, PSTR("STAGE 1  CLEAR!!"), 16);
        } else {
            memcpy_P(row + 3, PSTR("GAME  OVER"), 10);
        }
        cp_update_hud_slot(0u, row);

        memset(row, ' ', 32);
        memcpy_P(row + 2, PSTR("SCORE "), 6);
        put_u16_dec(row + 8, (uint16_t)(g_pl[0].score + g_pl[1].score), 5u);
        cp_update_hud_slot(1u, row);
        return;
    }

    /* SCR_PLAY HUD Row 0 (18 cols @ x=18..108): P1 | Timer | Enemy/P2 */
    memset(row, ' ', 32);
    memcpy_P(row + 0, k_heroes[g_pl[0].hero].name, 5);
    row[5] = (char)('0' + g_pl[0].lives);
    if (g_pl[0].stars > 0u) row[6] = '*';
    put_u16_dec(row + 8, g_stage_timer, 2u);

    if (g_pl[1].active) {
        memcpy_P(row + 12, k_heroes[g_pl[1].hero].name, 5);
        row[17] = (char)('0' + g_pl[1].lives);
    } else if (g_last_en_type != EN_NONE) {
        const char *enm = (g_last_en_type == EN_SHIVA)   ? PSTR("SHIVA  ")
                        : (g_last_en_type == EN_SIGNAL)  ? PSTR("SIGNAL ")
                        : (g_last_en_type == EN_DONOVAN) ? PSTR("DONOVAN")
                                                         : PSTR("GALSIA ");
        memcpy_P(row + 11, enm, 7);
    } else {
        memcpy_P(row + 11, PSTR("SC"), 2);
        put_u16_dec(row + 13, g_pl[0].score, 5u);
    }
    cp_update_hud_slot(0u, row);

    /* Row 1: PAUSE / GO! banner */
    memset(row, ' ', 32);
    if (g_paused) memcpy_P(row + 0, PSTR("PAUSED"), 6);
    else memcpy_P(row + 0, PSTR("GO!>>"), 5);
    cp_update_hud_slot(1u, row);
}

/* ---- Display List Emission Helpers ---- */
static uint16_t emit_rect(uint8_t *b, uint16_t p, int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    b[p+0] = FB_OP_RECT; b[p+1] = col;
    b[p+2] = (uint8_t)(x & 0xFF); b[p+3] = (uint8_t)(x >> 8);
    b[p+4] = (uint8_t)(y & 0xFF); b[p+5] = (uint8_t)(y >> 8);
    b[p+6] = (uint8_t)(w & 0xFF); b[p+7] = (uint8_t)(w >> 8);
    b[p+8] = (uint8_t)(h & 0xFF); b[p+9] = (uint8_t)(h >> 8);
    return (uint16_t)(p + 10u);
}

static uint16_t emit_spr(uint8_t *b, uint16_t p, uint8_t slot, uint8_t flags,
                         int16_t dx, int16_t dy, uint16_t w, uint16_t h,
                         uint16_t off, uint16_t stride) {
    b[p+0]  = FB_OP_SPRITE;
    b[p+1]  = slot;
    b[p+2]  = flags;
    b[p+3]  = 0u;
    b[p+4]  = (uint8_t)(dx & 0xFF); b[p+5]  = (uint8_t)(dx >> 8);
    b[p+6]  = (uint8_t)(dy & 0xFF); b[p+7]  = (uint8_t)(dy >> 8);
    b[p+8]  = (uint8_t)(w & 0xFF);  b[p+9]  = (uint8_t)(w >> 8);
    b[p+10] = (uint8_t)(h & 0xFF);  b[p+11] = (uint8_t)(h >> 8);
    b[p+12] = (uint8_t)(off & 0xFF); b[p+13] = (uint8_t)(off >> 8);
    b[p+14] = (uint8_t)(stride & 0xFF); b[p+15] = (uint8_t)(stride >> 8);
    return (uint16_t)(p + 16u);
}

static uint16_t emit_tm4(uint8_t *b, uint16_t p, uint8_t flags, uint16_t map_off,
                         uint16_t mw, uint16_t mh, int16_t sx, int16_t sy, uint8_t dy, uint8_t vh) {
    b[p+0]  = FB_OP_TILEMAP_4BPP;
    b[p+1]  = SLOT_MAPS;
    b[p+2]  = SLOT_TILES;
    b[p+3]  = flags;
    b[p+4]  = (uint8_t)(map_off & 0xFF); b[p+5]  = (uint8_t)(map_off >> 8);
    b[p+6]  = 0u; b[p+7] = 0u;
    b[p+8]  = (uint8_t)(mw & 0xFF); b[p+9]  = (uint8_t)(mw >> 8);
    b[p+10] = (uint8_t)(mh & 0xFF); b[p+11] = (uint8_t)(mh >> 8);
    b[p+12] = (uint8_t)(sx & 0xFF); b[p+13] = (uint8_t)(sx >> 8);
    b[p+14] = (uint8_t)(sy & 0xFF); b[p+15] = (uint8_t)(sy >> 8);
    b[p+16] = dy;
    b[p+17] = vh;
    return (uint16_t)(p + 18u);
}

static uint16_t emit_text(uint8_t *b, uint16_t p, uint8_t row_idx, uint8_t cols,
                          int16_t x, int16_t y, uint8_t fg, uint8_t bg, uint8_t opaque) {
    /* coproc_fb_op_text_grid_t (20 bytes) */
    uint16_t toff = (uint16_t)(row_idx & 3u) * 32u;
    b[p+0]  = FB_OP_TEXT_GRID;
    b[p+1]  = SLOT_HUD_TEXT;
    b[p+2]  = (uint8_t)(toff & 0xFF);
    b[p+3]  = (uint8_t)(toff >> 8);
    b[p+4]  = SLOT_FONT;
    b[p+5]  = cols;
    b[p+6]  = 1u;   /* rows */
    b[p+7]  = 5u;   /* cell_w */
    b[p+8]  = 7u;   /* cell_h */
    b[p+9]  = 4u;   /* glyph_w */
    b[p+10] = 6u;   /* glyph_h */
    b[p+11] = 32u;  /* first_char = ' ' */
    b[p+12] = 6u;   /* glyph_bytes */
    b[p+13] = fg;
    b[p+14] = bg;
    b[p+15] = opaque ? 0x01u : 0x00u; /* bit0 = COPROC_TGRID_OPAQUE */
    b[p+16] = (uint8_t)(x & 0xFF);
    b[p+17] = (uint8_t)(x >> 8);
    b[p+18] = (uint8_t)(y & 0xFF);
    b[p+19] = (uint8_t)(y >> 8);
    return (uint16_t)(p + 20u);
}

static uint8_t player_frame_idx(const Player *p) {
    switch (p->state) {
        case PST_WALK:     return (p->anim_tick & 4u) ? HF_WALK1 : HF_WALK2;
        case PST_DASH:     return HF_DASH;
        case PST_ATK1:     return HF_JAB;
        case PST_ATK2:     return HF_CROSS;
        case PST_ATK3:     return HF_FINISH;
        case PST_BLITZ:    return HF_BLITZ;
        case PST_SPECIAL:  return HF_SPECIAL;
        case PST_JUMP:     return HF_JUMP;
        case PST_JUMPKICK: return HF_JUMPKICK;
        case PST_ROLL:     return HF_ROLL;
        case PST_GRAB:
        case PST_THROW:    return HF_GRAB;
        case PST_HURT:
        case PST_DOWN:     return HF_HURT;
        default:           return HF_IDLE;
    }
}

static uint8_t enemy_frame_idx(const Enemy *e) {
    if (g_boss_loaded) {
        /* Boss pack: 0..10 = Shiva, 11..15 = Galsia */
        if (e->active == EN_SHIVA) {
            switch (e->state) {
                case EST_WALK:     return (e->anim_tick & 4u) ? 1u : 2u;
                case EST_ATK:      return (e->st_timer > 5u) ? 4u : 5u;
                case EST_SPEC:     return (e->st_timer > 7u) ? 6u : 8u;
                case EST_BACKFLIP: return 7u;
                case EST_HURT:     return 9u;
                case EST_DOWN:
                case EST_DYING:    return 10u;
                default:           return 0u;
            }
        } else {
            uint8_t base = 11u;
            if (e->state == EST_DOWN || e->state == EST_DYING || e->state == EST_THROWN) return (uint8_t)(base + 4u);
            if (e->state == EST_HURT || e->state == EST_GRABBED) return (uint8_t)(base + 3u);
            if (e->state == EST_ATK) return (uint8_t)(base + 2u);
            if (e->state == EST_WALK && (e->anim_tick & 4u)) return (uint8_t)(base + 1u);
            return base;
        }
    } else {
        /* Stage 1 pack: 0..4=Galsia, 5..9=Donovan, 10..15=Signal */
        uint8_t base = (e->active == EN_SIGNAL) ? 10u : (e->active == EN_DONOVAN) ? 5u : 0u;
        if (e->active == EN_SIGNAL) {
            if (e->state == EST_DOWN || e->state == EST_DYING || e->state == EST_THROWN) return 15u;
            if (e->state == EST_HURT || e->state == EST_GRABBED) return 14u;
            if (e->state == EST_SPEC) return 13u;
            if (e->state == EST_ATK)  return 12u;
            if (e->state == EST_WALK && (e->anim_tick & 4u)) return 11u;
            return 10u;
        }
        if (e->state == EST_DOWN || e->state == EST_DYING || e->state == EST_THROWN) return (uint8_t)(base + 4u);
        if (e->state == EST_HURT || e->state == EST_GRABBED) return (uint8_t)(base + 3u);
        if (e->state == EST_ATK || e->state == EST_SPEC) return (uint8_t)(base + 2u);
        if (e->state == EST_WALK && (e->anim_tick & 4u)) return (uint8_t)(base + 1u);
        return base;
    }
}

/* ---- Build Complete Frame Display List for ESP8266 Coprocessor ---- */
typedef struct {
    int16_t y;
    uint8_t kind; /* 0=P1, 1=P2, 2=Enemy, 3=Obj */
    uint8_t idx;
} DrawItem;

uint16_t game_build_draw_list(uint8_t *buf, uint16_t cap) {
    uint16_t p = 0;

    if (g_screen == SCR_TITLE) {
        /* Dramatic scrolling night docks background + Streets of Rage 3 Logo + Axel & Blaze! */
        p = emit_rect(buf, p, 0, 0, FB_W, FB_H, COL_NAVY);
        p = emit_tm4(buf, p, TM4_WRAP_X | TM4_TILE0_SKIP, 0u, BG_MAP_W, BG_MAP_H,
                     (int16_t)((g_tick >> 1) & 255u), 0, 16u, 32u);
        p = emit_tm4(buf, p, TM4_TRANSPARENT | TM4_TILE0_SKIP, FG_MAP_OFF, FG_MAP_W, FG_MAP_H,
                     (int16_t)(384 + ((g_tick >> 1) & 127u)), 0, 16u, 80u);
        /* Center menu panel framed cleanly between Axel (left) and Blaze (right) */
        p = emit_rect(buf, p, 28, 46, 72, 34, COL_BLACK);
        p = emit_rect(buf, p, 29, 47, 70, 1, COL_RED);
        p = emit_rect(buf, p, 29, 78, 70, 1, COL_RED);
        /* Full-width dark control legend strip cleanly inside bottom edge */
        p = emit_rect(buf, p, 0, 84, FB_W, 12, COL_BLACK);
        /* Title Logo (112x32 centered at x=8 in 128px frame!) */
        p = emit_spr(buf, p, SLOT_TITLE_LOGO, SPR_TRANSP_4BPP, 8, 8, TITLE_W, TITLE_H, 0u, TITLE_STRIDE);
        /* Axel left & Blaze right standing cleanly outside the menu box */
        p = emit_spr(buf, p, SLOT_TITLE_AXEL, SPR_TRANSP_4BPP, 0, 48, SPR_W, SPR_H, 0u, SPR_STRIDE);
        p = emit_spr(buf, p, SLOT_TITLE_BLAZ, (uint8_t)(SPR_TRANSP_4BPP | SPR_FLIP_X), 100, 48, SPR_W, SPR_H, 0u, SPR_STRIDE);
        p = emit_text(buf, p, 0u, 11u, 36, 51, (g_menu_mode == 0u) ? COL_YELLOW : COL_WHITE, COL_BLACK, 0u);
        p = emit_text(buf, p, 1u, 11u, 36, 60, (g_menu_mode == 1u) ? COL_YELLOW : COL_WHITE, COL_BLACK, 0u);
        p = emit_text(buf, p, 2u, 11u, 36, 69, (g_menu_mode == 2u) ? COL_CYAN   : COL_WHITE, COL_BLACK, 0u);
        p = emit_text(buf, p, 3u, 23u, 7,  87, COL_CYAN, COL_BLACK, 0u);
        return p;
    }

    if (g_screen == SCR_NET_LOBBY) {
        p = emit_rect(buf, p, 0, 0, FB_W, FB_H, COL_NAVY);
        p = emit_rect(buf, p, 6, 14, 116, 68, COL_BLACK);
        p = emit_rect(buf, p, 7, 15, 114, 2, COL_CYAN);
        p = emit_rect(buf, p, 7, 79, 114, 2, COL_RED);
        p = emit_text(buf, p, 0u, 14u, 29, 24, COL_YELLOW, COL_BLACK, 0u);
        p = emit_text(buf, p, 1u, 21u, 12, 44, (unet_state() == UNET_ST_ERROR) ? COL_RED : COL_CYAN, COL_BLACK, 0u);
        p = emit_text(buf, p, 2u, 17u, 22, 64, COL_WHITE, COL_BLACK, 0u);
        return p;
    }

    if (g_screen == SCR_SELECT) {
        p = emit_rect(buf, p, 0, 0, FB_W, FB_H, COL_NAVY);
        p = emit_rect(buf, p, 4, 4, 120, 12, COL_BLACK);
        p = emit_text(buf, p, 0u, 19u, 17, 7, COL_YELLOW, COL_BLACK, 0u);

        /* 4 Authentic 16x16 Hero Portraits with P1 (Yellow) & P2 (Cyan) highlight frames! */
        for (uint8_t h = 0; h < 4u; h++) {
            int16_t bx = (int16_t)(11 + h * 30);
            uint8_t border = COL_DARKG;
            if (h == g_p1_pick) border = g_p1_ready ? COL_GREEN : COL_YELLOW;
            else if (g_two_player && h == g_p2_pick) border = g_p2_ready ? COL_GREEN : COL_CYAN;
            p = emit_rect(buf, p, (int16_t)(bx - 2), 24, 20, 20, border);
            p = emit_spr(buf, p, SLOT_PROPS, 0x04u, bx, 26, PROP_W, PROP_H,
                         (uint16_t)h * PROP_FRAME_BYTES, PROP_STRIDE);
            HeroSpec hs;
            memcpy_P(&hs, &k_heroes[h], sizeof(hs));
            p = emit_rect(buf, p, bx, 48, (uint16_t)(hs.pwr + 2u), 3, COL_RED);
            p = emit_rect(buf, p, bx, 53, (uint16_t)(hs.spd_x >> 1), 3, COL_CYAN);
        }
        p = emit_text(buf, p, 1u, 21u, 11, 62, COL_WHITE, COL_BLACK, 0u);
        p = emit_rect(buf, p, 4, 74, 120, 16, COL_BLACK);
        p = emit_text(buf, p, 2u, 21u, 10, 79, COL_YELLOW, COL_BLACK, 0u);
        return p;
    }

    if (g_screen == SCR_STAGE_CLEAR || g_screen == SCR_GAME_OVER) {
        p = emit_rect(buf, p, 0, 0, FB_W, FB_H, COL_BLACK);
        p = emit_rect(buf, p, 8, 24, 112, 46, COL_NAVY);
        p = emit_rect(buf, p, 10, 26, 108, 42, COL_BLACK);
        p = emit_text(buf, p, 0u, 16u, 24, 34, (g_screen == SCR_STAGE_CLEAR) ? COL_YELLOW : COL_RED, COL_BLACK, 0u);
        p = emit_text(buf, p, 1u, 14u, 28, 50, COL_WHITE, COL_BLACK, 0u);
        return p;
    }

    /* ---- SCR_PLAY: 1) Sky/Backdrop + Parallax + Stage 1 Tilemap ---- */
    int16_t shake_y = (g_shake & 1u) ? 1 : 0;
    p = emit_rect(buf, p, 0, 0, FB_W, 16, COL_BLACK); /* Top HUD background */
    p = emit_rect(buf, p, 0, 16, FB_W, 32, COL_BG);   /* Sky clear for parallax */
    p = emit_tm4(buf, p, TM4_WRAP_X | TM4_TILE0_SKIP, 0u, BG_MAP_W, BG_MAP_H,
                 (int16_t)(g_cam_x >> 2), shake_y, 16u, 32u);
    p = emit_tm4(buf, p, TM4_TRANSPARENT | TM4_TILE0_SKIP, FG_MAP_OFF, FG_MAP_W, FG_MAP_H,
                 g_cam_x, shake_y, 16u, 80u);

    /* ---- 2) Gather & Y-Depth Sort All Actors & World Props! ---- */
    DrawItem items[2 + MAX_ENEMIES + MAX_OBJS];
    uint8_t n_items = 0;

    for (uint8_t i = 0; i < 2u; i++) {
        if (g_pl[i].active) {
            items[n_items++] = (DrawItem){ (int16_t)(g_pl[i].y >> 4), i, i };
        }
    }
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        if (g_en[i].active != EN_NONE) {
            items[n_items++] = (DrawItem){ (int16_t)(g_en[i].y >> 4), 2u, i };
        }
    }
    for (uint8_t i = 0; i < MAX_OBJS; i++) {
        if (g_obj[i].type != OBJ_NONE) {
            items[n_items++] = (DrawItem){ (int16_t)(g_obj[i].y >> 4), 3u, i };
        }
    }
    /* Fast insertion sort by ground Y (back-to-front painter's order!) */
    for (uint8_t i = 1u; i < n_items; i++) {
        DrawItem key = items[i];
        int8_t j = (int8_t)(i - 1u);
        while (j >= 0 && items[j].y > key.y) {
            items[j + 1] = items[j];
            j--;
        }
        items[j + 1] = key;
    }

    /* ---- 3) Emit Y-Sorted Drop Shadows + Dynamic Flash-Cached 4bpp Sprites ---- */
    cp_spr_begin_frame();
    for (uint8_t i = 0; i < n_items && p + 32u < cap; i++) {
        uint8_t kind = items[i].kind;
        uint8_t idx = items[i].idx;
        if (kind <= 1u) {
            const Player *pl = &g_pl[idx];
            if ((pl->invuln & 2u) && pl->state != PST_ROLL) continue; /* Invuln blink */
            int16_t sx = (int16_t)((pl->x >> 4) - g_cam_x);
            int16_t sy = (int16_t)((pl->y >> 4) + shake_y);
            int16_t sz = (int16_t)(pl->z >> 4);
            /* Ground drop shadow */
            p = emit_rect(buf, p, (int16_t)(sx - 7), (int16_t)(sy - 1), 14u, 3u, COL_BLACK);
            uint8_t fl = (uint8_t)(SPR_TRANSP_4BPP | (pl->facing_left ? SPR_FLIP_X : 0u));
            uint8_t fid = player_frame_idx(pl);
            uint8_t slot = cp_get_sprite_slot(pl->hero, fid);
            p = emit_spr(buf, p, slot, fl,
                         (int16_t)(sx - (int16_t)(SPR_W / 2u)),
                         (int16_t)(sy - (int16_t)SPR_H - sz),
                         SPR_W, SPR_H, 0u, SPR_STRIDE);
            /* Draw held weapon near hand! */
            if (pl->weapon != WEP_NONE && pl->state <= PST_ATK3) {
                uint8_t wp = (pl->weapon == WEP_PIPE) ? PROP_PIPE : PROP_KNIFE;
                int16_t wx = pl->facing_left ? (int16_t)(sx - 16) : (int16_t)(sx + 2);
                p = emit_spr(buf, p, SLOT_PROPS, fl, wx, (int16_t)(sy - 24 - sz),
                             PROP_W, PROP_H, (uint16_t)wp * PROP_FRAME_BYTES, PROP_STRIDE);
            }
        } else if (kind == 2u) {
            const Enemy *e = &g_en[idx];
            if (e->state == EST_DYING && (e->st_timer & 2u)) continue; /* Classic KO flash! */
            int16_t sx = (int16_t)((e->x >> 4) - g_cam_x);
            int16_t sy = (int16_t)((e->y >> 4) + shake_y);
            int16_t sz = (int16_t)(e->z >> 4);
            if (sx < -24 || sx > (int16_t)(FB_W + 24)) continue;
            p = emit_rect(buf, p, (int16_t)(sx - 7), (int16_t)(sy - 1), 14u, 3u, COL_BLACK);
            uint8_t fl = (uint8_t)(SPR_TRANSP_4BPP | (e->facing_left ? SPR_FLIP_X : 0u));
            uint8_t fid = enemy_frame_idx(e);
            uint8_t eslot = cp_get_sprite_slot(g_boss_loaded ? SHEET_BOSS : SHEET_ENEMY, fid);
            p = emit_spr(buf, p, eslot, fl,
                         (int16_t)(sx - (int16_t)(SPR_W / 2u)),
                         (int16_t)(sy - (int16_t)SPR_H - sz),
                         SPR_W, SPR_H, 0u, SPR_STRIDE);
        } else {
            const WorldObj *o = &g_obj[idx];
            int16_t sx = (int16_t)((o->x >> 4) - g_cam_x);
            int16_t sy = (int16_t)((o->y >> 4) + shake_y);
            if (sx < -16 || sx > (int16_t)(FB_W + 16)) continue;
            uint8_t pid = (uint8_t)(PROP_BARREL + (o->type - 1u));
            p = emit_spr(buf, p, SLOT_PROPS, SPR_TRANSP_4BPP,
                         (int16_t)(sx - 8), (int16_t)(sy - 15),
                         PROP_W, PROP_H, (uint16_t)pid * PROP_FRAME_BYTES, PROP_STRIDE);
        }
    }

    /* ---- 4) Hit Sparks ---- */
    for (uint8_t i = 0; i < MAX_SPARKS && p + 18u < cap; i++) {
        if (g_sparks[i].life > 0u) {
            int16_t sx = (int16_t)(g_sparks[i].x - g_cam_x - 8);
            int16_t sy = (int16_t)(g_sparks[i].y - 8);
            p = emit_spr(buf, p, SLOT_PROPS, SPR_TRANSP_4BPP, sx, sy,
                         PROP_W, PROP_H, (uint16_t)PROP_SPARK * PROP_FRAME_BYTES, PROP_STRIDE);
        }
    }

    /* ---- 5) Authentic Streets of Rage 3 Top HUD (y = 0..15, 128px width) ---- */
    /* P1 Portrait + HP Bar + Special OK Bar */
    p = emit_spr(buf, p, SLOT_PROPS, 0x04u, 0, 0, PROP_W, PROP_H,
                 (uint16_t)g_pl[0].hero * PROP_FRAME_BYTES, PROP_STRIDE);
    p = emit_rect(buf, p, 18, 8, 36u, 4u, COL_MAROON);
    if (g_pl[0].hp > 0u) {
        uint8_t w1 = (uint8_t)(((uint16_t)g_pl[0].hp * 36u) / 100u);
        uint8_t c1 = (g_pl[0].hp > 50u) ? COL_GREEN : (g_pl[0].hp > 25u) ? COL_YELLOW : COL_RED;
        p = emit_rect(buf, p, 18, 8, w1, 4u, c1);
    }
    /* SoR3 Special OK Meter (y=13, fills to bright yellow/white when OK!) */
    p = emit_rect(buf, p, 18, 13, 30u, 2u, COL_DARKG);
    {
        uint8_t okw = (uint8_t)(g_pl[0].special_ok >> 1);
        uint8_t okc = (g_pl[0].special_ok >= 60u) ? ((g_tick & 4u) ? COL_WHITE : COL_YELLOW) : COL_CYAN;
        if (okw > 0u) p = emit_rect(buf, p, 18, 13, okw, 2u, okc);
    }

    /* Right HUD: P2 (in 2P co-op) OR Active Target Enemy / Boss Shiva! */
    if (g_pl[1].active) {
        p = emit_spr(buf, p, SLOT_PROPS, 0x04u, 112, 0, PROP_W, PROP_H,
                     (uint16_t)g_pl[1].hero * PROP_FRAME_BYTES, PROP_STRIDE);
        p = emit_rect(buf, p, 74, 8, 36u, 4u, COL_MAROON);
        if (g_pl[1].hp > 0u) {
            uint8_t w2 = (uint8_t)(((uint16_t)g_pl[1].hp * 36u) / 100u);
            uint8_t c2 = (g_pl[1].hp > 50u) ? COL_GREEN : (g_pl[1].hp > 25u) ? COL_YELLOW : COL_RED;
            p = emit_rect(buf, p, 74, 8, w2, 4u, c2);
        }
        p = emit_rect(buf, p, 80, 13, 30u, 2u, COL_DARKG);
        uint8_t ok2 = (uint8_t)(g_pl[1].special_ok >> 1);
        if (ok2 > 0u) p = emit_rect(buf, p, 80, 13, ok2, 2u, (g_pl[1].special_ok >= 60u) ? COL_YELLOW : COL_CYAN);
    } else if (g_last_en_type != EN_NONE && g_last_en_hp > 0) {
        uint8_t eport = (uint8_t)(PROP_PORT_GALSIA + (g_last_en_type - 1u));
        p = emit_spr(buf, p, SLOT_PROPS, 0x04u, 112, 0, PROP_W, PROP_H,
                     (uint16_t)eport * PROP_FRAME_BYTES, PROP_STRIDE);
        p = emit_rect(buf, p, 74, 8, 36u, 5u, COL_MAROON);
        uint8_t ew = (uint8_t)(((uint32_t)g_last_en_hp * 36UL) / (uint32_t)g_last_en_max);
        if (ew == 0u) ew = 1u;
        uint8_t ec = (g_last_en_type == EN_SHIVA) ? ((g_last_en_hp > 110) ? COL_CYAN : COL_ORANGE) : COL_YELLOW;
        p = emit_rect(buf, p, 74, 8, ew, 5u, ec);
    }

    /* HUD text row (Names, Lives, Stars, Timer) */
    p = emit_text(buf, p, 0u, 18u, 18, 1, COL_WHITE, COL_BLACK, 0u);

    /* Flashing "GO! >>" arrow or PAUSED overlay */
    if (g_paused) {
        p = emit_rect(buf, p, 44, 42, 40u, 12u, COL_BLACK);
        p = emit_text(buf, p, 1u, 6u, 50, 45, COL_YELLOW, COL_BLACK, 0u);
    } else if (g_go_flash > 0u && (g_go_flash & 8u)) {
        p = emit_rect(buf, p, 92, 22, 32u, 11u, COL_RED);
        p = emit_text(buf, p, 1u, 5u, 96, 25, COL_YELLOW, COL_RED, 0u);
    }

    return p;
}
