#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "lolo_assets.h"

// Screen & playfield layout (Mode 74, 24x26 tiles = 192x208 px, 54 VBlank scanlines!)
// Row 0: Compact 1-Row HUD | Rows 1..2: Top Wall + Exit Door
// Rows 3..24: 11x11 Playfield (cols 1..22) + 1-tile side walls (cols 0, 23)
// Row 25: Bottom 1-tile wall (or Level Select hint bar)
#define FIRSTMAPX       1
#define FIRSTMAPY       3
#define PLAYFIELD_W     11
#define PLAYFIELD_H     11
#define HALF_W          22
#define HALF_H          22

// Entity capacities (verified across all 329 rooms: max enemies = 20)
#define MAX_ENEMIES     20
#define MAX_PROJ        6
#define MAX_WARPS       8
#define MAX_BURNS       4

// Directions (matches HAL Laboratory's canonical 0=U, 1=R, 2=D, 3=L)
#define DIR_UP          0
#define DIR_RIGHT       1
#define DIR_DOWN        2
#define DIR_LEFT        3

// Enemy types
#define EN_NONE         0
#define EN_SNAKEY       1
#define EN_MEDUSA       2
#define EN_DON          3
#define EN_GOL          4
#define EN_ALMA         5
#define EN_LEEPER       6
#define EN_SKULL        7
#define EN_ROCKY        8
#define EN_MOBY         9
#define EN_EXPLODE      10

// Enemy states
#define EST_NORMAL      0
#define EST_EGG         1
#define EST_EGG_CRACK   2
#define EST_EGG_WATER   3
#define EST_EGG_SINK    4
#define EST_RESPAWN     5
#define EST_SLEEP       6
#define EST_ROLL        7
#define EST_SPAWN_BOX   8
#define EST_EGG_FLY     9

// Partner-Egg states (2P Co-op: shoot partner to ferry across water / slide on ice / block beams!)
#define PEGG_NONE       0u
#define PEGG_LAND       1u
#define PEGG_WATER      2u
#define PEGG_SINK       3u

// Projectile types
#define PROJ_NONE       0
#define PROJ_LOLO       1
#define PROJ_GOL        2
#define PROJ_MEDUSA     3

// Screen / UI state machine
#define APP_TITLE       0
#define APP_CAMPAIGN    1
#define APP_LEVELSEL    2
#define APP_SOUNDTEST   3
#define APP_PLAYING     4
#define APP_PAUSE       5
#define APP_ENDING      6
#define APP_SD_ERROR    7
#define APP_ONLINE      8

// Compact enemy struct (10 bytes * 20 = 200 bytes)
typedef struct {
    uint8_t type;       // EN_*
    uint8_t state;      // EST_*
    uint8_t x;          // pixel x relative to playfield (0..160)
    uint8_t y;          // pixel y relative to playfield (0..160)
    uint8_t dir;        // DIR_*
    uint8_t home_xy;    // (home_cell_y << 4) | home_cell_x
    uint8_t step_rem;   // remaining pixels in current 8px or 16px step
    uint8_t anim;       // animation counter / snakey frame
    uint16_t timer;     // egg/water/respawn/cooldown timer
} Enemy;

// Projectile struct (5 bytes * 6 = 30 bytes)
typedef struct {
    uint8_t type;       // PROJ_*
    uint8_t x;          // pixel x relative to playfield
    uint8_t y;          // pixel y relative to playfield
    uint8_t dir;        // DIR_*
    uint8_t owner;      // enemy index or 0xFF for Lolo
} Projectile;

// Burning bridge timer (2 bytes * 4 = 8 bytes)
typedef struct {
    uint8_t cell;       // 0..120 (0xFF = inactive)
    uint8_t timer;      // frames left (counts down every 2 frames -> ~8.5s max)
} BurnBridge;

// Active pushed Emerald Framer (smooth 8px slide animation)
typedef struct {
    uint8_t active;     // 0 or 1
    uint8_t x;          // pixel x relative to playfield
    uint8_t y;          // pixel y relative to playfield
    uint8_t dir;        // DIR_*
    uint8_t rem;        // remaining pixels (0..8)
} PushedBlock;

// Player (Lolo = P1 [0], Lala = P2 [1])
typedef struct {
    uint8_t x;          // pixel x relative to playfield (0..160)
    uint8_t y;          // pixel y relative to playfield (0..160)
    uint8_t dir;        // DIR_*
    uint8_t step_rem;   // remaining pixels in current 8px step
    uint8_t step_speed; // 0 (0.5 px/f sand) or 1 (normal)
    uint8_t anim;       // walk frame counter
    uint8_t exited;     // 0=active in room, 1=exited (always 1 for P2 on 1P rooms)
    uint8_t riding_egg; // enemy index of water egg being ridden, or 0xFF
    uint8_t prev_cell;  // last full 11x11 cell occupied (for crumbling bridges & switches)
    uint8_t dead;       // 0=alive, 1=killed, 2=drowned, 3=medusa zap in-flight, 4=shock, 5=flail, 6=dizzy, 7=popped
    uint8_t egg_state;  // PEGG_* (0=normal, 1=land egg, 2=water egg, 3=sinking egg)
    uint8_t egg_timer;  // 2-frame tick timer (land/sink) or 1-frame drift sub-timer (water)
} Player;

