/*
 * alch_game.h - Core ARPG data structures for Alchemist's Folly:
 *               Up to 8 simultaneous players (Solo / 2..8P Co-op / 2..8P PvP),
 *               3 grounded non-magical classes, level-gated skill unlocks,
 *               rank scaling (R1..R5), cross-skill synergies, and mouse-driven UI.
 */
#ifndef ALCH_GAME_H
#define ALCH_GAME_H

#include <stdint.h>
#include "alch_config.h"
#include "alch_net.h"
#include "snes_pad.h"

/* ==================== Game Screens & Overlays ==================== */
#define SCR_TITLE       0u
#define SCR_LOBBY       1u
#define SCR_PLAY        2u
#define SCR_VICTORY     3u
#define SCR_GAMEOVER    4u

#define OVL_NONE        0u
#define OVL_AUTOMAP     1u
#define OVL_INVENTORY   2u
#define OVL_CHARACTER   3u
#define OVL_NPC_TOWN    4u
#define OVL_PAUSE       5u
#define OVL_CHAT        6u

/* ==================== Playable Grounded Classes (NO MAGIC!) ==================== */
#define CLS_ALCHEMIST   0u
#define CLS_ARTIFICER   1u
#define CLS_VANGUARD    2u

/* ==================== Zones (32x32 tiles = 256x256 px) ==================== */
#define MAP_W           32u
#define MAP_H           32u
#define ZONE_TOWN       0u
#define ZONE_BORDERLAND 1u
#define ZONE_FOUNDRY    2u
#define ZONE_STRONGHOLD 3u
#define ZONE_PVP_ARENA  4u
#define ZONE_COUNT      5u

/* ==================== Logical Per-Zone Tile Codes (0..15, 4-bit packed!) ==================== */
#define LT_FLOOR_A      0u
#define LT_FLOOR_B      1u
#define LT_ROAD         2u
#define LT_SCORCH       3u
#define LT_WALL_TOP     4u
#define LT_WALL_FACE    5u
#define LT_PILLAR       6u
#define LT_TORCH_WALL   7u
#define LT_HAZARD_WATER 8u
#define LT_CRATE        9u
#define LT_BARREL       10u
#define LT_RUBBLE       11u
#define LT_STAIRS_UP    12u
#define LT_STAIRS_DOWN  13u
#define LT_WAYSTONE     14u
#define LT_TENT_GATE    15u

/* ==================== Realistic Enemy Archetypes (ZERO SUPERNATURAL!) ==================== */
#define EN_NONE         0u
#define EN_BRIGAND      1u
#define EN_SAVAGE       2u
#define EN_CROSSBOW     3u
#define EN_BARBARIAN    4u
#define EN_PYROTECH     5u
#define EN_IRONCLAD     6u
#define EN_GIANT        7u

/* ==================== Projectile & Hazard Types ==================== */
#define PRJ_NONE        0u
#define PRJ_FIREBOMB    1u
#define PRJ_ACID_VIAL   2u
#define PRJ_ACID_POOL   3u
#define PRJ_CRYO_SHARD  4u
#define PRJ_VOLT_ARC    5u
#define PRJ_BOLT        6u
#define PRJ_STEAM_LANCE 7u
#define PRJ_TURRET      8u
#define PRJ_AXE         9u
#define PRJ_EN_BOMB     10u
#define PRJ_BOULDER     11u
#define PRJ_SLASH_ARC   12u

/* ==================== Loot & Inventory ==================== */
#define ITEM_NONE       0u
#define ITEM_GOLD       1u
#define ITEM_SALVE      2u
#define ITEM_REAGENT    3u
#define ITEM_CHEM       4u
#define ITEM_WEAPON     5u
#define ITEM_ARMOR      6u
#define ITEM_GADGET     7u

#define RAR_COMMON      0u
#define RAR_TEMPERED    1u
#define RAR_MASTERWORK  2u
#define RAR_CRUCIBLE    3u

#define INV_SLOTS       6u
#define MAX_ENEMIES     10u
#define MAX_PROJS       12u
#define MAX_LOOT        8u
#define MAX_FX          8u
#define MAX_CHESTS      5u

/* Level unlock requirements for Skills 0..3 */
#define SKILL_REQ_LVL(sk) (((sk) <= 1u) ? 1u : (((sk) == 2u) ? 2u : 4u))

/* ==================== Compact 8-Player SRAM Structs ==================== */
typedef struct {
    uint8_t type;
    uint8_t rarity;
    uint8_t power;
    uint8_t sub;
} ItemSlot;

/* Lean 38-byte combat Hero struct -> 8 players = 304 B total SRAM! */
typedef struct {
    uint8_t  active;
    uint8_t  cls;
    int16_t  x, y;
    int8_t   dir_x, dir_y;
    uint8_t  facing_left;
    uint8_t  anim;
    int16_t  hp, max_hp;
    int16_t  fuel, max_fuel;
    uint8_t  lvl;
    uint8_t  str, dex, eng, vit;
    uint8_t  skill_ranks[2]; /* Packed 4-bit ranks: [0]=sk0|(sk1<<4), [1]=sk2|(sk3<<4) */
    uint8_t  sel_skill;      /* 0..3 */
    uint8_t  salves;
    uint8_t  flasks;
    uint8_t  cd_prim;
    uint8_t  cd_skill;
    uint8_t  cd_tonic;
    uint8_t  invuln;
    uint8_t  buff_timer;
    uint8_t  slow_timer;
    uint8_t  burn_timer;
    uint8_t  pvp_wins;
    uint8_t  eq_weap_pwr;
    uint8_t  eq_arm_pwr;
    uint8_t  eq_gad_pwr;
    uint8_t  acid_melt_t;    /* PvP Vitriol armor-melt / Chemical Detonation priming! */
} Hero;