// Current room metadata & playfield state
typedef struct {
    uint8_t grid[121];      // 11x11 canonical terrain tiles (T_FLOOR..T_BURN_BRIDGE_Y)
    uint8_t ef_mask[61];    // 22x22 bitmask of top-left half-tiles of stationary Emerald Framers
    uint8_t warps[MAX_WARPS]; // (y<<4)|x respawn slots
    uint8_t num_warps;
    uint8_t door_pos;       // 0..10 top-wall door column, or 0xFF if stairs room
    uint8_t flags;          // FLAG_*
    uint8_t campaign;       // 0..4
    uint8_t power_type[3];  // PWR_*
    uint8_t power_hearts[3];// hearts needed to unlock
    uint8_t power_used[3];  // 0=not used, 1=used
    uint8_t floor_num;
    uint8_t room_in_floor;
    char label[8];          // NUL-terminated room label (e.g., "TRN-01", "C5-5")
    uint8_t shots;          // shared magic shots remaining (1P & 2P Co-op!)
    uint8_t hearts_left;
    uint8_t hearts_collected;
    uint8_t chest_open;     // 0=closed, 1=open, 2=captured
    uint8_t door_open;      // 0=closed, 1=open
    uint8_t water_frame;    // 0..4 (still pond sparkle)
    uint8_t water_timer;
    uint8_t flow_frame;     // 0..2 (directional water currents)
    uint8_t flow_timer;
    uint8_t lava_frame;     // 0..2
    uint8_t lava_timer;
    uint8_t num_enemies;    // actual enemy count loaded in room (<= MAX_ENEMIES)
    uint8_t room_cleared;   // 1 = level exit triggered, 2 = stairs victory
    uint8_t warp_flash_timer; // >0: flashes respawn square framer on warp holes at room start
    uint8_t started;        // 0 until player's first input (NES $64/$65: enemies freeze until first move!)
    uint8_t plates_active;  // 0=iron gates closed, 1=any pressure plate held (or gate propped open)
    uint8_t switch_state;   // 0/1 visual rocker polarity for T_SWITCH
} RoomState;

// Shared Alter Ego EEPROM block (AE_EEPROM_ID = 0x45):
//   Alter Ego uses data[0..15] (16 episodes); Lolo uses spare bytes data[16..24] ONLY,
//   preserving Alter Ego's bytes untouched on every read-modify-write!
#define AE_EEPROM_ID        0x45u
#define LOLO_EEP_OFF        16u
#define LOLO_EEP_MAGIC0     'L'
#define LOLO_EEP_MAGIC1_V1  '1'
#define LOLO_EEP_MAGIC1     '2'

typedef struct {
    uint8_t max_room[NUM_CAMPAIGNS]; // highest unlocked room per campaign (0..count; ==count => cleared!)
    uint8_t last_campaign;           // 0..4
    uint8_t last_room_rel;           // 0..count-1 within last_campaign
    uint8_t bgm_mode;                // 0=Auto per game, 1..5=fixed track, 6=Off
    uint8_t prefer_2a03;             // 0=BRR4 when coprocessor present, 1=force local 2A03
} SaveData;

// Campaign directory info loaded from ADV_LOLO.DAT sector 0
typedef struct {
    uint16_t start_room;
    uint16_t count;
} CampaignInfo;

// Direction delta tables (DIR_UP=0, DIR_RIGHT=1, DIR_DOWN=2, DIR_LEFT=3)
static const int8_t DIR_DX[4] PROGMEM = { 0,  1,  0, -1 };
static const int8_t DIR_DY[4] PROGMEM = {-1,  0,  1,  0 };

static int8_t __attribute__((noinline)) DirDx(uint8_t d) {
    return (int8_t)pgm_read_byte(&DIR_DX[d & 3u]);
}
static int8_t __attribute__((noinline)) DirDy(uint8_t d) {
    return (int8_t)pgm_read_byte(&DIR_DY[d & 3u]);
}

// Globals (defined in main.c)
extern RoomState room;
extern Player players[2];
extern Enemy enemies[MAX_ENEMIES];
extern Projectile projs[MAX_PROJ];
extern BurnBridge burns[MAX_BURNS];
extern PushedBlock pblocks[2];
extern SaveData save_data;
extern CampaignInfo camp_info[NUM_CAMPAIGNS];
extern uint16_t g_total_rooms;
extern uint16_t g_title_sector;
extern uint16_t g_ending_sector;
extern uint16_t g_brr_sector;
extern uint16_t g_brr_bytes;
extern uint32_t g_sfx_base_addr;
extern uint16_t g_dat_sectors;
extern uint8_t  g_num_songs;
extern uint16_t g_current_room;
extern uint8_t  g_app_state;
extern uint8_t  g_frame;
extern uint8_t  g_coproc_ok;
extern uint8_t  g_unlock_all;
extern uint16_t g_pad[2];
extern uint16_t g_old_pad[2];
extern uint16_t g_new_pad[2];
extern uint8_t  g_active_bgm;
extern uint8_t  g_anim_player;
extern uint8_t  g_net_active;
extern uint8_t  g_net_seat;

static inline bool IsCoopRoom(void) {
    return (room.flags & FLAG_COOP) != 0u;
}

static inline bool IsPlayerActive(uint8_t pi) {
    return players[pi].exited == 0u;
}

static inline bool AnyPlayerDead(void) {
    return (players[0].dead != 0u || players[1].dead != 0u);
}

static inline bool EfGet(uint8_t hx, uint8_t hy) {
    uint16_t bit = (uint16_t)hy * 22u + hx;
    return (room.ef_mask[bit >> 3] & (uint8_t)(1u << (bit & 7u))) != 0;
}

static inline void EfSet(uint8_t hx, uint8_t hy) {
    uint16_t bit = (uint16_t)hy * 22u + hx;
    room.ef_mask[bit >> 3] |= (uint8_t)(1u << (bit & 7u));
}

static inline void EfClear(uint8_t hx, uint8_t hy) {
    uint16_t bit = (uint16_t)hy * 22u + hx;
    room.ef_mask[bit >> 3] &= (uint8_t)~(1u << (bit & 7u));
}