/* Local player's detailed RPG sheet (backpack, XP, Gold, Reagents, rarities) */
typedef struct {
    uint16_t xp, xp_next;
    uint16_t gold;
    uint8_t  reagents;
    uint8_t  stat_pts;
    uint8_t  skill_pts;
    uint8_t  eq_rar[3];      /* rarity for weap, arm, gad */
    ItemSlot bag[INV_SLOTS];
} LocalSheet;

typedef struct {
    uint8_t type;
    uint8_t is_boss;
    int16_t x, y;
    int16_t hp, max_hp;
    uint8_t state_t;
    uint8_t anim;
    uint8_t flags;
    uint8_t slow_t;
    uint8_t burn_t;
    uint8_t stun_t;
    uint8_t armor_melt;
} Enemy;

typedef struct {
    uint8_t type;
    uint8_t owner;           /* 0..7 = Player seat, 8 = Enemy */
    int16_t x, y;
    int8_t  vx, vy;
    uint8_t dmg;
    uint8_t ttl;
    uint8_t param;
} Projectile;

typedef struct {
    uint8_t type;
    uint8_t rarity;
    uint8_t power;
    uint8_t sub;
    int16_t x, y;
} GroundLoot;

typedef struct {
    uint8_t kind;
    uint8_t ttl;
    int16_t x, y;
    int16_t x2, y2;
    uint8_t col;
} Effect;

typedef struct {
    uint8_t tx, ty;
    uint8_t opened;
    uint8_t tier;
} Chest;

typedef struct {
    uint8_t  screen;
    uint8_t  overlay;
    uint8_t  mode;           /* MODE_SOLO / MODE_COOP_MP / MODE_PVP_MP */
    uint8_t  zone;
    uint8_t  local_seat;     /* 0..7 */
    uint8_t  num_players;    /* 1..8 */
    uint8_t  menu_cur;
    uint8_t  cls_sel;
    uint8_t  ovl_cur;
    uint8_t  npc_id;
    uint8_t  boss_alive;
    uint8_t  boss_slain_mask;
    uint8_t  pvp_round;
    uint8_t  pvp_banner_t;
    uint8_t  pvp_winner;
    uint8_t  cam_shake;
    int16_t  cam_x, cam_y;
    uint8_t  mouse_x, mouse_y;
    uint8_t  mouse_active;
    uint16_t tick;
    uint32_t rng;
    char     toast[24];
    uint8_t  toast_t;
    char     chat_in[21];
    uint8_t  chat_len;

    uint8_t  map[512];
    uint8_t  fog[32];

    Hero       hero[MAX_PLAYERS];
    LocalSheet sheet;
    Enemy      enemies[MAX_ENEMIES];
    Projectile projs[MAX_PROJS];
    GroundLoot loot[MAX_LOOT];
    Effect     fx[MAX_FX];
    Chest      chests[MAX_CHESTS];
} GameState;

extern GameState g_game;

static inline uint8_t hero_skill_rank(const Hero *h, uint8_t sk) {
    uint8_t b = h->skill_ranks[(sk >> 1) & 1u];
    return (sk & 1u) ? (b >> 4) : (b & 0x0Fu);
}

static inline void hero_set_skill_rank(Hero *h, uint8_t sk, uint8_t rk) {
    uint8_t idx = (sk >> 1) & 1u;
    if (sk & 1u) h->skill_ranks[idx] = (uint8_t)((h->skill_ranks[idx] & 0x0Fu) | ((rk & 0x0Fu) << 4));
    else         h->skill_ranks[idx] = (uint8_t)((h->skill_ranks[idx] & 0xF0u) | (rk & 0x0Fu));
}

/* World helpers (alch_world.c) */
uint16_t alch_rand(void);
uint8_t  map_get(uint8_t tx, uint8_t ty);
void     map_set(uint8_t tx, uint8_t ty, uint8_t lt);
uint8_t  map_tile_solid(uint8_t lt);
uint8_t  map_global_tile(uint8_t zone, uint8_t lt);
void     world_load_zone(uint8_t zone, uint8_t from_prev);
void     world_reveal_fog(int16_t wx, int16_t wy);
uint8_t  world_fog_seen(uint8_t tx, uint8_t ty);
void     world_break_tile(uint8_t tx, uint8_t ty, uint8_t attacker_seat);

/* Core simulation (alch_game.c) */
void     game_init(void);
void     game_start_run(uint8_t mode, uint8_t local_seat, uint8_t num_players,
                        uint8_t local_cls, uint32_t seed);
uint16_t game_build_local_net_input(const SnesPadState *pad);
void     game_tick_title(const SnesPadState *pad);
void     game_tick_lobby(const SnesPadState *pad);
void     game_tick_play(const SnesPadState *pad, const uint16_t ins[MAX_PLAYERS]);
void     game_toast_P(const char *pmsg);
#define  game_toast(s) game_toast_P(PSTR(s))
void     game_spawn_loot(int16_t x, int16_t y, uint8_t tier, uint8_t force_gear);
void     game_spawn_fx(uint8_t kind, int16_t x, int16_t y, int16_t x2, int16_t y2, uint8_t col, uint8_t ttl);

/* Renderer (alch_render.c) */
uint8_t  render_frame(void);

#endif /* ALCH_GAME_H */
