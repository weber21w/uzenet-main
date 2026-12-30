/*
 * UzeDuke - Uzebox Mode 23 wireframe Build renderer
 *
 * Pass 51 keeps the fast Pass 37/38 renderer and targets remaining Build
 * inner-loop ordering artifacts without restoring the slow BSP path. Inner
 * obstacle loops use midpoint depth rather than nearest-endpoint depth, while
 * ordinary room walls retain the existing hot path. Very-close Build door USE
 * also no longer depends on exact facing.
 * Pass 42 SRAM reductions remain.
 */
#include <avr/pgmspace.h>
#include <avr/io.h>
#include <stdint.h>
#include <stddef.h>
#include <uzebox.h>

#ifndef WITH_KEYBOARD
#define WITH_KEYBOARD 0
#endif
#if WITH_KEYBOARD
#include "keyboard.h"
#endif

#include "doom_runtime_map.h"
#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif
#if !WITH_KEYBOARD && WITH_LINK_CHAT
#undef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif
#ifndef DOOM_COMPACT_MAP
#define DOOM_COMPACT_MAP 0
#endif
#ifndef DOOM_BUILD_MAP
#define DOOM_BUILD_MAP 0
#endif
#ifndef DOOM_BUILD_RENDER_BSP
#define DOOM_BUILD_RENDER_BSP 0
#endif
#ifndef BUILD_RENDER_BSP_AVAILABLE
#define BUILD_RENDER_BSP_AVAILABLE 0
#endif
#if !DOOM_BUILD_MAP || !BUILD_RENDER_BSP_AVAILABLE
#undef DOOM_BUILD_RENDER_BSP
#define DOOM_BUILD_RENDER_BSP 0
#endif
#ifndef DOOM_NODE_DIR8
#define DOOM_NODE_DIR8 0
#endif
#include "SerialLink.h"
#include "UzeDukeSounds.h"

extern void ArduboyClear(void);
extern void ArduboyDisplay(void);
extern void ArduboyDrawLine(int16_t x0, int16_t y0,
                            int16_t x1, int16_t y1,
                            uint8_t color);
extern void ArduboyDrawPixel(int16_t x, int16_t y, uint8_t color);
extern void SetPalette(uint8_t fg, uint8_t bg);

/* Doom writes sparse stipple directly through Mode 23's C-visible draw pointer.
 * Refuse to compile against the stock array-declaration kernel: the Makefile
 * must prepare the private pointer-flip kernel shadow first. */
#ifndef VM23_POINTER_FLIP
#error "UzeDuke requires the project-local Mode 23 pointer-flip kernel"
#endif

#define DOOM_COLOR_BLACK 0x00u
#define DOOM_COLOR_WHITE 0xffu
#define DOOM_LINE_WHITE  1u
#define DOOM_SCREEN_W 128
#define DOOM_SCREEN_H 64
#define DOOM_HALF_W 64
#define DOOM_HALF_H 32
#define DOOM_NEAR 1
#define DOOM_BSP_STACK 24u
#define DOOM_ANGLE_MASK 1023u
#define DOOM_ANGLE_QUARTER 256u
#define DOOM_PAD_TURN_FINE_TICKS 4u
#define DOOM_PAD_TURN_MED_TICKS  8u
#define DOOM_PAD_TURN_FAST_TICKS 12u
#define DOOM_PAD_TURN_MAX10 8u
#define DOOM_DEATH_TURN_STEP10 8u
#define DOOM_LOOK_LIMIT_PX 16
#define DOOM_LOOK_MOUSE_QUARTERS 4
#define DOOM_CHAT_CHARS 28u
#define DOOM_CHAT_TTL 240u

/* Gameplay is deliberately fixed at 30 Hz.  The renderer targets the same
 * cadence, while the outer loop still polls the joypad/Super Mouse at every
 * 60 Hz VSYNC so short taps and relative mouse motion are accumulated.
 * Expensive frames may be skipped while simulation catches up, but gameplay
 * time is never defined by the renderer's frame count. */
#define DOOM_GAME_VSYNC_TICKS 2u
#ifndef DOOM_FRAME_TICKS
#define DOOM_FRAME_TICKS 2u
#endif
#ifndef DOOM_MAX_SIM_TICKS
#define DOOM_MAX_SIM_TICKS 6u
#endif
#ifndef DOOM_BLINK_CROSSHAIR
#define DOOM_BLINK_CROSSHAIR 1
#endif
#ifndef DOOM_ENEMY_FLICKER
#define DOOM_ENEMY_FLICKER 1
#endif
#ifndef DOOM_SURFACE_STIPPLE
#define DOOM_SURFACE_STIPPLE 1
#endif
#ifndef DOOM_ENABLE_TELEPORTS
#define DOOM_ENABLE_TELEPORTS 0
#endif
#ifndef DOOM_ENABLE_BOTS
#define DOOM_ENABLE_BOTS 1
#endif
/* Older/generated maps that do not use tagged door groups compile them out. */
#ifndef DOOM_DOOR_USE_GROUP_COUNT
#define DOOM_DOOR_USE_GROUP_COUNT 0u
#endif
#ifndef DOOM_DOOR_WALK_GROUP_COUNT
#define DOOM_DOOR_WALK_GROUP_COUNT 0u
#endif
#ifndef DOOM_DOOR_SHOOT_GROUP_COUNT
#define DOOM_DOOR_SHOOT_GROUP_COUNT 0u
#endif
#ifndef DOOM_DOOR_STAY_MASK
#define DOOM_DOOR_STAY_MASK 0u
#endif

#define DOOM_DOOR_CLOSED  0u
#define DOOM_DOOR_OPENING 1u
#define DOOM_DOOR_OPEN    2u
#define DOOM_DOOR_CLOSING 3u
#if DOOM_BUILD_MAP
/* Simplified Build swing doors are narrow zero-height leaf sectors. Open them
 * briskly so the converted Doom-style vertical motion is obvious to the player. */
#define DOOM_DOOR_SPEED88 256
#else
#define DOOM_DOOR_SPEED88 96
#endif
#define DOOM_DOOR_WAIT_TICKS 120u
#define DOOM_DOOR_USE_RANGE 96

#define DOOM_LIFT_IDLE        0u
#define DOOM_LIFT_DOWN        1u
#define DOOM_LIFT_WAIT_BOTTOM 2u
#define DOOM_LIFT_UP          3u
#define DOOM_LIFT_STAY_BOTTOM 4u
#define DOOM_LIFT_CFG_STAY_BOTTOM 0x01u
#define DOOM_LIFT_CFG_FAST        0x02u
#define DOOM_LIFT_CFG_START_BOTTOM 0x04u
/* Classic slow lift ~= 1 WAD unit per 35 Hz Doom tic.  After the renderer's
 * 0.15 Z scale and our 30 Hz game tick, that is about 45/256 Z units/tick. */
#define DOOM_LIFT_SPEED88 45
#define DOOM_LIFT_FAST_SPEED88 (DOOM_LIFT_SPEED88*4)
#define DOOM_LIFT_WAIT_TICKS 90u
#if DOOM_BUILD_MAP
#define DOOM_BUILD_LIFT_SPEED88 128
#endif
#define DOOM_LIFT_TRIGGER_USE 0x80u

#if DOOM_BUILD_MAP
/* Duke's APLAYER sprites use clipdist=32. Build interprets that as roughly a
 * 128-map-unit radius; after UzeDuke's 16:1 XY scale this is 8 world units.
 * Keeping Doom's 16-unit radius made narrow E1L1 doors/windows impassable.
 * A 7-unit vertical capsule also leaves one unit of clearance in the original
 * 8-unit-high theater window/door openings. */
#define DOOM_PLAYER_HEIGHT_PS 7
#define DOOM_PLAYER_AIR_HEIGHT_PS 4
#define DOOM_PLAYER_CROUCH_HEIGHT_PS 3
#define DOOM_PLAYER_RADIUS_WAD 8
#define DOOM_PLAYER_AIR_RADIUS_WAD 3
/* The outside theater window rises 20 compact Z units above the pavement.
 * 704 in 8.8 velocity reaches about 21.5 units with the existing 30 Hz gravity,
 * enough to reproduce the original jump-through-window route. */
#define DOOM_JUMP_VEL88 704
#else
#define DOOM_PLAYER_HEIGHT_PS 8
#define DOOM_PLAYER_AIR_HEIGHT_PS 8
#define DOOM_PLAYER_RADIUS_WAD 16
#define DOOM_JUMP_VEL88 576
#endif
/* Original Doom permits a 24-WAD-unit step. Height projection uses a 0.15
 * scale, so 24 WAD -> 3.6 prescaled units and must round to 4, not 3. The old
 * value incorrectly made legitimate 24-unit rises (notably E1M1's zig-zag
 * walkway from the nukage) require a jump. Taller window ledges still block. */
#define DOOM_MAX_STEP_PS 4
#define DOOM_GRAVITY88 48
#define DOOM_PLAYER_DIAMETER_WAD (DOOM_PLAYER_RADIUS_WAD*2)

#define DOOM_WEAPON_SSG 0u
#define DOOM_WEAPON_ROCKET 1u
#define DOOM_WEAPON_PLASMA 2u
#define DOOM_WEAPON_CHAINGUN 3u
#define DOOM_WEAPON_COUNT 4u
#define DOOM_MAX_BOTS 3u
/* With bots compiled out, direct link only needs local + remote slots.  Keeping
 * four inactive DoomPlayer records in a solo/link test build wasted scarce SRAM. */
#if DOOM_ENABLE_BOTS
#define DOOM_MAX_PLAYERS 4u
#else
#define DOOM_MAX_PLAYERS 2u
#endif
#define DOOM_MAX_PROJECTILES 8u
/* Puffs are short-lived cosmetic wire marks.  Six is enough for the 128x64 Build
 * test renderer and saves 56 bytes including the matching subsector cache. */
#if DOOM_BUILD_MAP
#define DOOM_MAX_PUFFS 6u
#else
#define DOOM_MAX_PUFFS 10u
#endif
#define DOOM_FX_PUFF 1u
#define DOOM_FX_ROCKET 2u
#define DOOM_FX_PLASMA 3u
#define DOOM_FX_PLAYER_HIT 4u
#define DOOM_PROJECTILE_ROCKET 1u
#define DOOM_PROJECTILE_PLASMA 2u
#define DOOM_SSG_COOLDOWN 38u
#define DOOM_CHAINGUN_COOLDOWN 6u
#define DOOM_ROCKET_COOLDOWN 32u
#define DOOM_PLASMA_COOLDOWN 5u
#define DOOM_BOT_RESPAWN_TICKS 90u
#define DOOM_SPAWN_PROTECT_TICKS 30u
#define DOOM_DEATH_EYE_MIN_PS 1
/* respawn_ticks advances in legacy 60 Hz units (two per 30 Hz game tick).
 * 120 units therefore gives a roughly two-second Doom-style camera collapse. */
#define DOOM_DEATH_EYE_DROP_TICKS 120u

#define DOOM_BOT_SKILL_EASY   0u
#define DOOM_BOT_SKILL_NORMAL 1u
#define DOOM_BOT_SKILL_HARD   2u
#define DOOM_BOT_SKILL_COUNT  3u
#define DOOM_BOT_MECH_NONE  0u
#define DOOM_BOT_MECH_USE   1u
#define DOOM_BOT_MECH_WALK  2u
#define DOOM_BOT_MECH_SHOOT 3u
#define DOOM_START_SHELLS 12u
#define DOOM_START_ROCKETS 0u
#define DOOM_START_CELLS 0u
#define DOOM_START_BULLETS 0u
#define DOOM_MAX_SHELLS 50u
#define DOOM_MAX_ROCKETS 20u
#define DOOM_MAX_CELLS 100u
#define DOOM_MAX_BULLETS 200u
#ifndef DOOM_TEST_LOADOUT
#define DOOM_TEST_LOADOUT DOOM_BUILD_MAP
#endif
#if DOOM_BUILD_MAP
#define BUILD_JETPACK_MAX 100u
#define BUILD_MEDIPACK_MAX 100u
#define BUILD_JETPACK_RISE88 256
#endif
#define DOOM_PICKUP_RESPAWN_SECONDS 15u
#define DOOM_PICKUP_RENDER_MAX 6u
#define DOOM_PICKUP_RENDER_RANGE 640
#define DOOM_PICKUP_RADIUS_WAD 24
#define DOOM_WEAPON_BIT(w) ((uint8_t)(1u<<(w)))
#define DOOM_HURT_PERIOD 32u
#define DOOM_HURT_DAMAGE 5u
#define DOOM_LINK_SETTLE_TICKS 8u
#define DOOM_LINK_TIMEOUT_TICKS 240u
#define DOOM_PRACTICE_SEED 1u

#define DI_FWD    0x01u
#define DI_BACK   0x02u
#define DI_TURN_L 0x04u
#define DI_TURN_R 0x08u
#define DI_STRAFE_L 0x10u
#define DI_STRAFE_R 0x20u
#define DI_USE    0x40u
#define DI_FIRE   0x80u

/* The link packet remains two gameplay bytes. Byte 0 carries movement/actions.
 * Byte 1 keeps weapon/jump/respawn in the low nibble and a signed 4-bit
 * fine-yaw delta in the high nibble. On FIRE frames, the existing 7-bit
 * chat/sideband field carries the signed Y-shear shot pitch instead of text. */
#define DA_WEAPON_MASK 0x03u
#define DA_JUMP        0x04u
#define DA_RESPAWN     0x08u
#define DA_STATE_MASK  0x0fu
#define DA_TURN_SHIFT  4u

#define DOOM_MODE_TITLE   0u
#define DOOM_MODE_BOT     1u
#define DOOM_MODE_CONNECT 2u
#define DOOM_MODE_LINK    3u

#if DOOM_BUILD_MAP
/* Build maps have no moving lifts in UzeDuke, so these otherwise-unused runtime
 * flag bits carry Build sky/slope information without growing DoomSegRuntime. */
#define BUILD_SEG_FRONT_SKY   0x10u
#define BUILD_SEG_BACK_SKY    0x20u
#define BUILD_SEG_FRONT_SLOPE 0x40u
#define BUILD_SEG_BACK_SLOPE  0x80u
#endif

#ifndef DOOM_PORTAL_HLR
#define DOOM_PORTAL_HLR 1
#endif

/* Position is centered/prescaled world space in signed 8.8. One integer unit
 * is 8 WAD units. 32-bit storage is intentional: E1M1 exceeds s16 in 8.8. */
typedef struct {
    int32_t x88,y88;
    int16_t z88,vz88;
    uint16_t angle;
    uint8_t health;
    uint8_t armor;
    uint8_t armor_type; /* 0 none, 1 green (1/3), 2 blue (1/2) */
    uint8_t weapon;
    uint8_t owned;
    uint8_t ammo[DOOM_WEAPON_COUNT];
    uint8_t hurt_ticks;
    uint8_t cooldown;
    uint8_t muzzle_ticks;
    uint8_t respawn_ticks; /* non-zero = dead; saturating death age */
    uint8_t killer;
    int8_t frags;
    uint8_t spawn_protect;
    uint8_t active;
    uint8_t on_ground;
} DoomPlayer;

static uint8_t doom_player_collision_height(const DoomPlayer *p)
{
#if DOOM_BUILD_MAP
    /* Airborne movement keeps the compact tuck used for the theater window.
     * Grounded low-sector auto-crouch is resolved after sector lookup below;
     * this base helper remains cheap for general collision/player overlap. */
    return p->on_ground?DOOM_PLAYER_HEIGHT_PS:DOOM_PLAYER_AIR_HEIGHT_PS;
#else
    (void)p;
    return DOOM_PLAYER_HEIGHT_PS;
#endif
}

typedef struct {
    int32_t x88,y88;
    uint16_t angle;
    int16_t z88;
    int8_t pitch_q4;
    uint8_t type;
    uint8_t owner;
    uint8_t ttl;
    uint8_t active;
    uint16_t ss;
} DoomProjectile;

typedef struct {
    int32_t x88,y88;
    int16_t z88;
    uint8_t ttl;
    uint8_t active;
} DoomPuff;

static DoomPlayer players[DOOM_MAX_PLAYERS];
static DoomProjectile projectiles[DOOM_MAX_PROJECTILES];
static DoomPuff puffs[DOOM_MAX_PUFFS];
static uint8_t local_slot;
static uint8_t game_mode;
static uint8_t link_phase;
static uint8_t link_local_token,link_remote_token;
static uint8_t link_clash_counter,link_wait_ticks;
static int16_t link_mouse_turn_pending;
static uint16_t link_mouse_turn_target;
static int8_t link_mouse_turn_code;
/* 30 Hz transport must not lose 60 Hz taps. Edge-like gameplay actions are
 * latched until they are assigned to the next link sample. The complete
 * sample is then frozen while that frame is waiting for its peer. */
static uint8_t link_pending_input_actions,link_pending_aux_actions;
static uint16_t link_sample_target;
static uint8_t link_sample_raw,link_sample_aux;
static int8_t link_sample_pitch;
static uint16_t link_seed;
static uint16_t sim_frame;
static uint8_t render_phase;
/* Direct-link transport and deterministic gameplay now share one 30 Hz tick.
 * The 60 Hz outer loop only samples/latches controls and services presentation. */
static uint16_t link_frame;
static uint8_t bot_pending_input_actions,bot_pending_aux_actions;
static int16_t bot_mouse_turn_pending;
#if DOOM_ENABLE_BOTS
static uint8_t bot_count=1u;
static uint8_t bot_decision_cursor;
#else
#define bot_count 0u
#endif
static uint16_t doom_dist_approx(int16_t dx,int16_t dy);
static uint8_t doom_pickup_cooldown_get(uint8_t id);
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by);
static void doom_check_walk_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by);
static uint8_t doom_path_crosses_trigger(int16_t ax,int16_t ay,int16_t bx,int16_t by,uint16_t v1,uint16_t v2);
static void doom_check_walk_teleports(uint8_t slot,int16_t ax,int16_t ay,int16_t bx,int16_t by);
static void doom_damage_player(uint8_t victim,uint8_t damage,uint8_t attacker);
static void doom_spawn_puff_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl);
static void doom_spawn_effect_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl,uint8_t kind);
static uint16_t old_pad;
static int16_t view_shear_q4;
static uint8_t desired_weapon;
#if DOOM_BUILD_MAP
/* Deliberately tiny Duke inventory: only the two items that materially change
 * navigation/testing.  It is local/practice-only until inventory state is added
 * to the deterministic link packet. */
static uint8_t build_inventory_open;
static uint8_t build_inventory_choice; /* 0 jetpack, 1 medipack */
static uint8_t build_jetpack_active;
static uint8_t build_jetpack_fuel;
static uint8_t build_medipack_charge;
static uint8_t build_jetpack_up,build_jetpack_down;
#if BUILD_SECURITY_CAMERA_COUNT > 0
static uint8_t build_camera_active;
static uint8_t build_camera_index;
#endif
#endif
static uint8_t mouse_present;
static int8_t mouse_dx,mouse_dy;
#if WITH_LINK_CHAT
static uint8_t chat_active;
static uint8_t chat_local_len,chat_remote_len;
static uint8_t chat_remote_ttl;
static uint8_t chat_remote_open;
static char chat_local[DOOM_CHAT_CHARS+1u];
static char chat_remote[DOOM_CHAT_CHARS+1u];
static uint8_t chat_tx[8];
static uint8_t chat_tx_head,chat_tx_tail;
#endif
static uint8_t title_choice;
static uint8_t frag_limit_index=1u; /* 0=5, 1=10, 2=20, 3=none */
static uint8_t match_over;
static uint8_t match_winner=0xffu;
static uint8_t bot_skill;
#if DOOM_ENABLE_BOTS
static uint8_t bot_input[DOOM_MAX_BOTS],bot_aux[DOOM_MAX_BOTS];
static int8_t bot_pitch_q4[DOOM_MAX_BOTS];
static uint8_t bot_waypoint[DOOM_MAX_BOTS],bot_stuck[DOOM_MAX_BOTS],bot_decision_ticks[DOOM_MAX_BOTS];
static uint8_t bot_has_los[DOOM_MAX_BOTS],bot_los_ticks[DOOM_MAX_BOTS],bot_rng[DOOM_MAX_BOTS];
static int16_t bot_goal_x[DOOM_MAX_BOTS],bot_goal_y[DOOM_MAX_BOTS];
static uint8_t bot_goal_sector[DOOM_MAX_BOTS],bot_goal_ttl[DOOM_MAX_BOTS];
static int8_t bot_aim_yaw_q8[DOOM_MAX_BOTS],bot_aim_pitch_q4[DOOM_MAX_BOTS];
static int16_t bot_last_x[DOOM_MAX_BOTS],bot_last_y[DOOM_MAX_BOTS];
#endif
static uint8_t prev_input[DOOM_MAX_PLAYERS];
static uint8_t prev_aux[DOOM_MAX_PLAYERS];
static uint8_t turn_hold[DOOM_MAX_PLAYERS];
static uint8_t spawn_serial[DOOM_MAX_PLAYERS];
static uint16_t player_ss[DOOM_MAX_PLAYERS];
static uint16_t puff_ss[DOOM_MAX_PUFFS];
static uint8_t pickup_render_id[DOOM_PICKUP_RENDER_MAX];
static uint8_t pickup_render_count;
static uint8_t pickup_cooldown[(DOOM_PICKUP_STORAGE_COUNT+1u)/2u];
static uint8_t pickup_second_ticks;
static uint8_t pickup_notice_kind;
static uint8_t pickup_notice_ticks;
static uint8_t hitmarker_ticks;

#define player_x88 (players[local_slot].x88)
#define player_y88 (players[local_slot].y88)
#define player_angle (players[local_slot].angle)

static int16_t door_ceil88[DOOM_DOOR_STORAGE_COUNT];
static int16_t lift_floor88[DOOM_LIFT_STORAGE_COUNT];
#if DOOM_DOOR_COUNT > 0
static uint8_t door_state[DOOM_DOOR_STORAGE_COUNT];
static uint8_t door_timer[DOOM_DOOR_STORAGE_COUNT];
#endif
#if DOOM_LIFT_COUNT > 0
static uint8_t lift_state[DOOM_LIFT_STORAGE_COUNT];
static uint8_t lift_timer[DOOM_LIFT_STORAGE_COUNT];
#endif
#if DOOM_ENABLE_TELEPORTS && DOOM_TELEPORT_COUNT > 0
static uint8_t teleport_used_mask;
#endif
/* Current visible vertical aperture for each screen column.  Open when
 * clip_top[x] <= clip_bottom[x], closed otherwise. */
static uint8_t clip_top[DOOM_SCREEN_W];
static uint8_t clip_bottom[DOOM_SCREEN_W];
/* 128-bit summary of columns whose vertical aperture is still open.  Portal
 * clipping only closes columns during a frame, so range tests can use this
 * bitset instead of scanning clip_top/clip_bottom column by column. */
static uint8_t clip_open_mask[DOOM_SCREEN_W/8u];
static uint8_t clip_open_count;
#if DOOM_BUILD_MAP
#if DOOM_BUILD_RENDER_BSP
#define BUILD_RENDER_STACK 64u
#else
#define BUILD_RENDER_STACK 24u
#endif
#define BUILD_DEPTH_LISTS 16u
typedef struct __attribute__((packed)) {
    uint16_t sector;
    uint8_t lo,hi,depth;
} BuildRenderItem;
/* In BSP mode this bitset is the cheap portal-derived potentially-visible
 * sector set; in Pass38 mode it remains the rendered-sector visited set. */
static uint8_t build_sector_seen[(BUILD_SECTOR_COUNT+7u)/8u];
/* Every packed Build map coordinate is signed 11-bit.  The largest possible
 * camera-to-vertex vector therefore remains well inside signed 12-bit even after
 * rotation.  Packing vx/vy as 12+12 bits saves one byte per cached vertex while
 * retaining the transform-once hot path that made Pass 37 substantially faster. */
typedef struct __attribute__((packed)) { uint8_t b0,b1,b2; } BuildViewPoint;
static void build_view_pack(BuildViewPoint *p,int16_t vx,int16_t vy)
{
    const uint16_t x=(uint16_t)vx&0x0fffu;
    const uint16_t y=(uint16_t)vy&0x0fffu;
    p->b0=(uint8_t)x;
    p->b1=(uint8_t)((x>>8)|((y&0x0fu)<<4));
    p->b2=(uint8_t)(y>>4);
}
static void build_view_unpack(const BuildViewPoint *p,int16_t *vx,int16_t *vy)
{
    uint16_t x=(uint16_t)p->b0|((uint16_t)(p->b1&0x0fu)<<8);
    uint16_t y=(uint16_t)(p->b1>>4)|((uint16_t)p->b2<<4);
    if(x&0x0800u) x|=0xf000u;
    if(y&0x0800u) y|=0xf000u;
    *vx=(int16_t)x;*vy=(int16_t)y;
}
#if !DOOM_BUILD_RENDER_BSP
static BuildRenderItem build_sector_stack[BUILD_RENDER_STACK];
#if BUILD_COMPLEX_SECTOR_COUNT > 0
/* Only the small set of multi-loop Build sectors may need a second render
 * window. Two-bit visit counters cost five bytes for E1L1 and avoid restoring
 * the much heavier branch-local aperture renderer from Pass 33/34. */
static uint8_t build_complex_visits[(BUILD_COMPLEX_SECTOR_COUNT+3u)/4u];

static uint8_t build_complex_sector_index(uint16_t sector)
{
    uint8_t lo=0u,hi=BUILD_COMPLEX_SECTOR_COUNT;
    while(lo<hi){
        const uint8_t mid=(uint8_t)((lo+hi)>>1);
        const uint16_t v=(uint16_t)(pgm_read_word(&build_complex_sector_ids[mid])&0x01ffu);
        if(v<sector) lo=(uint8_t)(mid+1u); else hi=mid;
    }
    return (lo<BUILD_COMPLEX_SECTOR_COUNT &&
            (pgm_read_word(&build_complex_sector_ids[lo])&0x01ffu)==sector)?lo:0xffu;
}

static uint8_t build_complex_visit_get(uint8_t idx)
{
    return (uint8_t)((build_complex_visits[idx>>2]>>((idx&3u)*2u))&3u);
}

static void build_complex_visit_inc(uint8_t idx)
{
    uint8_t *p=&build_complex_visits[idx>>2];
    const uint8_t sh=(uint8_t)((idx&3u)*2u);
    const uint8_t v=(uint8_t)(((*p>>sh)&3u)+1u);
    *p=(uint8_t)((*p&~(uint8_t)(3u<<sh))|((v&3u)<<sh));
}
#else
#define build_complex_sector_index(s) 0xffu
#endif
static BuildViewPoint build_view_cache[BUILD_MAX_SECTOR_WALLS];
static void build_view_store(uint8_t i,int16_t vx,int16_t vy)
{
    build_view_pack(&build_view_cache[i],vx,vy);
}
static void build_view_load(uint8_t i,int16_t *vx,int16_t *vy)
{
    build_view_unpack(&build_view_cache[i],vx,vy);
}
static uint8_t build_depth_head[BUILD_DEPTH_LISTS];
/* BUILD_MAX_SECTOR_WALLS is 62, so 0..61 fit in six bits and 63 is a
 * sentinel.  Bit 6 caches the host-generated INNER-loop classification while
 * the list is alive.  That removes repeated PROGMEM hint reads from the
 * insertion/overlap hot path without spending another byte of SRAM. */
#define BUILD_DEPTH_NONE 0x3fu
#define BUILD_DEPTH_NEXT_MASK 0x3fu
#define BUILD_DEPTH_INNER 0x40u
static uint8_t build_depth_next[BUILD_MAX_SECTOR_WALLS];
static uint8_t build_depth_key[BUILD_MAX_SECTOR_WALLS];
#endif
static uint16_t build_find_hint;
static uint16_t build_wall_sector_hint;
static uint8_t build_clip_lo;
static uint8_t build_clip_hi;
/* Generic Build segment code also references these; the Pass39 BSP path does
 * not consume them, but keeping the tiny state avoids duplicating that helper. */
static uint16_t build_last_portal_sector;
static uint8_t build_last_portal_depth;
static uint8_t build_last_portal_lo;
static uint8_t build_last_portal_hi;
#if DOOM_BUILD_RENDER_BSP
/* Offline E1L1 BSP has a worst-case iterative traversal stack of 22 entries;
 * keep two spare entries instead of permanently reserving 64. */
#define BUILD_BSP_TRAVERSE_STACK 24u
typedef char BuildBspPvsScratchFitsMode23[
    (((sizeof(BuildRenderItem)*BUILD_RENDER_STACK)+BUILD_RENDER_STACK+
      (sizeof(BuildViewPoint)*BUILD_MAX_SECTOR_WALLS))<=VM23_BUFFER_SIZE)?1:-1];
static uint16_t build_bsp_stack[BUILD_BSP_TRAVERSE_STACK];
static uint8_t build_bsp_active_ranges[(BUILD_RENDER_BSP_RANGE_COUNT+7u)/8u];
static uint8_t build_bsp_active_nodes[(BUILD_RENDER_BSP_NODE_COUNT+7u)/8u];
static uint8_t build_bsp_pvs_overflow;
#endif
#if BUILD_TRANSPORT_COUNT > 0
static uint8_t build_transport_cooldown[DOOM_MAX_PLAYERS];
#endif
#endif
#if DOOM_ENABLE_BOTS
/* Bot BFS borrows the non-visible draw buffer before the frame is cleared. */
typedef char DoomNavScratchFitsMode23[((DOOM_SECTOR_COUNT*2u)<=VM23_BUFFER_SIZE)?1:-1];
#endif

/* Per-frame view constants. sin/cos are signed 8.8 (-256..+256). */
static int16_t view_sin;
static int16_t view_cos;
static int16_t player_x_int;
static int16_t player_y_int;
static int16_t frac_vx;
static int16_t frac_vy;
static int16_t eye_z88;
static int8_t view_shear_px;

typedef struct {
    int16_t vx;
    int16_t vy;
} ViewPoint;

#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
#ifndef BTN_MOUSE_LEFT
#define BTN_MOUSE_LEFT 0x0200u
#endif
#ifndef BTN_MOUSE_RIGHT
#define BTN_MOUSE_RIGHT 0x0100u
#endif

#ifdef __AVR__
static int8_t doom_mouse_axis(uint8_t raw)
{
    int8_t amount=(int8_t)(raw&0x7fu);
    return (raw&0x80u)?(int8_t)-amount:amount;
}
#endif

/* Port 1 is read locally so a 32-clock Super Mouse report can be captured as
 * one transaction. Keyboard/UzeBus polling remains disabled by default
 * build, so no second input-bus transaction occurs each frame. The kernel
 * SNES_MOUSE path remains disabled, preserving the extended sign/magnitude
 * protocol. */
static uint16_t doom_poll_controller(void)
{
    uint16_t keys;
    mouse_present=0u;mouse_dx=0;mouse_dy=0;
#ifdef __AVR__
    uint16_t lo=0u,hi=0u;
    uint8_t i,j;
#define DOOM_WAIT200NS() asm volatile("lpm\n\tlpm\n\t")
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for(i=0u;i<9u;++i) DOOM_WAIT200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for(i=0u;i<16u;++i){
        lo>>=1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0u) lo|=0x8000u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0u;j<34u;++j) DOOM_WAIT200NS();
    }
    if(lo&MOUSE_SIGNATURE){
        for(i=0u;i<9u;++i) DOOM_WAIT200NS();
        for(i=0u;i<16u;++i){
            hi<<=1;
            JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
            if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0u) hi|=1u;
            JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
            for(j=0u;j<34u;++j) DOOM_WAIT200NS();
        }
    }
#undef DOOM_WAIT200NS
    keys=(uint16_t)(lo&~MOUSE_SIGNATURE);
    if(lo&MOUSE_SIGNATURE){
        mouse_present=1u;
        mouse_dx=doom_mouse_axis((uint8_t)hi);
        mouse_dy=doom_mouse_axis((uint8_t)(hi>>8));
        keys&=(uint16_t)~(BTN_MOUSE_LEFT|BTN_MOUSE_RIGHT);
        if(lo&BTN_MOUSE_LEFT) keys|=BTN_B;   /* fire */
        if(lo&BTN_MOUSE_RIGHT) keys|=BTN_A; /* use */
    }
#else
    keys=ReadJoypad(0);
#endif
    return keys;
}

static void doom_adjust_view_shear(int16_t dq4)
{
    const int16_t lim=(int16_t)(DOOM_LOOK_LIMIT_PX*4);
    int16_t v=(int16_t)(view_shear_q4+dq4);
    if(v>lim) v=lim;
    if(v<-lim) v=-lim;
    view_shear_q4=v;
}

static int8_t doom_clamp_turn_code(int16_t v);

static int8_t doom_mouse_turn_code(void)
{
    /* Positive world angle is left/counter-clockwise; positive mouse X is
     * rightward, hence the sign inversion. One encoded count is one 10-bit
     * angle unit (0.3515625 degrees), with the signed nibble saturating only
     * on fast flicks. */
    return doom_clamp_turn_code((int16_t)-mouse_dx);
}

#if WITH_LINK_CHAT
static void doom_chat_reset(void)
{
    chat_active=0u;chat_local_len=chat_remote_len=0u;
    chat_remote_ttl=0u;chat_remote_open=0u;chat_tx_head=chat_tx_tail=0u;
    chat_local[0]=chat_remote[0]='\0';
}

static void doom_chat_queue(uint8_t ch)
{
    const uint8_t next=(uint8_t)((chat_tx_head+1u)&7u);
    if(next==chat_tx_tail) return;
    chat_tx[chat_tx_head]=ch;chat_tx_head=next;
}

uint8_t LinkChat_TakeOutgoingByte(void)
{
    uint8_t ch;
    if(chat_tx_tail==chat_tx_head) return 0u;
    ch=chat_tx[chat_tx_tail];chat_tx_tail=(uint8_t)((chat_tx_tail+1u)&7u);
    return (uint8_t)(ch&0x7fu);
}

void LinkChat_ReceiveByte(uint8_t ch)
{
    ch&=0x7fu;
    if(ch==KB_ESC){
        chat_remote_len=0u;chat_remote[0]='\0';chat_remote_open=0u;chat_remote_ttl=0u;
        return;
    }
    if(ch==KB_ENTER){
        chat_remote_open=0u;chat_remote_ttl=DOOM_CHAT_TTL;
        return;
    }
    if(ch==KB_BCKSP){
        if(chat_remote_len) chat_remote[--chat_remote_len]='\0';
        chat_remote_open=1u;chat_remote_ttl=DOOM_CHAT_TTL;
        return;
    }
    if(ch>=32u && ch<127u){
        if(!chat_remote_open){chat_remote_len=0u;chat_remote[0]='\0';chat_remote_open=1u;}
        if(chat_remote_len<DOOM_CHAT_CHARS){
            chat_remote[chat_remote_len++]=(char)ch;chat_remote[chat_remote_len]='\0';
        }
        chat_remote_ttl=DOOM_CHAT_TTL;
    }
}

static uint8_t doom_chat_sanitize(uint8_t key)
{
    if((key>='A'&&key<='Z') || (key>='a'&&key<='z') ||
       (key>='0'&&key<='9') || key==' ' || key=='.' || key==',' || key=='!' ||
       key=='?' || key==':' || key=='/' || key=='-' || key=='<' || key=='>') return key;
    return '?';
}

static uint8_t doom_chat_handle_key(uint8_t key)
{
    if(!chat_active){
        if(game_mode==DOOM_MODE_LINK && (key=='t' || key=='T')){
            chat_active=1u;chat_local_len=0u;chat_local[0]='\0';
            return 1u;
        }
        return 0u;
    }
    if(!key) return 1u;
    if(key==KB_ESC){
        doom_chat_queue(KB_ESC);chat_active=0u;chat_local_len=0u;chat_local[0]='\0';
        return 1u;
    }
    if(key==KB_ENTER){
        doom_chat_queue(KB_ENTER);chat_active=0u;
        return 1u;
    }
    if(key==KB_BCKSP){
        if(chat_local_len){chat_local[--chat_local_len]='\0';doom_chat_queue(KB_BCKSP);}
        return 1u;
    }
    if(key>=32u && key<127u && chat_local_len<DOOM_CHAT_CHARS){
        key=doom_chat_sanitize(key);
        chat_local[chat_local_len++]=(char)key;chat_local[chat_local_len]='\0';
        doom_chat_queue(key);
    }
    return 1u;
}
#else
static void doom_chat_reset(void) {}
#endif

static int16_t doom_round_shift8(int32_t v)
{
    if(v >= 0) return (int16_t)((v + 128) >> 8);
    return (int16_t)(-(((-v) + 128) >> 8));
}

static int16_t doom_round_shift16(int32_t v)
{
    if(v >= 0) return (int16_t)((v + 32768L) >> 16);
    return (int16_t)(-(((-v) + 32768L) >> 16));
}

static int16_t doom_frac_mul(int16_t a, int16_t b)
{
    return doom_round_shift8((int32_t)a * (int32_t)b);
}

static int8_t doom_door_ceil_ps(uint8_t door)
{
    return (int8_t)doom_round_shift8(door_ceil88[door]);
}

static uint8_t doom_door_passable(uint8_t door)
{
    const int8_t floor=(int8_t)pgm_read_byte(&doom_doors[door].floor);
    return (int16_t)doom_door_ceil_ps(door) - floor >= DOOM_PLAYER_HEIGHT_PS;
}

#if DOOM_DOOR_COUNT > 0
static void doom_reset_doors(void)
{
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i){
        const int8_t closed=(int8_t)pgm_read_byte(&doom_doors[i].closed);
        door_ceil88[i]=(int16_t)((int16_t)closed * 256);
        door_state[i]=DOOM_DOOR_CLOSED;
        door_timer[i]=0u;
    }
}

static void doom_open_door(uint8_t door)
{
    if(door>=DOOM_DOOR_COUNT) return;
    if(door_state[door]==DOOM_DOOR_OPEN){
        if(DOOM_DOOR_STAY_MASK & ((uint16_t)1u<<door)) return;
        door_timer[door]=DOOM_DOOR_WAIT_TICKS;
    }else{
        door_state[door]=DOOM_DOOR_OPENING;
        door_timer[door]=0u;
    }
}

static void doom_open_doors_mask(uint16_t mask)
{
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i)
        if(mask&((uint16_t)1u<<i)) doom_open_door(i);
}

static void doom_update_doors(uint8_t ticks)
{
    if(ticks==0u) return;
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i){
        const int16_t closed=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_doors[i].closed) * 256);
        const int16_t opened=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_doors[i].opened) * 256);
        const int16_t step=(int16_t)(DOOM_DOOR_SPEED88 * ticks);
        switch(door_state[i]){
        case DOOM_DOOR_OPENING:
            door_ceil88[i]=(int16_t)(door_ceil88[i]+step);
            if(door_ceil88[i]>=opened){
                door_ceil88[i]=opened;
                door_state[i]=DOOM_DOOR_OPEN;
                door_timer[i]=(DOOM_DOOR_STAY_MASK&((uint16_t)1u<<i))?0u:DOOM_DOOR_WAIT_TICKS;
            }
            break;
        case DOOM_DOOR_OPEN:
            if(DOOM_DOOR_STAY_MASK&((uint16_t)1u<<i)){
                door_ceil88[i]=opened;
                break;
            }
            if(ticks>=door_timer[i]){
                door_timer[i]=0u;
                door_state[i]=DOOM_DOOR_CLOSING;
            }else door_timer[i]=(uint8_t)(door_timer[i]-ticks);
            break;
        case DOOM_DOOR_CLOSING:
            door_ceil88[i]=(int16_t)(door_ceil88[i]-step);
            if(door_ceil88[i]<=closed){
                door_ceil88[i]=closed;
                door_state[i]=DOOM_DOOR_CLOSED;
            }
            break;
        default:
            door_ceil88[i]=closed;
            break;
        }
    }
}
#else
static void doom_reset_doors(void) { door_ceil88[0]=0; }
static void doom_update_doors(uint8_t ticks) { (void)ticks; }
static void doom_open_doors_mask(uint16_t mask) { (void)mask; }
#endif

static int8_t doom_lift_floor_ps(uint8_t lift)
{
    return (int8_t)doom_round_shift8(lift_floor88[lift]);
}

#if DOOM_LIFT_COUNT > 0
static void doom_reset_lifts(void)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        const int8_t top=(int8_t)pgm_read_byte(&doom_lifts[i].top);
#if DOOM_BUILD_MAP
        const int8_t bottom=(int8_t)pgm_read_byte(&doom_lifts[i].bottom);
        const uint8_t cfg=pgm_read_byte(&doom_lifts[i].flags);
        const int8_t initial=(cfg&DOOM_LIFT_CFG_START_BOTTOM)?bottom:top;
        lift_floor88[i]=(int16_t)((int16_t)initial<<8);
#else
        lift_floor88[i]=(int16_t)((int16_t)top<<8);
#endif
        lift_state[i]=DOOM_LIFT_IDLE;
        lift_timer[i]=0u;
    }
}

static void doom_activate_lifts(uint8_t mask)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        if(!(mask&(uint8_t)(1u<<i))) continue;
#if DOOM_BUILD_MAP
        if(lift_state[i]==DOOM_LIFT_IDLE){
            const int16_t top=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_lifts[i].top)<<8);
            const int16_t bottom=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_lifts[i].bottom)<<8);
            const int16_t mid=(int16_t)((top+bottom)/2);
            lift_state[i]=(lift_floor88[i]<=mid)?DOOM_LIFT_UP:DOOM_LIFT_DOWN;
        }
#else
        if(lift_state[i]==DOOM_LIFT_IDLE){
            lift_state[i]=DOOM_LIFT_DOWN;
            lift_timer[i]=0u;
        }
#endif
    }
}

static void doom_update_lifts(void)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        const int16_t top=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_lifts[i].top)<<8);
        const int16_t bottom=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_lifts[i].bottom)<<8);
#if DOOM_BUILD_MAP
        switch(lift_state[i]){
        case DOOM_LIFT_DOWN:
            lift_floor88[i]=(int16_t)(lift_floor88[i]-DOOM_BUILD_LIFT_SPEED88);
            if(lift_floor88[i]<=bottom){lift_floor88[i]=bottom;lift_state[i]=DOOM_LIFT_IDLE;}
            break;
        case DOOM_LIFT_UP:
            lift_floor88[i]=(int16_t)(lift_floor88[i]+DOOM_BUILD_LIFT_SPEED88);
            if(lift_floor88[i]>=top){lift_floor88[i]=top;lift_state[i]=DOOM_LIFT_IDLE;}
            break;
        default: break;
        }
#else
        const uint8_t cfg=pgm_read_byte(&doom_lifts[i].flags);
        const int16_t speed=(cfg&DOOM_LIFT_CFG_FAST)?DOOM_LIFT_FAST_SPEED88:DOOM_LIFT_SPEED88;
        switch(lift_state[i]){
        case DOOM_LIFT_DOWN:
            lift_floor88[i]=(int16_t)(lift_floor88[i]-speed);
            if(lift_floor88[i]<=bottom){
                lift_floor88[i]=bottom;
                if(cfg&DOOM_LIFT_CFG_STAY_BOTTOM){lift_state[i]=DOOM_LIFT_STAY_BOTTOM;lift_timer[i]=0u;}
                else{lift_state[i]=DOOM_LIFT_WAIT_BOTTOM;lift_timer[i]=DOOM_LIFT_WAIT_TICKS;}
            }
            break;
        case DOOM_LIFT_STAY_BOTTOM: lift_floor88[i]=bottom; break;
        case DOOM_LIFT_WAIT_BOTTOM:
            if(lift_timer[i]) --lift_timer[i]; else lift_state[i]=DOOM_LIFT_UP;
            break;
        case DOOM_LIFT_UP:
            lift_floor88[i]=(int16_t)(lift_floor88[i]+speed);
            if(lift_floor88[i]>=top){lift_floor88[i]=top;lift_state[i]=DOOM_LIFT_IDLE;}
            break;
        default: lift_floor88[i]=top; break;
        }
#endif
    }
}
#else
static void doom_reset_lifts(void) { lift_floor88[0]=0; }
static void doom_update_lifts(void) {}
static void doom_activate_lifts(uint8_t mask) { (void)mask; }
#endif

#if DOOM_COMPACT_MAP
static int16_t doom_sign10(uint16_t v)
{
    v&=0x03ffu;
    return (v&0x0200u)?(int16_t)(v|0xfc00u):(int16_t)v;
}
#endif

#if DOOM_BUILD_MAP
static int16_t build_sign11(uint16_t v)
{
    v&=0x07ffu;
    return (v&0x0400u)?(int16_t)(v|0xf800u):(int16_t)v;
}

static uint8_t build_sector_wall_count(uint16_t sector,uint8_t packed_count)
{
    if(packed_count) return packed_count;
#if BUILD_SECTOR_COUNT_OVERFLOW_COUNT > 0
    for(uint8_t i=0u;i<BUILD_SECTOR_COUNT_OVERFLOW_COUNT;++i){
        const uint16_t p=pgm_read_word(&build_sector_count_overflow[i]);
        if((p&0x01ffu)==sector) return (uint8_t)((p>>9)&0x3fu);
    }
#endif
    return 0u;
}

static void build_load_sector(uint16_t sector,uint16_t *first,uint8_t *count,
                              int8_t *floor,int8_t *ceil)
{
    const uint32_t p=(uint32_t)pgm_read_byte(&build_sectors[sector].b0) |
                     ((uint32_t)pgm_read_byte(&build_sectors[sector].b1)<<8) |
                     ((uint32_t)pgm_read_byte(&build_sectors[sector].b2)<<16) |
                     ((uint32_t)pgm_read_byte(&build_sectors[sector].b3)<<24);
    if(first) *first=(uint16_t)(p&0x07ffu);
    if(count) *count=build_sector_wall_count(sector,(uint8_t)((p>>11)&0x1fu));
    if(floor) *floor=(int8_t)(p>>16);
    if(ceil) *ceil=(int8_t)(p>>24);
}

static uint16_t build_wall_meta(uint16_t wall)
{
    /* Pass 43 wall packing is X11 | Y11 | neighbour9 | loop-end.  Sky/slope
     * are already sector-level hot flags, so the old duplicated per-wall bits
     * buy another XY precision bit at no record-size cost.  Return the same
     * local meta shape used elsewhere: neighbour9 | loop-end(bit9). */
    const uint8_t b2=pgm_read_byte(&build_walls[wall].b2);
    const uint8_t b3=pgm_read_byte(&build_walls[wall].b3);
    return (uint16_t)((b2>>6)|((uint16_t)b3<<2));
}

static uint8_t build_sector_flags_fast(uint16_t sector)
{
    uint8_t v;
    if(sector>=BUILD_SECTOR_COUNT) return 0u;
    v=pgm_read_byte(&build_sector_flags[sector>>2]);
    return (uint8_t)((v>>((sector&3u)<<1))&3u);
}

static uint8_t build_sector_sky_ceiling(uint16_t sector)
{
    return (uint8_t)(build_sector_flags_fast(sector)&2u);
}

static uint8_t build_sector_floor_slope(uint16_t sector)
{
    return (uint8_t)(build_sector_flags_fast(sector)&1u);
}

static uint8_t build_sector_terminal_island(uint16_t sector)
{
#if BUILD_TERMINAL_ISLAND_COUNT > 0
    if(sector>=BUILD_SECTOR_COUNT) return 0u;
    return (uint8_t)(pgm_read_byte(&build_terminal_island[sector>>3]) &
                     (uint8_t)(1u<<(sector&7u)));
#else
    (void)sector;
    return 0u;
#endif
}

static uint8_t build_mover_role_for_sector(uint16_t sector)
{
    uint8_t v;
    if(sector>=BUILD_SECTOR_COUNT) return 0u;
    v=pgm_read_byte(&build_sector_mover_role[sector>>1]);
    return (sector&1u)?(uint8_t)(v>>4):(uint8_t)(v&0x0fu);
}

static uint8_t build_door_role_for_sector(uint16_t sector)
{
    const uint8_t r=build_mover_role_for_sector(sector);
    return (r>0u && r<=12u)?r:0u;
}

static uint8_t build_lift_role_for_sector(uint16_t sector)
{
    const uint8_t r=build_mover_role_for_sector(sector);
    return (r>=13u)?(uint8_t)(r-12u):0u; /* 1-based lift id */
}

#if BUILD_TRANSPORT_COUNT > 0
static void build_load_transport(uint8_t id,uint16_t *sector,int16_t *x,int16_t *y,
                                 int8_t *z,uint8_t *pair)
{
    if(sector) *sector=pgm_read_word(&build_transports[id].sector);
    if(x) *x=(int16_t)pgm_read_word(&build_transports[id].x);
    if(y) *y=(int16_t)pgm_read_word(&build_transports[id].y);
    if(z) *z=(int8_t)pgm_read_byte(&build_transports[id].z);
    if(pair) *pair=pgm_read_byte(&build_transports[id].pair);
}
#endif

static uint16_t build_sector_for_wall(uint16_t wall)
{
    if(build_wall_sector_hint<BUILD_SECTOR_COUNT){
        uint16_t first;uint8_t count;
        build_load_sector(build_wall_sector_hint,&first,&count,NULL,NULL);
        if(wall>=first && wall<(uint16_t)(first+count)) return build_wall_sector_hint;
    }
#if BUILD_WALL_OWNER_PAGE_COUNT > 0
    /* Render-BSP source refs are deliberately non-monotonic.  A precomputed
     * 16-wall page hint avoids a 9-step binary search for every rendered edge. */
    {
        uint16_t sec=pgm_read_word(&build_wall_owner_page[wall>>4]);
        while(sec<BUILD_SECTOR_COUNT){
            uint16_t first;uint8_t count;
            build_load_sector(sec,&first,&count,NULL,NULL);
            if(wall<first) break;
            if(wall<(uint16_t)(first+count)){build_wall_sector_hint=sec;return sec;}
            ++sec;
        }
    }
#else
    {
        uint16_t lo=0u,hi=BUILD_SECTOR_COUNT;
        while(lo<hi){
            const uint16_t mid=(uint16_t)((lo+hi)>>1);
            uint16_t first;uint8_t count;
            build_load_sector(mid,&first,&count,NULL,NULL);
            if(wall<first) hi=mid;
            else if(wall>=(uint16_t)(first+count)) lo=(uint16_t)(mid+1u);
            else {build_wall_sector_hint=mid;return mid;}
        }
    }
#endif
    return 0u;
}

static uint16_t build_wall_point2(uint16_t wall,uint16_t sector)
{
    const uint16_t meta=build_wall_meta(wall);
    uint16_t first,loop_start;uint8_t count;
    if(!(meta&BUILD_WALL_LOOP_END)) return (uint16_t)(wall+1u);
    build_load_sector(sector,&first,&count,NULL,NULL);
    (void)count;
    loop_start=first;
    for(uint16_t i=first;i<wall;++i)
        if(build_wall_meta(i)&BUILD_WALL_LOOP_END) loop_start=(uint16_t)(i+1u);
    return loop_start;
}
#endif

#if DOOM_BUILD_MAP
static void build_load_vertex_geom(uint16_t index,int16_t *x,int16_t *y)
{
    const uint32_t p=(uint32_t)pgm_read_byte(&build_walls[index].b0) |
                     ((uint32_t)pgm_read_byte(&build_walls[index].b1)<<8) |
                     ((uint32_t)pgm_read_byte(&build_walls[index].b2)<<16);
    *x=build_sign11((uint16_t)p);
    *y=build_sign11((uint16_t)(p>>11));
}
#endif

static void doom_load_vertex(uint16_t index, int16_t *x, int16_t *y)
{
#if DOOM_BUILD_MAP
    int16_t gx,gy;
    build_load_vertex_geom(index,&gx,&gy);
    /* Renderer remains on the fast 8-world-unit grid so its packed 12+12-bit
     * transformed-vertex cache still fits SRAM.  Collision/topology below use
     * the full 4-unit Build geometry instead. */
    *x=(int16_t)(gx/2);
    *y=(int16_t)(gy/2);
#elif DOOM_COMPACT_MAP
    const uint32_t p=(uint32_t)pgm_read_byte(&doom_vertices[index].b0) |
                     ((uint32_t)pgm_read_byte(&doom_vertices[index].b1)<<8) |
                     ((uint32_t)pgm_read_byte(&doom_vertices[index].b2)<<16);
    *x=doom_sign10((uint16_t)p);
    *y=doom_sign10((uint16_t)(p>>10));
#else
    *x = (int16_t)pgm_read_word(&doom_vertices[index].x);
    *y = (int16_t)pgm_read_word(&doom_vertices[index].y);
#endif
}

static void doom_load_vertex_full(uint16_t index, int16_t *x, int16_t *y)
{
#if DOOM_BUILD_MAP
    build_load_vertex_geom(index,x,y);
    *x=(int16_t)(DOOM_MAP_CENTER_X + (*x)*BUILD_GEOM_PRESCALE);
    *y=(int16_t)(DOOM_MAP_CENTER_Y + (*y)*BUILD_GEOM_PRESCALE);
#else
    doom_load_vertex(index,x,y);
    *x=(int16_t)(DOOM_MAP_CENTER_X + (*x)*DOOM_RUNTIME_PRESCALE);
    *y=(int16_t)(DOOM_MAP_CENTER_Y + (*y)*DOOM_RUNTIME_PRESCALE);
#endif
}

typedef struct {
    uint16_t v1,v2; int8_t ff,fc,bf,bc; uint8_t flags,door_roles;
} DoomSegRuntime;

static void doom_load_seg(uint16_t index, DoomSegRuntime *s)
{
#if DOOM_BUILD_MAP
    const uint16_t front=build_sector_for_wall(index);
    const uint16_t meta=build_wall_meta(index);
    const uint16_t back=(uint16_t)(meta&0x01ffu);
    s->v1=index;
    s->v2=build_wall_point2(index,front);
    build_load_sector(front,NULL,NULL,&s->ff,&s->fc);
    s->bf=s->ff;s->bc=s->fc;
    s->flags=DOOM_SEG_SOLID;
    {
        const uint8_t front_attr=build_sector_flags_fast(front);
        if(front_attr&2u) s->flags|=BUILD_SEG_FRONT_SKY;
        if(front_attr&1u) s->flags|=BUILD_SEG_FRONT_SLOPE;
    }
    if(back<BUILD_SECTOR_COUNT){
        build_load_sector(back,NULL,NULL,&s->bf,&s->bc);
        s->flags=(uint8_t)((s->flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_FRONT_SLOPE))|DOOM_SEG_TWOSIDED);
        if(build_sector_sky_ceiling(back)) s->flags|=BUILD_SEG_BACK_SKY;
        if(build_sector_floor_slope(back)) s->flags|=BUILD_SEG_BACK_SLOPE;
        if(s->bc<=s->ff || s->bf>=s->fc) s->flags|=DOOM_SEG_SOLID;
    }
    {
        const uint8_t fm=build_mover_role_for_sector(front);
        const uint8_t bm=(back<BUILD_SECTOR_COUNT)?build_mover_role_for_sector(back):0u;
        s->door_roles=(uint8_t)(fm | (uint8_t)(bm<<4));
    }
#elif DOOM_COMPACT_MAP
    const uint32_t p=(uint32_t)pgm_read_byte(&doom_segs[index].vb0) |
                     ((uint32_t)pgm_read_byte(&doom_segs[index].vb1)<<8) |
                     ((uint32_t)pgm_read_byte(&doom_segs[index].vb2)<<16);
    s->v1=(uint16_t)(p&0x03ffu);
    s->v2=(uint16_t)((p>>10)&0x03ffu);
#else
    s->v1 = pgm_read_word(&doom_segs[index].v1);
    s->v2 = pgm_read_word(&doom_segs[index].v2);
#endif
#if !DOOM_BUILD_MAP
    s->ff = (int8_t)pgm_read_byte(&doom_segs[index].ff);
    s->fc = (int8_t)pgm_read_byte(&doom_segs[index].fc);
    s->bf = (int8_t)pgm_read_byte(&doom_segs[index].bf);
    s->bc = (int8_t)pgm_read_byte(&doom_segs[index].bc);
    s->flags = pgm_read_byte(&doom_segs[index].flags);
    s->door_roles = pgm_read_byte(&doom_segs[index].door_roles);
#endif
}

static void doom_apply_dynamic_seg(DoomSegRuntime *s)
{
#if DOOM_BUILD_MAP
    /* Swinging Build doors are deliberately represented as vertical Doom-style
     * doors. Only their ceiling moves; every other Duke moving-sector effect
     * remains omitted. */
    const uint8_t fm=(uint8_t)(s->door_roles & 0x0fu);
    const uint8_t bm=(uint8_t)(s->door_roles >> 4);
    if(fm && fm<=12u) s->fc=doom_door_ceil_ps((uint8_t)(fm-1u));
    else if(fm>=13u) s->ff=doom_lift_floor_ps((uint8_t)(fm-13u));
    if(bm && bm<=12u) s->bc=doom_door_ceil_ps((uint8_t)(bm-1u));
    else if(bm>=13u) s->bf=doom_lift_floor_ps((uint8_t)(bm-13u));
    /* The static loader marks a collapsed two-sided door as SOLID.  Once its
     * dynamic ceiling rises that cached bit must be recomputed, otherwise the
     * renderer and collision code continue treating an audibly opening door as
     * a permanent wall. One-sided/explicit blocking Build walls remain solid. */
    if(s->flags&DOOM_SEG_TWOSIDED){
        s->flags=(uint8_t)(s->flags&~DOOM_SEG_SOLID);
        if(s->bc<=s->ff || s->bf>=s->fc) s->flags|=DOOM_SEG_SOLID;
    }
#else
    const uint8_t fd=(uint8_t)(s->door_roles & 0x0fu);
    const uint8_t bd=(uint8_t)(s->door_roles >> 4);
    const uint8_t lr=(uint8_t)((s->flags&DOOM_SEG_LIFT_ID_MASK)>>4);
    if(fd) s->fc=doom_door_ceil_ps((uint8_t)(fd-1u));
    if(bd) s->bc=doom_door_ceil_ps((uint8_t)(bd-1u));
    if(lr){
        const int8_t floor=doom_lift_floor_ps((uint8_t)(lr-1u));
        if(s->flags&DOOM_SEG_LIFT_BACK) s->bf=floor;
        else s->ff=floor;
    }
#endif
}

static uint8_t doom_seg_blocking(const DoomSegRuntime *s)
{
#if DOOM_BUILD_MAP
    if(s->flags&DOOM_SEG_SOLID) return 1u;
    if(s->flags&DOOM_SEG_TWOSIDED){
        const int8_t high_floor=(s->ff>s->bf)?s->ff:s->bf;
        const int8_t low_ceil=(s->fc<s->bc)?s->fc:s->bc;
        if(high_floor>=low_ceil) return 1u;
    }
    return 0u;
#else
    uint8_t solid=(uint8_t)(s->flags & DOOM_SEG_SOLID);
    if((s->flags & DOOM_SEG_TWOSIDED) &&
       (s->door_roles || (s->flags&DOOM_SEG_LIFT_ID_MASK)))
        solid=(uint8_t)(s->bc <= s->ff || s->bf >= s->fc);
    return solid!=0u;
#endif
}

/* Movement collision is vertical-aware. Two-sided linedef flags are not used
 * as an artificial blocker: the actual floor/ceiling opening decides whether
 * the player's vertical capsule can pass. This intentionally makes jumpable
 * windows/ledges possible even if the original linedef was flagged blocking. */
static uint8_t doom_seg_blocks_player(const DoomSegRuntime *s,const DoomPlayer *p,
                                      int8_t source_floor)
{
    int8_t high_floor,low_ceil;
    int16_t fit_z88=p->z88;
    if(!(s->flags & DOOM_SEG_TWOSIDED)) return 1u;
    high_floor=(s->ff>s->bf)?s->ff:s->bf;
    low_ceil=(s->fc<s->bc)?s->fc:s->bc;
    if(high_floor>=low_ceil) return 1u;

    if(high_floor>source_floor){
        const int8_t rise=(int8_t)(high_floor-source_floor);
        const int16_t high88=(int16_t)((int16_t)high_floor*256);
        if(fit_z88<high88){
            if(p->on_ground && rise<=DOOM_MAX_STEP_PS){
                fit_z88=high88;
            }else{
#if DOOM_BUILD_MAP
                /* Horizontal collision is evaluated before the matching 30 Hz
                 * vertical update.  Duke's outside-theater window is only four
                 * world units deep, so waiting for the *previous* frame's feet
                 * position leaves too little time to cross it.  Use the same
                 * closed-form next-Z as doom_update_player_z(), plus a tiny
                 * two-unit airborne ledge/mantle allowance.  The actual Z is
                 * still resolved by the normal vertical physics immediately
                 * after XY movement. */
                if(!p->on_ground && p->vz88>0){
                    int16_t next88=(int16_t)(p->z88+(int16_t)(p->vz88*2)-DOOM_GRAVITY88);
                    if((int32_t)next88+(2L<<8)>=high88) fit_z88=high88;
                    else return 1u;
                }else
#endif
                return 1u;
            }
        }
    }
    if((int32_t)fit_z88+((int16_t)doom_player_collision_height(p)<<8) >
       ((int16_t)low_ceil*256)){
#if DOOM_BUILD_MAP
        /* Automatic Duke crouch: if standing/air-tuck will not fit but the
         * four-unit crouched capsule does, allow the portal.  This makes low
         * bathroom vents usable without dedicating another controller button. */
        if((int32_t)fit_z88+((int16_t)DOOM_PLAYER_CROUCH_HEIGHT_PS<<8) <=
           ((int16_t)low_ceil*256)) return 0u;
#endif
        return 1u;
    }
    return 0u;
}

typedef struct { int16_t x,y,dx,dy; uint16_t child0,child1; } DoomNodeRuntime;

#if DOOM_COMPACT_MAP
static uint16_t doom_unpack_child10(uint16_t v)
{
    return (v&0x0200u)?(uint16_t)(DOOM_NF_SUBSECTOR|(v&0x01ffu)):(uint16_t)(v&0x01ffu);
}
#endif

static void doom_load_node(uint16_t index, DoomNodeRuntime *n)
{
    n->x = (int16_t)pgm_read_word(&doom_nodes[index].x);
    n->y = (int16_t)pgm_read_word(&doom_nodes[index].y);
#if DOOM_COMPACT_MAP
  #if DOOM_NODE_DIR8
    n->dx = (int8_t)pgm_read_byte(&doom_nodes[index].dx);
    n->dy = (int8_t)pgm_read_byte(&doom_nodes[index].dy);
  #else
    n->dx = (int16_t)pgm_read_word(&doom_nodes[index].dx);
    n->dy = (int16_t)pgm_read_word(&doom_nodes[index].dy);
  #endif
    {
        const uint32_t p=(uint32_t)pgm_read_byte(&doom_nodes[index].cb0) |
                         ((uint32_t)pgm_read_byte(&doom_nodes[index].cb1)<<8) |
                         ((uint32_t)pgm_read_byte(&doom_nodes[index].cb2)<<16);
        n->child0=doom_unpack_child10((uint16_t)(p&0x03ffu));
        n->child1=doom_unpack_child10((uint16_t)((p>>10)&0x03ffu));
    }
#else
    n->dx = (int16_t)pgm_read_word(&doom_nodes[index].dx);
    n->dy = (int16_t)pgm_read_word(&doom_nodes[index].dy);
    n->child0 = pgm_read_word(&doom_nodes[index].child0);
    n->child1 = pgm_read_word(&doom_nodes[index].child1);
#endif
}

static uint8_t doom_point_side(int16_t x, int16_t y, const DoomNodeRuntime *n)
{
    const int32_t dx = (int32_t)x - n->x;
    const int32_t dy = (int32_t)y - n->y;
    return ((int32_t)n->dy * dx - (int32_t)n->dx * dy) > 0 ? 0u : 1u;
}

static int16_t doom_pos_full_x(int32_t x88)
{
    return (int16_t)(DOOM_MAP_CENTER_X + (x88 >> 5));
}

static int16_t doom_pos_full_y(int32_t y88)
{
    return (int16_t)(DOOM_MAP_CENTER_Y + (y88 >> 5));
}

static int16_t doom_player_full_x(void)
{
    return doom_pos_full_x(player_x88);
}

static int16_t doom_player_full_y(void)
{
    return doom_pos_full_y(player_y88);
}

#if DOOM_BUILD_MAP
static int16_t build_bbox_coord_world(const int8_t *p,int16_t center)
{
    const int16_t q=(int16_t)((int8_t)pgm_read_byte(p))*(int16_t)(1u<<BUILD_BBOX_SHIFT);
    return (int16_t)(center + q*BUILD_GEOM_PRESCALE);
}

/* Point-location stays in full gameplay/world coordinates. Dividing the player
 * point down to the compact grid made E1L1's four-world-unit-thick window/door
 * strips effectively have no interior sample. Vertices remain X11/Y11 in flash;
 * expanding them here preserves sub-cell player movement with no map-size cost. */
static uint8_t build_point_in_sector(uint16_t sector,int16_t px,int16_t py)
{
    uint16_t first,loop_start;uint8_t count,inside=0u;
    build_load_sector(sector,&first,&count,NULL,NULL);
    loop_start=first;
    for(uint16_t i=first;i<(uint16_t)(first+count);++i){
        uint16_t j;
        int16_t x1,y1,x2,y2;
        const uint16_t meta=build_wall_meta(i);
        if(meta&BUILD_WALL_LOOP_END) j=loop_start;
        else j=(uint16_t)(i+1u);
        build_load_vertex_geom(i,&x1,&y1);build_load_vertex_geom(j,&x2,&y2);
        x1=(int16_t)(DOOM_MAP_CENTER_X+x1*BUILD_GEOM_PRESCALE);
        y1=(int16_t)(DOOM_MAP_CENTER_Y+y1*BUILD_GEOM_PRESCALE);
        x2=(int16_t)(DOOM_MAP_CENTER_X+x2*BUILD_GEOM_PRESCALE);
        y2=(int16_t)(DOOM_MAP_CENTER_Y+y2*BUILD_GEOM_PRESCALE);
        if(((y1>py)!=(y2>py)) &&
           ((int32_t)px < (int32_t)x1 + ((int32_t)(x2-x1)*(py-y1))/(y2-y1)))
            inside^=1u;
        if(meta&BUILD_WALL_LOOP_END) loop_start=(uint16_t)(i+1u);
    }
    return inside;
}

static uint8_t build_bbox_contains(uint16_t sector,int16_t px,int16_t py)
{
    const BuildSectorBBox *b=&build_sector_bbox[sector];
    const int16_t minx=build_bbox_coord_world(&b->minx,DOOM_MAP_CENTER_X);
    const int16_t maxx=build_bbox_coord_world(&b->maxx,DOOM_MAP_CENTER_X);
    const int16_t miny=build_bbox_coord_world(&b->miny,DOOM_MAP_CENTER_Y);
    const int16_t maxy=build_bbox_coord_world(&b->maxy,DOOM_MAP_CENTER_Y);
    return (uint8_t)(px>=minx && px<=maxx && py>=miny && py<=maxy);
}
#endif

#if DOOM_BUILD_MAP
/* Resolve an XY point while preferring a caller-owned current sector.  This is
 * important for Build maps because the same XY footprint can participate in
 * room-over-room tricks; a global last-search hint is not a valid player-sector
 * state.  Ordinary movement therefore stays in the current polygon until it
 * actually crosses into one of that sector's portal neighbours. */
static uint16_t build_find_sector_xy_hint(uint16_t hint,int16_t px,int16_t py)
{
    if(hint<BUILD_SECTOR_COUNT){
        uint16_t first;uint8_t count;
        if(build_bbox_contains(hint,px,py) && build_point_in_sector(hint,px,py))
            return hint;
        build_load_sector(hint,&first,&count,NULL,NULL);
        for(uint8_t i=0u;i<count;++i){
            const uint16_t nb=(uint16_t)(build_wall_meta((uint16_t)(first+i))&0x01ffu);
            if(nb>=BUILD_SECTOR_COUNT || nb==hint) continue;
            if(build_bbox_contains(nb,px,py) && build_point_in_sector(nb,px,py))
                return nb;
        }
    }
    for(uint16_t sec=0u;sec<BUILD_SECTOR_COUNT;++sec){
        if(sec==hint || !build_bbox_contains(sec,px,py)) continue;
        if(build_point_in_sector(sec,px,py)) return sec;
    }
    return hint<BUILD_SECTOR_COUNT?hint:0u;
}
#endif

static uint16_t doom_find_subsector_xy(int16_t px,int16_t py)
{
#if DOOM_BUILD_MAP
    const uint16_t found=build_find_sector_xy_hint(build_find_hint,px,py);
    if(found<BUILD_SECTOR_COUNT) build_find_hint=found;
    return found;
#else
    uint16_t nid = DOOM_BSP_ROOT;
    while((nid & DOOM_NF_SUBSECTOR) == 0u){
        DoomNodeRuntime n;
        doom_load_node(nid, &n);
        nid = doom_point_side(px, py, &n) ? n.child1 : n.child0;
    }
    return (uint16_t)(nid & 0x7fffu);
#endif
}

static void doom_load_subsector(uint16_t ss,uint8_t *count,uint16_t *first)
{
#if DOOM_BUILD_MAP
    build_load_sector(ss,first,count,NULL,NULL);
#elif DOOM_COMPACT_MAP
    const uint16_t p=pgm_read_word(&doom_ssectors[ss]);
    *first=(uint16_t)(p&0x07ffu);
    *count=(uint8_t)(p>>11);
#else
    *count=pgm_read_byte(&doom_ssectors[ss].count);
    *first=pgm_read_word(&doom_ssectors[ss].first);
#endif
}

static int8_t doom_subsector_floor(uint16_t ss)
{
#if DOOM_BUILD_MAP
    const uint8_t l=build_lift_role_for_sector(ss);
    int8_t floor;
    if(l) return doom_lift_floor_ps((uint8_t)(l-1u));
    build_load_sector(ss,NULL,NULL,&floor,NULL);return floor;
#else
    const uint8_t m=pgm_read_byte(&doom_ss_mover_hurt[ss]);
    const uint8_t l=(uint8_t)((m>>4)&0x07u);
    if(l) return doom_lift_floor_ps((uint8_t)(l-1u));
    return (int8_t)pgm_read_byte(&doom_ss_floor[ss]);
#endif
}

static int8_t doom_subsector_ceil(uint16_t ss)
{
#if DOOM_BUILD_MAP
    const uint8_t d=build_door_role_for_sector(ss);
    int8_t ceil;
    if(d) return doom_door_ceil_ps((uint8_t)(d-1u));
    build_load_sector(ss,NULL,NULL,NULL,&ceil);return ceil;
#else
    const uint8_t d=(uint8_t)(pgm_read_byte(&doom_ss_mover_hurt[ss])&0x0fu);
    if(d) return doom_door_ceil_ps((uint8_t)(d-1u));
    return (int8_t)pgm_read_byte(&doom_ss_ceil[ss]);
#endif
}

static uint8_t doom_subsector_hurt(uint16_t ss)
{
#if DOOM_BUILD_MAP
    (void)ss;return 0u;
#else
    return (uint8_t)(pgm_read_byte(&doom_ss_mover_hurt[ss])>>7);
#endif
}

static int8_t doom_player_z_ps(const DoomPlayer *p)
{
    return (int8_t)doom_round_shift8(p->z88);
}

static int16_t doom_sin8(uint8_t a)
{
#if DOOM_COMPACT_MAP
    const uint8_t q=(uint8_t)(a>>6),i=(uint8_t)(a&63u);
    int16_t v;
    if(q==0u) v=(int16_t)pgm_read_word(&doom_sin_q[i]);
    else if(q==1u) v=(int16_t)pgm_read_word(&doom_sin_q[64u-i]);
    else if(q==2u) v=(int16_t)-((int16_t)pgm_read_word(&doom_sin_q[i]));
    else v=(int16_t)-((int16_t)pgm_read_word(&doom_sin_q[64u-i]));
    return v;
#else
    return (int16_t)pgm_read_word(&doom_sin256[a]);
#endif
}

/* 10-bit angle lookup (1024 steps/turn) interpolated from the compact 256-step
 * sine source. This costs two table reads only when the low two angle bits are
 * non-zero; exact quarter-byte angles retain the old path. */
static int16_t doom_sin10(uint16_t a)
{
    const uint8_t base=(uint8_t)((a>>2)&0xffu);
    const uint8_t frac=(uint8_t)(a&3u);
    int16_t v0;
    if(!frac) return doom_sin8(base);
    v0=doom_sin8(base);
    {
        const int16_t v1=doom_sin8((uint8_t)(base+1u));
        const int16_t d=(int16_t)(v1-v0);
        if(d>=0) return (int16_t)(v0+(int16_t)((d*frac+2)/4));
        return (int16_t)(v0-(int16_t)(((-d)*frac+2)/4));
    }
}

static uint16_t doom_angle_add(uint16_t a,int16_t delta)
{
    return (uint16_t)((a+(uint16_t)delta)&DOOM_ANGLE_MASK);
}

static int8_t doom_clamp_pitch_q4(int16_t q4)
{
    if(q4>63) return 63;
    if(q4<-64) return -64;
    return (int8_t)q4;
}

/* Y shear maps directly to a perspective ray slope. With Fx=64 and the
 * renderer's 4/5 vertical scale, dz/depth = shear_px*5/256. Because q4 is
 * quarter-pixels, a horizontal WAD distance d changes Z (8.8 prescaled) by
 * d*q4*5/32. This keeps firing aligned with the screen center. */
static int16_t doom_pitch_dz88(int16_t distance_wad,int8_t pitch_q4)
{
    return (int16_t)(((int32_t)distance_wad*(int16_t)pitch_q4*5) / 32);
}

static void doom_prepare_view(void)
{
#if DOOM_BUILD_MAP && BUILD_SECURITY_CAMERA_COUNT > 0
    if(build_camera_active){
        const BuildSecurityCamera *cam=&build_security_cameras[build_camera_index%BUILD_SECURITY_CAMERA_COUNT];
        const int16_t wx=(int16_t)pgm_read_word(&cam->x);
        const int16_t wy=(int16_t)pgm_read_word(&cam->y);
        const int32_t x88=((int32_t)(wx-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        const int32_t y88=((int32_t)(wy-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        const uint16_t a=(uint16_t)((uint16_t)pgm_read_byte(&cam->angle)<<2);
        view_sin=doom_sin10(a);
        view_cos=doom_sin10(doom_angle_add(a,DOOM_ANGLE_QUARTER));
        player_x_int=(int16_t)(x88>>8);player_y_int=(int16_t)(y88>>8);
        view_shear_px=0;
        {
            const int16_t pxf=(int16_t)(uint8_t)x88;
            const int16_t pyf=(int16_t)(uint8_t)y88;
            frac_vx=(int16_t)(-doom_frac_mul(pxf,view_sin)+doom_frac_mul(pyf,view_cos));
            frac_vy=(int16_t)(-doom_frac_mul(pxf,view_cos)-doom_frac_mul(pyf,view_sin));
        }
        eye_z88=(int16_t)((int16_t)(int8_t)pgm_read_byte(&cam->z)<<8);
        return;
    }
#endif
    view_sin = doom_sin10(player_angle);
    view_cos = doom_sin10(doom_angle_add(player_angle,DOOM_ANGLE_QUARTER));
    player_x_int = (int16_t)(player_x88 >> 8);
    player_y_int = (int16_t)(player_y88 >> 8);
    view_shear_px=(int8_t)(view_shear_q4/4);

    /* Vertex fractions are zero, so relative fractional XY is simply the
     * negative player fraction. Fold that into two constants once per frame. */
    {
        const int16_t pxf = (int16_t)(uint8_t)player_x88;
        const int16_t pyf = (int16_t)(uint8_t)player_y88;
        frac_vx = (int16_t)(-doom_frac_mul(pxf, view_sin)
                            + doom_frac_mul(pyf, view_cos));
        frac_vy = (int16_t)(-doom_frac_mul(pxf, view_cos)
                            - doom_frac_mul(pyf, view_sin));
    }

    {
        const DoomPlayer *vp=&players[local_slot];
        int16_t eye88=(int16_t)(DOOM_EYE_HEIGHT_PS<<8);
#if DOOM_BUILD_MAP
        if(vp->on_ground && player_ss[local_slot]<BUILD_SECTOR_COUNT){
            const int16_t room=((int16_t)doom_subsector_ceil(player_ss[local_slot])-(int16_t)doom_subsector_floor(player_ss[local_slot]));
            if(room<DOOM_PLAYER_HEIGHT_PS) eye88=(int16_t)(2<<8);
        }
#endif
        if(vp->respawn_ticks){
            uint8_t age=vp->respawn_ticks;
            if(age>DOOM_DEATH_EYE_DROP_TICKS) age=DOOM_DEATH_EYE_DROP_TICKS;
            eye88=(int16_t)(eye88-
                  ((int32_t)((DOOM_EYE_HEIGHT_PS-DOOM_DEATH_EYE_MIN_PS)<<8)*age)/
                  DOOM_DEATH_EYE_DROP_TICKS);
            if(eye88<(DOOM_DEATH_EYE_MIN_PS<<8)) eye88=(DOOM_DEATH_EYE_MIN_PS<<8);
        }
        /* Keep fractional player/camera Z. Besides making jumps smoother, this
         * makes the death view actually sink a little every rendered frame
         * instead of stepping through six integer eye heights. */
        eye_z88=(int16_t)(vp->z88+eye88);
    }
}

static ViewPoint doom_to_view(int16_t wx, int16_t wy)
{
    const int16_t dx = (int16_t)(wx - player_x_int);
    const int16_t dy = (int16_t)(wy - player_y_int);
    int32_t vx88 = (int32_t)dx * view_sin - (int32_t)dy * view_cos + frac_vx;
    int32_t vy88 = (int32_t)dx * view_cos + (int32_t)dy * view_sin + frac_vy;
    ViewPoint p;
    p.vx = doom_round_shift8(vx88);
    p.vy = doom_round_shift8(vy88);
    return p;
}

static uint8_t doom_near_clip(ViewPoint *a, ViewPoint *b)
{
    if(a->vy < DOOM_NEAR && b->vy < DOOM_NEAR) return 0u;
    if(a->vy >= DOOM_NEAR && b->vy >= DOOM_NEAR) return 1u;

    if(a->vy < DOOM_NEAR){
        const int16_t den = (int16_t)(b->vy - a->vy);
        const int16_t num = (int16_t)(DOOM_NEAR - a->vy);
        if(den == 0) return 0u;
        a->vx = (int16_t)(a->vx + ((int32_t)(b->vx - a->vx) * num) / den);
        a->vy = DOOM_NEAR;
    }else{
        const int16_t den = (int16_t)(a->vy - b->vy);
        const int16_t num = (int16_t)(DOOM_NEAR - b->vy);
        if(den == 0) return 0u;
        b->vx = (int16_t)(b->vx + ((int32_t)(a->vx - b->vx) * num) / den);
        b->vy = DOOM_NEAR;
    }
    return 1u;
}

static uint16_t doom_depth_scale(int16_t vy)
{
    if(vy < 1) vy = 1;
    if(vy > 1023) vy = 1023;
#if DOOM_BUILD_MAP
    if(vy<65) return pgm_read_word(&doom_recip_near16[(uint8_t)vy]);
    if(vy<128) return pgm_read_byte(&doom_recip_near8[(uint8_t)(vy-65)]);
    return pgm_read_byte(&doom_recip_far[(uint8_t)(((uint16_t)vy-128u)>>2)]);
#elif DOOM_COMPACT_MAP
    if(vy<128) return pgm_read_word(&doom_recip_near[(uint8_t)vy]);
    return pgm_read_word(&doom_recip_far[(uint8_t)(((uint16_t)vy-128u)>>2)]);
#else
    return pgm_read_word(&doom_recip64_88[(uint16_t)vy]);
#endif
}

static int16_t doom_project_x(int16_t vx, uint16_t scale)
{
    return (int16_t)(DOOM_HALF_W + doom_round_shift8((int32_t)vx * scale));
}

static int16_t doom_project_y(int8_t z, uint16_t scale)
{
    /* The source renderer's Z values already contain the 1.2 aspect
     * correction. Scaling 256x160 -> 128x64 makes Fy/Fx = 4/5. */
    int16_t q = doom_round_shift16(((int32_t)((int16_t)z<<8)-eye_z88) * scale);
    int16_t yoff;
    if(q >= 0) yoff = (int16_t)((q * 4 + 2) / 5);
    else yoff = (int16_t)(-(((-q) * 4 + 2) / 5));
    return (int16_t)(DOOM_HALF_H + view_shear_px - yoff);
}

static int16_t doom_project_y88(int16_t z88,uint16_t scale)
{
    int16_t q=doom_round_shift16((int32_t)(z88-eye_z88)*scale);
    int16_t yoff;
    if(q>=0) yoff=(int16_t)((q*4+2)/5);
    else yoff=(int16_t)(-(((-q)*4+2)/5));
    return (int16_t)(DOOM_HALF_H+view_shear_px-yoff);
}

static int16_t doom_lerp_y(int16_t x0, int16_t y0,
                           int16_t x1, int16_t y1, int16_t x)
{
    const int16_t dx = (int16_t)(x1 - x0);
    if(dx == 0) return y0;
    return (int16_t)(y0 + ((int32_t)(y1 - y0) * (x - x0)) / dx);
}

typedef struct {
    int16_t y;
    uint16_t den;
    uint16_t rem;
    uint16_t err;
    uint16_t whole;
    int8_t sign;
} DoomYStep;

/* Set up a linearly interpolated integer Y walk over `dx` X intervals.
 * The expensive divide is 16-bit and happens once; stepping is add/compare. */
static void doom_ystep_init(DoomYStep *st, int16_t y0, int16_t y1, uint16_t dx)
{
    int16_t dy = (int16_t)(y1 - y0);
    uint16_t ady;
    st->y = y0;
    st->den = dx;
    st->err = (uint16_t)(dx >> 1);
    if(dy < 0){
        st->sign = -1;
        ady = (uint16_t)(-(int32_t)dy);
    }else{
        st->sign = 1;
        ady = (uint16_t)dy;
    }
    if(dx == 0u){
        st->whole = 0u;
        st->rem = 0u;
#if DOOM_BUILD_MAP
    }else if(dx == 1u){
        st->whole = ady;
        st->rem = 0u;
    }else if(dx < DOOM_SCREEN_W){
        /* floor(65536/dx) gives a quotient at most one low for 16-bit ady.
         * One 16x16 multiply plus a single correction is much cheaper on AVR
         * than libgcc's general 16-bit divide/mod pair. */
        const uint16_t recip=pgm_read_word(&build_span_recip16[(uint8_t)(dx-2u)]);
        uint16_t q=(uint16_t)(((uint32_t)ady*recip)>>16);
        uint16_t rem=(uint16_t)(ady-q*dx);
        if(rem>=dx){ ++q; rem=(uint16_t)(rem-dx); }
        st->whole=q;
        st->rem=rem;
#endif
    }else{
        st->whole = (uint16_t)(ady / dx);
        st->rem = (uint16_t)(ady % dx);
    }
}

static void doom_ystep_next(DoomYStep *st)
{
    if(st->den == 0u) return;
    if(st->whole){
        if(st->sign > 0) st->y = (int16_t)(st->y + st->whole);
        else st->y = (int16_t)(st->y - st->whole);
    }
    st->err = (uint16_t)(st->err + st->rem);
    if(st->err >= st->den){
        st->err = (uint16_t)(st->err - st->den);
        st->y = (int16_t)(st->y + st->sign);
    }
}

static void doom_clip_reset(void)
{
    for(uint8_t x=0u;x<DOOM_SCREEN_W;++x){
        clip_top[x]=0u;
        clip_bottom[x]=(uint8_t)(DOOM_SCREEN_H-1);
    }
    for(uint8_t i=0u;i<(DOOM_SCREEN_W/8u);++i) clip_open_mask[i]=0xffu;
    clip_open_count=DOOM_SCREEN_W;
}

static void doom_close_column(uint8_t x)
{
    const uint8_t bit=(uint8_t)(1u<<(x&7u));
    uint8_t *m=&clip_open_mask[x>>3];
    if(*m&bit){ *m=(uint8_t)(*m&~bit); --clip_open_count; }
    clip_top[x]=DOOM_SCREEN_H;
    clip_bottom[x]=0u;
}

static uint8_t doom_range_has_gap(int16_t x0,int16_t x1)
{
    int16_t lo=x0<x1?x0:x1;
    int16_t hi=x0<x1?x1:x0;
    uint8_t b0,b1;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
#if DOOM_BUILD_MAP
    if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
    if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
#endif
    if(lo>hi || !clip_open_count) return 0u;
    b0=(uint8_t)lo>>3; b1=(uint8_t)hi>>3;
    if(b0==b1){
        const uint8_t left=(uint8_t)(0xffu<<((uint8_t)lo&7u));
        const uint8_t right=(uint8_t)(0xffu>>(7u-((uint8_t)hi&7u)));
        return (uint8_t)((clip_open_mask[b0]&(left&right))!=0u);
    }
    if(clip_open_mask[b0]&(uint8_t)(0xffu<<((uint8_t)lo&7u))) return 1u;
    for(uint8_t b=(uint8_t)(b0+1u);b<b1;++b) if(clip_open_mask[b]) return 1u;
    return (uint8_t)((clip_open_mask[b1]&(uint8_t)(0xffu>>(7u-((uint8_t)hi&7u))))!=0u);
}

/* Draw a projected line only where it falls inside the current portal
 * aperture.  X is sampled once per screen column; vertical lines are clipped
 * exactly.  Runs are handed to Mode 23's assembly Bresenham line routine. */
static void doom_draw_visible_line(int16_t x0,int16_t y0,
                                   int16_t x1,int16_t y1)
{
    int16_t lo,hi,ylo,yhi;
    DoomYStep ys;

    if(x0==x1){
        int16_t t,b,a,c;
        if(x0<0 || x0>=DOOM_SCREEN_W) return;
#if DOOM_BUILD_MAP
        if(x0<(int16_t)build_clip_lo || x0>(int16_t)build_clip_hi) return;
#endif
        t=clip_top[(uint8_t)x0];
        b=clip_bottom[(uint8_t)x0];
        if(t>b) return;
        a=y0<y1?y0:y1;
        c=y0<y1?y1:y0;
        if(a<t) a=t;
        if(c>b) c=b;
        if(a<=c) ArduboyDrawLine(x0,a,x0,c,DOOM_LINE_WHITE);
        return;
    }

    if(x0>x1){
        int16_t t;
        t=x0;x0=x1;x1=t;
        t=y0;y0=y1;y1=t;
    }
    lo=x0<0?0:x0;
    hi=x1>=DOOM_SCREEN_W?DOOM_SCREEN_W-1:x1;
#if DOOM_BUILD_MAP
    if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
    if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
#endif
    if(lo>hi) return;
    ylo=(lo==x0)?y0:doom_lerp_y(x0,y0,x1,y1,lo);
    yhi=(hi==x1)?y1:doom_lerp_y(x0,y0,x1,y1,hi);
    doom_ystep_init(&ys,ylo,yhi,(uint16_t)(hi-lo));

    {
        uint8_t in_run=0u;
        int16_t run_x=0,run_y=0,prev_x=0,prev_y=0;
        for(int16_t x=lo;x<=hi;++x){
            const int16_t y=ys.y;
            const uint8_t ux=(uint8_t)x;
            const uint8_t visible=(clip_top[ux]<=clip_bottom[ux] &&
                                   y>=(int16_t)clip_top[ux] &&
                                   y<=(int16_t)clip_bottom[ux]);
            if(visible){
                if(!in_run){ run_x=x; run_y=y; in_run=1u; }
                prev_x=x; prev_y=y;
            }else if(in_run){
                ArduboyDrawLine(run_x,run_y,prev_x,prev_y,DOOM_LINE_WHITE);
                in_run=0u;
            }
            doom_ystep_next(&ys);
        }
        if(in_run) ArduboyDrawLine(run_x,run_y,prev_x,prev_y,DOOM_LINE_WHITE);
    }
}

static void doom_mark_solid(int16_t x0,int16_t x1)
{
    int16_t lo=x0<x1?x0:x1;
    int16_t hi=x0<x1?x1:x0;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
#if DOOM_BUILD_MAP
    if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
    if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
#endif
    for(;lo<=hi;++lo) doom_close_column((uint8_t)lo);
}

#if DOOM_PORTAL_HLR
/* Intersect the current aperture with a projected two-sided portal opening.
 * top0/top1 are the lower of the two ceilings in screen Y (larger Y wins),
 * bottom0/bottom1 are the higher of the two floors (smaller Y wins). */
static void doom_tighten_portal(int16_t x0,int16_t x1,
                                int16_t top0,int16_t top1,
                                int16_t bottom0,int16_t bottom1)
{
    int16_t lo,hi,tlo,thi,blo,bhi;
    DoomYStep ts,bs;
    if(x0>x1){
        int16_t t;
        t=x0;x0=x1;x1=t;
        t=top0;top0=top1;top1=t;
        t=bottom0;bottom0=bottom1;bottom1=t;
    }
    if(x0==x1){
        lo=hi=x0;
        tlo=thi=top0;
        blo=bhi=bottom0;
    }else{
        lo=x0<0?0:x0;
        hi=x1>=DOOM_SCREEN_W?DOOM_SCREEN_W-1:x1;
#if DOOM_BUILD_MAP
        if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
        if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
#endif
        if(lo>hi) return;
        tlo=(lo==x0)?top0:doom_lerp_y(x0,top0,x1,top1,lo);
        thi=(hi==x1)?top1:doom_lerp_y(x0,top0,x1,top1,hi);
        blo=(lo==x0)?bottom0:doom_lerp_y(x0,bottom0,x1,bottom1,lo);
        bhi=(hi==x1)?bottom1:doom_lerp_y(x0,bottom0,x1,bottom1,hi);
    }
#if DOOM_BUILD_MAP
    if(lo<(int16_t)build_clip_lo || hi>(int16_t)build_clip_hi) return;
#endif
    if(lo<0 || lo>=DOOM_SCREEN_W || hi<0) return;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    doom_ystep_init(&ts,tlo,thi,(uint16_t)(hi-lo));
    doom_ystep_init(&bs,blo,bhi,(uint16_t)(hi-lo));
    for(int16_t x=lo;x<=hi;++x){
        const uint8_t ux=(uint8_t)x;
        int16_t nt=ts.y;
        int16_t nb=bs.y;
        if(clip_top[ux] <= clip_bottom[ux]){
            if(nt<0) nt=0;
            if(nb>=DOOM_SCREEN_H) nb=DOOM_SCREEN_H-1;
            if(nt>=DOOM_SCREEN_H || nb<0 || nt>nb){
                doom_close_column(ux);
            }else{
                if(nt>(int16_t)clip_top[ux]) clip_top[ux]=(uint8_t)nt;
                if(nb<(int16_t)clip_bottom[ux]) clip_bottom[ux]=(uint8_t)nb;
                if(clip_top[ux]>clip_bottom[ux]){
                    doom_close_column(ux);
                }
            }
        }
        doom_ystep_next(&ts);
        doom_ystep_next(&bs);
    }
}
#endif

static uint8_t doom_front_facing(int16_t x1, int16_t y1,
                                 int16_t x2, int16_t y2)
{
#if DOOM_BUILD_MAP
    /* Pass 31 reflects Build's +Y-south coordinate system in the packer so
     * UzeDuke uses the same +Y-north / CCW convention as the inherited Doom
     * movement and view math. Reflection reverses polygon winding too. */
    const int16_t dx = (int16_t)(x2 - x1);
    const int16_t dy = (int16_t)(y2 - y1);
    const int32_t cross = (int32_t)dy * (player_x_int - x1)
                        - (int32_t)dx * (player_y_int - y1);
#if defined(BUILD_COORD_Y_FLIPPED) && BUILD_COORD_Y_FLIPPED
    return cross > 0;
#else
    return cross < 0;
#endif
#else
    const int16_t dx = (int16_t)(x2 - x1);
    const int16_t dy = (int16_t)(y2 - y1);
    const int32_t cross = (int32_t)dy * (player_x_int - x1)
                        - (int32_t)dx * (player_y_int - y1);
    return cross > 0;
#endif
}

static void doom_render_seg(uint16_t si)
{
    DoomSegRuntime s;
    int16_t wx1,wy1,wx2,wy2;
#if DOOM_BUILD_MAP
    build_last_portal_sector=0xffffu;
#endif
    ViewPoint a,b;
    uint16_t sc1,sc2;
    int16_t sx1,sx2;
    int16_t ft1,ft2,fb1,fb2;

    doom_load_seg(si,&s);
    doom_apply_dynamic_seg(&s);
    doom_load_vertex(s.v1,&wx1,&wy1);
    doom_load_vertex(s.v2,&wx2,&wy2);
#if !DOOM_BUILD_MAP
    if(!doom_front_facing(wx1,wy1,wx2,wy2)) return;
#endif

    a=doom_to_view(wx1,wy1); b=doom_to_view(wx2,wy2);
    if(!doom_near_clip(&a,&b)) return;

    /* 90-degree horizontal FOV: x in [-depth,+depth]. */
    if(a.vx < -a.vy && b.vx < -b.vy) return;
    if(a.vx >  a.vy && b.vx >  b.vy) return;

    sc1=doom_depth_scale(a.vy); sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1); sx2=doom_project_x(b.vx,sc2);
    if((sx1 < 0 && sx2 < 0) ||
       (sx1 >= DOOM_SCREEN_W && sx2 >= DOOM_SCREEN_W)) return;
    if(!doom_range_has_gap(sx1,sx2)) return;

    ft1=doom_project_y(s.fc,sc1); ft2=doom_project_y(s.fc,sc2);
    fb1=doom_project_y(s.ff,sc1); fb2=doom_project_y(s.ff,sc2);

    {
        if(doom_seg_blocking(&s)){
#if DOOM_BUILD_MAP
            /* A parallax ceiling is open sky, not a drawable roof edge.  Keep
             * the actual wall sides/floor line so outdoor boundaries remain
             * readable and collision/occlusion stay unchanged. */
            if(!(s.flags&BUILD_SEG_FRONT_SKY))
#endif
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,fb1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,fb2);
            doom_mark_solid(sx1,sx2);
            return;
        }
    }

    {
        const int16_t bt1=doom_project_y(s.bc,sc1);
        const int16_t bt2=doom_project_y(s.bc,sc2);
        const int16_t bb1=doom_project_y(s.bf,sc1);
        const int16_t bb2=doom_project_y(s.bf,sc2);

        /* Draw wall portions introduced by ceiling/floor height changes while
         * the old aperture is still active.  Build joins two parallax-sky
         * ceilings visually regardless of their numeric ceiling heights;
         * reproduce that useful sky hack by omitting the upper seam entirely. */
#if DOOM_BUILD_MAP
        if((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)) !=
           (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY))
#endif
        {
            if(s.bc < s.fc){
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
                doom_draw_visible_line(sx1,bt1,sx2,bt2);
                if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,bt1);
                if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,bt2);
            }else if(s.bc > s.fc){
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
            }
        }

        if(s.bf > s.ff){
            doom_draw_visible_line(sx1,bb1,sx2,bb2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,bb1,sx1,fb1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,bb2,sx2,fb2);
        }else if(s.bf < s.ff){
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }
#if DOOM_BUILD_MAP
        else if(s.flags&(BUILD_SEG_FRONT_SLOPE|BUILD_SEG_BACK_SLOPE)){
            /* If flattening made a former ramp coplanar with its neighbour,
             * retain its footprint as a structural floor edge. */
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }
#endif

        /* The opening beyond this seg is bounded by the lower ceiling and
         * higher floor.  In screen coordinates that is max(ceiling Y) and
         * min(floor Y), respectively. */
#if DOOM_PORTAL_HLR
        {
            int16_t pt1=ft1>bt1?ft1:bt1;
            int16_t pt2=ft2>bt2?ft2:bt2;
#if DOOM_BUILD_MAP
            /* Two parallax ceilings share an unbounded sky opening.  Do not
             * let their arbitrary sector ceiling heights close the top of the
             * portal aperture after we have intentionally hidden that seam. */
            if((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY))==
               (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)) pt1=pt2=-32767;
#endif
            doom_tighten_portal(sx1,sx2,pt1,pt2,
                                fb1<bb1?fb1:bb1,
                                fb2<bb2?fb2:bb2);
#if DOOM_BUILD_MAP
            /* Reuse the projection we already paid for.  If this two-sided
             * wall still exposes any columns after tightening, publish the
             * child portal to the sector queue instead of transforming the
             * wall a second time in a separate portal-discovery pass. */
            {
                const uint16_t nb=(uint16_t)(build_wall_meta(si)&0x01ffu);
                int16_t lo=sx1<sx2?sx1:sx2;
                int16_t hi=sx1<sx2?sx2:sx1;
                if(nb<BUILD_SECTOR_COUNT){
                    if(lo<0) lo=0;
                    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
                    if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
                    if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
                    if(lo<=hi && doom_range_has_gap(lo,hi)){
                        int16_t d=(a.vy<b.vy)?a.vy:b.vy;
                        if(d<0) d=0;
                        build_last_portal_sector=nb;
                        build_last_portal_lo=(uint8_t)lo;
                        build_last_portal_hi=(uint8_t)hi;
                        build_last_portal_depth=(uint16_t)d;
                    }
                }
            }
#endif
        }
#endif
    }
}


#if DOOM_BUILD_MAP
/* Resolve the endpoint of a local Build wall. Most edges point to the next
 * local wall; only loop-ending edges need the short backwards scan. */
static uint8_t build_wall_point2_local(uint16_t first,uint8_t local,
                                       uint16_t meta,uint8_t complex)
{
    if(!(meta&BUILD_WALL_LOOP_END)) return (uint8_t)(local+1u);
    /* A normal Build sector has exactly one loop, so its final edge always
     * returns to local vertex zero.  Only the 19 multi-loop E1L1 sectors need
     * the backwards loop-start scan.  Passing meta also avoids rereading the
     * current wall's packed neighbour/loop bytes in the render hot path. */
    if(!complex) return 0u;
    while(local){
        --local;
        if(build_wall_meta((uint16_t)(first+local))&BUILD_WALL_LOOP_END)
            return (uint8_t)(local+1u);
    }
    return 0u;
}

#if !DOOM_BUILD_RENDER_BSP
/* Render one Build edge from current-sector cached view coordinates. Front
 * floor/ceiling and sector flags are supplied once per sector; only the back
 * sector needs loading here. This avoids build_sector_for_wall(), front-sector
 * reloads, point2 reconstruction and two fresh world->view transforms per edge. */
static void build_render_wall_fast(uint16_t first,uint8_t local,
                                   int8_t front_floor,int8_t front_ceil,
                                   uint8_t front_attr,uint8_t complex)
{
    const uint16_t si=(uint16_t)(first+local);
    const uint16_t meta=build_wall_meta(si);
    const uint16_t back=(uint16_t)(meta&0x01ffu);
    const uint8_t p2=build_wall_point2_local(first,local,meta,complex);
    DoomSegRuntime s;
    ViewPoint a,b;
    uint16_t sc1,sc2;
    int16_t sx1,sx2,ft1,ft2,fb1,fb2;

    build_last_portal_sector=0xffffu;
    s.v1=si;s.v2=(uint16_t)(first+p2);
    s.ff=front_floor;s.fc=front_ceil;s.bf=front_floor;s.bc=front_ceil;
    s.flags=DOOM_SEG_SOLID;
    s.door_roles=0u;
    if(front_attr&2u) s.flags|=BUILD_SEG_FRONT_SKY;
    if(front_attr&1u) s.flags|=BUILD_SEG_FRONT_SLOPE;
    if(back<BUILD_SECTOR_COUNT){
        const uint8_t back_attr=build_sector_flags_fast(back);
        const uint8_t back_mover=build_mover_role_for_sector(back);
        /* b2/b3 are exactly the packed floor/ceiling bytes.  The old generic
         * build_load_sector() assembled all four bytes even though this hot
         * path needed only heights, then read the mover table twice (door +
         * lift).  Two direct LPMs + one mover nibble are enough. */
        s.bf=(int8_t)pgm_read_byte(&build_sectors[back].b2);
        s.bc=(int8_t)pgm_read_byte(&build_sectors[back].b3);
        if(back_mover && back_mover<=12u)
            s.bc=doom_door_ceil_ps((uint8_t)(back_mover-1u));
        else if(back_mover>=13u && back_mover<=14u)
            s.bf=doom_lift_floor_ps((uint8_t)(back_mover-13u));
        s.flags=(uint8_t)((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_FRONT_SLOPE))|DOOM_SEG_TWOSIDED);
        if(back_attr&2u) s.flags|=BUILD_SEG_BACK_SKY;
        if(back_attr&1u) s.flags|=BUILD_SEG_BACK_SLOPE;
        if(s.bc<=s.ff || s.bf>=s.fc) s.flags|=DOOM_SEG_SOLID;
    }

    build_view_load(local,&a.vx,&a.vy);
    build_view_load(p2,&b.vx,&b.vy);
    if(!doom_near_clip(&a,&b)) return;
    if(a.vx < -a.vy && b.vx < -b.vy) return;
    if(a.vx >  a.vy && b.vx >  b.vy) return;

    sc1=doom_depth_scale(a.vy);sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1);sx2=doom_project_x(b.vx,sc2);
    if((sx1<0 && sx2<0) || (sx1>=DOOM_SCREEN_W && sx2>=DOOM_SCREEN_W)) return;
    if(!doom_range_has_gap(sx1,sx2)) return;

    /* Texture/shade-only Build sector partitions are fully transparent to this
     * wireframe renderer. If floor and effective ceiling match (or both sides
     * are the same open sky) and neither side was a slope, the portal cannot
     * draw or tighten anything: publish its span immediately and skip all four
     * height projections plus the per-column portal walk. */
    if(back<BUILD_SECTOR_COUNT && !(s.flags&DOOM_SEG_SOLID) &&
       s.bf==s.ff && !(s.flags&(BUILD_SEG_FRONT_SLOPE|BUILD_SEG_BACK_SLOPE)) &&
       (s.bc==s.fc || ((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY))==
                       (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)))){
        int16_t lo=sx1<sx2?sx1:sx2;
        int16_t hi=sx1<sx2?sx2:sx1;
        if(lo<0) lo=0;
        if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
        if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
        if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
        if(lo<=hi){
            int16_t d=(a.vy<b.vy)?a.vy:b.vy;
            if(d<0) d=0;
            if(d>255) d=255;
            build_last_portal_sector=back;
            build_last_portal_lo=(uint8_t)lo;
            build_last_portal_hi=(uint8_t)hi;
            build_last_portal_depth=(uint8_t)d;
        }
        return;
    }

    ft1=doom_project_y(s.fc,sc1);ft2=doom_project_y(s.fc,sc2);
    fb1=doom_project_y(s.ff,sc1);fb2=doom_project_y(s.ff,sc2);

    if(doom_seg_blocking(&s)){
        if(!(s.flags&BUILD_SEG_FRONT_SKY)) doom_draw_visible_line(sx1,ft1,sx2,ft2);
        doom_draw_visible_line(sx1,fb1,sx2,fb2);
        if(!(s.flags&DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,fb1);
        if(!(s.flags&DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,fb2);
        doom_mark_solid(sx1,sx2);
        return;
    }

    {
        const int16_t bt1=doom_project_y(s.bc,sc1);
        const int16_t bt2=doom_project_y(s.bc,sc2);
        const int16_t bb1=doom_project_y(s.bf,sc1);
        const int16_t bb2=doom_project_y(s.bf,sc2);

        if((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)) !=
           (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)){
            if(s.bc<s.fc){
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
                doom_draw_visible_line(sx1,bt1,sx2,bt2);
                if(!(s.flags&DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,bt1);
                if(!(s.flags&DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,bt2);
            }else if(s.bc>s.fc){
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
            }
        }

        if(s.bf>s.ff){
            doom_draw_visible_line(sx1,bb1,sx2,bb2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(!(s.flags&DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,bb1,sx1,fb1);
            if(!(s.flags&DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,bb2,sx2,fb2);
        }else if(s.bf<s.ff){
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }else if(s.flags&(BUILD_SEG_FRONT_SLOPE|BUILD_SEG_BACK_SLOPE)){
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }

#if DOOM_PORTAL_HLR
        {
            int16_t pt1=ft1>bt1?ft1:bt1;
            int16_t pt2=ft2>bt2?ft2:bt2;
            int16_t lo=sx1<sx2?sx1:sx2;
            int16_t hi=sx1<sx2?sx2:sx1;
            if((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY))==
               (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)) pt1=pt2=-32767;
            doom_tighten_portal(sx1,sx2,pt1,pt2,
                                fb1<bb1?fb1:bb1,
                                fb2<bb2?fb2:bb2);
            if(back<BUILD_SECTOR_COUNT){
                if(lo<0) lo=0;
                if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
                if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
                if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
                if(lo<=hi && doom_range_has_gap(lo,hi)){
                    int16_t d=(a.vy<b.vy)?a.vy:b.vy;
                    if(d<0) d=0;
                    if(d>255) d=255;
                    build_last_portal_sector=back;
                    build_last_portal_lo=(uint8_t)lo;
                    build_last_portal_hi=(uint8_t)hi;
                    build_last_portal_depth=(uint8_t)d;
                }
            }
        }
#endif
    }
 }
#endif /* !DOOM_BUILD_RENDER_BSP */
#endif

static uint16_t doom_trace_world_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                     int16_t *hx,int16_t *hy);

static void doom_render_player_outline(const DoomPlayer *p,uint16_t ssid)
{
    ViewPoint v;
#if DOOM_ENEMY_FLICKER
    /* Normal opponents use even frames. Spawn-protected opponents use the
     * opposite phase, making invulnerability visible without a new graphic. */
    if(p->spawn_protect){if(!(render_phase&1u)) return;}
    else if(render_phase&1u) return;
#endif
    uint16_t sc;
    int16_t sx,feet,head,neck,chest,hip,half,hh;
    int8_t floor;
    if(!p->active || p->respawn_ticks) return;
    v=doom_to_view((int16_t)(p->x88>>8),(int16_t)(p->y88>>8));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    /* BSP aperture clipping handles normal cross-subsector occlusion. The
     * extra center trace is only needed for the same-subsector one-sided-wall
     * leak case; keeping it conditional makes three-bot rendering practical. */
    if(ssid==player_ss[local_slot] &&
       doom_trace_world_t10(doom_player_full_x(),doom_player_full_y(),
                            doom_pos_full_x(p->x88),doom_pos_full_y(p->y88),
                            NULL,NULL)<1020u) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    if(sx < -16 || sx >= DOOM_SCREEN_W+16) return;
    (void)ssid;
    floor=doom_player_z_ps(p);
    feet=doom_project_y(floor,sc);
    head=doom_project_y((int8_t)(floor+DOOM_PLAYER_HEIGHT_PS),sc);
    if(feet<head){ int16_t t=feet;feet=head;head=t; }
    if(feet==head) feet=(int16_t)(head+1);
    half=doom_round_shift8((int32_t)2*sc);
    if(half<1) half=1;
    if(half>10) half=10;
    hh=half>>1; if(hh<1) hh=1;
    neck=(int16_t)(head + (feet-head)/4);
    chest=(int16_t)(head + (feet-head)*3/7);
    hip=(int16_t)(head + (feet-head)*5/7);
    /* Tiny monochrome Doom-guy silhouette: square head, shoulders/arms,
     * spine, hips and two legs. */
    doom_draw_visible_line((int16_t)(sx-hh),head,(int16_t)(sx+hh),head);
    doom_draw_visible_line((int16_t)(sx-hh),head,(int16_t)(sx-hh),neck);
    doom_draw_visible_line((int16_t)(sx+hh),head,(int16_t)(sx+hh),neck);
    doom_draw_visible_line((int16_t)(sx-hh),neck,(int16_t)(sx+hh),neck);
    doom_draw_visible_line((int16_t)(sx-half),chest,(int16_t)(sx+half),chest);
    doom_draw_visible_line(sx,neck,sx,hip);
    doom_draw_visible_line((int16_t)(sx-half),chest,(int16_t)(sx-hh),hip);
    doom_draw_visible_line((int16_t)(sx+half),chest,(int16_t)(sx+hh),hip);
    doom_draw_visible_line(sx,hip,(int16_t)(sx-half),feet);
    doom_draw_visible_line(sx,hip,(int16_t)(sx+half),feet);
}

static void doom_render_projectile_outline(const DoomProjectile *pr)
{
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy,r;
    v=doom_to_view((int16_t)(pr->x88>>8),(int16_t)(pr->y88>>8));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y88(pr->z88,sc);
    r=doom_round_shift8((int32_t)(pr->type==DOOM_PROJECTILE_ROCKET?2:1)*sc);
    if(r<1) r=1;
    if(r>5) r=5;
    if(pr->type==DOOM_PROJECTILE_ROCKET){
        doom_draw_visible_line((int16_t)(sx-r),sy,sx,(int16_t)(sy-r));
        doom_draw_visible_line(sx,(int16_t)(sy-r),(int16_t)(sx+r),sy);
        doom_draw_visible_line((int16_t)(sx+r),sy,sx,(int16_t)(sy+r));
        doom_draw_visible_line(sx,(int16_t)(sy+r),(int16_t)(sx-r),sy);
    }else{
        doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }
}

static void doom_render_puff_outline(const DoomPuff *pf)
{
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy;
    const uint8_t kind=pf->active;
    v=doom_to_view((int16_t)(pf->x88>>8),(int16_t)(pf->y88>>8));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y88(pf->z88,sc);
    if(kind==DOOM_FX_ROCKET){
        /* Expanding diamond: radius grows as the 20-tick explosion expires. */
        int16_t r=(int16_t)(1u+((20u-(pf->ttl>20u?20u:pf->ttl))>>2));
        if(r>5) r=5;
        doom_draw_visible_line((int16_t)(sx-r),sy,sx,(int16_t)(sy-r));
        doom_draw_visible_line(sx,(int16_t)(sy-r),(int16_t)(sx+r),sy);
        doom_draw_visible_line((int16_t)(sx+r),sy,sx,(int16_t)(sy+r));
        doom_draw_visible_line(sx,(int16_t)(sy+r),(int16_t)(sx-r),sy);
        if((pf->ttl&4u)==0u){
            doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
            doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
        }
    }else if(kind==DOOM_FX_PLASMA){
        /* Plasma impact alternates orthogonal/diagonal sparks. */
        if(render_phase&1u){
            doom_draw_visible_line((int16_t)(sx-2),sy,(int16_t)(sx+2),sy);
            doom_draw_visible_line(sx,(int16_t)(sy-2),sx,(int16_t)(sy+2));
        }else{
            doom_draw_visible_line((int16_t)(sx-2),(int16_t)(sy-2),(int16_t)(sx+2),(int16_t)(sy+2));
            doom_draw_visible_line((int16_t)(sx-2),(int16_t)(sy+2),(int16_t)(sx+2),(int16_t)(sy-2));
        }
    }else if(kind==DOOM_FX_PLAYER_HIT){
        doom_draw_visible_line((int16_t)(sx-2),sy,(int16_t)(sx+2),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-2),sx,(int16_t)(sy+2));
    }else{
        doom_draw_visible_line((int16_t)(sx-1),(int16_t)(sy-1),(int16_t)(sx+1),(int16_t)(sy+1));
        doom_draw_visible_line((int16_t)(sx-1),(int16_t)(sy+1),(int16_t)(sx+1),(int16_t)(sy-1));
    }
}

static void doom_render_pickup_outline(uint8_t id)
{
#if DOOM_PICKUP_COUNT > 0
    const int16_t x=(int16_t)pgm_read_word(&doom_pickups[id].x);
    const int16_t y=(int16_t)pgm_read_word(&doom_pickups[id].y);
    const uint16_t ss=pgm_read_word(&doom_pickups[id].ss);
    const uint8_t kind=pgm_read_byte(&doom_pickups[id].kind);
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy,r;
    v=doom_to_view((int16_t)((x-DOOM_MAP_CENTER_X)/DOOM_RUNTIME_PRESCALE),
                   (int16_t)((y-DOOM_MAP_CENTER_Y)/DOOM_RUNTIME_PRESCALE));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y((int8_t)(doom_subsector_floor(ss)+1),sc);
    r=doom_round_shift8((int32_t)2*sc);if(r<1) r=1;if(r>4) r=4;
    if(kind==DOOM_PICKUP_ARMOR || kind==DOOM_PICKUP_MEGA_ARMOR){
        /* Monochrome shield. Megaarmor adds an inner cross so the two classic
         * armor classes remain distinguishable without color. */
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy-r));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx-r),(int16_t)(sy+1));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy+1));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+1),sx,(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy+1),sx,(int16_t)(sy+r));
        if(kind==DOOM_PICKUP_MEGA_ARMOR){
            doom_draw_visible_line((int16_t)(sx-r+1),sy,(int16_t)(sx+r-1),sy);
            doom_draw_visible_line(sx,(int16_t)(sy-r+1),sx,(int16_t)(sy+r-1));
        }
    }else if(kind==DOOM_PICKUP_STIM || kind==DOOM_PICKUP_MEDI){
        doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }else if(kind==DOOM_PICKUP_ROCKET_WEAPON || kind==DOOM_PICKUP_ROCKET || kind==DOOM_PICKUP_ROCKET_BOX){
        doom_draw_visible_line((int16_t)(sx-r),sy,sx,(int16_t)(sy-r));
        doom_draw_visible_line(sx,(int16_t)(sy-r),(int16_t)(sx+r),sy);
        doom_draw_visible_line((int16_t)(sx+r),sy,sx,(int16_t)(sy+r));
        doom_draw_visible_line(sx,(int16_t)(sy+r),(int16_t)(sx-r),sy);
    }else if(kind==DOOM_PICKUP_PLASMA_WEAPON || kind==DOOM_PICKUP_CELL || kind==DOOM_PICKUP_CELL_PACK){
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy-r));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy-r));
        if(kind==DOOM_PICKUP_PLASMA_WEAPON)
            doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
    }else if(kind==DOOM_PICKUP_CHAINGUN || kind==DOOM_PICKUP_BULLETS || kind==DOOM_PICKUP_BULLET_BOX){
        /* Chaingun/bullets: twin vertical barrels with a small feed line. */
        doom_draw_visible_line((int16_t)(sx-1),(int16_t)(sy-r),(int16_t)(sx-1),(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx+1),(int16_t)(sy-r),(int16_t)(sx+1),(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
        if(kind==DOOM_PICKUP_CHAINGUN)
            doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+r),(int16_t)(sx+r),(int16_t)(sy+r));
    }else{
        /* SSG/shells: a tiny double-barrel / shell-pair glyph. */
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-1),(int16_t)(sx+r),(int16_t)(sy-1));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+1),(int16_t)(sx+r),(int16_t)(sy+1));
        if(kind==DOOM_PICKUP_SSG)
            doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }
#else
    (void)id;
#endif
}


#if DOOM_BUILD_MAP
static void build_render_wall_marker(int16_t x,int16_t y,int8_t z,uint8_t kind)
{
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy,r;
    v=doom_to_view((int16_t)((x-DOOM_MAP_CENTER_X)/DOOM_RUNTIME_PRESCALE),
                   (int16_t)((y-DOOM_MAP_CENTER_Y)/DOOM_RUNTIME_PRESCALE));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);sx=doom_project_x(v.vx,sc);sy=doom_project_y(z,sc);
    r=doom_round_shift8((int32_t)2*sc);if(r<1)r=1;if(r>3)r=3;
    /* Wall switch. Exit/nuke button gets a center cross. */
    doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy-r));
    doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy+r));
    doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy+r));
    doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy-r));
    if(kind==1u){
        doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }
}

/* VIEWSCREEN is a 96x96 Duke wall sprite. E1L1 uses x/y repeat around 22,
 * which is almost exactly a four-runtime-unit square after our Build scaling.
 * Represent it as real wall-plane geometry rather than a screen-space icon:
 * it therefore naturally shrinks, shears and foreshortens with distance.
 * The 5-unit Z span compensates the renderer's 4/5 vertical projection so the
 * panel appears approximately square on screen. */
static void build_render_viewscreen(const BuildViewscreen *vs)
{
    const int16_t cx=(int16_t)pgm_read_word(&vs->x);
    const int16_t cy=(int16_t)pgm_read_word(&vs->y);
    const int8_t cz=(int8_t)pgm_read_byte(&vs->z);
    const uint16_t normal=(uint16_t)((uint16_t)pgm_read_byte(&vs->angle)<<2);
    const uint16_t tangent=doom_angle_add(normal,DOOM_ANGLE_QUARTER);
    const int16_t tx=doom_sin10(doom_angle_add(tangent,DOOM_ANGLE_QUARTER));
    const int16_t ty=doom_sin10(tangent);
    const int16_t hx=doom_round_shift8((int32_t)tx*16);
    const int16_t hy=doom_round_shift8((int32_t)ty*16);
    const int16_t x1=(int16_t)(cx-hx),y1=(int16_t)(cy-hy);
    const int16_t x2=(int16_t)(cx+hx),y2=(int16_t)(cy+hy);
    ViewPoint a=doom_to_view((int16_t)((x1-DOOM_MAP_CENTER_X)/DOOM_RUNTIME_PRESCALE),
                             (int16_t)((y1-DOOM_MAP_CENTER_Y)/DOOM_RUNTIME_PRESCALE));
    ViewPoint b=doom_to_view((int16_t)((x2-DOOM_MAP_CENTER_X)/DOOM_RUNTIME_PRESCALE),
                             (int16_t)((y2-DOOM_MAP_CENTER_Y)/DOOM_RUNTIME_PRESCALE));
    uint16_t sc1,sc2;
    int16_t sx1,sx2,t1,t2,b1,b2;
    if(!doom_near_clip(&a,&b)) return;
    if((a.vx < -a.vy && b.vx < -b.vy) || (a.vx > a.vy && b.vx > b.vy)) return;
    sc1=doom_depth_scale(a.vy);sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1);sx2=doom_project_x(b.vx,sc2);
    t1=doom_project_y88((int16_t)(((int16_t)cz<<8)+640),sc1);
    t2=doom_project_y88((int16_t)(((int16_t)cz<<8)+640),sc2);
    b1=doom_project_y88((int16_t)(((int16_t)cz<<8)-640),sc1);
    b2=doom_project_y88((int16_t)(((int16_t)cz<<8)-640),sc2);

    doom_draw_visible_line(sx1,t1,sx2,t2);
    doom_draw_visible_line(sx2,t2,sx2,b2);
    doom_draw_visible_line(sx2,b2,sx1,b1);
    doom_draw_visible_line(sx1,b1,sx1,t1);

    /* A couple of broken scanlines are enough to read as animated static.
     * They stay inside the projected quadrilateral instead of becoming a HUD
     * symbol, and naturally disappear when the monitor projects to only 1-2 px. */
    if((sx1-sx2>2 || sx2-sx1>2) &&
       ((b1-t1>2)||(t1-b1>2)||(b2-t2>2)||(t2-b2>2))){
        const int16_t ya1=(int16_t)(t1+(b1-t1)/3),ya2=(int16_t)(t2+(b2-t2)/3);
        const int16_t yb1=(int16_t)(t1+((b1-t1)*2)/3),yb2=(int16_t)(t2+((b2-t2)*2)/3);
        const int16_t qx1=(int16_t)(sx1+(sx2-sx1)/4),qx2=(int16_t)(sx1+((sx2-sx1)*3)/4);
        const int16_t qa1=(int16_t)(ya1+(ya2-ya1)/4),qa2=(int16_t)(ya1+((ya2-ya1)*3)/4);
        const int16_t qb1=(int16_t)(yb1+(yb2-yb1)/4),qb2=(int16_t)(yb1+((yb2-yb1)*3)/4);
        if(render_phase&1u){
            doom_draw_visible_line(qx1,qa1,sx2,ya2);
            doom_draw_visible_line(sx1,yb1,qx2,qb2);
        }else{
            doom_draw_visible_line(sx1,ya1,qx2,qa2);
            doom_draw_visible_line(qx1,qb1,sx2,yb2);
        }
        if(render_phase&2u){
            const int16_t mx=(int16_t)((sx1+sx2)/2);
            const int16_t my=(int16_t)((t1+t2+b1+b2)/4);
            doom_draw_visible_line(mx,my,mx,my);
        }
    }
}

static void build_render_map_sprites_for_sector(uint16_t ssid)
{
#if BUILD_SWITCH_COUNT > 0
    for(uint8_t i=0u;i<BUILD_SWITCH_COUNT;++i){
        if(pgm_read_word(&build_switches[i].sector)!=ssid) continue;
        build_render_wall_marker((int16_t)pgm_read_word(&build_switches[i].x),
                                 (int16_t)pgm_read_word(&build_switches[i].y),
                                 (int8_t)pgm_read_byte(&build_switches[i].z),
                                 pgm_read_byte(&build_switches[i].kind));
    }
#endif
#if BUILD_VIEWSCREEN_COUNT > 0
    for(uint8_t i=0u;i<BUILD_VIEWSCREEN_COUNT;++i){
        if(pgm_read_word(&build_viewscreens[i].sector)!=ssid) continue;
        build_render_viewscreen(&build_viewscreens[i]);
    }
#endif
}
#endif

static void doom_prepare_entity_subsectors(void)
{
    for(uint8_t i=0;i<DOOM_MAX_PLAYERS;++i){
        if(!players[i].active) player_ss[i]=0xffffu;
#if !DOOM_BUILD_MAP
        else player_ss[i]=doom_find_subsector_xy(doom_pos_full_x(players[i].x88),doom_pos_full_y(players[i].y88));
#else
        else if(player_ss[i]>=BUILD_SECTOR_COUNT)
            player_ss[i]=build_find_sector_xy_hint(0xffffu,doom_pos_full_x(players[i].x88),doom_pos_full_y(players[i].y88));
#endif
    }
    /* Puffs/explosions never move after spawn. Their sector is assigned once
     * in doom_spawn_effect_full() and cleared when the effect expires, avoiding
     * up to six Build point-in-sector searches on every rendered frame. */
    pickup_render_count=0u;
#if DOOM_PICKUP_COUNT > 0
    {
        uint32_t best_d2[DOOM_PICKUP_RENDER_MAX];
        const int16_t px=doom_player_full_x(),py=doom_player_full_y();
        for(uint8_t k=0u;k<DOOM_PICKUP_RENDER_MAX;++k) best_d2[k]=0xffffffffUL;
        for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
            int16_t x,y,dx,dy; uint32_t d2; uint8_t pos;
            if(doom_pickup_cooldown_get(i)) continue;
            x=(int16_t)pgm_read_word(&doom_pickups[i].x);
            y=(int16_t)pgm_read_word(&doom_pickups[i].y);
            dx=(int16_t)(x-px);dy=(int16_t)(y-py);
            d2=(uint32_t)((int32_t)dx*dx+(int32_t)dy*dy);
            if(d2>(uint32_t)DOOM_PICKUP_RENDER_RANGE*DOOM_PICKUP_RENDER_RANGE) continue;
            pos=pickup_render_count;
            if(pos<DOOM_PICKUP_RENDER_MAX){
                pickup_render_id[pos]=i;best_d2[pos]=d2;++pickup_render_count;
            }else{
                uint8_t worst=0u;
                for(uint8_t k=1u;k<DOOM_PICKUP_RENDER_MAX;++k) if(best_d2[k]>best_d2[worst]) worst=k;
                if(d2<best_d2[worst]){pickup_render_id[worst]=i;best_d2[worst]=d2;}
            }
        }
    }
#endif
}

#if DOOM_BUILD_MAP && BUILD_MIRROR_COUNT > 0
static uint8_t build_mirror_source_side(uint8_t mi,int16_t x,int16_t y)
{
    const uint8_t a=pgm_read_byte(&build_mirrors[mi].axis);
    const uint8_t axis=(uint8_t)(a&0x7fu);
    const uint8_t positive=(uint8_t)((a&0x80u)!=0u);
    const int16_t plane=(axis==0u)?(int16_t)pgm_read_word(&build_mirrors[mi].y1):
                                   (int16_t)pgm_read_word(&build_mirrors[mi].x1);
    const int16_t v=(axis==0u)?y:x;
    return positive?(v>=plane):(v<=plane);
}

static void build_reflect_xy(uint8_t mi,int16_t x,int16_t y,int16_t *rx,int16_t *ry)
{
    const uint8_t axis=(uint8_t)(pgm_read_byte(&build_mirrors[mi].axis)&0x7fu);
    *rx=x;*ry=y;
    if(axis==0u){const int16_t p=(int16_t)pgm_read_word(&build_mirrors[mi].y1);*ry=(int16_t)(p+(p-y));}
    else if(axis==1u){const int16_t p=(int16_t)pgm_read_word(&build_mirrors[mi].x1);*rx=(int16_t)(p+(p-x));}
}

static void build_render_mirror_entities(uint16_t ssid)
{
    for(uint8_t mi=0u;mi<BUILD_MIRROR_COUNT;++mi){
        if(pgm_read_word(&build_mirrors[mi].mirror)!=ssid) continue;
        for(uint8_t pi=0u;pi<DOOM_MAX_PLAYERS;++pi){
            DoomPlayer q;int16_t x,y,rx,ry;
            if(!players[pi].active || players[pi].respawn_ticks) continue;
            x=doom_pos_full_x(players[pi].x88);y=doom_pos_full_y(players[pi].y88);
            if(!build_mirror_source_side(mi,x,y)) continue;
            build_reflect_xy(mi,x,y,&rx,&ry);q=players[pi];
            q.x88=(int32_t)(rx-DOOM_MAP_CENTER_X)<<5;q.y88=(int32_t)(ry-DOOM_MAP_CENTER_Y)<<5;
            doom_render_player_outline(&q,ssid);
        }
        for(uint8_t i=0u;i<DOOM_MAX_PROJECTILES;++i){
            DoomProjectile q;int16_t x,y,rx,ry;
            if(!projectiles[i].active) continue;
            x=doom_pos_full_x(projectiles[i].x88);y=doom_pos_full_y(projectiles[i].y88);
            if(!build_mirror_source_side(mi,x,y)) continue;
            build_reflect_xy(mi,x,y,&rx,&ry);q=projectiles[i];
            q.x88=(int32_t)(rx-DOOM_MAP_CENTER_X)<<5;q.y88=(int32_t)(ry-DOOM_MAP_CENTER_Y)<<5;
            doom_render_projectile_outline(&q);
        }
        for(uint8_t i=0u;i<DOOM_MAX_PUFFS;++i){
            DoomPuff q;int16_t x,y,rx,ry;
            if(!puffs[i].active) continue;
            x=doom_pos_full_x(puffs[i].x88);y=doom_pos_full_y(puffs[i].y88);
            if(!build_mirror_source_side(mi,x,y)) continue;
            build_reflect_xy(mi,x,y,&rx,&ry);q=puffs[i];
            q.x88=(int32_t)(rx-DOOM_MAP_CENTER_X)<<5;q.y88=(int32_t)(ry-DOOM_MAP_CENTER_Y)<<5;
            doom_render_puff_outline(&q);
        }
    }
}
#endif

static void doom_render_entities_for_subsector(uint16_t ssid)
{
    for(uint8_t p=0u;p<DOOM_MAX_PLAYERS;++p)
        if((p!=local_slot
#if DOOM_BUILD_MAP && BUILD_SECURITY_CAMERA_COUNT > 0
            || build_camera_active
#endif
           ) && player_ss[p]==ssid)
            doom_render_player_outline(&players[p],ssid);
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i)
        if(projectiles[i].active && projectiles[i].ss==ssid) doom_render_projectile_outline(&projectiles[i]);
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i)
        if(puff_ss[i]==ssid) doom_render_puff_outline(&puffs[i]);
#if DOOM_PICKUP_COUNT > 0
    for(uint8_t i=0u;i<pickup_render_count;++i){
        const uint8_t id=pickup_render_id[i];
        if(pgm_read_word(&doom_pickups[id].ss)==ssid) doom_render_pickup_outline(id);
    }
#endif
#if DOOM_BUILD_MAP
    build_render_map_sprites_for_sector(ssid);
#endif
#if DOOM_BUILD_MAP && BUILD_MIRROR_COUNT > 0
    build_render_mirror_entities(ssid);
#endif
}

static void doom_render_subsector(uint16_t ssid)
{
    uint8_t count; uint16_t first;
    doom_load_subsector(ssid,&count,&first);
    doom_render_entities_for_subsector(ssid);
    for(uint8_t i=0;i<count;++i) doom_render_seg((uint16_t)(first+i));
}

static uint8_t doom_columns_full(void)
{
    return clip_open_count==0u;
}

#if DOOM_BUILD_MAP && !DOOM_BUILD_RENDER_BSP
static uint8_t build_depth_bucket(int16_t d)
{
    if(d<DOOM_NEAR) d=DOOM_NEAR;
    if(d<64) return (uint8_t)(d>>3);                 /* 8-unit bins  */
    if(d<176) return (uint8_t)(8u+((d-64)>>4));      /* 16-unit bins */
    return 15u;
}

/* Pass 52 resolves the last ambiguous ordering case without touching the hot
 * path for normal room walls.  For two inner-loop edges that already landed
 * in the same coarse depth bin, project just those two edges.  If their screen
 * spans genuinely overlap, inverse depth (doom_depth_scale) is linear in
 * projected X, so compare the interpolated scales at the centre of the shared
 * span.  Larger scale == nearer.  A return of 0 means the cheap midpoint key
 * remains authoritative; 1 means wall a is nearer, 2 means wall b is nearer.
 *
 * This deliberately requires >=2 pixels of overlap. Walls that merely meet at
 * a shared corner should retain stable loop/source ordering instead of paying
 * for (and potentially oscillating on) an essentially zero-area comparison. */
static uint8_t build_inner_overlap_order(uint16_t first,uint8_t wa,uint8_t wb)
{
    ViewPoint a0,a1,b0,b1;
    const uint16_t am=build_wall_meta((uint16_t)(first+wa));
    const uint16_t bm=build_wall_meta((uint16_t)(first+wb));
    uint8_t ap2=build_wall_point2_local(first,wa,am,1u);
    uint8_t bp2=build_wall_point2_local(first,wb,bm,1u);
    uint16_t as0,as1,bs0,bs1;
    int16_t ax0,ax1,bx0,bx1,lo,hi,x;
    int16_t ads,bds;
    int32_t av,bv;

    build_view_load(wa,&a0.vx,&a0.vy);
    build_view_load(ap2,&a1.vx,&a1.vy);
    build_view_load(wb,&b0.vx,&b0.vy);
    build_view_load(bp2,&b1.vx,&b1.vy);
    if(!doom_near_clip(&a0,&a1) || !doom_near_clip(&b0,&b1)) return 0u;
    if((a0.vx < -a0.vy && a1.vx < -a1.vy) ||
       (a0.vx >  a0.vy && a1.vx >  a1.vy) ||
       (b0.vx < -b0.vy && b1.vx < -b1.vy) ||
       (b0.vx >  b0.vy && b1.vx >  b1.vy)) return 0u;

    as0=doom_depth_scale(a0.vy);as1=doom_depth_scale(a1.vy);
    bs0=doom_depth_scale(b0.vy);bs1=doom_depth_scale(b1.vy);
    ax0=doom_project_x(a0.vx,as0);ax1=doom_project_x(a1.vx,as1);
    bx0=doom_project_x(b0.vx,bs0);bx1=doom_project_x(b1.vx,bs1);
    if(ax0>ax1){int16_t tx=ax0;uint16_t ts=as0;ax0=ax1;ax1=tx;as0=as1;as1=ts;}
    if(bx0>bx1){int16_t tx=bx0;uint16_t ts=bs0;bx0=bx1;bx1=tx;bs0=bs1;bs1=ts;}
    lo=ax0>bx0?ax0:bx0;
    hi=ax1<bx1?ax1:bx1;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    if(lo<(int16_t)build_clip_lo) lo=build_clip_lo;
    if(hi>(int16_t)build_clip_hi) hi=build_clip_hi;
    if(hi-lo<1) return 0u;
    x=(int16_t)((lo+hi)>>1);

    /* Scale is inverse depth and therefore perspective-correct linear in X.
     * These divides occur only for overlapping inner-loop pairs (normally a
     * handful around the crate/dumpster), never for ordinary sector walls. */
    ads=(int16_t)as1-(int16_t)as0;
    bds=(int16_t)bs1-(int16_t)bs0;
    av=(int32_t)as0;
    bv=(int32_t)bs0;
    if(ax1!=ax0) av+=((int32_t)ads*(x-ax0))/(ax1-ax0);
    if(bx1!=bx0) bv+=((int32_t)bds*(x-bx0))/(bx1-bx0);
    if(av>bv+1) return 1u;
    if(bv>av+1) return 2u;
    return 0u;
}

/* Transform every local Build vertex exactly once, then link walls into
 * sixteen coarse near->far lists. Pass 52 retains the cheap Pass 51 midpoint
 * ordering hint for inner loops, then uses the exact projected-overlap test
 * above only to resolve ambiguous same-bin inner-loop pairs. */
static void build_prepare_sector_view(uint16_t first,uint8_t count,uint8_t complex_idx)
{
    uint8_t loop_start=0u;
#if BUILD_INNER_RUN_COUNT > 0
    uint8_t inner_pos=0u,inner_stop=0u;
    uint16_t inner_first=0xffffu,inner_end=0xffffu;
    if(complex_idx!=0xffu){
        inner_pos=(uint8_t)(pgm_read_word(&build_complex_sector_ids[complex_idx])>>9);
        inner_stop=(complex_idx+1u<BUILD_COMPLEX_SECTOR_COUNT)?
            (uint8_t)(pgm_read_word(&build_complex_sector_ids[(uint8_t)(complex_idx+1u)])>>9):
            (uint8_t)BUILD_INNER_RUN_COUNT;
        if(inner_pos<inner_stop){
            inner_first=pgm_read_word(&build_inner_runs[inner_pos].first);
            inner_end=(uint16_t)(inner_first+pgm_read_byte(&build_inner_runs[inner_pos].count));
        }
    }
#else
    (void)complex_idx;
#endif
    for(uint8_t b=0u;b<BUILD_DEPTH_LISTS;++b) build_depth_head[b]=BUILD_DEPTH_NONE;
    for(uint8_t i=0u;i<count;++i){
        int16_t x,y;
        ViewPoint v;
        doom_load_vertex((uint16_t)(first+i),&x,&y);
        v=doom_to_view(x,y);
        build_view_store(i,v.vx,v.vy);
    }
    for(uint8_t i=0u;i<count;++i){
        const uint16_t wall=(uint16_t)(first+i);
        const uint16_t meta=build_wall_meta(wall);
        const uint8_t p2=(meta&BUILD_WALL_LOOP_END)?loop_start:(uint8_t)(i+1u);
        uint8_t is_inner=0u;
        int16_t avx,avy;
        int16_t d;
#if BUILD_INNER_RUN_COUNT > 0
        while(inner_pos<inner_stop && wall>=inner_end){
            ++inner_pos;
            if(inner_pos<inner_stop){
                inner_first=pgm_read_word(&build_inner_runs[inner_pos].first);
                inner_end=(uint16_t)(inner_first+pgm_read_byte(&build_inner_runs[inner_pos].count));
            }else{
                inner_first=inner_end=0xffffu;
            }
        }
        is_inner=(uint8_t)(wall>=inner_first && wall<inner_end);
#endif
        build_view_load(i,&avx,&avy);
        d=avy;
        {
            int16_t bvx,bvy;
            build_view_load(p2,&bvx,&bvy);
            if(is_inner){
                /* Nearest-endpoint depth makes a side wall tie the near face
                 * at their shared corner. Midpoint depth produces a stable
                 * near-face -> sides -> far-face order for closed inner loops. */
                d=(int16_t)(((int32_t)avy+bvy)>>1);
            }else if(bvy<d) d=bvy;
        }
        {
            const uint8_t b=build_depth_bucket(d);
            const uint8_t key=(d<0)?0u:(d>255)?255u:(uint8_t)d;
            uint8_t prev=BUILD_DEPTH_NONE;
            uint8_t cur=build_depth_head[b];
            build_depth_key[i]=key;
            while(cur!=BUILD_DEPTH_NONE){
                uint8_t before=0u;
                if(is_inner && (build_depth_next[cur]&BUILD_DEPTH_INNER)){
                    const uint8_t exact=build_inner_overlap_order(first,i,cur);
                    if(exact==1u) before=1u;
                    else if(exact==2u){
                        prev=cur;
                        cur=(uint8_t)(build_depth_next[cur]&BUILD_DEPTH_NEXT_MASK);
                        continue;
                    }
                }
                if(before || build_depth_key[cur]>key) break;
                prev=cur;
                cur=(uint8_t)(build_depth_next[cur]&BUILD_DEPTH_NEXT_MASK);
            }
            build_depth_next[i]=(uint8_t)((cur&BUILD_DEPTH_NEXT_MASK) |
                                          (is_inner?BUILD_DEPTH_INNER:0u));
            if(prev==BUILD_DEPTH_NONE) build_depth_head[b]=i;
            else build_depth_next[prev]=(uint8_t)((build_depth_next[prev]&~BUILD_DEPTH_NEXT_MASK)|i);
        }
        if(meta&BUILD_WALL_LOOP_END) loop_start=(uint8_t)(i+1u);
    }
}

static void build_queue_portal(uint8_t *sp,uint16_t sector,uint8_t lo,uint8_t hi,uint8_t depth)
{
    uint8_t n=*sp;
    uint8_t ci;
    if(sector>=BUILD_SECTOR_COUNT) return;
    ci=build_complex_sector_index(sector);
    if(build_sector_seen[sector>>3]&(uint8_t)(1u<<(sector&7u))){
#if BUILD_COMPLEX_SECTOR_COUNT > 0
        if(ci==0xffu || build_complex_visit_get(ci)>=2u) return;
#else
        return;
#endif
    }
    for(uint8_t i=0u;i<n;++i){
        BuildRenderItem *q=&build_sector_stack[i];
        if(q->sector==sector){
            if(lo<q->lo) q->lo=lo;
            if(hi>q->hi) q->hi=hi;
            if(depth<q->depth) q->depth=depth;
            return;
        }
    }
    if(n<BUILD_RENDER_STACK){
        BuildRenderItem *q=&build_sector_stack[n];
        q->sector=sector;q->lo=lo;q->hi=hi;q->depth=depth;
        *sp=(uint8_t)(n+1u);
    }
}
#endif

#if DOOM_BUILD_MAP && DOOM_BUILD_RENDER_BSP
/* Pass 39 keeps the native Build graph only as a cheap conservative PVS.
 * Actual world edges are emitted by an offline render-only BSP, restoring the
 * global front-to-back ordering that made the original Doom renderer both
 * fast and reliable.  PVS sector -> BSP-range memberships are generated on
 * the host so runtime never scans all 1,248 BSP segment references. */
static uint8_t build_bsp_range_is_active(uint16_t rid)
{
    return (uint8_t)(build_bsp_active_ranges[rid>>3] & (uint8_t)(1u<<(rid&7u)));
}

static void build_bsp_activate_sector(uint16_t sector)
{
    const uint16_t packed=pgm_read_word(&build_sector_bsp_range_index[sector]);
    const uint16_t first=(uint16_t)(packed&0x07ffu);
    const uint8_t count=(uint8_t)(packed>>11);
    for(uint8_t i=0u;i<count;++i){
        uint8_t rid=pgm_read_byte(&build_sector_bsp_range_ids[first+i]);
        build_bsp_active_ranges[rid>>3]|=(uint8_t)(1u<<(rid&7u));
        for(;;){
            if(rid<BUILD_RENDER_BSP_NODE_COUNT)
                build_bsp_active_nodes[rid>>3]|=(uint8_t)(1u<<(rid&7u));
            rid=pgm_read_byte(&build_bsp_range_parent[rid]);
            if(rid==0xffu) break;
        }
    }
}

static uint8_t build_bsp_pvs_add(uint16_t sector)
{
    const uint8_t mask=(uint8_t)(1u<<(sector&7u));
    uint8_t *b=&build_sector_seen[sector>>3];
    if(*b&mask) return 0u;
    *b|=mask;
    build_bsp_activate_sector(sector);
    return 1u;
}

static uint8_t build_bsp_queue_has(const uint8_t *queue,uint8_t qcount,uint8_t state_id)
{
    for(uint8_t i=0u;i<qcount;++i)
        if(queue[i]==state_id) return 1u;
    return 0u;
}

/* Conservative portal-window relaxation for the BSP range filter.  Unlike the
 * old renderer, this does not draw or modify the vertical aperture at all. A
 * sector owns one accumulated horizontal window; if another portal path makes
 * that window wider, the sector is queued again and its children are relaxed.
 * Cycles therefore converge instead of making "first portal wins" decisions.
 * If the 64-sector state table ever fills, all BSP ranges are enabled for that
 * frame, preserving correctness at the cost of only that unusually broad view. */
static void build_bsp_collect_pvs(uint16_t start)
{
    /* Pass 40: PVS discovery is a pre-render operation, so borrow the 1 KiB
     * Mode 23 draw buffer before ArduboyClear() instead of permanently
     * reserving the state/window caches in scarce ATmega644 SRAM.  The active
     * sector/range/node bitsets below are the only PVS data that survives the
     * clear and is needed by the actual BSP render. */
    BuildRenderItem *const states=(BuildRenderItem *)(void *)sBuffer;
    uint8_t *const queue=sBuffer+(uint16_t)(sizeof(BuildRenderItem)*BUILD_RENDER_STACK);
    BuildViewPoint *const view=(BuildViewPoint *)(void *)(queue+BUILD_RENDER_STACK);
    uint8_t state_count=0u,qcount=0u;
    for(uint8_t i=0u;i<sizeof(build_sector_seen);++i) build_sector_seen[i]=0u;
    for(uint8_t i=0u;i<sizeof(build_bsp_active_ranges);++i) build_bsp_active_ranges[i]=0u;
    for(uint8_t i=0u;i<sizeof(build_bsp_active_nodes);++i) build_bsp_active_nodes[i]=0u;
    build_bsp_pvs_overflow=0u;
    if(start>=BUILD_SECTOR_COUNT) return;

    states[0].sector=start;
    states[0].lo=0u;
    states[0].hi=(uint8_t)(DOOM_SCREEN_W-1);
    states[0].depth=0u;
    state_count=1u;
    queue[qcount++]=0u;
    (void)build_bsp_pvs_add(start);

    while(qcount){
        uint8_t best=0u,state_id;
        BuildRenderItem item;
        for(uint8_t i=1u;i<qcount;++i)
            if(states[queue[i]].depth < states[queue[best]].depth) best=i;
        state_id=queue[best];
        item=states[state_id];
        --qcount;
        if(best!=qcount) queue[best]=queue[qcount];

        {
            const uint16_t ss=item.sector;
            uint16_t first;uint8_t count,front_door;
            int8_t front_floor,front_ceil;
            build_load_sector(ss,&first,&count,&front_floor,&front_ceil);
            if(count>BUILD_MAX_SECTOR_WALLS) count=BUILD_MAX_SECTOR_WALLS;
            front_door=build_door_role_for_sector(ss);
            if(front_door) front_ceil=doom_door_ceil_ps((uint8_t)(front_door-1u));
            { const uint8_t fl=build_lift_role_for_sector(ss); if(fl) front_floor=doom_lift_floor_ps((uint8_t)(fl-1u)); }

            for(uint8_t i=0u;i<count;++i){
                int16_t x,y;ViewPoint v;
                doom_load_vertex((uint16_t)(first+i),&x,&y);
                v=doom_to_view(x,y);
                build_view_pack(&view[i],v.vx,v.vy);
            }
            for(uint8_t i=0u;i<count;++i){
                const uint16_t meta=build_wall_meta((uint16_t)(first+i));
                const uint16_t nb=(uint16_t)(meta&0x01ffu);
                uint8_t p2,back_door,found=0xffu;
                int8_t back_floor,back_ceil,high_floor,low_ceil;
                ViewPoint a,b;
                uint16_t sc1,sc2;
                int16_t sx1,sx2,lo,hi,d;
                if(nb>=BUILD_SECTOR_COUNT) continue;
                build_load_sector(nb,NULL,NULL,&back_floor,&back_ceil);
                back_door=build_door_role_for_sector(nb);
                if(back_door) back_ceil=doom_door_ceil_ps((uint8_t)(back_door-1u));
                high_floor=(front_floor>back_floor)?front_floor:back_floor;
                low_ceil=(front_ceil<back_ceil)?front_ceil:back_ceil;
                if(high_floor>=low_ceil) continue;
                p2=build_wall_point2_local(first,i,meta,1u);
                build_view_unpack(&view[i],&a.vx,&a.vy);
                build_view_unpack(&view[p2],&b.vx,&b.vy);
                if(!doom_near_clip(&a,&b)) continue;
                if(a.vx < -a.vy && b.vx < -b.vy) continue;
                if(a.vx >  a.vy && b.vx >  b.vy) continue;
                sc1=doom_depth_scale(a.vy);sc2=doom_depth_scale(b.vy);
                sx1=doom_project_x(a.vx,sc1);sx2=doom_project_x(b.vx,sc2);
                lo=sx1<sx2?sx1:sx2;hi=sx1<sx2?sx2:sx1;
                if(lo<0) lo=0;
                if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
                if(lo<(int16_t)item.lo) lo=item.lo;
                if(hi>(int16_t)item.hi) hi=item.hi;
                if(lo>hi) continue;
                d=(a.vy<b.vy)?a.vy:b.vy;
                if(d<0) d=0;
                if(d>255) d=255;

                for(uint8_t st=0u;st<state_count;++st)
                    if(states[st].sector==nb){found=st;break;}
                if(found==0xffu){
                    if(state_count>=BUILD_RENDER_STACK){build_bsp_pvs_overflow=1u;break;}
                    found=state_count++;
                    states[found].sector=nb;
                    states[found].lo=(uint8_t)lo;
                    states[found].hi=(uint8_t)hi;
                    states[found].depth=(uint8_t)d;
                    (void)build_bsp_pvs_add(nb);
                    if(qcount>=BUILD_RENDER_STACK){build_bsp_pvs_overflow=1u;break;}
                    queue[qcount++]=found;
                }else{
                    BuildRenderItem *st=&states[found];
                    const uint8_t nlo=(lo<(int16_t)st->lo)?(uint8_t)lo:st->lo;
                    const uint8_t nhi=(hi>(int16_t)st->hi)?(uint8_t)hi:st->hi;
                    const uint8_t nd=(d<(int16_t)st->depth)?(uint8_t)d:st->depth;
                    if(nlo!=st->lo || nhi!=st->hi || nd!=st->depth){
                        st->lo=nlo;st->hi=nhi;st->depth=nd;
                        if(!build_bsp_queue_has(queue,qcount,found)){
                            if(qcount>=BUILD_RENDER_STACK){build_bsp_pvs_overflow=1u;break;}
                            queue[qcount++]=found;
                        }
                    }
                }
            }
        }
        if(build_bsp_pvs_overflow) break;
    }
    if(build_bsp_pvs_overflow){
        for(uint8_t i=0u;i<sizeof(build_bsp_active_ranges);++i)
            build_bsp_active_ranges[i]=0xffu;
        for(uint8_t i=0u;i<sizeof(build_bsp_active_nodes);++i)
            build_bsp_active_nodes[i]=0xffu;
    }
}

/* Must run before ArduboyClear(): build_bsp_collect_pvs() intentionally uses
 * the non-displayed Mode 23 draw buffer as temporary PVS scratch. */
static void build_bsp_prepare_frame_pvs(void)
{
    const uint16_t start=
#if BUILD_SECURITY_CAMERA_COUNT > 0
        build_camera_active?pgm_read_word(&build_security_cameras[build_camera_index%BUILD_SECURITY_CAMERA_COUNT].sector):
#endif
        ((player_ss[local_slot]<BUILD_SECTOR_COUNT)?player_ss[local_slot]:
         doom_find_subsector_xy(doom_player_full_x(),doom_player_full_y()));
    doom_prepare_view();
    build_bsp_collect_pvs(start);
}

static int16_t build_bsp_interp128(int16_t a,int16_t b,uint8_t t)
{
    int32_t v=(int32_t)(b-a)*(int16_t)t;
    if(v>=0) v+=64; else v-=64;
    return (int16_t)(a+(int16_t)(v>>7));
}

static uint16_t build_bsp_decode_ref(uint16_t ref,uint8_t *t0,uint8_t *t1)
{
    if(ref&0x8000u){
        const uint16_t fi=(uint16_t)(ref&0x7fffu);
        const BuildBspFragment *f=&build_bsp_fragments[fi];
        *t0=pgm_read_byte(&f->t0);*t1=pgm_read_byte(&f->t1);
        return pgm_read_word(&f->wall);
    }
    *t0=0u;*t1=128u;return ref;
}

static void build_bsp_swap_seg_sides(DoomSegRuntime *s)
{
    int8_t t;
    const uint8_t flags=s->flags;
    t=s->ff;s->ff=s->bf;s->bf=t;
    t=s->fc;s->fc=s->bc;s->bc=t;
    s->flags=(uint8_t)(flags&~(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY|
                               BUILD_SEG_FRONT_SLOPE|BUILD_SEG_BACK_SLOPE));
    if(flags&BUILD_SEG_FRONT_SKY) s->flags|=BUILD_SEG_BACK_SKY;
    if(flags&BUILD_SEG_BACK_SKY) s->flags|=BUILD_SEG_FRONT_SKY;
    if(flags&BUILD_SEG_FRONT_SLOPE) s->flags|=BUILD_SEG_BACK_SLOPE;
    if(flags&BUILD_SEG_BACK_SLOPE) s->flags|=BUILD_SEG_FRONT_SLOPE;
}

/* Render one globally ordered BSP fragment.  Gameplay data still supplies the
 * current dynamic floor/ceiling opening; only XY ordering comes from the BSP. */
static void build_bsp_render_ref(uint16_t ref)
{
    uint8_t t0,t1;
    const uint16_t src=build_bsp_decode_ref(ref,&t0,&t1);
    const uint16_t owner=build_sector_for_wall(src);
    const uint16_t meta=build_wall_meta(src);
    const uint16_t back=(uint16_t)(meta&0x01ffu);
    DoomSegRuntime s;
    int16_t ox1,oy1,ox2,oy2,x1,y1,x2,y2;
    ViewPoint a,b;
    uint16_t sc1,sc2;
    int16_t sx1,sx2,ft1,ft2,fb1,fb2;

    build_wall_sector_hint=owner;
    doom_load_seg(src,&s);
    doom_apply_dynamic_seg(&s);
    doom_load_vertex(s.v1,&ox1,&oy1);doom_load_vertex(s.v2,&ox2,&oy2);

    /* After the Build-Y reflection, a sector's interior is on the right side
     * of its directed wall loop.  If the camera is on the left side of a
     * two-sided edge, the generated source wall's back sector is the visible
     * front side; swap only vertical attributes, never the BSP XY fragment. */
    if(back<BUILD_SECTOR_COUNT){
        const int32_t side=(int32_t)(ox2-ox1)*(player_y_int-oy1)-
                           (int32_t)(oy2-oy1)*(player_x_int-ox1);
        if(side>0) build_bsp_swap_seg_sides(&s);
    }

    x1=(t0==0u)?ox1:build_bsp_interp128(ox1,ox2,t0);
    y1=(t0==0u)?oy1:build_bsp_interp128(oy1,oy2,t0);
    x2=(t1==128u)?ox2:build_bsp_interp128(ox1,ox2,t1);
    y2=(t1==128u)?oy2:build_bsp_interp128(oy1,oy2,t1);
    if(x1==x2 && y1==y2) return;

    a=doom_to_view(x1,y1);b=doom_to_view(x2,y2);
    if(!doom_near_clip(&a,&b)) return;
    if(a.vx < -a.vy && b.vx < -b.vy) return;
    if(a.vx >  a.vy && b.vx >  b.vy) return;
    sc1=doom_depth_scale(a.vy);sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1);sx2=doom_project_x(b.vx,sc2);
    if((sx1<0 && sx2<0) || (sx1>=DOOM_SCREEN_W && sx2>=DOOM_SCREEN_W)) return;
    if(!doom_range_has_gap(sx1,sx2)) return;

    /* Coplanar texture/shade partitions have no geometric wireframe edge. */
    if((s.flags&DOOM_SEG_TWOSIDED) && !doom_seg_blocking(&s) &&
       s.bf==s.ff && !(s.flags&(BUILD_SEG_FRONT_SLOPE|BUILD_SEG_BACK_SLOPE)) &&
       (s.bc==s.fc || ((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY))==
                       (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)))) return;

    ft1=doom_project_y(s.fc,sc1);ft2=doom_project_y(s.fc,sc2);
    fb1=doom_project_y(s.ff,sc1);fb2=doom_project_y(s.ff,sc2);
    if(doom_seg_blocking(&s)){
        if(!(s.flags&BUILD_SEG_FRONT_SKY)) doom_draw_visible_line(sx1,ft1,sx2,ft2);
        doom_draw_visible_line(sx1,fb1,sx2,fb2);
        if(t0==0u) doom_draw_visible_line(sx1,ft1,sx1,fb1);
        if(t1==128u) doom_draw_visible_line(sx2,ft2,sx2,fb2);
        doom_mark_solid(sx1,sx2);
        return;
    }
    {
        const int16_t bt1=doom_project_y(s.bc,sc1),bt2=doom_project_y(s.bc,sc2);
        const int16_t bb1=doom_project_y(s.bf,sc1),bb2=doom_project_y(s.bf,sc2);
        if((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)) !=
           (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)){
            if(s.bc<s.fc){
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
                doom_draw_visible_line(sx1,bt1,sx2,bt2);
                if(t0==0u) doom_draw_visible_line(sx1,ft1,sx1,bt1);
                if(t1==128u) doom_draw_visible_line(sx2,ft2,sx2,bt2);
            }else if(s.bc>s.fc) doom_draw_visible_line(sx1,ft1,sx2,ft2);
        }
        if(s.bf>s.ff){
            doom_draw_visible_line(sx1,bb1,sx2,bb2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(t0==0u) doom_draw_visible_line(sx1,bb1,sx1,fb1);
            if(t1==128u) doom_draw_visible_line(sx2,bb2,sx2,fb2);
        }else if(s.bf<s.ff || (s.flags&(BUILD_SEG_FRONT_SLOPE|BUILD_SEG_BACK_SLOPE)))
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
#if DOOM_PORTAL_HLR
        {
            int16_t pt1=ft1>bt1?ft1:bt1,pt2=ft2>bt2?ft2:bt2;
            if((s.flags&(BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY))==
               (BUILD_SEG_FRONT_SKY|BUILD_SEG_BACK_SKY)) pt1=pt2=-32767;
            doom_tighten_portal(sx1,sx2,pt1,pt2,
                                fb1<bb1?fb1:bb1,fb2<bb2?fb2:bb2);
        }
#endif
    }
}

static void build_bsp_render_range(uint16_t packed)
{
    const uint16_t first=(uint16_t)(packed&0x07ffu);
    const uint8_t count=(uint8_t)(packed>>11);
    for(uint8_t i=0u;i<count;++i){
        build_bsp_render_ref(pgm_read_word(&build_bsp_segrefs[first+i]));
        if(doom_columns_full()) return;
    }
}

static int32_t build_bsp_node_side(const BuildBspNode *np)
{
    int16_t x1,y1,x2,y2;
    const uint16_t v1=pgm_read_word(&np->splitter);
    const uint16_t v2=(uint16_t)(v1+(int8_t)pgm_read_byte(&np->splitter2_delta));
    doom_load_vertex(v1,&x1,&y1);doom_load_vertex(v2,&x2,&y2);
    return (int32_t)(x2-x1)*(player_y_int-y1)-
           (int32_t)(y2-y1)*(player_x_int-x1);
}

/* Iterative near/range/far BSP traversal.  Child byte 0..127 is a node,
 * 0x80..0xfe a leaf, and 0xff empty.  A stack item with bit15 set is a node's
 * coplanar range marker.  All 96 cheap splitter tests may run, but only PVS-
 * activated ranges touch segment references or projection math. */
static uint8_t build_bsp_sector_visible(uint16_t ss)
{
    if(build_bsp_pvs_overflow) return 1u;
    return (uint8_t)(ss<BUILD_SECTOR_COUNT &&
           (build_sector_seen[ss>>3]&(uint8_t)(1u<<(ss&7u))));
}

/* Avoid the expensive "for every PVS sector, scan every entity array" shape.
 * The current Duke test has bots disabled, but projectiles/puffs still use
 * this path; scan each small entity list once and test its already-known
 * sector against the PVS bitset. */
static void build_bsp_render_visible_entities(void)
{
    for(uint8_t p=0u;p<DOOM_MAX_PLAYERS;++p)
        if(p!=local_slot && build_bsp_sector_visible(player_ss[p]))
            doom_render_player_outline(&players[p],player_ss[p]);
    for(uint8_t i=0u;i<DOOM_MAX_PROJECTILES;++i)
        if(projectiles[i].active && build_bsp_sector_visible(projectiles[i].ss))
            doom_render_projectile_outline(&projectiles[i]);
    for(uint8_t i=0u;i<DOOM_MAX_PUFFS;++i)
        if(build_bsp_sector_visible(puff_ss[i]))
            doom_render_puff_outline(&puffs[i]);
#if DOOM_PICKUP_COUNT > 0
    for(uint8_t i=0u;i<pickup_render_count;++i){
        const uint8_t id=pickup_render_id[i];
        const uint16_t ss=pgm_read_word(&doom_pickups[id].ss);
        if(build_bsp_sector_visible(ss)) doom_render_pickup_outline(id);
    }
#endif
}

static void build_bsp_render_world(void)
{
    uint8_t sp=0u;
    uint16_t item=(uint16_t)BUILD_RENDER_BSP_ROOT;
    for(;;){
        if(item&0x8000u){
            const uint8_t ni=(uint8_t)(item&0x7fu);
            if(build_bsp_range_is_active(ni))
                build_bsp_render_range(pgm_read_word(&build_bsp_nodes[ni].range));
        }else{
            const uint8_t code=(uint8_t)item;
            if(code==0xffu){
                /* empty child */
            }else if(code&BUILD_RENDER_BSP_LEAF_FLAG){
                const uint8_t li=(uint8_t)(code&0x7fu);
                const uint16_t rid=(uint16_t)BUILD_RENDER_BSP_NODE_COUNT+li;
                if(build_bsp_range_is_active(rid))
                    build_bsp_render_range(pgm_read_word(&build_bsp_leaves[li]));
            }else{
                const uint8_t ni=code;
                const BuildBspNode *np;
                int32_t side;
                if(!(build_bsp_active_nodes[ni>>3]&(uint8_t)(1u<<(ni&7u)))){
                    if(sp==0u) break;
                    item=build_bsp_stack[--sp];
                    continue;
                }
                np=&build_bsp_nodes[ni];
                side=build_bsp_node_side(np);
                const uint8_t nearc=pgm_read_byte(side>=0?&np->front:&np->back);
                const uint8_t farc =pgm_read_byte(side>=0?&np->back:&np->front);
                const uint16_t rg=pgm_read_word(&np->range);
                if(farc!=0xffu && sp<BUILD_BSP_TRAVERSE_STACK)
                    build_bsp_stack[sp++]=farc;
                if((rg>>11)!=0u && build_bsp_range_is_active(ni) && sp<BUILD_BSP_TRAVERSE_STACK)
                    build_bsp_stack[sp++]=(uint16_t)(0x8000u|ni);
                if(nearc!=0xffu){item=nearc;continue;}
            }
        }
        if(doom_columns_full() || sp==0u) break;
        item=build_bsp_stack[--sp];
    }
}
#endif /* DOOM_BUILD_MAP && DOOM_BUILD_RENDER_BSP */

static void doom_render_world(void)
{
#if DOOM_BUILD_MAP
#if DOOM_BUILD_RENDER_BSP
    const uint16_t start=
#if BUILD_SECURITY_CAMERA_COUNT > 0
        build_camera_active?pgm_read_word(&build_security_cameras[build_camera_index%BUILD_SECURITY_CAMERA_COUNT].sector):
#endif
        ((player_ss[local_slot]<BUILD_SECTOR_COUNT)?player_ss[local_slot]:
         doom_find_subsector_xy(doom_player_full_x(),doom_player_full_y()));
    doom_clip_reset();
    doom_prepare_view();
    doom_prepare_entity_subsectors();
    build_clip_lo=0u;build_clip_hi=(uint8_t)(DOOM_SCREEN_W-1);
    build_wall_sector_hint=start;
    build_bsp_render_world();
    build_bsp_render_visible_entities();
#else
    uint8_t sp=0u;
    const uint16_t start=
#if BUILD_SECURITY_CAMERA_COUNT > 0
        build_camera_active?pgm_read_word(&build_security_cameras[build_camera_index%BUILD_SECURITY_CAMERA_COUNT].sector):
#endif
        ((player_ss[local_slot]<BUILD_SECTOR_COUNT)?player_ss[local_slot]:
         doom_find_subsector_xy(doom_player_full_x(),doom_player_full_y()));
    doom_clip_reset();
    doom_prepare_view();
    doom_prepare_entity_subsectors();
    for(uint8_t i=0u;i<sizeof(build_sector_seen);++i) build_sector_seen[i]=0u;
#if BUILD_COMPLEX_SECTOR_COUNT > 0
    for(uint8_t i=0u;i<sizeof(build_complex_visits);++i) build_complex_visits[i]=0u;
#endif
    if(start<BUILD_SECTOR_COUNT){
        BuildRenderItem *root=&build_sector_stack[0];
        root->sector=start;root->lo=0u;root->hi=(uint8_t)(DOOM_SCREEN_W-1);root->depth=0u;
        sp=1u;
    }
    while(sp){
        uint8_t best=0u;
        for(uint8_t q=1u;q<sp;++q)
            if(build_sector_stack[q].depth<build_sector_stack[best].depth) best=q;
        {
            const BuildRenderItem item=build_sector_stack[best];
            const uint16_t ss=item.sector;
            uint16_t first;uint8_t count,front_attr,front_door;
            int8_t front_floor,front_ceil;
            --sp;
            if(best!=sp) build_sector_stack[best]=build_sector_stack[sp];
            if(ss>=BUILD_SECTOR_COUNT || item.lo>item.hi) continue;
            const uint8_t ci=build_complex_sector_index(ss);
            if(ci!=0xffu){
#if BUILD_COMPLEX_SECTOR_COUNT > 0
                if(build_complex_visit_get(ci)>=2u) continue;
                build_complex_visit_inc(ci);
#endif
            }else if(build_sector_seen[ss>>3]&(uint8_t)(1u<<(ss&7u))) continue;
            build_sector_seen[ss>>3]|=(uint8_t)(1u<<(ss&7u));
            build_clip_lo=item.lo;build_clip_hi=item.hi;
            build_wall_sector_hint=ss;
            build_load_sector(ss,&first,&count,&front_floor,&front_ceil);
            if(count>BUILD_MAX_SECTOR_WALLS) count=BUILD_MAX_SECTOR_WALLS;
            front_attr=build_sector_flags_fast(ss);
            front_door=build_mover_role_for_sector(ss);
            if(front_door && front_door<=12u)
                front_ceil=doom_door_ceil_ps((uint8_t)(front_door-1u));
            else if(front_door>=13u && front_door<=14u)
                front_floor=doom_lift_floor_ps((uint8_t)(front_door-13u));
            build_prepare_sector_view(first,count,ci);
            doom_render_entities_for_subsector(ss);

            for(uint8_t bucket=0u;bucket<BUILD_DEPTH_LISTS;++bucket){
                uint8_t local=build_depth_head[bucket];
                while(local!=BUILD_DEPTH_NONE){
                    const uint8_t next=(uint8_t)(build_depth_next[local]&BUILD_DEPTH_NEXT_MASK);
                    build_render_wall_fast(first,local,front_floor,front_ceil,front_attr,
                                           (uint8_t)(ci!=0xffu));
                    if(build_last_portal_sector<BUILD_SECTOR_COUNT){
                        const uint16_t child=build_last_portal_sector;
                        if(build_sector_terminal_island(child)){
                            /* The containing loop already emits every physical
                             * boundary of a terminal island. Entering the child
                             * can only redraw those edges in reverse order, which
                             * was a major source of crate/dumpster/SE11 artifacts.
                             * Still emit entities once so a player/projectile on
                             * an island remains visible. */
                            const uint8_t bit=(uint8_t)(1u<<(child&7u));
                            if(!(build_sector_seen[child>>3]&bit)){
                                build_sector_seen[child>>3]|=bit;
                                doom_render_entities_for_subsector(child);
                            }
                        }else{
                            build_queue_portal(&sp,child,
                                               build_last_portal_lo,build_last_portal_hi,
                                               build_last_portal_depth);
                        }
                    }
                    local=next;
                }
                if(doom_columns_full()) break;
            }
            if(doom_columns_full()) break;
        }
    }
#endif /* DOOM_BUILD_RENDER_BSP */
#else
    uint16_t stack[DOOM_BSP_STACK];
    uint8_t sp=0;
    uint16_t nid=DOOM_BSP_ROOT;
    const int16_t px=doom_player_full_x();
    const int16_t py=doom_player_full_y();

    doom_clip_reset();
    doom_prepare_view();
    doom_prepare_entity_subsectors();

    for(;;){
        if(nid & DOOM_NF_SUBSECTOR){
            doom_render_subsector((uint16_t)(nid & 0x7fffu));
            if(doom_columns_full()) break;
            if(sp==0u) break;
            nid=stack[--sp];
            continue;
        }
        {
            DoomNodeRuntime n;
            uint8_t side;
            doom_load_node(nid,&n);
            side=doom_point_side(px,py,&n);
            if(sp < DOOM_BSP_STACK)
                stack[sp++]= side ? n.child0 : n.child1; /* far */
            nid= side ? n.child1 : n.child0;             /* near */
        }
    }
#endif
}

static uint16_t doom_abs16(int16_t v)
{
    return (uint16_t)(v<0?-v:v);
}

static uint8_t doom_circle_hits_segment(int16_t px,int16_t py,
                                        int16_t x1,int16_t y1,
                                        int16_t x2,int16_t y2,
                                        uint8_t radius)
{
    const int16_t vx=(int16_t)(x2-x1), vy=(int16_t)(y2-y1);
    const int16_t wx=(int16_t)(px-x1), wy=(int16_t)(py-y1);
    const int16_t ex=(int16_t)(px-x2), ey=(int16_t)(py-y2);
    const int32_t dot1=(int32_t)wx*vx+(int32_t)wy*vy;
    const int32_t dot2=(int32_t)ex*(-vx)+(int32_t)ey*(-vy);
    const int32_t r2=(int32_t)radius*radius;
    if(dot1<=0) return (int32_t)wx*wx+(int32_t)wy*wy < r2;
    if(dot2<=0) return (int32_t)ex*ex+(int32_t)ey*ey < r2;
    {
        const int32_t cross=(int32_t)vx*wy-(int32_t)vy*wx;
        const uint32_t ac=(uint32_t)(cross<0?-cross:cross);
        const uint16_t avx=doom_abs16(vx),avy=doom_abs16(vy);
        const uint16_t hi=avx>avy?avx:avy;
        const uint16_t lo=avx>avy?avy:avx;
        /* max + min/2 is a conservative, division-free length estimate.
         * It makes the effective radius at most a few percent larger. */
        const uint16_t approx_len=(uint16_t)(hi+(lo>>1));
        return ac < (uint32_t)radius*approx_len;
    }
}

/* Approximate point-to-segment distance in WAD units. It is only used when a
 * candidate position already overlaps a blocker. If a floor-height change
 * turns that edge into a wall while the circle is still straddling it, allow
 * tangent/separating movement so the player can escape instead of becoming
 * wedged against the newly blocking ledge. */
static uint16_t doom_point_segment_distance_approx(int16_t px,int16_t py,
                                                    int16_t x1,int16_t y1,
                                                    int16_t x2,int16_t y2)
{
    const int16_t vx=(int16_t)(x2-x1),vy=(int16_t)(y2-y1);
    const int16_t wx=(int16_t)(px-x1),wy=(int16_t)(py-y1);
    const int16_t ex=(int16_t)(px-x2),ey=(int16_t)(py-y2);
    const int32_t dot1=(int32_t)wx*vx+(int32_t)wy*vy;
    const int32_t dot2=(int32_t)ex*(-vx)+(int32_t)ey*(-vy);
    uint16_t ax,ay,hi,lo;
    if(dot1<=0){
        ax=doom_abs16(wx);ay=doom_abs16(wy);hi=ax>ay?ax:ay;lo=ax>ay?ay:ax;
        return (uint16_t)(hi+(lo>>1));
    }
    if(dot2<=0){
        ax=doom_abs16(ex);ay=doom_abs16(ey);hi=ax>ay?ax:ay;lo=ax>ay?ay:ax;
        return (uint16_t)(hi+(lo>>1));
    }
    {
        const int32_t cross=(int32_t)vx*wy-(int32_t)vy*wx;
        const uint32_t ac=(uint32_t)(cross<0?-cross:cross);
        ax=doom_abs16(vx);ay=doom_abs16(vy);hi=ax>ay?ax:ay;lo=ax>ay?ay:ax;
        {
            const uint16_t len=(uint16_t)(hi+(lo>>1));
            return len ? (uint16_t)(ac/len) : 0u;
        }
    }
}

static uint8_t doom_circle_hits_subsector(uint16_t ssid,int16_t px,int16_t py,
                                           const DoomPlayer *p,int8_t source_floor,
                                           uint16_t *seg_out)
{
    uint8_t count; uint16_t first;
#if DOOM_BUILD_MAP
    uint8_t radius=DOOM_PLAYER_RADIUS_WAD;
    /* Narrow Duke windows/vents are traversed while tucked.  The original
     * Build player clip circle is effectively reduced by collision handling in
     * these structures; keeping the full standing radius while airborne made
     * the 4-world-unit theater sill impossible despite sufficient jump height. */
    if(!p->on_ground || ((int16_t)doom_subsector_ceil(ssid)-(int16_t)doom_subsector_floor(ssid))<DOOM_PLAYER_HEIGHT_PS)
        radius=DOOM_PLAYER_AIR_RADIUS_WAD;
#endif
    doom_load_subsector(ssid,&count,&first);
#if DOOM_BUILD_MAP
    build_wall_sector_hint=ssid;
#endif
    for(uint8_t k=0;k<count;++k){
        const uint16_t si=(uint16_t)(first+k);
        DoomSegRuntime s;
        int16_t x1,y1,x2,y2,minx,maxx,miny,maxy;
        doom_load_seg(si,&s);doom_apply_dynamic_seg(&s);
        if(!doom_seg_blocks_player(&s,p,source_floor)) continue;
        doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
        minx=x1<x2?x1:x2;maxx=x1>x2?x1:x2;
        miny=y1<y2?y1:y2;maxy=y1>y2?y1:y2;
#if DOOM_BUILD_MAP
        if(px<minx-radius || px>maxx+radius || py<miny-radius || py>maxy+radius) continue;
        if(doom_circle_hits_segment(px,py,x1,y1,x2,y2,radius)){
#else
        if(px<minx-DOOM_PLAYER_RADIUS_WAD || px>maxx+DOOM_PLAYER_RADIUS_WAD ||
           py<miny-DOOM_PLAYER_RADIUS_WAD || py>maxy+DOOM_PLAYER_RADIUS_WAD) continue;
        if(doom_circle_hits_segment(px,py,x1,y1,x2,y2,DOOM_PLAYER_RADIUS_WAD)){
#endif
            const int16_t cx=doom_pos_full_x(p->x88),cy=doom_pos_full_y(p->y88);
#if DOOM_BUILD_MAP
            if(doom_circle_hits_segment(cx,cy,x1,y1,x2,y2,radius)){
#else
            if(doom_circle_hits_segment(cx,cy,x1,y1,x2,y2,DOOM_PLAYER_RADIUS_WAD)){
#endif
                const uint16_t oldd=doom_point_segment_distance_approx(cx,cy,x1,y1,x2,y2);
                const uint16_t newd=doom_point_segment_distance_approx(px,py,x1,y1,x2,y2);
                if(newd>=oldd) continue; /* separating or tangent: let it escape/slide */
            }
            if(seg_out) *seg_out=si;
            return 1u;
        }
    }
    return 0u;
}

#if DOOM_BUILD_MAP && BUILD_MIRROR_COUNT > 0
static uint8_t build_circle_hits_mirror(const DoomPlayer *p,int16_t px,int16_t py)
{
    const int16_t ox=doom_pos_full_x(p->x88),oy=doom_pos_full_y(p->y88);
    uint8_t radius=p->on_ground?DOOM_PLAYER_RADIUS_WAD:DOOM_PLAYER_AIR_RADIUS_WAD;
    for(uint8_t i=0u;i<BUILD_MIRROR_COUNT;++i){
        const int16_t x1=(int16_t)pgm_read_word(&build_mirrors[i].x1);
        const int16_t y1=(int16_t)pgm_read_word(&build_mirrors[i].y1);
        const int16_t x2=(int16_t)pgm_read_word(&build_mirrors[i].x2);
        const int16_t y2=(int16_t)pgm_read_word(&build_mirrors[i].y2);
        if(!doom_circle_hits_segment(px,py,x1,y1,x2,y2,radius)) continue;
        if(doom_circle_hits_segment(ox,oy,x1,y1,x2,y2,radius)){
            const uint16_t od=doom_point_segment_distance_approx(ox,oy,x1,y1,x2,y2);
            const uint16_t nd=doom_point_segment_distance_approx(px,py,x1,y1,x2,y2);
            if(nd>=od) continue;
        }
        return 1u;
    }
    return 0u;
}

static uint8_t build_is_mirror_pair(uint16_t a,uint16_t b)
{
    for(uint8_t i=0u;i<BUILD_MIRROR_COUNT;++i){
        const uint16_t f=pgm_read_word(&build_mirrors[i].front);
        const uint16_t m=pgm_read_word(&build_mirrors[i].mirror);
        if((a==f && b==m)||(a==m && b==f)) return 1u;
    }
    return 0u;
}
#endif

static uint8_t doom_circle_hits_world_near(const DoomPlayer *p,int32_t nx88,int32_t ny88,
                                            uint16_t *seg_out)
{
    const int16_t px=doom_pos_full_x(nx88),py=doom_pos_full_y(ny88);
#if DOOM_BUILD_MAP && BUILD_MIRROR_COUNT > 0
    /* Mirror geometry remains a render portal into Duke's prebuilt dummy room,
     * but the player must never physically walk through the mirror plane. */
    if(build_circle_hits_mirror(p,px,py)){if(seg_out)*seg_out=DOOM_SEG_COUNT;return 1u;}
#endif
#if DOOM_BUILD_MAP
    const uint8_t slot=(uint8_t)(p-players);
    const uint16_t oldss=(slot<DOOM_MAX_PLAYERS && player_ss[slot]<BUILD_SECTOR_COUNT)?
                         player_ss[slot]:build_find_sector_xy_hint(0xffffu,doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const uint16_t newss=build_find_sector_xy_hint(oldss,px,py);
#else
    const uint16_t oldss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const uint16_t newss=doom_find_subsector_xy(px,py);
#endif
    const int8_t source_floor=doom_subsector_floor(oldss);
    if(doom_circle_hits_subsector(oldss,px,py,p,source_floor,seg_out)) return 1u;
    if(newss!=oldss && doom_circle_hits_subsector(newss,px,py,p,source_floor,seg_out)) return 1u;
    return 0u;
}

static uint8_t doom_circle_hits_other_player(uint8_t slot,int32_t nx88,int32_t ny88)
{
    for(uint8_t other=0u;other<DOOM_MAX_PLAYERS;++other){
        int16_t dx,dy;
        if(other==slot || !players[other].active || players[other].respawn_ticks) continue;
        /* Players only block one another when their vertical spans overlap. */
        if((int32_t)players[slot].z88+((int16_t)doom_player_collision_height(&players[slot])<<8) <= players[other].z88 ||
           (int32_t)players[other].z88+((int16_t)doom_player_collision_height(&players[other])<<8) <= players[slot].z88)
            continue;
        dx=(int16_t)(doom_pos_full_x(nx88)-doom_pos_full_x(players[other].x88));
        dy=(int16_t)(doom_pos_full_y(ny88)-doom_pos_full_y(players[other].y88));
        if((int32_t)dx*dx+(int32_t)dy*dy <
           (int32_t)DOOM_PLAYER_DIAMETER_WAD*DOOM_PLAYER_DIAMETER_WAD) return 1u;
    }
    return 0u;
}

static uint8_t doom_position_blocked(uint8_t slot,int32_t x88,int32_t y88,uint16_t *seg)
{
    if(doom_circle_hits_world_near(&players[slot],x88,y88,seg)) return 1u;
    if(doom_circle_hits_other_player(slot,x88,y88)) return 1u;
    return 0u;
}

static void doom_accept_player_xy(uint8_t slot,DoomPlayer *p,int32_t nx,int32_t ny)
{
    const int16_t oldx=doom_pos_full_x(p->x88),oldy=doom_pos_full_y(p->y88);
    const int16_t newx=doom_pos_full_x(nx),newy=doom_pos_full_y(ny);
#if DOOM_BUILD_MAP
    const uint16_t oldss=(player_ss[slot]<BUILD_SECTOR_COUNT)?player_ss[slot]:
                         build_find_sector_xy_hint(0xffffu,oldx,oldy);
#else
    const uint16_t oldss=doom_find_subsector_xy(oldx,oldy);
#endif
    const int8_t oldfloor=doom_subsector_floor(oldss);
    const uint8_t was_grounded=p->on_ground;
    doom_check_walk_lifts(oldx,oldy,newx,newy);
    doom_check_walk_doors(oldx,oldy,newx,newy);
    p->x88=nx;p->y88=ny;
#if DOOM_BUILD_MAP
    const uint16_t newss=build_find_sector_xy_hint(oldss,newx,newy);
    player_ss[slot]=newss;
#endif
    if(was_grounded){
#if !DOOM_BUILD_MAP
        const uint16_t newss=doom_find_subsector_xy(doom_pos_full_x(nx),doom_pos_full_y(ny));
#endif
        const int8_t newfloor=doom_subsector_floor(newss);
        const int8_t delta=(int8_t)(newfloor-oldfloor);
        if(delta>=-DOOM_MAX_STEP_PS && delta<=DOOM_MAX_STEP_PS){
            p->z88=(int16_t)((int16_t)newfloor*256);
            p->vz88=0;
            p->on_ground=1u;
        }else if(delta<0){
            /* Walked off a real drop: retain the old feet height and fall. */
            p->on_ground=0u;
        }
    }
    doom_check_walk_teleports(slot,oldx,oldy,newx,newy);
}

static void doom_try_move_player(uint8_t slot,int16_t dx88,int16_t dy88)
{
    DoomPlayer *p=&players[slot];
    int16_t mx=dx88,my=dy88;
    for(uint8_t iter=0u;iter<3u;++iter){
        int32_t nx=p->x88+mx,ny=p->y88+my;
        uint16_t seg=0xffffu;
        if(!doom_position_blocked(slot,nx,ny,&seg)){
            doom_accept_player_xy(slot,p,nx,ny);return;
        }
        if(seg>=DOOM_SEG_COUNT) return;
        {
            DoomSegRuntime s;
            int16_t x1,y1,x2,y2,vx,vy;
            int32_t dot,len2;
            doom_load_seg(seg,&s);
            doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
            vx=(int16_t)(x2-x1);vy=(int16_t)(y2-y1);
            len2=(int32_t)vx*vx+(int32_t)vy*vy;
            if(len2<=0) return;
            dot=(int32_t)mx*vx+(int32_t)my*vy;
            mx=(int16_t)((dot*vx)/len2);
            my=(int16_t)((dot*vy)/len2);
            if(!mx && !my) return;
        }
    }
}

static void doom_update_player_z(DoomPlayer *p)
{
#if DOOM_BUILD_MAP
    const uint8_t slot=(uint8_t)(p-players);
    uint16_t ss=(slot<DOOM_MAX_PLAYERS && player_ss[slot]<BUILD_SECTOR_COUNT)?
                player_ss[slot]:build_find_sector_xy_hint(0xffffu,doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
#else
    uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
#endif
    const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);
    const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(ss)*256);

#if DOOM_BUILD_MAP
    if(p==&players[local_slot] && game_mode==DOOM_MODE_BOT && build_jetpack_active && build_jetpack_fuel){
        int16_t maxz=(int16_t)(ceil88-((int16_t)DOOM_PLAYER_AIR_HEIGHT_PS<<8));
        if(maxz<floor88) maxz=floor88;
        if(build_jetpack_up) p->z88=(int16_t)(p->z88+BUILD_JETPACK_RISE88);
        if(build_jetpack_down) p->z88=(int16_t)(p->z88-BUILD_JETPACK_RISE88);
        if(p->z88<floor88) p->z88=floor88;
        if(p->z88>maxz) p->z88=maxz;
        p->vz88=0;p->on_ground=0u;
        if((sim_frame&7u)==0u) DoomSound_Play(DOOM_SFX_JET,105u);
        if((sim_frame&15u)==0u){
            if(build_jetpack_fuel) --build_jetpack_fuel;
            if(!build_jetpack_fuel) build_jetpack_active=0u;
        }
        return;
    }
#endif
    if(p->on_ground){
        /* A grounded player rides a moving platform in either direction.
         * Walking off an ordinary drop clears on_ground in doom_accept_player_xy,
         * so this does not snap genuine falls to the lower sector. */
        p->z88=floor88;
        p->vz88=0;
    }else{
        /* One 30 Hz vertical update is the closed-form equivalent of two of
         * the old 60 Hz Euler steps: z += v + (v-g), v -= 2g. */
        p->z88=(int16_t)(p->z88 + (int16_t)(p->vz88*2) - DOOM_GRAVITY88);
        p->vz88=(int16_t)(p->vz88-(DOOM_GRAVITY88*2));
    }

    /* Hit the ceiling with the current collision capsule.  Build uses the
     * shorter airborne capsule here as well as at portals, so a jump through
     * a low opening cannot be rejected one function later. */
    {
        uint8_t ph=doom_player_collision_height(p);
#if DOOM_BUILD_MAP
        if(p->on_ground && (int16_t)(ceil88-floor88) < ((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) &&
           (int16_t)(ceil88-floor88) >= ((int16_t)DOOM_PLAYER_CROUCH_HEIGHT_PS<<8))
            ph=DOOM_PLAYER_CROUCH_HEIGHT_PS;
#endif
        if((int32_t)p->z88+((int16_t)ph<<8)>ceil88){
        p->z88=(int16_t)(ceil88-((int16_t)ph<<8));
        if(p->vz88>0) p->vz88=0;
        p->on_ground=0u;
        }
    }

    if(p->z88<=floor88){
        p->z88=floor88;p->vz88=0;p->on_ground=1u;
    }else if(p->on_ground){
        p->on_ground=0u;
    }
}

static uint8_t doom_pickup_cooldown_get(uint8_t id)
{
#if DOOM_PICKUP_COUNT > 0
    const uint8_t b=pickup_cooldown[id>>1];
    return (id&1u)?(uint8_t)(b>>4):(uint8_t)(b&0x0fu);
#else
    (void)id;return 0u;
#endif
}

static void doom_pickup_cooldown_set(uint8_t id,uint8_t v)
{
#if DOOM_PICKUP_COUNT > 0
    uint8_t *b=&pickup_cooldown[id>>1];
    v&=0x0fu;
    if(id&1u) *b=(uint8_t)((*b&0x0fu)|(v<<4));
    else *b=(uint8_t)((*b&0xf0u)|v);
#else
    (void)id;(void)v;
#endif
}

static void doom_reset_pickups(void)
{
    for(uint8_t i=0u;i<(uint8_t)((DOOM_PICKUP_STORAGE_COUNT+1u)/2u);++i)
        pickup_cooldown[i]=0u;
    pickup_second_ticks=0u;pickup_notice_kind=0u;pickup_notice_ticks=0u;hitmarker_ticks=0u;
}

static void doom_update_pickups(void)
{
    if(pickup_notice_ticks) pickup_notice_ticks--;
#if DOOM_PICKUP_COUNT > 0
    if(++pickup_second_ticks<30u) return;
    pickup_second_ticks=0u;
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        uint8_t c=doom_pickup_cooldown_get(i);
        if(c) doom_pickup_cooldown_set(i,(uint8_t)(c-1u));
    }
#endif
}

static uint8_t doom_add_ammo(uint8_t *v,uint8_t add,uint8_t cap)
{
    uint16_t n=(uint16_t)*v+add;
    if(*v>=cap) return 0u;
    *v=(uint8_t)(n>cap?cap:n);
    return 1u;
}

static uint8_t doom_weapon_usable(const DoomPlayer *p,uint8_t w)
{
    if(w>=DOOM_WEAPON_COUNT || !(p->owned&DOOM_WEAPON_BIT(w))) return 0u;
    if(w==DOOM_WEAPON_SSG) return p->ammo[w]>=2u;
    return p->ammo[w]!=0u;
}

static uint8_t doom_next_owned_weapon(const DoomPlayer *p,uint8_t current)
{
    /* Manual cycling skips weapons that cannot currently fire. */
    for(uint8_t i=1u;i<=DOOM_WEAPON_COUNT;++i){
        const uint8_t w=(uint8_t)((current+i)%DOOM_WEAPON_COUNT);
        if(doom_weapon_usable(p,w)) return w;
    }
    return current;
}

static uint8_t doom_best_usable_weapon(const DoomPlayer *p,uint8_t current)
{
    /* General-purpose fallback priority.  Plasma is the safest/strongest
     * all-range choice, followed by rocket, chaingun, then the SSG. */
    static const uint8_t priority[DOOM_WEAPON_COUNT] PROGMEM={
        DOOM_WEAPON_PLASMA,DOOM_WEAPON_ROCKET,
        DOOM_WEAPON_CHAINGUN,DOOM_WEAPON_SSG
    };
    for(uint8_t i=0u;i<DOOM_WEAPON_COUNT;++i){
        const uint8_t w=pgm_read_byte(&priority[i]);
        if(w!=current && doom_weapon_usable(p,w)) return w;
    }
    return current;
}

static uint8_t doom_take_pickup(uint8_t slot,uint8_t kind)
{
    DoomPlayer *p=&players[slot];
    uint8_t changed=0u,new_weapon=0xffu;
    switch(kind){
    case DOOM_PICKUP_SSG:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_SSG))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_SSG);changed=1u;new_weapon=DOOM_WEAPON_SSG;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_SSG],8u,DOOM_MAX_SHELLS);
        break;
    case DOOM_PICKUP_ROCKET_WEAPON:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET);changed=1u;new_weapon=DOOM_WEAPON_ROCKET;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_ROCKET],2u,DOOM_MAX_ROCKETS);
        break;
    case DOOM_PICKUP_PLASMA_WEAPON:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA);changed=1u;new_weapon=DOOM_WEAPON_PLASMA;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_PLASMA],40u,DOOM_MAX_CELLS);
        break;
    case DOOM_PICKUP_CHAINGUN:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN);changed=1u;new_weapon=DOOM_WEAPON_CHAINGUN;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_CHAINGUN],20u,DOOM_MAX_BULLETS);
        break;
    case DOOM_PICKUP_SHELLS: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_SSG],4u,DOOM_MAX_SHELLS);break;
    case DOOM_PICKUP_SHELL_BOX: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_SSG],20u,DOOM_MAX_SHELLS);break;
    case DOOM_PICKUP_ROCKET: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_ROCKET],1u,DOOM_MAX_ROCKETS);break;
    case DOOM_PICKUP_ROCKET_BOX: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_ROCKET],5u,DOOM_MAX_ROCKETS);break;
    case DOOM_PICKUP_CELL: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_PLASMA],20u,DOOM_MAX_CELLS);break;
    case DOOM_PICKUP_CELL_PACK: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_PLASMA],100u,DOOM_MAX_CELLS);break;
    case DOOM_PICKUP_BULLETS: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_CHAINGUN],10u,DOOM_MAX_BULLETS);break;
    case DOOM_PICKUP_BULLET_BOX: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_CHAINGUN],50u,DOOM_MAX_BULLETS);break;
    case DOOM_PICKUP_STIM:
        if(p->health<100u){p->health=(uint8_t)((p->health>90u)?100u:p->health+10u);changed=1u;}
        break;
    case DOOM_PICKUP_MEDI:
        if(p->health<100u){p->health=(uint8_t)((p->health>75u)?100u:p->health+25u);changed=1u;}
        break;
    case DOOM_PICKUP_ARMOR:
        if(p->armor<100u){p->armor=100u;p->armor_type=1u;changed=1u;}
        break;
    case DOOM_PICKUP_MEGA_ARMOR:
        if(p->armor<200u){p->armor=200u;p->armor_type=2u;changed=1u;}
        break;
    default: break;
    }
    if(new_weapon<DOOM_WEAPON_COUNT){
        p->weapon=new_weapon;
        if(slot==local_slot) desired_weapon=new_weapon;
    }
    return changed;
}

static void doom_check_pickups(uint8_t slot)
{
#if DOOM_PICKUP_COUNT > 0
    DoomPlayer *p=&players[slot];
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const uint16_t ss=doom_find_subsector_xy(px,py);
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        int16_t x,y,dx,dy,floor88;
        uint16_t pss;
        uint8_t kind;
        if(doom_pickup_cooldown_get(i)) continue;
        pss=pgm_read_word(&doom_pickups[i].ss);
        if(pss!=ss) continue;
        x=(int16_t)pgm_read_word(&doom_pickups[i].x);
        y=(int16_t)pgm_read_word(&doom_pickups[i].y);
        dx=(int16_t)(x-px);dy=(int16_t)(y-py);
        if((int32_t)dx*dx+(int32_t)dy*dy >
           (int32_t)DOOM_PICKUP_RADIUS_WAD*DOOM_PICKUP_RADIUS_WAD) continue;
        floor88=(int16_t)((int16_t)doom_subsector_floor(pss)<<8);
        if(p->z88>floor88+(2<<8) ||
           (int32_t)p->z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8)<floor88) continue;
        kind=pgm_read_byte(&doom_pickups[i].kind);
        if(doom_take_pickup(slot,kind)){
            doom_pickup_cooldown_set(i,DOOM_PICKUP_RESPAWN_SECONDS);
            if(slot==local_slot){
                pickup_notice_kind=kind;pickup_notice_ticks=15u;
                DoomSound_Play(DOOM_SFX_PICKUP,255u);
            }
        }
    }
#else
    (void)slot;
#endif
}

static void doom_spawn_player(uint8_t slot)
{
    DoomPlayer *p=&players[slot];
    const uint8_t base=(uint8_t)((link_seed + (uint16_t)slot*2u +
                           (uint16_t)spawn_serial[slot]*3u) % DOOM_DM_START_COUNT);
    uint8_t idx=base;
    uint8_t have_other=0u;
    uint16_t best_min_dist=0u;
    int16_t x=0,y=0;

    /* Deathmatch respawns choose the start whose nearest live opponent is
     * farthest away.  The seed-derived base only breaks ties, keeping startup
     * and link play deterministic without leaning on spawn protection. */
    for(uint8_t other=0u;other<DOOM_MAX_PLAYERS;++other)
        if(other!=slot && players[other].active && !players[other].respawn_ticks)
            { have_other=1u; break; }
    if(have_other){
        for(uint8_t off=0u;off<DOOM_DM_START_COUNT;++off){
            const uint8_t cand=(uint8_t)((base+off)%DOOM_DM_START_COUNT);
            const int16_t cx=(int16_t)pgm_read_word(&doom_dm_starts[cand].x);
            const int16_t cy=(int16_t)pgm_read_word(&doom_dm_starts[cand].y);
            uint16_t min_dist=0xffffu;
            for(uint8_t other=0u;other<DOOM_MAX_PLAYERS;++other){
                uint16_t d;
                if(other==slot || !players[other].active || players[other].respawn_ticks) continue;
                d=doom_dist_approx((int16_t)(cx-doom_pos_full_x(players[other].x88)),
                                   (int16_t)(cy-doom_pos_full_y(players[other].y88)));
                if(d<min_dist) min_dist=d;
            }
            if(min_dist>best_min_dist){ best_min_dist=min_dist; idx=cand; }
        }
    }
    x=(int16_t)pgm_read_word(&doom_dm_starts[idx].x);
    y=(int16_t)pgm_read_word(&doom_dm_starts[idx].y);
    {
        const uint16_t ss=doom_find_subsector_xy(x,y);
        p->x88=((int32_t)(x-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        p->y88=((int32_t)(y-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);p->vz88=0;p->on_ground=1u;
        player_ss[slot]=ss;
    }
    spawn_serial[slot]++;
    p->angle=(uint16_t)((uint16_t)pgm_read_byte(&doom_dm_starts[idx].angle)<<2);
    p->health=100u;p->armor=0u;p->armor_type=0u;
#if DOOM_TEST_LOADOUT
    /* Renderer bring-up loadout: every implemented weapon, every ammo pool full. */
    p->weapon=DOOM_WEAPON_SSG;
    p->owned=(uint8_t)((1u<<DOOM_WEAPON_COUNT)-1u);
    p->cooldown=0u;
    p->ammo[DOOM_WEAPON_SSG]=DOOM_MAX_SHELLS;
    p->ammo[DOOM_WEAPON_ROCKET]=DOOM_MAX_ROCKETS;
    p->ammo[DOOM_WEAPON_PLASMA]=DOOM_MAX_CELLS;
    p->ammo[DOOM_WEAPON_CHAINGUN]=DOOM_MAX_BULLETS;
#else
    p->weapon=DOOM_WEAPON_SSG;p->owned=DOOM_WEAPON_BIT(DOOM_WEAPON_SSG);p->cooldown=0u;
    p->ammo[DOOM_WEAPON_SSG]=DOOM_START_SHELLS;
    p->ammo[DOOM_WEAPON_ROCKET]=DOOM_START_ROCKETS;
    p->ammo[DOOM_WEAPON_PLASMA]=DOOM_START_CELLS;
    p->ammo[DOOM_WEAPON_CHAINGUN]=DOOM_START_BULLETS;
#endif
    p->hurt_ticks=0u;
    p->muzzle_ticks=0u;p->respawn_ticks=0u;p->killer=0xffu;
    p->spawn_protect=DOOM_SPAWN_PROTECT_TICKS;p->active=1u;
    if(slot==local_slot) desired_weapon=DOOM_WEAPON_SSG;
}

static void doom_reset_match(void)
{
#if DOOM_BUILD_MAP
    build_inventory_open=0u;build_inventory_choice=0u;build_jetpack_active=0u;
    build_jetpack_up=build_jetpack_down=0u;
#if BUILD_SECURITY_CAMERA_COUNT > 0
    build_camera_active=0u;build_camera_index=0u;
#endif
    build_jetpack_fuel=DOOM_TEST_LOADOUT?BUILD_JETPACK_MAX:0u;
    build_medipack_charge=DOOM_TEST_LOADOUT?BUILD_MEDIPACK_MAX:0u;
#endif
    int8_t frags[DOOM_MAX_PLAYERS];
    uint8_t total=(game_mode==DOOM_MODE_BOT)?(uint8_t)(1u+bot_count):2u;
    if(total>DOOM_MAX_PLAYERS) total=DOOM_MAX_PLAYERS;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        frags[i]=players[i].frags;
        spawn_serial[i]=0u;players[i].active=0u;player_ss[i]=0xffffu;
        prev_input[i]=0u;prev_aux[i]=0u;turn_hold[i]=0u;
    }
    doom_reset_doors();doom_reset_lifts();doom_reset_pickups();
#if DOOM_BUILD_MAP && BUILD_TRANSPORT_COUNT > 0
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) build_transport_cooldown[i]=0u;
#endif
#if DOOM_ENABLE_TELEPORTS && DOOM_TELEPORT_COUNT > 0
    teleport_used_mask=0u;
#endif
    for(uint8_t i=0u;i<total;++i) doom_spawn_player(i);
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=frags[i];
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i) projectiles[i].active=0u;
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i){puffs[i].active=0u;puff_ss[i]=0xffffu;}
    sim_frame=0u;link_frame=0u;match_over=0u;match_winner=0xffu;
}

static uint8_t doom_frag_limit(void)
{
    static const uint8_t limits[4]={5u,10u,20u,0u};
    return limits[frag_limit_index&3u];
}

static void doom_zero_scores_and_reset(void)
{
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=0;
    doom_reset_match();
}

static void doom_check_frag_limit(uint8_t scorer)
{
    const uint8_t limit=doom_frag_limit();
    if(limit && scorer<DOOM_MAX_PLAYERS && players[scorer].frags>=(int8_t)limit){
        match_over=1u;match_winner=scorer;
    }
}

static void doom_use_world_player(const DoomPlayer *p)
{
#if DOOM_BUILD_MAP
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const int16_t ssin=doom_sin10(p->angle);
    const int16_t cc=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    int32_t best=(int32_t)DOOM_DOOR_USE_RANGE*DOOM_DOOR_USE_RANGE+1;
    uint16_t best_door_mask=0u;
    uint8_t best_lift_mask=0u;
    uint8_t best_switch=0xffu;
#if BUILD_VIEWSCREEN_COUNT > 0 && BUILD_SECURITY_CAMERA_COUNT > 0
    uint8_t best_view=0xffu;
#endif
#if BUILD_LIFT_USE_COUNT > 0
    /* Standing on an elevator: USE always toggles it, independent of facing.
     * This is friendlier than requiring the invisible original Build switch. */
    {
        const uint8_t slot=(uint8_t)(p-players);
        const uint16_t cur=(slot<DOOM_MAX_PLAYERS)?player_ss[slot]:doom_find_subsector_xy(px,py);
        const uint8_t lr=build_lift_role_for_sector(cur);
        if(lr){
            doom_activate_lifts((uint8_t)(1u<<(lr-1u)));
            if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,190u);
            return;
        }
    }
#endif
#if BUILD_VIEWSCREEN_COUNT > 0 && BUILD_SECURITY_CAMERA_COUNT > 0
    if(p==&players[local_slot] && game_mode==DOOM_MODE_BOT){
        for(uint8_t i=0u;i<BUILD_VIEWSCREEN_COUNT;++i){
            const int16_t x=(int16_t)pgm_read_word(&build_viewscreens[i].x);
            const int16_t y=(int16_t)pgm_read_word(&build_viewscreens[i].y);
            const int16_t dx=(int16_t)(x-px),dy=(int16_t)(y-py);
            const int32_t d2=(int32_t)dx*dx+(int32_t)dy*dy;
            const int32_t facing=(int32_t)cc*dx+(int32_t)ssin*dy;
            if(d2<=best && facing>0){
                best=d2;best_view=i;best_switch=0xffu;best_door_mask=0u;best_lift_mask=0u;
            }
        }
    }
#endif
#if BUILD_SWITCH_COUNT > 0
    for(uint8_t i=0u;i<BUILD_SWITCH_COUNT;++i){
        const int16_t x=(int16_t)pgm_read_word(&build_switches[i].x);
        const int16_t y=(int16_t)pgm_read_word(&build_switches[i].y);
        const int16_t dx=(int16_t)(x-px),dy=(int16_t)(y-py);
        const int32_t d2=(int32_t)dx*dx+(int32_t)dy*dy;
        const int32_t facing=(int32_t)cc*dx+(int32_t)ssin*dy;
        if(d2<=best && facing>0){best=d2;best_switch=i;best_door_mask=0u;best_lift_mask=0u;
#if BUILD_VIEWSCREEN_COUNT > 0 && BUILD_SECURITY_CAMERA_COUNT > 0
            best_view=0xffu;
#endif
        }
    }
#endif
#if BUILD_DOOR_USE_COUNT > 0
    for(uint8_t i=0u;i<BUILD_DOOR_USE_COUNT;++i){
        const int16_t x=(int16_t)pgm_read_word(&build_door_uses[i].x);
        const int16_t y=(int16_t)pgm_read_word(&build_door_uses[i].y);
        const int16_t dx=(int16_t)(x-px),dy=(int16_t)(y-py);
        const int32_t d2=(int32_t)dx*dx+(int32_t)dy*dy;
        const int32_t facing=(int32_t)cc*dx+(int32_t)ssin*dy;
        if(d2<=best && (facing>0 || d2<=2304L)){best=d2;best_door_mask=pgm_read_word(&build_door_uses[i].mask);best_lift_mask=0u;best_switch=0xffu;
#if BUILD_VIEWSCREEN_COUNT > 0 && BUILD_SECURITY_CAMERA_COUNT > 0
            best_view=0xffu;
#endif
        }
    }
#endif
#if BUILD_LIFT_USE_COUNT > 0
    for(uint8_t i=0u;i<BUILD_LIFT_USE_COUNT;++i){
        const int16_t x=(int16_t)pgm_read_word(&build_lift_uses[i].x);
        const int16_t y=(int16_t)pgm_read_word(&build_lift_uses[i].y);
        const int16_t dx=(int16_t)(x-px),dy=(int16_t)(y-py);
        const int32_t d2=(int32_t)dx*dx+(int32_t)dy*dy;
        const int32_t facing=(int32_t)cc*dx+(int32_t)ssin*dy;
        if(d2<=best && (facing>0 || d2<256)){
            const uint8_t lift=pgm_read_byte(&build_lift_uses[i].lift);
            best=d2;best_lift_mask=(uint8_t)(1u<<lift);best_door_mask=0u;best_switch=0xffu;
#if BUILD_VIEWSCREEN_COUNT > 0 && BUILD_SECURITY_CAMERA_COUNT > 0
            best_view=0xffu;
#endif
        }
    }
#endif
#if BUILD_VIEWSCREEN_COUNT > 0 && BUILD_SECURITY_CAMERA_COUNT > 0
    if(best_view!=0xffu){
        build_camera_index=(uint8_t)(best_view%BUILD_SECURITY_CAMERA_COUNT);
        build_camera_active=1u;build_inventory_open=0u;
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_UI,190u);
        return;
    }
#endif
    if(best_switch!=0xffu){
        const uint8_t kind=pgm_read_byte(&build_switches[best_switch].kind);
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_UI,205u);
        if(kind==1u){match_over=1u;match_winner=local_slot;}
    }else if(best_door_mask){doom_open_doors_mask(best_door_mask);if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,210u);}
    else if(best_lift_mask){doom_activate_lifts(best_lift_mask);if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,190u);}
#else
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const int16_t ss=doom_sin10(p->angle);
    const int16_t cc=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    int32_t best=(int32_t)DOOM_DOOR_USE_RANGE*DOOM_DOOR_USE_RANGE+1;
    uint8_t best_kind=0u,best_value=0u;
    uint16_t best_mask=0u;
#if DOOM_DOOR_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_TRIGGER_COUNT;++i){
        const uint16_t v1=pgm_read_word(&doom_door_triggers[i].v1);
        const uint16_t v2=pgm_read_word(&doom_door_triggers[i].v2);
        const uint8_t door=pgm_read_byte(&doom_door_triggers[i].door);
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=1u;best_value=door;
    }
#endif
#if DOOM_DOOR_USE_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_USE_GROUP_COUNT;++i){
        const uint16_t v1=pgm_read_word(&doom_door_use_groups[i].v1);
        const uint16_t v2=pgm_read_word(&doom_door_use_groups[i].v2);
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=3u;
        best_mask=pgm_read_word(&doom_door_use_groups[i].mask);
    }
#endif
#if DOOM_LIFT_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        const uint8_t fl=pgm_read_byte(&doom_lift_triggers[i].flags);
        uint16_t v1,v2;
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        if(!(fl&DOOM_LIFT_TRIGGER_USE)) continue;
        v1=pgm_read_word(&doom_lift_triggers[i].v1);
        v2=pgm_read_word(&doom_lift_triggers[i].v2);
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=2u;best_value=(uint8_t)(fl&0x7fu);
    }
#endif
    if(best_kind==1u){
        doom_open_door(best_value);
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,210u);
    }else if(best_kind==2u){
        doom_activate_lifts(best_value);
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,210u);
    }else if(best_kind==3u){
        doom_open_doors_mask(best_mask);
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,210u);
    }
#endif
}

static uint8_t doom_path_crosses_trigger(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                         uint16_t v1,uint16_t v2)
{
    int16_t x1,y1,x2,y2;
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    int16_t sx,sy;
    int32_t den,num,unum;
    if(ax==bx && ay==by) return 0u;
    doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
    if((ax<bx?bx:ax)<(x1<x2?x1:x2) || (ax<bx?ax:bx)>(x1>x2?x1:x2) ||
       (ay<by?by:ay)<(y1<y2?y1:y2) || (ay<by?ay:by)>(y1>y2?y1:y2)) return 0u;
    sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
    den=(int32_t)rx*sy-(int32_t)ry*sx;
    if(den==0) return 0u;
    num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
    unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
    if(den<0){den=-den;num=-num;unum=-unum;}
    return (uint8_t)(num>=0 && num<=den && unum>=0 && unum<=den);
}

#if DOOM_LIFT_TRIGGER_COUNT > 0
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        const uint8_t fl=pgm_read_byte(&doom_lift_triggers[i].flags);
        uint16_t v1,v2;
        if(fl&DOOM_LIFT_TRIGGER_USE) continue;
        v1=pgm_read_word(&doom_lift_triggers[i].v1);
        v2=pgm_read_word(&doom_lift_triggers[i].v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_activate_lifts((uint8_t)(fl&0x7fu));
    }
}
#else
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_DOOR_WALK_GROUP_COUNT > 0
static void doom_check_walk_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_DOOR_WALK_GROUP_COUNT;++i){
        const uint16_t v1=pgm_read_word(&doom_door_walk_groups[i].v1);
        const uint16_t v2=pgm_read_word(&doom_door_walk_groups[i].v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_open_doors_mask(pgm_read_word(&doom_door_walk_groups[i].mask));
    }
}
#else
static void doom_check_walk_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_DOOR_SHOOT_GROUP_COUNT > 0
static void doom_check_shoot_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_DOOR_SHOOT_GROUP_COUNT;++i){
        const uint16_t v1=pgm_read_word(&doom_door_shoot_groups[i].v1);
        const uint16_t v2=pgm_read_word(&doom_door_shoot_groups[i].v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_open_doors_mask(pgm_read_word(&doom_door_shoot_groups[i].mask));
    }
}
#else
static void doom_check_shoot_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_ENABLE_TELEPORTS && DOOM_TELEPORT_COUNT > 0
static int32_t doom_teleport_line_side(int16_t px,int16_t py,uint16_t v1,uint16_t v2)
{
    int16_t x1,y1,x2,y2;
    doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
    return (int32_t)(px-x1)*(y2-y1)-(int32_t)(py-y1)*(x2-x1);
}

static void doom_check_walk_teleports(uint8_t slot,int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    DoomPlayer *p=&players[slot];
    for(uint8_t i=0u;i<DOOM_TELEPORT_COUNT;++i){
        const uint8_t flags=pgm_read_byte(&doom_teleports[i].flags);
        const uint8_t bit=(uint8_t)(1u<<i);
        const uint16_t v1=pgm_read_word(&doom_teleports[i].v1);
        const uint16_t v2=pgm_read_word(&doom_teleports[i].v2);
        int32_t sa,sb; int16_t tx,ty; uint16_t ss;
        if(!(flags&1u) && (teleport_used_mask&bit)) continue;
        if(!doom_path_crosses_trigger(ax,ay,bx,by,v1,v2)) continue;
        sa=doom_teleport_line_side(ax,ay,v1,v2);sb=doom_teleport_line_side(bx,by,v1,v2);
        /* Standard Doom teleports are crossed from the line's front side. */
        if(sa<=0 || sb>0) continue;
        tx=(int16_t)pgm_read_word(&doom_teleports[i].x);
        ty=(int16_t)pgm_read_word(&doom_teleports[i].y);
        for(uint8_t other=0u;other<DOOM_MAX_PLAYERS;++other){
            int16_t dx,dy;
            if(other==slot || !players[other].active || players[other].respawn_ticks) continue;
            dx=(int16_t)(tx-doom_pos_full_x(players[other].x88));
            dy=(int16_t)(ty-doom_pos_full_y(players[other].y88));
            if((int32_t)dx*dx+(int32_t)dy*dy <
               (int32_t)DOOM_PLAYER_DIAMETER_WAD*DOOM_PLAYER_DIAMETER_WAD)
                doom_damage_player(other,255u,slot);
        }
        doom_spawn_puff_full(ax,ay,p->z88,10u);
        p->x88=((int32_t)(tx-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        p->y88=((int32_t)(ty-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        ss=doom_find_subsector_xy(tx,ty);
        p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)<<8);p->vz88=0;p->on_ground=1u;
        p->angle=(uint16_t)((uint16_t)pgm_read_byte(&doom_teleports[i].angle)<<2);
        doom_spawn_puff_full(tx,ty,p->z88,14u);
        if(!(flags&1u)) teleport_used_mask|=bit;
        if(slot==local_slot) view_shear_q4=0;
        return;
    }
}
#else
static void doom_check_walk_teleports(uint8_t slot,int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)slot;(void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_BUILD_MAP && BUILD_TRANSPORT_COUNT > 0
/* Duke SE 7 transporters are static paired coordinate transforms.  Trigger on
 * crossing the effector Z plane, then apply the pair's XYZ delta while keeping
 * angle and vertical velocity.  This reproduces E1L1's silent falling-shaft
 * transfer without carrying the general moving-sector/effector engine. */
static void build_check_transport(uint8_t slot,int16_t old_z88)
{
    DoomPlayer *p=&players[slot];
    const uint16_t sector=(player_ss[slot]<BUILD_SECTOR_COUNT)?player_ss[slot]:
                          doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const int16_t new_z88=p->z88;
    if(build_transport_cooldown[slot]){
        build_transport_cooldown[slot]--;
        return;
    }
    for(uint8_t i=0u;i<BUILD_TRANSPORT_COUNT;++i){
        uint16_t src_sector,dst_sector;int16_t sx,sy,dx,dy;int8_t sz,dz;uint8_t pair;
        if(!(BUILD_TRANSPORT_ENTRY_MASK & ((uint16_t)1u<<i))) continue;
        int16_t plane;
        build_load_transport(i,&src_sector,&sx,&sy,&sz,&pair);
        if(src_sector!=sector || pair>=BUILD_TRANSPORT_COUNT) continue;
        plane=(int16_t)((int16_t)sz<<8);
        /* Only a downward crossing of the designated entry endpoint transfers.
         * The paired endpoint never fires in reverse; that deliberately drops
         * Duke's general room-over-room transporter behavior. */
        if(p->vz88>=0 || !(old_z88>=plane && new_z88<plane)) continue;
        build_load_transport(pair,&dst_sector,&dx,&dy,&dz,NULL);
        {
            const int16_t ox=doom_pos_full_x(p->x88),oy=doom_pos_full_y(p->y88);
            int16_t nx=(int16_t)(ox+dx-sx),ny=(int16_t)(oy+dy-sy);
            /* The paired shafts are intentionally similar but not bit-identical.
             * Preserve lateral offset when it still lands inside the paired
             * sector; otherwise fall back to the destination effector center. */
            if(dst_sector>=BUILD_SECTOR_COUNT ||
               !build_bbox_contains(dst_sector,nx,ny) ||
               !build_point_in_sector(dst_sector,nx,ny)){nx=dx;ny=dy;}
            p->x88=((int32_t)(nx-DOOM_MAP_CENTER_X)<<5);
            p->y88=((int32_t)(ny-DOOM_MAP_CENTER_Y)<<5);
            build_find_hint=dst_sector;
            player_ss[slot]=dst_sector;
        }
        p->z88=(int16_t)(p->z88+((int16_t)(dz-sz)<<8));
        /* Two 30 Hz ticks are enough to move clear of the destination plane,
         * preventing an immediate bounce back through the paired transporter. */
        build_transport_cooldown[slot]=2u;
        return;
    }
}
#else
static void build_check_transport(uint8_t slot,int16_t old_z88)
{ (void)slot;(void)old_z88; }
#endif

static uint16_t doom_trace_world_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                     int16_t *hx,int16_t *hy)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint16_t best=1025u;
#if DOOM_BUILD_MAP
    /* Preserve the original global blocking-wall LOS result, but reject whole
     * sectors whose conservative packed bbox cannot intersect this segment.
     * This avoids both map-wide wall decoding and wall->owner searches in the
     * common case without changing which wall wins the nearest-hit test. */
    {
        const int16_t ray_minx=(ax<bx)?ax:bx,ray_maxx=(ax>bx)?ax:bx;
        const int16_t ray_miny=(ay<by)?ay:by,ray_maxy=(ay>by)?ay:by;
        const int16_t bbox_scale=(int16_t)((1u<<BUILD_BBOX_SHIFT)*BUILD_GEOM_PRESCALE);
        for(uint16_t sector=0u;sector<BUILD_SECTOR_COUNT;++sector){
            const BuildSectorBBox *bb=&build_sector_bbox[sector];
            const int16_t bminx=(int16_t)(DOOM_MAP_CENTER_X+(int16_t)(int8_t)pgm_read_byte(&bb->minx)*bbox_scale);
            const int16_t bmaxx=(int16_t)(DOOM_MAP_CENTER_X+(int16_t)(int8_t)pgm_read_byte(&bb->maxx)*bbox_scale);
            const int16_t bminy=(int16_t)(DOOM_MAP_CENTER_Y+(int16_t)(int8_t)pgm_read_byte(&bb->miny)*bbox_scale);
            const int16_t bmaxy=(int16_t)(DOOM_MAP_CENTER_Y+(int16_t)(int8_t)pgm_read_byte(&bb->maxy)*bbox_scale);
            uint16_t first;uint8_t count;
            if(ray_maxx<bminx || ray_minx>bmaxx || ray_maxy<bminy || ray_miny>bmaxy) continue;
            build_load_sector(sector,&first,&count,NULL,NULL);
            build_wall_sector_hint=sector;
            for(uint8_t k=0u;k<count;++k){
                const uint16_t wall=(uint16_t)(first+k);
                DoomSegRuntime ds;
                int16_t x1,y1,x2,y2,sx,sy;
                int32_t den,num,unum;
                uint16_t t;
                doom_load_seg(wall,&ds);doom_apply_dynamic_seg(&ds);
                if(!doom_seg_blocking(&ds)) continue;
                doom_load_vertex_full(ds.v1,&x1,&y1);
                doom_load_vertex_full(ds.v2,&x2,&y2);
                if(ray_maxx < (x1<x2?x1:x2) || ray_minx > (x1>x2?x1:x2) ||
                   ray_maxy < (y1<y2?y1:y2) || ray_miny > (y1>y2?y1:y2)) continue;
                sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
                den=(int32_t)rx*sy-(int32_t)ry*sx;
                if(den==0) continue;
                num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
                unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
                if(den<0){den=-den;num=-num;unum=-unum;}
                if(num<0 || num>den || unum<0 || unum>den) continue;
                t=(uint16_t)(((uint32_t)num<<10)/(uint32_t)den);
                if(t<best) best=t;
            }
        }
    }
#else
    for(uint16_t i=0;i<DOOM_COLLISION_EDGE_COUNT;++i){
#if DOOM_COMPACT_MAP
        const uint32_t ep=(uint32_t)pgm_read_byte(&doom_collision_edges[i].b0) |
                          ((uint32_t)pgm_read_byte(&doom_collision_edges[i].b1)<<8) |
                          ((uint32_t)pgm_read_byte(&doom_collision_edges[i].b2)<<16);
        const uint8_t dc=(uint8_t)((ep>>20)&0x0fu);
        const uint8_t door=dc?(uint8_t)(dc-1u):0xffu;
        const uint16_t v1=(uint16_t)(ep&0x03ffu);
        const uint16_t v2=(uint16_t)((ep>>10)&0x03ffu);
#else
        const uint8_t door=pgm_read_byte(&doom_collision_edges[i].door);
        const uint16_t v1=pgm_read_word(&doom_collision_edges[i].v1);
        const uint16_t v2=pgm_read_word(&doom_collision_edges[i].v2);
#endif
        int16_t x1,y1,x2,y2,sx,sy;
        int32_t den,num,unum;
        uint16_t t;
        if(door!=0xffu && doom_door_passable(door)) continue;
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        if((ax<bx?bx:ax) < (x1<x2?x1:x2) || (ax<bx?ax:bx) > (x1>x2?x1:x2) ||
           (ay<by?by:ay) < (y1<y2?y1:y2) || (ay<by?ay:by) > (y1>y2?y1:y2)) continue;
        sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
        den=(int32_t)rx*sy-(int32_t)ry*sx;
        if(den==0) continue;
        num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
        unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
        if(den<0){den=-den;num=-num;unum=-unum;}
        if(num<0 || num>den || unum<0 || unum>den) continue;
        t=(uint16_t)(((uint32_t)num<<10)/(uint32_t)den);
        if(t<best) best=t;
    }
#endif
    if(best<=1024u){
        if(hx) *hx=(int16_t)(ax+((int32_t)rx*best>>10));
        if(hy) *hy=(int16_t)(ay+((int32_t)ry*best>>10));
    }
    return best;
}

static int16_t doom_lerp_z88_t10(int16_t z0,int16_t z1,uint16_t t)
{
    return (int16_t)(z0 + ((int32_t)(z1-z0)*t>>10));
}

static uint8_t doom_seg_blocks_shot(const DoomSegRuntime *s,int16_t z88)
{
    int8_t high_floor,low_ceil;
    if(!(s->flags&DOOM_SEG_TWOSIDED)) return 1u;
    high_floor=(s->ff>s->bf)?s->ff:s->bf;
    low_ceil=(s->fc<s->bc)?s->fc:s->bc;
    if(high_floor>=low_ceil) return 1u;
    if(z88<=((int16_t)high_floor<<8)) return 1u;
    if(z88>=((int16_t)low_ceil<<8)) return 1u;
    return 0u;
}

static uint16_t doom_trace_subsector_3d_t10(uint16_t ssid,
                                             int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                             int16_t z0,int16_t z1,
                                             int16_t *hx,int16_t *hy,int16_t *hz,
                                             uint16_t best)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint8_t count; uint16_t first;
    doom_load_subsector(ssid,&count,&first);
#if DOOM_BUILD_MAP
    build_wall_sector_hint=ssid;
#endif
    for(uint8_t k=0;k<count;++k){
        DoomSegRuntime s;
        int16_t x1,y1,x2,y2,sx,sy,iz;
        int32_t den,num,unum;
        uint16_t t;
        doom_load_seg((uint16_t)(first+k),&s);doom_apply_dynamic_seg(&s);
        doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
        if((ax<bx?bx:ax)<(x1<x2?x1:x2) || (ax<bx?ax:bx)>(x1>x2?x1:x2) ||
           (ay<by?by:ay)<(y1<y2?y1:y2) || (ay<by?ay:by)>(y1>y2?y1:y2)) continue;
        sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
        den=(int32_t)rx*sy-(int32_t)ry*sx;
        if(den==0) continue;
        num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
        unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
        if(den<0){den=-den;num=-num;unum=-unum;}
        if(num<0 || num>den || unum<0 || unum>den) continue;
        t=(uint16_t)(((uint32_t)num<<10)/(uint32_t)den);
        if(t>=best) continue;
        iz=doom_lerp_z88_t10(z0,z1,t);
        if(!doom_seg_blocks_shot(&s,iz)) continue;
        best=t;
        if(hx) *hx=(int16_t)(ax+((int32_t)rx*t>>10));
        if(hy) *hy=(int16_t)(ay+((int32_t)ry*t>>10));
        if(hz) *hz=iz;
    }
    return best;
}

#if DOOM_BUILD_MAP
/* Convert an already validated non-negative intersection fraction to 10-bit
 * ray time without overflowing the 32-bit numerator.  Build walls can be long
 * enough that (num<<10) would wrap; scale both terms together first. */
static uint16_t build_frac_t10(int32_t num,int32_t den)
{
    uint32_t n=(uint32_t)num,d=(uint32_t)den;
    while(d>0x003fffffUL){ n>>=1;d>>=1; }
    if(!d) return 1025u;
    return (uint16_t)((n<<10)/d);
}

static uint16_t build_plane_t10(int16_t z0,int16_t z1,int16_t plane88)
{
    const int32_t dz=(int32_t)z1-z0;
    const int32_t num=(int32_t)plane88-z0;
    int32_t t;
    if(!dz) return 1025u;
    t=(num*1024L)/dz;
    if(t<0 || t>1024) return 1025u;
    return (uint16_t)t;
}

/* Build does not need Doom's old 64-sample long-ray walk.  Starting in the
 * shooter's sector, find only the nearest boundary crossed by the ray, test
 * the current flat floor/ceiling over that interval, then either stop at the
 * wall or continue through its portal.  A normal E1L1 shot therefore touches
 * a handful of sectors instead of doing up to 64 point-in-sector searches per
 * pellet.  Pass 40 streams shared wall endpoints instead of reserving a
 * permanent XY cache in BSP builds. */
static uint16_t build_trace_shot_3d_t10(uint16_t ss,
                                         int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                         int16_t z0,int16_t z1,
                                         int16_t *hx,int16_t *hy,int16_t *hz)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint16_t cur_t=0u;
    uint8_t hops=0u;
    if(ss>=BUILD_SECTOR_COUNT) return 1025u;

    while(cur_t<=1024u && hops++<48u){
        uint16_t first;uint8_t count,door;
        int8_t floor,ceil;
        uint16_t wall_t=1025u,wall_back=BUILD_WALL_SOLID_SECTOR;
        uint8_t loop_start=0u;

        build_load_sector(ss,&first,&count,&floor,&ceil);
        if(count>BUILD_MAX_SECTOR_WALLS) count=BUILD_MAX_SECTOR_WALLS;
        door=build_door_role_for_sector(ss);
        if(door) ceil=doom_door_ceil_ps((uint8_t)(door-1u));

        /* Walk the stored Build loops sequentially.  Adjacent walls share an
         * endpoint, so keep that endpoint in registers/locals instead of a
         * permanent 61x4-byte RAM cache.  This retains roughly one PROGMEM
         * vertex load per wall while freeing 244 bytes in BSP builds. */
        if(count){
            int16_t x1,y1,loop_x,loop_y;
            doom_load_vertex_full(first,&x1,&y1);
            loop_x=x1;loop_y=y1;
            for(uint8_t i=0u;i<count;++i){
                const uint16_t meta=build_wall_meta((uint16_t)(first+i));
                int16_t x2,y2;
                int16_t sx,sy;
                int32_t den,num,unum;
                uint16_t t;
                if(meta&BUILD_WALL_LOOP_END){
                    x2=loop_x;y2=loop_y;
                }else{
                    doom_load_vertex_full((uint16_t)(first+i+1u),&x2,&y2);
                }
                sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
                den=(int32_t)rx*sy-(int32_t)ry*sx;
                if(den){
                    num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
                    unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
                    if(den<0){den=-den;num=-num;unum=-unum;}
                    if(num>=0 && num<=den && unum>=0 && unum<=den){
                        t=build_frac_t10(num,den);
                        /* +1 skips the reciprocal wall at the portal just crossed. */
                        if(t>(uint16_t)(cur_t+1u) && t<wall_t && t<=1024u){
                            wall_t=t;
                            wall_back=(uint16_t)(meta&0x01ffu);
                        }
                    }
                }
                if(meta&BUILD_WALL_LOOP_END){
                    loop_start=(uint8_t)(i+1u);
                    if(loop_start<count){
                        doom_load_vertex_full((uint16_t)(first+loop_start),&x1,&y1);
                        loop_x=x1;loop_y=y1;
                    }
                }else{x1=x2;y1=y2;}
            }
        }

        {
            const uint16_t span_end=(wall_t<=1024u)?wall_t:1024u;
            const int16_t zcur=doom_lerp_z88_t10(z0,z1,cur_t);
            const int16_t zend=doom_lerp_z88_t10(z0,z1,span_end);
            const int16_t floor88=(int16_t)((int16_t)floor<<8);
            const int16_t ceil88=(int16_t)((int16_t)ceil<<8);
            uint16_t plane_t=1025u;
            int16_t plane_z=0;

            if(zcur<=floor88){ plane_t=cur_t;plane_z=floor88; }
            else if(zcur>=ceil88){ plane_t=cur_t;plane_z=ceil88; }
            else if(zend<=floor88){ plane_t=build_plane_t10(z0,z1,floor88);plane_z=floor88; }
            else if(zend>=ceil88){ plane_t=build_plane_t10(z0,z1,ceil88);plane_z=ceil88; }

            if(plane_t<=span_end){
                if(hx) *hx=(int16_t)(ax+((int32_t)rx*plane_t>>10));
                if(hy) *hy=(int16_t)(ay+((int32_t)ry*plane_t>>10));
                if(hz) *hz=plane_z;
                return plane_t;
            }
        }

        if(wall_t>1024u) return 1025u;
        {
            const int16_t iz=doom_lerp_z88_t10(z0,z1,wall_t);
            uint8_t blocked=1u;
            if(wall_back<BUILD_SECTOR_COUNT && !build_is_mirror_pair(ss,wall_back)){
                int8_t bf,bc;uint8_t bd;
                build_load_sector(wall_back,NULL,NULL,&bf,&bc);
                bd=build_door_role_for_sector(wall_back);
                if(bd) bc=doom_door_ceil_ps((uint8_t)(bd-1u));
                {
                    const int8_t high_floor=(floor>bf)?floor:bf;
                    const int8_t low_ceil=(ceil<bc)?ceil:bc;
                    if(high_floor<low_ceil &&
                       iz>((int16_t)high_floor<<8) && iz<((int16_t)low_ceil<<8))
                        blocked=0u;
                }
            }
            if(blocked){
                if(hx) *hx=(int16_t)(ax+((int32_t)rx*wall_t>>10));
                if(hy) *hy=(int16_t)(ay+((int32_t)ry*wall_t>>10));
                if(hz) *hz=iz;
                return wall_t;
            }
            ss=wall_back;
            cur_t=(uint16_t)(wall_t+1u);
        }
    }
    return 1025u;
}
#endif

/* Long hitscan rays can hit a flat floor/ceiling without crossing a linedef.
 * Doom maps retain the exact sampled subsector walk. Build maps use the much
 * cheaper portal-boundary trace above. */
static uint16_t doom_trace_shot_3d_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                        int16_t z0,int16_t z1,
                                        int16_t *hx,int16_t *hy,int16_t *hz)
{
#if DOOM_BUILD_MAP
    static int16_t last_ax,last_ay;
    static uint16_t last_ss=0xffffu;
    uint16_t ss;
    /* Nine SSG pellets share exactly one origin, so resolve its sector once. */
    if(last_ss<BUILD_SECTOR_COUNT && ax==last_ax && ay==last_ay) ss=last_ss;
    else{
        ss=build_find_sector_xy_hint(build_find_hint,ax,ay);
        last_ax=ax;last_ay=ay;last_ss=ss;
    }
    return build_trace_shot_3d_t10(ss,ax,ay,bx,by,z0,z1,hx,hy,hz);
#else
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint16_t best=1025u;
    uint16_t ss=doom_find_subsector_xy(ax,ay);
    best=doom_trace_subsector_3d_t10(ss,ax,ay,bx,by,z0,z1,hx,hy,hz,best);
    for(uint16_t t=16u;t<=1024u && t<best;t=(uint16_t)(t+16u)){
        const int16_t x=(int16_t)(ax+((int32_t)rx*t>>10));
        const int16_t y=(int16_t)(ay+((int32_t)ry*t>>10));
        const int16_t z=doom_lerp_z88_t10(z0,z1,t);
        const uint16_t nss=doom_find_subsector_xy(x,y);
        const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(nss)<<8);
        const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(nss)<<8);
        if(nss!=ss){
            ss=nss;
            best=doom_trace_subsector_3d_t10(ss,ax,ay,bx,by,z0,z1,hx,hy,hz,best);
            if(t>=best) break;
        }
        if(z<=floor88 || z>=ceil88){
            best=t;
            if(hx) *hx=x;
            if(hy) *hy=y;
            if(hz) *hz=(z<=floor88)?floor88:ceil88;
            break;
        }
    }
    return best;
#endif
}

static uint16_t doom_trace_player_t10(const DoomPlayer *target,
                                      int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                      int16_t z0,int16_t z1)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    const int16_t tx=(int16_t)(doom_pos_full_x(target->x88)-ax);
    const int16_t ty=(int16_t)(doom_pos_full_y(target->y88)-ay);
    const int32_t len2=(int32_t)rx*rx+(int32_t)ry*ry;
    int32_t dot;
    uint16_t t;
    int16_t qx,qy,dx,dy,shot_z88;
    if(!target->active || target->respawn_ticks || len2<=0) return 1025u;
    dot=(int32_t)tx*rx+(int32_t)ty*ry;
    if(dot<0 || dot>len2) return 1025u;
    t=(uint16_t)(((uint32_t)dot<<10)/(uint32_t)len2);
    qx=(int16_t)(ax+((int32_t)rx*t>>10));qy=(int16_t)(ay+((int32_t)ry*t>>10));
    dx=(int16_t)(doom_pos_full_x(target->x88)-qx);
    dy=(int16_t)(doom_pos_full_y(target->y88)-qy);
    if((int32_t)dx*dx+(int32_t)dy*dy >
       (int32_t)DOOM_PLAYER_RADIUS_WAD*DOOM_PLAYER_RADIUS_WAD) return 1025u;
    shot_z88=doom_lerp_z88_t10(z0,z1,t);
    {
        const int16_t feet=(int16_t)((int16_t)doom_player_z_ps(target)<<8);
        const int16_t head=(int16_t)(feet+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8));
        if(shot_z88<feet || shot_z88>head) return 1025u;
    }
    return t;
}

static uint16_t doom_trace_any_player_t10(uint8_t shooter,
                                          int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                          int16_t z0,int16_t z1,uint8_t *target_out)
{
    uint16_t best=1025u;
    uint8_t best_target=0xffu;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        uint16_t t;
        if(i==shooter) continue;
        t=doom_trace_player_t10(&players[i],ax,ay,bx,by,z0,z1);
        if(t<best){best=t;best_target=i;}
    }
    if(target_out) *target_out=best_target;
    return best;
}

static void doom_spawn_effect_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl,uint8_t kind)
{
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) if(!puffs[i].active){
        puffs[i].x88=((int32_t)(x-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        puffs[i].y88=((int32_t)(y-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        puffs[i].z88=z88;puffs[i].ttl=ttl;puffs[i].active=kind;
        puff_ss[i]=doom_find_subsector_xy(x,y);
        return;
    }
}

static void doom_spawn_puff_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl)
{
    doom_spawn_effect_full(x,y,z88,ttl,DOOM_FX_PUFF);
}

static uint8_t doom_sfx_world_volume(int16_t x,int16_t y)
{
    const DoomPlayer *lp=&players[local_slot];
    const int16_t lx=doom_pos_full_x(lp->x88),ly=doom_pos_full_y(lp->y88);
    uint16_t d=doom_dist_approx((int16_t)(x-lx),(int16_t)(y-ly));
    if(d>=1024u) return 0u;
    return (uint8_t)(255u-(d>>2));
}

static void doom_sfx_at(uint8_t id,int16_t x,int16_t y)
{
    const uint8_t v=doom_sfx_world_volume(x,y);
    if(v) DoomSound_Play(id,v);
}

static void doom_sfx_player(uint8_t id,uint8_t slot)
{
    DoomPlayer *p=&players[slot];
    if(slot==local_slot) DoomSound_Play(id,255u);
    else doom_sfx_at(id,doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
}

static void doom_damage_player(uint8_t victim,uint8_t damage,uint8_t attacker)
{
    DoomPlayer *p=&players[victim];
    if(match_over || !p->active || p->respawn_ticks) return;
    /* Spawn protection only blocks combat damage. Environmental damage uses
     * attacker=0xff and remains active, so nukage cannot be exploited. */
    if(attacker<DOOM_MAX_PLAYERS && p->spawn_protect) return;
    /* Classic Doom armor: green absorbs floor(damage/3), blue absorbs
     * floor(damage/2), capped by remaining armor points. */
    if(p->armor && p->armor_type){
        uint8_t saved=(p->armor_type>=2u)?(uint8_t)(damage>>1):(uint8_t)(damage/3u);
        if(saved>p->armor) saved=p->armor;
        p->armor=(uint8_t)(p->armor-saved);
        damage=(uint8_t)(damage-saved);
        if(!p->armor) p->armor_type=0u;
    }
    if(damage>=p->health){
        const uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
        p->health=0u;p->armor=0u;p->armor_type=0u;p->respawn_ticks=1u;p->killer=attacker;
        p->cooldown=0u;p->muzzle_ticks=0u;
        /* A corpse no longer remains suspended if killed during a jump. The
         * camera begins at standing eye height over the local floor and then
         * sinks smoothly toward it while tracking the killer. */
        p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)<<8);
        p->vz88=0;p->on_ground=1u;
        p->spawn_protect=0u;
        doom_sfx_player(DOOM_SFX_DEATH,victim);
        if(attacker<DOOM_MAX_PLAYERS && attacker!=victim){
            if(players[attacker].frags<99) players[attacker].frags++;
            doom_check_frag_limit(attacker);
        }else{
            /* Classic deathmatch convention: suicides and environmental
             * deaths count against the victim rather than rewarding anyone. */
            if(players[victim].frags>-99) players[victim].frags--;
        }
    }else{
        p->health=(uint8_t)(p->health-damage);
        if(victim==local_slot && (damage>=10u || attacker==0xffu)) DoomSound_Play(DOOM_SFX_HURT,255u);
    }
}

static void doom_fire_ssg(uint8_t slot,int8_t shot_pitch_q4)
{
    static const int8_t spread[9]={-32,-24,-16,-8,0,8,16,24,32};
    static const int8_t vspread[9]={-4,3,-2,4,0,-3,2,-4,4};
    DoomPlayer *p=&players[slot];
    const int16_t ax=doom_pos_full_x(p->x88),ay=doom_pos_full_y(p->y88);
    const int16_t z0=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS)<<8);
    uint8_t hits[DOOM_MAX_PLAYERS]={0u};
    for(uint8_t i=0;i<9u;++i){
        uint16_t a=doom_angle_add(p->angle,spread[i]);
        int8_t pitch=doom_clamp_pitch_q4((int16_t)shot_pitch_q4+vspread[i]);
        int16_t sn=doom_sin10(a);
        int16_t cs=doom_sin10(doom_angle_add(a,DOOM_ANGLE_QUARTER));
        int16_t bx=(int16_t)(ax+((int32_t)cs*2048>>8));
        int16_t by=(int16_t)(ay+((int32_t)sn*2048>>8));
        int16_t z1=(int16_t)(z0+doom_pitch_dz88(2048,pitch));
        int16_t hx=bx,hy=by,hz=z1;
        uint8_t target=0xffu;
        uint16_t tw=doom_trace_shot_3d_t10(ax,ay,bx,by,z0,z1,&hx,&hy,&hz);
        uint16_t tp=doom_trace_any_player_t10(slot,ax,ay,bx,by,z0,z1,&target);
        {
            int16_t sx,sy;
            if(tp<tw){
                sx=(int16_t)(ax+((int32_t)(bx-ax)*tp>>10));
                sy=(int16_t)(ay+((int32_t)(by-ay)*tp>>10));
            }else if(tw<=1024u){ sx=hx;sy=hy; }
            else{ sx=bx;sy=by; }
            doom_check_shoot_doors(ax,ay,sx,sy);
        }
        if(tp<tw && target<DOOM_MAX_PLAYERS) hits[target]++;
        else if(tw<=1024u) doom_spawn_puff_full(hx,hy,hz,12u);
    }
    for(uint8_t target=0u;target<DOOM_MAX_PLAYERS;++target) if(hits[target]){
        DoomPlayer *t=&players[target];
        doom_spawn_effect_full(doom_pos_full_x(t->x88),doom_pos_full_y(t->y88),
            (int16_t)((doom_player_z_ps(t)+(DOOM_PLAYER_HEIGHT_PS/2))<<8),8u,DOOM_FX_PLAYER_HIT);
        if(slot==local_slot && !players[target].spawn_protect) hitmarker_ticks=3u;
        doom_damage_player(target,(uint8_t)(hits[target]*12u),slot);
    }
    doom_sfx_player(DOOM_SFX_SSG,slot);
    p->cooldown=DOOM_SSG_COOLDOWN;p->muzzle_ticks=5u;
}

static void doom_fire_chaingun(uint8_t slot,int8_t shot_pitch_q4)
{
    static const int8_t hspread[8]={-8,4,-4,7,0,-6,5,-2};
    static const int8_t vspread[8]={-2,1,0,2,-1,1,-2,0};
    DoomPlayer *p=&players[slot];
    const uint8_t si=(uint8_t)((sim_frame+(uint16_t)slot*3u)&7u);
    const uint16_t a=doom_angle_add(p->angle,hspread[si]);
    const int8_t pitch=doom_clamp_pitch_q4((int16_t)shot_pitch_q4+vspread[si]);
    const int16_t ax=doom_pos_full_x(p->x88),ay=doom_pos_full_y(p->y88);
    const int16_t z0=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS)<<8);
    const int16_t sn=doom_sin10(a),cs=doom_sin10(doom_angle_add(a,DOOM_ANGLE_QUARTER));
    const int16_t bx=(int16_t)(ax+((int32_t)cs*2048>>8));
    const int16_t by=(int16_t)(ay+((int32_t)sn*2048>>8));
    const int16_t z1=(int16_t)(z0+doom_pitch_dz88(2048,pitch));
    int16_t hx=bx,hy=by,hz=z1;
    uint8_t target=0xffu;
    const uint16_t tw=doom_trace_shot_3d_t10(ax,ay,bx,by,z0,z1,&hx,&hy,&hz);
    const uint16_t tp=doom_trace_any_player_t10(slot,ax,ay,bx,by,z0,z1,&target);
    {
        int16_t sx,sy;
        if(tp<tw){
            sx=(int16_t)(ax+((int32_t)(bx-ax)*tp>>10));
            sy=(int16_t)(ay+((int32_t)(by-ay)*tp>>10));
        }else if(tw<=1024u){ sx=hx;sy=hy; }
        else{ sx=bx;sy=by; }
        doom_check_shoot_doors(ax,ay,sx,sy);
    }
    if(tp<tw && target<DOOM_MAX_PLAYERS){
        const int16_t ix=(int16_t)(ax+((int32_t)(bx-ax)*tp>>10));
        const int16_t iy=(int16_t)(ay+((int32_t)(by-ay)*tp>>10));
        const int16_t iz=doom_lerp_z88_t10(z0,z1,tp);
        doom_spawn_effect_full(ix,iy,iz,6u,DOOM_FX_PLAYER_HIT);
        if(slot==local_slot && !players[target].spawn_protect) hitmarker_ticks=3u;
        doom_damage_player(target,8u,slot);
    }else if(tw<=1024u) doom_spawn_puff_full(hx,hy,hz,6u);
    doom_sfx_player(DOOM_SFX_CHAINGUN,slot);
    p->cooldown=DOOM_CHAINGUN_COOLDOWN;p->muzzle_ticks=2u;
}

static void doom_spawn_projectile(uint8_t slot,uint8_t type,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    int16_t sn=doom_sin10(p->angle);
    int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i) if(!projectiles[i].active){
        projectiles[i].x88=p->x88+((int32_t)cs*24/8);
        projectiles[i].y88=p->y88+((int32_t)sn*24/8);
        projectiles[i].angle=p->angle;
        projectiles[i].z88=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS-1)<<8);
        projectiles[i].pitch_q4=doom_clamp_pitch_q4(shot_pitch_q4);
        projectiles[i].type=type;projectiles[i].owner=slot;
        projectiles[i].ttl=(type==DOOM_PROJECTILE_ROCKET)?120u:90u;
        projectiles[i].ss=doom_find_subsector_xy(doom_pos_full_x(projectiles[i].x88),
                                                doom_pos_full_y(projectiles[i].y88));
        projectiles[i].active=1u;break;
    }
    doom_sfx_player((type==DOOM_PROJECTILE_ROCKET)?DOOM_SFX_ROCKET:DOOM_SFX_PLASMA,slot);
    p->cooldown=(type==DOOM_PROJECTILE_ROCKET)?DOOM_ROCKET_COOLDOWN:DOOM_PLASMA_COOLDOWN;
    p->muzzle_ticks=(type==DOOM_PROJECTILE_ROCKET)?5u:3u;
}

static void doom_fire_weapon(uint8_t slot,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    if(p->cooldown || p->respawn_ticks) return;
    if(!doom_weapon_usable(p,p->weapon)){
        const uint8_t fallback=doom_best_usable_weapon(p,p->weapon);
        if(fallback!=p->weapon){
            p->weapon=fallback;
            if(slot==local_slot) desired_weapon=fallback;
            /* Switching replaces the empty click; holding FIRE will shoot the
             * fallback on the following simulation tick. */
            p->cooldown=2u;
            return;
        }
        if(slot==local_slot) DoomSound_Play(DOOM_SFX_DRY,165u);
        p->cooldown=4u;
        return;
    }
    if(p->weapon==DOOM_WEAPON_SSG){
        p->ammo[DOOM_WEAPON_SSG]-=2u;
        doom_fire_ssg(slot,shot_pitch_q4);
    }else if(p->weapon==DOOM_WEAPON_ROCKET){
        p->ammo[DOOM_WEAPON_ROCKET]--;
        doom_spawn_projectile(slot,DOOM_PROJECTILE_ROCKET,shot_pitch_q4);
    }else if(p->weapon==DOOM_WEAPON_PLASMA){
        p->ammo[DOOM_WEAPON_PLASMA]--;
        doom_spawn_projectile(slot,DOOM_PROJECTILE_PLASMA,shot_pitch_q4);
    }else{
        p->ammo[DOOM_WEAPON_CHAINGUN]--;
        doom_fire_chaingun(slot,shot_pitch_q4);
    }
}

static void doom_projectile_impact(DoomProjectile *pr,int16_t hx,int16_t hy,int16_t hz88)
{
    doom_spawn_effect_full(hx,hy,hz88,
                           (pr->type==DOOM_PROJECTILE_ROCKET)?20u:8u,
                           (pr->type==DOOM_PROJECTILE_ROCKET)?DOOM_FX_ROCKET:DOOM_FX_PLASMA);
    doom_sfx_at((pr->type==DOOM_PROJECTILE_ROCKET)?DOOM_SFX_EXPLODE:DOOM_SFX_PLASMA_HIT,hx,hy);
    if(pr->type==DOOM_PROJECTILE_ROCKET){
        for(uint8_t p=0;p<DOOM_MAX_PLAYERS;++p){
            int16_t dx=(int16_t)(doom_pos_full_x(players[p].x88)-hx);
            int16_t dy=(int16_t)(doom_pos_full_y(players[p].y88)-hy);
            if(players[p].active && !players[p].respawn_ticks &&
               (int32_t)dx*dx+(int32_t)dy*dy <= 64L*64L){
                if(pr->owner==local_slot && p!=local_slot && !players[p].spawn_protect) hitmarker_ticks=3u;
                doom_damage_player(p,70u,pr->owner);
            }
        }
    }
    pr->active=0u;
}

static void doom_update_projectiles(void)
{
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i){
        DoomProjectile *pr=&projectiles[i];
        uint8_t target;
        int16_t sn,cs,ax,ay,bx,by,hx=0,hy=0,hz=0,z0,z1;
        uint8_t speed;
        if(!pr->active) continue;
        if(pr->ttl==0u){pr->active=0u;continue;}
        pr->ttl=(pr->ttl>2u)?(uint8_t)(pr->ttl-2u):0u;
        sn=doom_sin10(pr->angle);
        cs=doom_sin10(doom_angle_add(pr->angle,DOOM_ANGLE_QUARTER));
        speed=(pr->type==DOOM_PROJECTILE_ROCKET)?12u:15u;
        ax=doom_pos_full_x(pr->x88);ay=doom_pos_full_y(pr->y88);z0=pr->z88;
        /* Sweep one segment spanning exactly two former 60 Hz projectile
         * advances. This halves trace count without changing open-space speed. */
        pr->x88+=((int32_t)cs*speed/8)*2;pr->y88+=((int32_t)sn*speed/8)*2;
        z1=(int16_t)(z0+(int16_t)(doom_pitch_dz88(speed,pr->pitch_q4)*2));
        pr->z88=z1;
        bx=doom_pos_full_x(pr->x88);by=doom_pos_full_y(pr->y88);
        {
            const uint16_t oldss=pr->ss;
            const uint16_t newss=doom_find_subsector_xy(bx,by);
            uint16_t wallt=doom_trace_subsector_3d_t10(oldss,ax,ay,bx,by,z0,z1,
                                                        &hx,&hy,&hz,1025u);
            if(newss!=oldss)
                wallt=doom_trace_subsector_3d_t10(newss,ax,ay,bx,by,z0,z1,
                                                   &hx,&hy,&hz,wallt);
            if(wallt<=1024u){
                doom_projectile_impact(pr,hx,hy,hz);
                continue;
            }
            {
                const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(newss)<<8);
                const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(newss)<<8);
                if(z1<=floor88 || z1>=ceil88){
                    doom_projectile_impact(pr,bx,by,(z1<=floor88)?floor88:ceil88);
                    continue;
                }
            }
            pr->ss=newss;
        }
        {
            const uint16_t tp=doom_trace_any_player_t10(pr->owner,ax,ay,bx,by,z0,z1,&target);
            if(tp<=1024u && target<DOOM_MAX_PLAYERS){
                const int16_t iz=doom_lerp_z88_t10(z0,z1,tp);
                if(pr->owner==local_slot && !players[target].spawn_protect) hitmarker_ticks=3u;
                if(pr->type==DOOM_PROJECTILE_ROCKET) doom_damage_player(target,100u,pr->owner);
                else doom_damage_player(target,20u,pr->owner);
                {
                    const int16_t ix=(int16_t)(ax+((int32_t)(bx-ax)*tp>>10));
                    const int16_t iy=(int16_t)(ay+((int32_t)(by-ay)*tp>>10));
                    doom_spawn_effect_full(ix,iy,iz,
                        (pr->type==DOOM_PROJECTILE_ROCKET)?20u:8u,
                        (pr->type==DOOM_PROJECTILE_ROCKET)?DOOM_FX_ROCKET:DOOM_FX_PLASMA);
                    doom_sfx_at((pr->type==DOOM_PROJECTILE_ROCKET)?DOOM_SFX_EXPLODE:DOOM_SFX_PLASMA_HIT,ix,iy);
                }
                pr->active=0u;
            }
        }
    }
}

static void doom_update_puffs(void)
{
    if(hitmarker_ticks) --hitmarker_ticks;
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) if(puffs[i].active){
        if(puffs[i].ttl) puffs[i].ttl=(puffs[i].ttl>2u)?(uint8_t)(puffs[i].ttl-2u):0u;
        if(!puffs[i].ttl){puffs[i].active=0u;puff_ss[i]=0xffffu;}
    }
}

static void doom_apply_player_input(uint8_t slot,uint8_t input,uint8_t aux,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    const uint8_t weapon=(uint8_t)(aux&DA_WEAPON_MASK);
    const uint8_t jump=(uint8_t)(aux&DA_JUMP);
    const int16_t old_z88=p->z88;
    const uint8_t pressed=(uint8_t)(input & (uint8_t)~prev_input[slot]);
    const uint8_t jump_pressed=(uint8_t)(jump && !(prev_aux[slot]&DA_JUMP));
    if(p->respawn_ticks){
        turn_hold[slot]=0u;
        /* Death is a persistent state.  The counter is only the death-camera
         * age; it never reaches zero on its own.  A fresh respawn request is
         * carried in the deterministic aux byte, so link peers respawn on the
         * same simulation tick. */
        if((aux&DA_RESPAWN) && !(prev_aux[slot]&DA_RESPAWN)){
            doom_spawn_player(slot);
            prev_input[slot]=input;prev_aux[slot]=aux;return;
        }
        if(p->respawn_ticks<254u) p->respawn_ticks=(uint8_t)(p->respawn_ticks+2u);
        else p->respawn_ticks=255u;
        /* Original-Doom-like death camera: remain at the corpse and turn
         * toward the killer instead of switching to the killer's viewpoint. */
        if(p->killer<DOOM_MAX_PLAYERS && p->killer!=slot && players[p->killer].active &&
           !players[p->killer].respawn_ticks){
            const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
            const int16_t kx=doom_pos_full_x(players[p->killer].x88);
            const int16_t ky=doom_pos_full_y(players[p->killer].y88);
            const int16_t dx=(int16_t)(kx-px),dy=(int16_t)(ky-py);
            const int16_t sn=doom_sin10(p->angle);
            const int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
            const int32_t cross=(int32_t)cs*dy-(int32_t)sn*dx;
            const uint16_t dist=doom_dist_approx(dx,dy);
            if(cross>(int32_t)dist*4) p->angle=doom_angle_add(p->angle,DOOM_DEATH_TURN_STEP10);
            else if(cross<-(int32_t)dist*4) p->angle=doom_angle_add(p->angle,-(int16_t)DOOM_DEATH_TURN_STEP10);
        }
        prev_input[slot]=input;prev_aux[slot]=aux;return;
    }
    if(weapon<DOOM_WEAPON_COUNT && (p->owned&DOOM_WEAPON_BIT(weapon))) p->weapon=weapon;
    if(p->spawn_protect) p->spawn_protect--;
    if(p->cooldown) p->cooldown=(p->cooldown>2u)?(uint8_t)(p->cooldown-2u):0u;
    if(p->muzzle_ticks) p->muzzle_ticks=(p->muzzle_ticks>2u)?(uint8_t)(p->muzzle_ticks-2u):0u;
    {
        const uint8_t turning=(uint8_t)(((input&DI_TURN_L)!=0u)^((input&DI_TURN_R)!=0u));
        int16_t step=0;
        if(turning){
            uint8_t held=turn_hold[slot];
            /* Sum two virtual 60 Hz turn steps. This preserves the fine-tap
             * acceleration curve while gameplay itself only runs at 30 Hz. */
            for(uint8_t sub=0u;sub<2u;++sub){
                int16_t one;
                if(held<255u) ++held;
                if(held<=DOOM_PAD_TURN_FINE_TICKS) one=1;
                else if(held<=DOOM_PAD_TURN_MED_TICKS) one=2;
                else if(held<=DOOM_PAD_TURN_FAST_TICKS) one=4;
                else one=DOOM_PAD_TURN_MAX10;
                step=(int16_t)(step+one);
            }
            turn_hold[slot]=held;
            if(input&DI_TURN_R) step=-step;
#if DOOM_ENABLE_BOTS
            if(game_mode==DOOM_MODE_BOT && slot>0u){
                if(bot_skill==DOOM_BOT_SKILL_EASY) step=(int16_t)(step/2);
                else if(bot_skill==DOOM_BOT_SKILL_NORMAL) step=(int16_t)(((int32_t)step*3)/4);
                if(step==0) step=(input&DI_TURN_R)?-1:1;
            }
#endif
            p->angle=doom_angle_add(p->angle,step);
        }else turn_hold[slot]=0u;
        /* High nibble is a signed four-bit fine yaw delta. Mouse movement is
         * sampled once per VSYNC and therefore remains deterministic in link play. */
        {
            int8_t fine=(int8_t)(aux>>DA_TURN_SHIFT);
            if(fine&0x08) fine=(int8_t)(fine-16);
            if(fine) p->angle=doom_angle_add(p->angle,fine);
        }
    }
    if(pressed&DI_USE) doom_use_world_player(p);
    if(jump_pressed && p->on_ground){
        p->vz88=DOOM_JUMP_VEL88;
        p->on_ground=0u;
    }
    {
        const int16_t sn=doom_sin10(p->angle);
        const int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
        /* One swept move replaces two old 60 Hz collision passes while
         * preserving the exact open-space displacement after integer rounding. */
        const int16_t fdx=(int16_t)((((int32_t)cs*5)/8)*2);
        const int16_t fdy=(int16_t)((((int32_t)sn*5)/8)*2);
        const int16_t ldx=(int16_t)-fdy,ldy=fdx;
        const uint8_t fa=(uint8_t)(((input&DI_FWD)!=0u)^((input&DI_BACK)!=0u));
        const uint8_t sa=(uint8_t)(((input&DI_STRAFE_L)!=0u)^((input&DI_STRAFE_R)!=0u));
        int16_t dx=0,dy=0;
        if((input&DI_FWD) && !(input&DI_BACK)){dx+=fdx;dy+=fdy;}
        if((input&DI_BACK) && !(input&DI_FWD)){dx-=fdx;dy-=fdy;}
        if((input&DI_STRAFE_L) && !(input&DI_STRAFE_R)){dx+=ldx;dy+=ldy;}
        if((input&DI_STRAFE_R) && !(input&DI_STRAFE_L)){dx-=ldx;dy-=ldy;}
        if(fa&&sa){dx=(int16_t)(((int32_t)dx*181)>>8);dy=(int16_t)(((int32_t)dy*181)>>8);}
#if DOOM_ENABLE_BOTS
        if(game_mode==DOOM_MODE_BOT && slot>0u){
            if(bot_skill==DOOM_BOT_SKILL_EASY){dx=(int16_t)(((int32_t)dx*3)/4);dy=(int16_t)(((int32_t)dy*3)/4);}
            else if(bot_skill==DOOM_BOT_SKILL_NORMAL){dx=(int16_t)(((int32_t)dx*7)/8);dy=(int16_t)(((int32_t)dy*7)/8);}
        }
#endif
        if(dx||dy) doom_try_move_player(slot,dx,dy);
    }
    doom_update_player_z(p);
    build_check_transport(slot,old_z88);
    {
        const uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
        const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);
        if(p->on_ground && p->z88==floor88 && doom_subsector_hurt(ss)){
            uint8_t ht=(uint8_t)(p->hurt_ticks+2u);
            if(ht>=DOOM_HURT_PERIOD){
                p->hurt_ticks=0u;
                doom_damage_player(slot,DOOM_HURT_DAMAGE,0xffu);
            }else p->hurt_ticks=ht;
        }else p->hurt_ticks=0u;
    }
    doom_check_pickups(slot);
    if(input&DI_FIRE){
        p->spawn_protect=0u;
        doom_fire_weapon(slot,shot_pitch_q4);
    }
    prev_input[slot]=input;prev_aux[slot]=aux;
}

static void doom_sim_tick(uint8_t in0,uint8_t aux0,int8_t pitch0,
                          uint8_t in1,uint8_t aux1,int8_t pitch1)
{
    if(match_over){
        if((in0|in1)&DI_USE) doom_zero_scores_and_reset();
        return;
    }
    /* Move platforms first so grounded players ride the new floor position in
     * the same 30 Hz tick. Newly triggered lifts begin moving next tick. */
    doom_update_lifts();
    doom_apply_player_input(0u,in0,aux0,pitch0);
    doom_apply_player_input(1u,in1,aux1,pitch1);
    doom_update_doors(2u);
    doom_update_projectiles();
    doom_update_puffs();
    doom_update_pickups();
#if WITH_LINK_CHAT
    if(chat_remote_ttl) chat_remote_ttl=(chat_remote_ttl>2u)?(uint8_t)(chat_remote_ttl-2u):0u;
#endif
}

static void doom_sim_tick_bots(uint8_t human_in,uint8_t human_aux,int8_t human_pitch)
{
    if(match_over){
        if(human_in&DI_USE) doom_zero_scores_and_reset();
        return;
    }
    doom_update_lifts();
    doom_apply_player_input(0u,human_in,human_aux,human_pitch);
#if DOOM_ENABLE_BOTS
    for(uint8_t bi=0u;bi<bot_count && bi<DOOM_MAX_BOTS;++bi)
        doom_apply_player_input((uint8_t)(bi+1u),bot_input[bi],bot_aux[bi],bot_pitch_q4[bi]);
#endif
    doom_update_doors(2u);
    doom_update_projectiles();doom_update_puffs();doom_update_pickups();
}

static int8_t doom_clamp_turn_code(int16_t v)
{
    if(v>7) return 7;
    if(v<-8) return -8;
    return (int8_t)v;
}

static uint8_t doom_encode_input(uint16_t pad,uint16_t kb)
{
    uint8_t v=0u;
    if(pad&BTN_UP) v|=DI_FWD;
    if(pad&BTN_DOWN) v|=DI_BACK;
    if(pad&BTN_LEFT) v|=DI_TURN_L;
    if(pad&BTN_RIGHT) v|=DI_TURN_R;
    if(pad&BTN_SL) v|=DI_STRAFE_L;
    if(pad&BTN_SR) v|=DI_STRAFE_R;
    if(pad&BTN_A) v|=DI_USE;
    if(pad&BTN_B) v|=DI_FIRE;
#if WITH_KEYBOARD
    if(kb&DOOM_KB_FWD) v|=DI_FWD;
    if(kb&DOOM_KB_BACK) v|=DI_BACK;
    if(kb&DOOM_KB_TURN_L) v|=DI_TURN_L;
    if(kb&DOOM_KB_TURN_R) v|=DI_TURN_R;
    if(kb&DOOM_KB_STRAFE_L) v|=DI_STRAFE_L;
    if(kb&DOOM_KB_STRAFE_R) v|=DI_STRAFE_R;
    if(kb&DOOM_KB_USE) v|=DI_USE;
    if(kb&DOOM_KB_FIRE) v|=DI_FIRE;
#else
    (void)kb;
#endif
    return v;
}

static uint8_t doom_encode_aux(uint16_t pad,uint16_t pressed,uint16_t kb,
                               uint8_t key_event,int8_t fine_turn)
{
    const uint16_t respawn_buttons=(uint16_t)(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|
                                              BTN_SL|BTN_SR|BTN_A|BTN_B|BTN_X|BTN_Y|BTN_START|BTN_SELECT);
    uint8_t jump=(uint8_t)((pad&BTN_X)!=0u);
    uint8_t respawn=(uint8_t)((pressed&respawn_buttons)!=0u);
    const uint8_t turn_nibble=(uint8_t)((uint8_t)fine_turn&0x0fu);
#if WITH_KEYBOARD
    if(kb&DOOM_KB_JUMP) jump=1u;
    if(key_event!=0u) respawn=1u;
#else
    (void)kb;(void)key_event;
#endif
    return (uint8_t)((desired_weapon&DA_WEAPON_MASK) |
                     (jump?DA_JUMP:0u) |
                     (respawn?DA_RESPAWN:0u) |
                     (uint8_t)(turn_nibble<<DA_TURN_SHIFT));
}

static uint16_t doom_dist_approx(int16_t dx,int16_t dy)
{
    uint16_t ax=doom_abs16(dx),ay=doom_abs16(dy);
    uint16_t hi=ax>ay?ax:ay,lo=ax>ay?ay:ax;
    return (uint16_t)(hi+(lo>>1));
}

#if DOOM_ENABLE_BOTS
static uint8_t doom_bot_rand8(uint8_t bi)
{
    uint8_t x=bot_rng[bi];
    if(!x) x=(uint8_t)(0x5du+bi*23u);
    x^=(uint8_t)(x<<3);x^=(uint8_t)(x>>5);x^=(uint8_t)(x<<1);
    bot_rng[bi]=x;
    return x;
}

static uint8_t doom_bot_decision_reload(void)
{
    return bot_skill==DOOM_BOT_SKILL_EASY?3u:
           bot_skill==DOOM_BOT_SKILL_NORMAL?2u:1u;
}

static uint8_t doom_bot_reaction_ticks(void)
{
    return bot_skill==DOOM_BOT_SKILL_EASY?15u:
           bot_skill==DOOM_BOT_SKILL_NORMAL?7u:2u;
}

static void doom_bot_refresh_aim_error(uint8_t bi)
{
    const uint8_t yaw_amp=bot_skill==DOOM_BOT_SKILL_EASY?40u:
                          bot_skill==DOOM_BOT_SKILL_NORMAL?20u:6u;
    const uint8_t pitch_amp=bot_skill==DOOM_BOT_SKILL_EASY?8u:
                            bot_skill==DOOM_BOT_SKILL_NORMAL?4u:1u;
    int16_t r=(int16_t)(doom_bot_rand8(bi)&0x7fu)-64;
    bot_aim_yaw_q8[bi]=(int8_t)((r*yaw_amp)>>6);
    r=(int16_t)(doom_bot_rand8(bi)&0x7fu)-64;
    bot_aim_pitch_q4[bi]=(int8_t)((r*pitch_amp)>>6);
}

static void doom_bot_reset(void)
{
    bot_pending_input_actions=bot_pending_aux_actions=0u;bot_mouse_turn_pending=0;bot_decision_cursor=0u;
    for(uint8_t bi=0u;bi<DOOM_MAX_BOTS;++bi){
        const uint8_t slot=(uint8_t)(bi+1u);
        bot_input[bi]=0u;bot_aux[bi]=DOOM_WEAPON_SSG;bot_pitch_q4[bi]=0;
        bot_waypoint[bi]=(DOOM_DM_START_COUNT>1u)?(uint8_t)((bi+1u)%DOOM_DM_START_COUNT):0u;
        bot_stuck[bi]=0u;bot_decision_ticks[bi]=bi;
        bot_has_los[bi]=0u;bot_los_ticks[bi]=0u;
        bot_rng[bi]=(uint8_t)(link_seed^(link_seed>>8)^0xa7u^(uint8_t)(bi*53u));
        if(!bot_rng[bi]) bot_rng[bi]=(uint8_t)(0x5du+bi);
        bot_aim_yaw_q8[bi]=0;bot_aim_pitch_q4[bi]=0;
        bot_goal_x[bi]=0;bot_goal_y[bi]=0;bot_goal_sector[bi]=0xffu;bot_goal_ttl[bi]=0u;
        if(slot<DOOM_MAX_PLAYERS){
            bot_last_x[bi]=doom_pos_full_x(players[slot].x88);
            bot_last_y[bi]=doom_pos_full_y(players[slot].y88);
        }
    }
}

static int16_t doom_nav_sign10(uint16_t v)
{
    v&=0x03ffu;
    return (v&0x0200u)?(int16_t)(v|0xfc00u):(int16_t)v;
}

static uint8_t doom_nav_sector_for_xy(int16_t x,int16_t y)
{
#if DOOM_BUILD_MAP
    (void)x;(void)y;
    return 0u;
#else
    const uint16_t ss=doom_find_subsector_xy(x,y);
    return pgm_read_byte(&doom_ss_sector[ss]);
#endif
}

static void doom_nav_load_edge(uint16_t id,uint8_t *neighbour,int16_t *x,int16_t *y)
{
    const uint32_t p=(uint32_t)pgm_read_byte(&doom_nav_edges[id].b0) |
                     ((uint32_t)pgm_read_byte(&doom_nav_edges[id].b1)<<8) |
                     ((uint32_t)pgm_read_byte(&doom_nav_edges[id].b2)<<16);
    *neighbour=pgm_read_byte(&doom_nav_edges[id].neighbour);
    *x=(int16_t)(DOOM_MAP_CENTER_X + doom_nav_sign10((uint16_t)p)*DOOM_RUNTIME_PRESCALE);
    *y=(int16_t)(DOOM_MAP_CENTER_Y + doom_nav_sign10((uint16_t)(p>>10))*DOOM_RUNTIME_PRESCALE);
}

static void doom_bot_line_midpoint(uint16_t v1,uint16_t v2,int16_t *x,int16_t *y)
{
    int16_t x1,y1,x2,y2;
    doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
    *x=(int16_t)(((int32_t)x1+x2)/2);*y=(int16_t)(((int32_t)y1+y2)/2);
}

static uint8_t doom_bot_door_for_sector(uint8_t sector)
{
#if DOOM_DOOR_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i)
        if(pgm_read_byte(&doom_doors[i].sector)==sector) return i;
#else
    (void)sector;
#endif
    return 0xffu;
}

static uint8_t doom_bot_lift_for_sector(uint16_t sector)
{
#if DOOM_LIFT_COUNT > 0
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i)
        #if DOOM_BUILD_MAP
        if(pgm_read_word(&doom_lifts[i].sector)==sector) return i;
#else
        if(pgm_read_byte(&doom_lifts[i].sector)==sector) return i;
#endif
#else
    (void)sector;
#endif
    return 0xffu;
}

static void doom_bot_consider_trigger(uint16_t v1,uint16_t v2,uint8_t action,
                                      int16_t bx,int16_t by,uint16_t *best,
                                      uint8_t *best_action,int16_t *tx,int16_t *ty,uint8_t *tsec)
{
    int16_t x,y;uint16_t d;
    doom_bot_line_midpoint(v1,v2,&x,&y);
    d=doom_dist_approx((int16_t)(x-bx),(int16_t)(y-by));
    if(d>=*best) return;
    *best=d;*best_action=action;*tx=x;*ty=y;
    /* A trigger midpoint can lie exactly on a BSP boundary. Nudge the sector
     * probe a few WAD units toward the bot so a manual door switch routes to
     * the usable/front side instead of into the closed door sector. */
    *tsec=doom_nav_sector_for_xy((int16_t)(x+(bx>x?4:(bx<x?-4:0))),
                                 (int16_t)(y+(by>y?4:(by<y?-4:0))));
}

static uint8_t doom_bot_find_door_trigger(uint8_t door,int16_t bx,int16_t by,
                                          int16_t *tx,int16_t *ty,uint8_t *tsec)
{
#if DOOM_BUILD_MAP
    (void)door;(void)bx;(void)by;(void)tx;(void)ty;(void)tsec;
    return DOOM_BOT_MECH_NONE;
#else
    uint16_t best=0xffffu;uint8_t action=DOOM_BOT_MECH_NONE;
#if DOOM_DOOR_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_TRIGGER_COUNT;++i) if(pgm_read_byte(&doom_door_triggers[i].door)==door)
        doom_bot_consider_trigger(pgm_read_word(&doom_door_triggers[i].v1),
                                  pgm_read_word(&doom_door_triggers[i].v2),DOOM_BOT_MECH_USE,
                                  bx,by,&best,&action,tx,ty,tsec);
#endif
#if DOOM_DOOR_USE_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_USE_GROUP_COUNT;++i) if(pgm_read_word(&doom_door_use_groups[i].mask)&((uint16_t)1u<<door))
        doom_bot_consider_trigger(pgm_read_word(&doom_door_use_groups[i].v1),
                                  pgm_read_word(&doom_door_use_groups[i].v2),DOOM_BOT_MECH_USE,
                                  bx,by,&best,&action,tx,ty,tsec);
#endif
#if DOOM_DOOR_WALK_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_WALK_GROUP_COUNT;++i) if(pgm_read_word(&doom_door_walk_groups[i].mask)&((uint16_t)1u<<door))
        doom_bot_consider_trigger(pgm_read_word(&doom_door_walk_groups[i].v1),
                                  pgm_read_word(&doom_door_walk_groups[i].v2),DOOM_BOT_MECH_WALK,
                                  bx,by,&best,&action,tx,ty,tsec);
#endif
#if DOOM_DOOR_SHOOT_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_SHOOT_GROUP_COUNT;++i) if(pgm_read_word(&doom_door_shoot_groups[i].mask)&((uint16_t)1u<<door))
        doom_bot_consider_trigger(pgm_read_word(&doom_door_shoot_groups[i].v1),
                                  pgm_read_word(&doom_door_shoot_groups[i].v2),DOOM_BOT_MECH_SHOOT,
                                  bx,by,&best,&action,tx,ty,tsec);
#endif
    return action;
#endif
}

static uint8_t doom_bot_find_lift_trigger(uint8_t lift,int16_t bx,int16_t by,
                                          int16_t *tx,int16_t *ty,uint8_t *tsec)
{
#if DOOM_LIFT_TRIGGER_COUNT > 0
    uint16_t best=0xffffu;uint8_t action=DOOM_BOT_MECH_NONE;
    const uint8_t bit=(uint8_t)(1u<<lift);
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        const uint8_t fl=pgm_read_byte(&doom_lift_triggers[i].flags);
        if(!(fl&bit)) continue;
        doom_bot_consider_trigger(pgm_read_word(&doom_lift_triggers[i].v1),
                                  pgm_read_word(&doom_lift_triggers[i].v2),
                                  (fl&DOOM_LIFT_TRIGGER_USE)?DOOM_BOT_MECH_USE:DOOM_BOT_MECH_WALK,
                                  bx,by,&best,&action,tx,ty,tsec);
    }
    return action;
#else
    (void)lift;(void)bx;(void)by;(void)tx;(void)ty;(void)tsec;
    return DOOM_BOT_MECH_NONE;
#endif
}

/* Breadth-first search from the goal sector back toward the bot. Parent and
 * queue arrays borrow sBuffer before ArduboyClear(), avoiding permanent SRAM. */
static uint8_t doom_bot_nav_next_sector(uint8_t from,uint8_t goal)
{
    uint8_t *const parent=sBuffer;
    uint8_t *const queue=sBuffer+DOOM_SECTOR_COUNT;
    uint8_t head=0u,tail=0u;
    if(from>=DOOM_SECTOR_COUNT || goal>=DOOM_SECTOR_COUNT) return 0xffu;
    if(from==goal) return goal;
    for(uint16_t i=0u;i<DOOM_SECTOR_COUNT;++i) parent[i]=0xffu;
    parent[goal]=goal;queue[tail++]=goal;
    while(head<tail){
        const uint8_t sec=queue[head++];
        const uint16_t first=pgm_read_word(&doom_nav_offsets[sec]);
        const uint16_t last=pgm_read_word(&doom_nav_offsets[(uint8_t)(sec+1u)]);
        for(uint16_t e=first;e<last;++e){
            const uint8_t nb=pgm_read_byte(&doom_nav_edges[e].neighbour);
            if(nb>=DOOM_SECTOR_COUNT || parent[nb]!=0xffu) continue;
            parent[nb]=sec;
            if(nb==from) return sec;
            queue[tail++]=nb;
        }
    }
    return 0xffu;
}

static uint8_t doom_bot_nav_portal(uint8_t from,uint8_t next,int16_t bx,int16_t by,
                                   int16_t *wx,int16_t *wy)
{
    const uint16_t first=pgm_read_word(&doom_nav_offsets[from]);
    const uint16_t last=pgm_read_word(&doom_nav_offsets[(uint8_t)(from+1u)]);
    uint32_t best=0xffffffffUL;uint8_t found=0u;
    for(uint16_t e=first;e<last;++e){
        uint8_t nb;int16_t x,y,dx,dy;uint32_t d2;
        doom_nav_load_edge(e,&nb,&x,&y);
        if(nb!=next) continue;
        dx=(int16_t)(x-bx);dy=(int16_t)(y-by);d2=(uint32_t)((int32_t)dx*dx+(int32_t)dy*dy);
        if(d2<best){best=d2;*wx=x;*wy=y;found=1u;}
    }
    return found;
}

/* Route toward a normal goal, but if the next graph sector is currently
 * blocked by a dynamic door or a too-high lift/floor, temporarily route to
 * the existing WAD trigger that operates it. No additional bot path state is
 * needed: once the mechanism changes, the original chase/pickup goal resumes. */
static uint8_t doom_bot_route_goal(uint8_t cur_sector,int8_t source_floor,
                                   int16_t bx,int16_t by,int16_t gx,int16_t gy,uint8_t goal_sector,
                                   int16_t *dx,int16_t *dy)
{
    uint8_t next;int16_t wx,wy;
    if(cur_sector==goal_sector){*dx=(int16_t)(gx-bx);*dy=(int16_t)(gy-by);return DOOM_BOT_MECH_NONE;}
    next=doom_bot_nav_next_sector(cur_sector,goal_sector);
    if(next>=DOOM_SECTOR_COUNT || !doom_bot_nav_portal(cur_sector,next,bx,by,&wx,&wy)){
        *dx=(int16_t)(gx-bx);*dy=(int16_t)(gy-by);return DOOM_BOT_MECH_NONE;
    }
    {
        uint8_t action=DOOM_BOT_MECH_NONE,tsec=0xffu;int16_t tx=0,ty=0;
#if DOOM_DOOR_COUNT > 0
        {
            const uint8_t door=doom_bot_door_for_sector(next);
            if(door<DOOM_DOOR_COUNT && !doom_door_passable(door))
                action=doom_bot_find_door_trigger(door,bx,by,&tx,&ty,&tsec);
        }
#endif
#if DOOM_LIFT_COUNT > 0
        if(action==DOOM_BOT_MECH_NONE){
            const uint8_t lift=doom_bot_lift_for_sector(next);
            if(lift<DOOM_LIFT_COUNT && doom_lift_floor_ps(lift)>(int8_t)(source_floor+DOOM_MAX_STEP_PS))
                action=doom_bot_find_lift_trigger(lift,bx,by,&tx,&ty,&tsec);
        }
#else
        (void)source_floor;
#endif
        if(action!=DOOM_BOT_MECH_NONE){
            if(tsec==cur_sector){
                *dx=(int16_t)(tx-bx);*dy=(int16_t)(ty-by);return action;
            }
            if(tsec<DOOM_SECTOR_COUNT){
                const uint8_t tnext=doom_bot_nav_next_sector(cur_sector,tsec);
                if(tnext<DOOM_SECTOR_COUNT && doom_bot_nav_portal(cur_sector,tnext,bx,by,&wx,&wy)){
                    *dx=(int16_t)(wx-bx);*dy=(int16_t)(wy-by);return DOOM_BOT_MECH_NONE;
                }
            }
        }
    }
    *dx=(int16_t)(wx-bx);*dy=(int16_t)(wy-by);return DOOM_BOT_MECH_NONE;
}

static uint8_t doom_bot_pickup_priority(const DoomPlayer *b,uint8_t kind)
{
    switch(kind){
    case DOOM_PICKUP_MEDI: return b->health<45u?0u:(b->health<100u?3u:0xffu);
    case DOOM_PICKUP_STIM: return b->health<35u?1u:(b->health<100u?4u:0xffu);
    case DOOM_PICKUP_MEGA_ARMOR: return b->armor<150u?2u:0xffu;
    case DOOM_PICKUP_ARMOR: return b->armor<80u?3u:0xffu;
    case DOOM_PICKUP_ROCKET_WEAPON: return !(b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET))?1u:(b->ammo[DOOM_WEAPON_ROCKET]<DOOM_MAX_ROCKETS?5u:0xffu);
    case DOOM_PICKUP_PLASMA_WEAPON: return !(b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA))?1u:(b->ammo[DOOM_WEAPON_PLASMA]<DOOM_MAX_CELLS?5u:0xffu);
    case DOOM_PICKUP_CHAINGUN: return !(b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN))?1u:(b->ammo[DOOM_WEAPON_CHAINGUN]<DOOM_MAX_BULLETS?5u:0xffu);
    case DOOM_PICKUP_SSG: return b->ammo[DOOM_WEAPON_SSG]<DOOM_MAX_SHELLS?4u:0xffu;
    case DOOM_PICKUP_SHELLS: case DOOM_PICKUP_SHELL_BOX: return b->ammo[DOOM_WEAPON_SSG]<DOOM_MAX_SHELLS?5u:0xffu;
    case DOOM_PICKUP_ROCKET: case DOOM_PICKUP_ROCKET_BOX: return (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET))&&b->ammo[DOOM_WEAPON_ROCKET]<DOOM_MAX_ROCKETS?5u:0xffu;
    case DOOM_PICKUP_CELL: case DOOM_PICKUP_CELL_PACK: return (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA))&&b->ammo[DOOM_WEAPON_PLASMA]<DOOM_MAX_CELLS?5u:0xffu;
    case DOOM_PICKUP_BULLETS: case DOOM_PICKUP_BULLET_BOX: return (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN))&&b->ammo[DOOM_WEAPON_CHAINGUN]<DOOM_MAX_BULLETS?5u:0xffu;
    default: return 0xffu;
    }
}

static uint8_t doom_bot_choose_pickup_goal(const DoomPlayer *b,int16_t bx,int16_t by,
                                           int16_t *gx,int16_t *gy,uint8_t *gsec)
{
#if DOOM_BUILD_MAP
    (void)b;(void)bx;(void)by;(void)gx;(void)gy;(void)gsec;
    return 0u;
#else
    uint8_t best_pri=0xffu,found=0u;uint16_t best_dist=0xffffu;
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        const uint8_t kind=pgm_read_byte(&doom_pickups[i].kind);
        uint8_t pri=doom_bot_pickup_priority(b,kind);
        uint16_t ss,dist;int16_t x,y;
        if(pri==0xffu || doom_pickup_cooldown_get(i)) continue;
        ss=pgm_read_word(&doom_pickups[i].ss);
        if(doom_subsector_hurt(ss)){
            if(b->health<70u) continue;
            if(pri<7u) pri=(uint8_t)(pri+2u);
        }
        x=(int16_t)pgm_read_word(&doom_pickups[i].x);y=(int16_t)pgm_read_word(&doom_pickups[i].y);
        dist=doom_dist_approx((int16_t)(x-bx),(int16_t)(y-by));
        if(pri<best_pri || (pri==best_pri && dist<best_dist)){
            best_pri=pri;best_dist=dist;*gx=x;*gy=y;*gsec=doom_nav_sector_for_xy(x,y);found=1u;
        }
    }
    return found;
#endif
}

static uint8_t doom_bot_choose_weapon(const DoomPlayer *b,uint16_t dist)
{
    if(dist<260u && (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN)) && b->ammo[DOOM_WEAPON_CHAINGUN])
        return DOOM_WEAPON_CHAINGUN;
    if(dist<340u && b->ammo[DOOM_WEAPON_SSG]>=2u) return DOOM_WEAPON_SSG;
    if(dist<760u && (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA)) && b->ammo[DOOM_WEAPON_PLASMA])
        return DOOM_WEAPON_PLASMA;
    if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET)) && b->ammo[DOOM_WEAPON_ROCKET])
        return DOOM_WEAPON_ROCKET;
    if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN)) && b->ammo[DOOM_WEAPON_CHAINGUN])
        return DOOM_WEAPON_CHAINGUN;
    if(b->ammo[DOOM_WEAPON_SSG]>=2u) return DOOM_WEAPON_SSG;
    if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA)) && b->ammo[DOOM_WEAPON_PLASMA])
        return DOOM_WEAPON_PLASMA;
    return b->weapon;
}

/* Each bot independently chooses the nearest visible opponent. Expensive LOS
 * and steering decisions stay below 15 Hz according to skill; the selected
 * controls are consumed by the same 30 Hz game tick as the human. */
static void doom_bot_decide(uint8_t bi)
{
    const uint8_t slot=(uint8_t)(bi+1u);
    DoomPlayer *b=&players[slot];
    DoomPlayer *t=NULL;
    uint8_t target_slot=0xffu;
    int16_t bx,by,dx=0,dy=0,aim_dx=0,aim_dy=0,sn,cs;
    int32_t cross,dot;
    uint16_t dist=0xffffu;
    uint8_t los=0u,weapon=DOOM_WEAPON_SSG,in=0u,aux=0u,mech_action=DOOM_BOT_MECH_NONE;
    int16_t goal_x=0,goal_y=0;uint8_t goal_sector=0xffu;
    if(slot>=DOOM_MAX_PLAYERS || !b->active){bot_input[bi]=0u;bot_aux[bi]=b->weapon;bot_pitch_q4[bi]=0;return;}
    if(b->respawn_ticks){
        bot_input[bi]=0u;
        bot_aux[bi]=(uint8_t)(b->weapon | ((b->respawn_ticks>=DOOM_BOT_RESPAWN_TICKS)?DA_RESPAWN:0u));
        bot_pitch_q4[bi]=0;
        return;
    }
    bx=doom_pos_full_x(b->x88);by=doom_pos_full_y(b->y88);

    /* Find nearest currently visible opponent. Bots can fight one another as
     * well as the human, so 4-player bot deathmatch remains true free-for-all. */
    for(uint8_t pslot=0u;pslot<DOOM_MAX_PLAYERS;++pslot){
        uint16_t d;
        int16_t tx,ty,tdx,tdy;
        if(pslot==slot || !players[pslot].active || players[pslot].respawn_ticks) continue;
        tx=doom_pos_full_x(players[pslot].x88);ty=doom_pos_full_y(players[pslot].y88);
        tdx=(int16_t)(tx-bx);tdy=(int16_t)(ty-by);d=doom_dist_approx(tdx,tdy);
        if(d>=dist) continue;
        if(doom_trace_world_t10(bx,by,tx,ty,NULL,NULL)>=1020u){
            dist=d;dx=tdx;dy=tdy;target_slot=pslot;los=1u;
        }
    }
    if(target_slot<DOOM_MAX_PLAYERS) t=&players[target_slot];
    bot_has_los[bi]=los;
    aim_dx=dx;aim_dy=dy;bot_pitch_q4[bi]=0;
    if(los && dist && t){
        const int16_t target_z=(int16_t)doom_player_z_ps(t)+(DOOM_PLAYER_HEIGHT_PS/2);
        const int16_t bot_z=(int16_t)doom_player_z_ps(b)+DOOM_EYE_HEIGHT_PS;
        doom_bot_refresh_aim_error(bi);
        aim_dx=(int16_t)(dx-((int32_t)dy*bot_aim_yaw_q8[bi]>>8));
        aim_dy=(int16_t)(dy+((int32_t)dx*bot_aim_yaw_q8[bi]>>8));
        bot_pitch_q4[bi]=doom_clamp_pitch_q4(
            ((int32_t)(target_z-bot_z)*8192L)/((int32_t)dist*5L)+bot_aim_pitch_q4[bi]);
        weapon=doom_bot_choose_weapon(b,dist);
        bot_goal_x[bi]=doom_pos_full_x(t->x88);bot_goal_y[bi]=doom_pos_full_y(t->y88);
        bot_goal_sector[bi]=doom_nav_sector_for_xy(bot_goal_x[bi],bot_goal_y[bi]);
        bot_goal_ttl[bi]=90u;
    }else{
        uint8_t have_goal=0u;
        /* Critically hurt bots break pursuit and look for health; otherwise they
         * remember a lost opponent for three seconds before scavenging. */
        if(b->health>=35u && bot_goal_ttl[bi] && bot_goal_sector[bi]<DOOM_SECTOR_COUNT){
            goal_x=bot_goal_x[bi];goal_y=bot_goal_y[bi];goal_sector=bot_goal_sector[bi];have_goal=1u;
        }
        if(!have_goal) have_goal=doom_bot_choose_pickup_goal(b,bx,by,&goal_x,&goal_y,&goal_sector);
        if(!have_goal){
            goal_x=(int16_t)pgm_read_word(&doom_dm_starts[bot_waypoint[bi]].x);
            goal_y=(int16_t)pgm_read_word(&doom_dm_starts[bot_waypoint[bi]].y);
            goal_sector=doom_nav_sector_for_xy(goal_x,goal_y);
            if(doom_dist_approx((int16_t)(goal_x-bx),(int16_t)(goal_y-by))<72u)
                bot_waypoint[bi]=(uint8_t)((bot_waypoint[bi]+1u)%DOOM_DM_START_COUNT);
        }
        {
            const uint16_t cur_ss=doom_find_subsector_xy(bx,by);
            const uint8_t cur_sector=doom_nav_sector_for_xy(bx,by);
            mech_action=doom_bot_route_goal(cur_sector,doom_subsector_floor(cur_ss),
                                             bx,by,goal_x,goal_y,goal_sector,&dx,&dy);
        }
        dist=doom_dist_approx(dx,dy);weapon=b->weapon;aim_dx=dx;aim_dy=dy;
    }

    sn=doom_sin10(b->angle);cs=doom_sin10(doom_angle_add(b->angle,DOOM_ANGLE_QUARTER));
    cross=(int32_t)cs*aim_dy-(int32_t)sn*aim_dx;
    dot=(int32_t)cs*aim_dx+(int32_t)sn*aim_dy;
    if(cross>(int32_t)dist*12) in|=DI_TURN_L;
    else if(cross<-(int32_t)dist*12) in|=DI_TURN_R;

    if(los){
        if(((sim_frame>>5)+bi)&1u) in|=DI_STRAFE_L; else in|=DI_STRAFE_R;
        if(dist>220u && dot>0) in|=DI_FWD;
        if(dist<120u) in|=DI_BACK;
        if(bot_los_ticks[bi]>=doom_bot_reaction_ticks() && dot>0 &&
           (cross<0?-cross:cross)<(int32_t)dist*44){
            const uint8_t roll=doom_bot_rand8(bi);
            if(bot_skill==DOOM_BOT_SKILL_HARD ||
               (bot_skill==DOOM_BOT_SKILL_NORMAL && (roll&3u)!=0u) ||
               (bot_skill==DOOM_BOT_SKILL_EASY && (roll&1u)==0u))
                in|=DI_FIRE;
        }
    }else{
        if(dot>0) in|=DI_FWD;
        if(mech_action==DOOM_BOT_MECH_USE){
            if(dist<=DOOM_DOOR_USE_RANGE && dot>0 &&
               (cross<0?-cross:cross)<(int32_t)dist*36){
                in|=DI_USE;
                if(dist<48u) in&=(uint8_t)~DI_FWD;
            }
        }else if(mech_action==DOOM_BOT_MECH_SHOOT){
            if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN)) && b->ammo[DOOM_WEAPON_CHAINGUN])
                weapon=DOOM_WEAPON_CHAINGUN;
            else weapon=DOOM_WEAPON_SSG;
            if(dot>0 && (cross<0?-cross:cross)<(int32_t)dist*28 && dist<768u){
                in|=DI_FIRE;
                if(dist<160u) in&=(uint8_t)~DI_FWD;
            }
        }
        if(bot_stuck[bi]>1u && mech_action==DOOM_BOT_MECH_NONE){
            in|=DI_USE;aux|=DA_JUMP;
            if(bot_stuck[bi]>3u){
                bot_goal_ttl[bi]=0u;
                bot_waypoint[bi]=(uint8_t)((bot_waypoint[bi]+1u)%DOOM_DM_START_COUNT);
                bot_stuck[bi]=0u;
            }
        }
    }
    aux|=(uint8_t)(weapon&DA_WEAPON_MASK);
    bot_input[bi]=in;bot_aux[bi]=aux;

    if(doom_dist_approx((int16_t)(bx-bot_last_x[bi]),(int16_t)(by-bot_last_y[bi]))<6u){
        if(bot_stuck[bi]<7u) bot_stuck[bi]++;
    }else bot_stuck[bi]=0u;
    bot_last_x[bi]=bx;bot_last_y[bi]=by;
}

static void doom_bot_tick(void)
{
    uint8_t ready=0xffu;
    if(match_over) return;
    /* Count down everybody, but allow at most one expensive LOS/steering
     * refresh per 30 Hz tick. One/two bots retain their requested skill rate;
     * three hard bots naturally cap at 10 Hz each instead of causing a 3-trace
     * CPU spike on the same frame. */
    for(uint8_t bi=0u;bi<bot_count && bi<DOOM_MAX_BOTS;++bi){
        if(bot_decision_ticks[bi]) bot_decision_ticks[bi]--;
        if(bot_goal_ttl[bi]) bot_goal_ttl[bi]--;
        if(bot_has_los[bi]){if(bot_los_ticks[bi]<255u) bot_los_ticks[bi]++;}
        else bot_los_ticks[bi]=0u;
    }
    for(uint8_t n=0u;n<bot_count && n<DOOM_MAX_BOTS;++n){
        const uint8_t bi=(uint8_t)((bot_decision_cursor+n)%bot_count);
        if(bot_decision_ticks[bi]==0u){ready=bi;break;}
    }
    if(ready<DOOM_MAX_BOTS){
        doom_bot_decide(ready);
        bot_decision_ticks[ready]=(uint8_t)(doom_bot_decision_reload()+1u);
        bot_decision_cursor=(uint8_t)((ready+1u)%bot_count);
    }
}

#else
static void doom_bot_reset(void) {}
static void doom_bot_tick(void) {}
#endif

static uint8_t doom_make_link_token(uint16_t entropy)
{
    uint8_t t=(uint8_t)(entropy^(entropy>>8)^GetVsyncCounter())|1u;
    if(t==SERIAL_LINK_MAGIC) t^=2u;
    return t;
}

static void doom_begin_link(void)
{
    doom_chat_reset();
    link_mouse_turn_pending=0;link_mouse_turn_target=0xffffu;link_mouse_turn_code=0;
    link_pending_input_actions=link_pending_aux_actions=0u;
    link_sample_target=0xffffu;link_sample_raw=link_sample_aux=0u;link_sample_pitch=0;
    link_frame=0u;
    link_seed=GetTrueRandomSeed();
    link_local_token=doom_make_link_token((uint16_t)(link_seed^old_pad));
    link_remote_token=0u;link_clash_counter=0u;link_wait_ticks=0u;link_phase=0u;
    SerialLink_Init();game_mode=DOOM_MODE_CONNECT;
}

static void doom_cancel_link(void)
{
    doom_chat_reset();
    link_mouse_turn_pending=0;link_mouse_turn_target=0xffffu;link_mouse_turn_code=0;
    link_pending_input_actions=link_pending_aux_actions=0u;
    link_sample_target=0xffffu;link_sample_raw=link_sample_aux=0u;link_sample_pitch=0;
    link_frame=0u;
    SerialLink_Stop();game_mode=DOOM_MODE_TITLE;local_slot=0u;link_seed=DOOM_PRACTICE_SEED;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=0u;
    doom_reset_match();desired_weapon=DOOM_WEAPON_SSG;
}

static void doom_connect_tick(void)
{
    if(link_phase==0u){
        SerialAutoConnectResult r=SerialLink_AutoConnect(link_local_token,&link_remote_token);
        if(r==SERIAL_AUTO_TOKEN_CLASH){
            link_clash_counter++;link_local_token=doom_make_link_token((uint16_t)(link_seed+link_clash_counter*257u));
            return;
        }
        if(r!=SERIAL_AUTO_CONNECTED) return;
        local_slot=(link_local_token<link_remote_token)?0u:1u;
        if(local_slot==0u){
            link_seed=(uint16_t)(GetTrueRandomSeed()^GetVsyncCounter()^0xd00du);
            /* Piggyback the host-selected frag-limit index on the shared seed;
             * both peers already exchange this word before deterministic play. */
            link_seed=(uint16_t)((link_seed&0xfffcu)|(frag_limit_index&3u));
        }else link_seed=0u;
        SerialLink_ResetSync();link_phase=1u;link_wait_ticks=0u;
    }else if(link_phase==1u){
        SerialLink_Advertise(link_local_token);
        if(SerialLink_ExchangeSeed(local_slot==0u,&link_seed)){
            frag_limit_index=(uint8_t)(link_seed&3u);
            SerialLink_BeginSync();link_phase=2u;link_wait_ticks=0u;
        }else if(++link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
    }else if(link_phase==2u){
        if(SerialLink_Sync()){
            link_phase=3u;link_wait_ticks=DOOM_LINK_SETTLE_TICKS;
        }else if(++link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
    }else{
        (void)SerialLink_Sync();
        if(link_wait_ticks) link_wait_ticks--;
        else{
            for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){players[i].frags=0u;prev_input[i]=0u;prev_aux[i]=0u;}
            doom_reset_match();desired_weapon=DOOM_WEAPON_SSG;
            /* Include the build-time map id in the READY token. Different map ROMs
             * therefore refuse to enter deterministic gameplay instead of silently
             * desynchronizing their geometry/physics. */
            SerialLink_BeginGameplay((uint16_t)(link_seed^0xd00du^((uint16_t)DOOM_MAP<<8)));
            game_mode=DOOM_MODE_LINK;link_wait_ticks=0u;
        }
    }
}

static void doom_draw_weapon_overlay(void)
{
    DoomPlayer *p=&players[local_slot];
    const int16_t y=63;
    int16_t kick=0;
    if(p->respawn_ticks) return;

    /* A few line-art frames, derived entirely from existing cooldown state so
     * they cost no animation RAM and remain deterministic in link play. */
    if(p->muzzle_ticks) kick=3;
    else if(p->cooldown) kick=1;

    if(p->weapon==DOOM_WEAPON_SSG){
        if(p->cooldown>8u && p->cooldown<29u){
            /* Break-open/reload frame. */
            ArduboyDrawLine(54,y,59,(int16_t)(53+kick),1);
            ArduboyDrawLine(74,y,69,(int16_t)(53+kick),1);
            ArduboyDrawLine(59,(int16_t)(53+kick),62,(int16_t)(47+kick),1);
            ArduboyDrawLine(69,(int16_t)(53+kick),66,(int16_t)(47+kick),1);
            ArduboyDrawLine(62,(int16_t)(47+kick),59,(int16_t)(42+kick),1);
            ArduboyDrawLine(66,(int16_t)(47+kick),69,(int16_t)(42+kick),1);
            ArduboyDrawLine(62,(int16_t)(47+kick),66,(int16_t)(47+kick),1);
        }else{
            ArduboyDrawLine(54,y,58,(int16_t)(52+kick),1);
            ArduboyDrawLine(74,y,70,(int16_t)(52+kick),1);
            ArduboyDrawLine(58,(int16_t)(52+kick),62,(int16_t)(45+kick),1);
            ArduboyDrawLine(70,(int16_t)(52+kick),66,(int16_t)(45+kick),1);
            ArduboyDrawLine(62,(int16_t)(45+kick),66,(int16_t)(45+kick),1);
            ArduboyDrawLine(64,(int16_t)(45+kick),64,(int16_t)(39+kick),1);
        }
    }else if(p->weapon==DOOM_WEAPON_ROCKET){
        ArduboyDrawLine(55,y,55,(int16_t)(48+kick),1);
        ArduboyDrawLine(73,y,73,(int16_t)(48+kick),1);
        ArduboyDrawLine(55,(int16_t)(48+kick),73,(int16_t)(48+kick),1);
        ArduboyDrawLine(58,(int16_t)(48+kick),62,(int16_t)(40+kick),1);
        ArduboyDrawLine(70,(int16_t)(48+kick),66,(int16_t)(40+kick),1);
        ArduboyDrawLine(62,(int16_t)(40+kick),66,(int16_t)(40+kick),1);
    }else if(p->weapon==DOOM_WEAPON_PLASMA){
        ArduboyDrawLine(52,y,56,(int16_t)(49+kick),1);
        ArduboyDrawLine(76,y,72,(int16_t)(49+kick),1);
        ArduboyDrawLine(56,(int16_t)(49+kick),72,(int16_t)(49+kick),1);
        ArduboyDrawLine(58,(int16_t)(49+kick),60,(int16_t)(43+kick),1);
        ArduboyDrawLine(70,(int16_t)(49+kick),68,(int16_t)(43+kick),1);
        ArduboyDrawLine(60,(int16_t)(43+kick),68,(int16_t)(43+kick),1);
        ArduboyDrawLine(62,(int16_t)(43+kick),64,(int16_t)(38+kick),1);
        ArduboyDrawLine(66,(int16_t)(43+kick),64,(int16_t)(38+kick),1);
    }else{
        /* Compact chaingun silhouette: receiver plus twin barrels. */
        ArduboyDrawLine(54,y,58,(int16_t)(50+kick),1);
        ArduboyDrawLine(74,y,70,(int16_t)(50+kick),1);
        ArduboyDrawLine(58,(int16_t)(50+kick),70,(int16_t)(50+kick),1);
        ArduboyDrawLine(61,(int16_t)(50+kick),61,(int16_t)(40+kick),1);
        ArduboyDrawLine(67,(int16_t)(50+kick),67,(int16_t)(40+kick),1);
        ArduboyDrawLine(61,(int16_t)(40+kick),67,(int16_t)(40+kick),1);
    }
    if(p->muzzle_ticks){
        const int16_t my=(int16_t)(38+kick);
        if(p->weapon==DOOM_WEAPON_CHAINGUN){
            const int16_t mx=(sim_frame&1u)?61:67;
            ArduboyDrawLine(mx,my,(int16_t)(mx-2),(int16_t)(my-4),1);
            ArduboyDrawLine(mx,my,(int16_t)(mx+2),(int16_t)(my-4),1);
            ArduboyDrawPixel(mx,(int16_t)(my-6),1);
        }else if(p->weapon==DOOM_WEAPON_ROCKET){
            ArduboyDrawLine(64,my,60,(int16_t)(my-4),1);
            ArduboyDrawLine(60,(int16_t)(my-4),64,(int16_t)(my-7),1);
            ArduboyDrawLine(64,(int16_t)(my-7),68,(int16_t)(my-4),1);
            ArduboyDrawLine(68,(int16_t)(my-4),64,my,1);
        }else if(p->weapon==DOOM_WEAPON_PLASMA){
            ArduboyDrawLine(59,my,69,my,1);
            ArduboyDrawLine(64,(int16_t)(my-5),64,(int16_t)(my+2),1);
        }else{
            ArduboyDrawLine(64,my,59,(int16_t)(my-5),1);
            ArduboyDrawLine(64,my,69,(int16_t)(my-5),1);
            ArduboyDrawLine(64,my,64,(int16_t)(my-8),1);
            ArduboyDrawLine(61,(int16_t)(my-3),67,(int16_t)(my-3),1);
        }
    }
}

static const uint8_t doom_digit_rows[10][5] PROGMEM = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1}, {7,5,7,5,7}, {7,5,7,1,7}
};

static const uint8_t doom_letter_rows[26][5] PROGMEM = {
    {2,5,7,5,5}, /* A */ {6,5,6,5,6}, /* B */ {3,4,4,4,3}, /* C */
    {6,5,5,5,6}, /* D */ {7,4,6,4,7}, /* E */ {7,4,6,4,4}, /* F */
    {3,4,5,5,3}, /* G */ {5,5,7,5,5}, /* H */ {7,2,2,2,7}, /* I */
    {1,1,1,5,2}, /* J */ {5,5,6,5,5}, /* K */ {4,4,4,4,7}, /* L */
    {5,7,7,5,5}, /* M */ {5,7,7,7,5}, /* N */ {2,5,5,5,2}, /* O */
    {6,5,6,4,4}, /* P */ {2,5,5,7,3}, /* Q */ {6,5,6,5,5}, /* R */
    {3,4,2,1,6}, /* S */ {7,2,2,2,2}, /* T */ {5,5,5,5,7}, /* U */
    {5,5,5,5,2}, /* V */ {5,5,7,7,5}, /* W */ {5,5,2,5,5}, /* X */
    {5,5,2,2,2}, /* Y */ {7,1,2,4,7}  /* Z */
};

static void doom_draw_glyph_rows(int16_t x,int16_t y,const uint8_t *rows5)
{
    for(uint8_t r=0u;r<5u;++r){
        const uint8_t bits=pgm_read_byte(rows5+r);
        for(uint8_t c=0u;c<3u;++c)
            if(bits&(uint8_t)(4u>>c)) ArduboyDrawPixel((int16_t)(x+c),(int16_t)(y+r),1u);
    }
}

static void doom_draw_digit(int16_t x,int16_t y,uint8_t d)
{
    doom_draw_glyph_rows(x,y,&doom_digit_rows[d%10u][0]);
}

static void doom_draw_char(int16_t x,int16_t y,char ch)
{
    if(ch>='a' && ch<='z') ch=(char)(ch-'a'+'A');
    if(ch>='A' && ch<='Z') doom_draw_glyph_rows(x,y,&doom_letter_rows[(uint8_t)(ch-'A')][0]);
    else if(ch>='0' && ch<='9') doom_draw_digit(x,y,(uint8_t)(ch-'0'));
    else if(ch=='-') ArduboyDrawLine(x,(int16_t)(y+2),(int16_t)(x+2),(int16_t)(y+2),1u);
    else if(ch=='.') ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);
    else if(ch==','){ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel(x,(int16_t)(y+4),1u);}
    else if(ch=='!'){ArduboyDrawLine((int16_t)(x+1),y,(int16_t)(x+1),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);}
    else if(ch=='?'){ArduboyDrawLine(x,y,(int16_t)(x+2),y,1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);}
    else if(ch==':'){ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);}
    else if(ch=='>'){ArduboyDrawPixel(x,y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel(x,(int16_t)(y+4),1u);}
    else if(ch=='<'){ArduboyDrawPixel((int16_t)(x+2),y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel(x,(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+4),1u);}
    else if(ch=='/') ArduboyDrawLine(x,(int16_t)(y+4),(int16_t)(x+2),y,1u);
    else if(ch=='*'){
        ArduboyDrawPixel((int16_t)(x+1),y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);
        ArduboyDrawPixel(x,(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+2),1u);
        ArduboyDrawPixel(x,(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+3),1u);
    }
}

static void doom_draw_text_P(int16_t x,int16_t y,const char *s)
{
    char ch;
    while((ch=(char)pgm_read_byte(s++))!=0){
        if(ch!=' ') doom_draw_char(x,y,ch);
        x=(int16_t)(x+4);
    }
}

static void doom_draw_text_scaled2_P(int16_t x,int16_t y,const char *s)
{
    char ch;
    while((ch=(char)pgm_read_byte(s++))!=0){
        if(ch>='A' && ch<='Z'){
            const uint8_t *g=&doom_letter_rows[(uint8_t)(ch-'A')][0];
            for(uint8_t r=0;r<5u;++r){
                uint8_t bits=pgm_read_byte(g+r);
                for(uint8_t c=0;c<3u;++c) if(bits&(uint8_t)(4u>>c)){
                    int16_t px=(int16_t)(x+c*2),py=(int16_t)(y+r*2);
                    ArduboyDrawLine(px,py,(int16_t)(px+1),py,1u);
                    ArduboyDrawLine(px,(int16_t)(py+1),(int16_t)(px+1),(int16_t)(py+1),1u);
                }
            }
        }
        x=(int16_t)(x+8);
    }
}

static const char doom_title_logo[] PROGMEM="DOOM";
#if DOOM_ENABLE_BOTS
static const char doom_bot_label[] PROGMEM="BOT DEATHMATCH";
#else
static const char doom_bot_label[] PROGMEM="SOLO TEST";
#endif
static const char doom_link_label[] PROGMEM="LINK DEATHMATCH";
static const char doom_map_label[] PROGMEM="MAP";
static const char doom_map_name[] PROGMEM=DOOM_MAP_NAME;
#if DOOM_ENABLE_BOTS
static const char doom_skill_label[] PROGMEM="SKILL";
static const char doom_bots_label[] PROGMEM="BOTS";
#endif
static const char doom_limit_label[] PROGMEM="LIMIT";
static const char doom_none_label[] PROGMEM="NONE";
static const char doom_winner_label[] PROGMEM="WINNER";
static const char doom_rematch_label[] PROGMEM="A REMATCH";
static const char doom_title_return_label[] PROGMEM="SELECT TITLE";
#if DOOM_BUILD_MAP
static const char build_inventory_label[] PROGMEM="INVENTORY";
static const char build_jetpack_label[] PROGMEM="JETPACK";
static const char build_medipack_label[] PROGMEM="MEDIPACK";
static const char build_on_label[] PROGMEM="ON";
static const char build_off_label[] PROGMEM="OFF";
static const char build_rec_label[] PROGMEM="*REC";
#endif
static const char doom_notice_ssg[] PROGMEM="SSG";
static const char doom_notice_rocket[] PROGMEM="ROCKET";
static const char doom_notice_plasma[] PROGMEM="PLASMA";
static const char doom_notice_chaingun[] PROGMEM="CHAINGUN";
static const char doom_notice_shells[] PROGMEM="SHELLS";
static const char doom_notice_rockets[] PROGMEM="ROCKETS";
static const char doom_notice_cells[] PROGMEM="CELLS";
static const char doom_notice_bullets[] PROGMEM="BULLETS";
static const char doom_notice_stim[] PROGMEM="STIM";
static const char doom_notice_medikit[] PROGMEM="MEDIKIT";
static const char doom_notice_armor[] PROGMEM="ARMOR";
static const char doom_notice_mega[] PROGMEM="MEGA ARMOR";
#if DOOM_ENABLE_BOTS
static const char doom_skill_easy[] PROGMEM="EASY";
static const char doom_skill_normal[] PROGMEM="NORMAL";
static const char doom_skill_hard[] PROGMEM="HARD";

static const char *doom_bot_skill_name(void)
{
    if(bot_skill==DOOM_BOT_SKILL_EASY) return doom_skill_easy;
    if(bot_skill==DOOM_BOT_SKILL_HARD) return doom_skill_hard;
    return doom_skill_normal;
}
#endif

static void doom_draw_uint(int16_t x,int16_t y,uint8_t v);

static void doom_draw_frag_limit_value(int16_t x,int16_t y)
{
    const uint8_t limit=doom_frag_limit();
    if(limit) doom_draw_uint(x,y,limit);
    else doom_draw_text_P(x,y,doom_none_label);
}

static void doom_draw_title(void)
{
    doom_draw_text_scaled2_P(48,4,doom_title_logo);
    doom_draw_text_P(36,18,doom_map_label);
    doom_draw_text_P(52,18,doom_map_name);
    if(title_choice==0u) ArduboyDrawLine(24,31,29,31,1u);
    else ArduboyDrawLine(24,42,29,42,1u);
    doom_draw_text_P(32,29,doom_bot_label);
    doom_draw_text_P(32,40,doom_link_label);
#if DOOM_ENABLE_BOTS
    if(title_choice==0u){
        doom_draw_text_P(4,51,doom_bots_label);
        doom_draw_digit(24,51,bot_count);
        doom_draw_text_P(40,51,doom_skill_label);
        doom_draw_text_P(64,51,doom_bot_skill_name());
    }
#endif
    doom_draw_text_P(4,58,doom_limit_label);
    doom_draw_frag_limit_value(28,58);
}

static void doom_draw_uint(int16_t x,int16_t y,uint8_t v)
{
    if(v>=100u){
        doom_draw_digit(x,y,(uint8_t)(v/100u));x+=4;
        v=(uint8_t)(v%100u);
        doom_draw_digit(x,y,(uint8_t)(v/10u));x+=4;
        doom_draw_digit(x,y,(uint8_t)(v%10u));
    }else if(v>=10u){
        doom_draw_digit(x,y,(uint8_t)(v/10u));x+=4;
        doom_draw_digit(x,y,(uint8_t)(v%10u));
    }else doom_draw_digit(x,y,v);
}

static void doom_draw_plus(int16_t x,int16_t y)
{
    ArduboyDrawPixel((int16_t)(x+1),y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);
    ArduboyDrawLine(x,(int16_t)(y+2),(int16_t)(x+2),(int16_t)(y+2),1u);
    ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);
}

static void doom_draw_x(int16_t x,int16_t y)
{
    ArduboyDrawPixel(x,y,1u);ArduboyDrawPixel((int16_t)(x+2),y,1u);
    ArduboyDrawPixel(x,(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+1),1u);
    ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+2),1u);
    ArduboyDrawPixel(x,(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+3),1u);
    ArduboyDrawPixel(x,(int16_t)(y+4),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+4),1u);
}

static void doom_draw_signed(int16_t x,int16_t y,int8_t v)
{
    if(v<0){doom_draw_char(x,y,'-');x=(int16_t)(x+4);v=(int8_t)-v;}
    doom_draw_uint(x,y,(uint8_t)v);
}

static void doom_clear_scoreboard_box(void)
{
    /* 24x24 aligned HUD reserve in the upper-right, cleared directly in the
     * active 1bpp draw buffer so world/stipple lines cannot hide the scores. */
    for(uint8_t page=0u;page<3u;++page){
        uint8_t *d=&sBuffer[(uint16_t)page*DOOM_SCREEN_W+104u];
        for(uint8_t x=0u;x<24u;++x) d[x]=0u;
    }
}

static void doom_draw_scoreboard(void)
{
    doom_clear_scoreboard_box();
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        if(!players[i].active) continue;
        doom_draw_digit(105,(int16_t)(1+i*6u),(uint8_t)(i+1u));
        doom_draw_char(109,(int16_t)(1+i*6u),':');
        doom_draw_signed(113,(int16_t)(1+i*6u),players[i].frags);
    }
}

#if DOOM_BUILD_MAP
static void build_draw_inventory_overlay(void)
{
    for(uint8_t y=18u;y<48u;++y) ArduboyDrawLine(24,y,103,y,0u);
    ArduboyDrawLine(24,18,103,18,1u);ArduboyDrawLine(24,47,103,47,1u);
    ArduboyDrawLine(24,18,24,47,1u);ArduboyDrawLine(103,18,103,47,1u);
    doom_draw_text_P(44,21,build_inventory_label);
    doom_draw_char(29,(int16_t)(30+build_inventory_choice*8u),'>');
    doom_draw_text_P(34,30,build_jetpack_label);doom_draw_uint(66,30,build_jetpack_fuel);
    doom_draw_text_P(84,30,build_jetpack_active?build_on_label:build_off_label);
    doom_draw_text_P(34,38,build_medipack_label);doom_draw_uint(70,38,build_medipack_charge);
}

static void build_draw_camera_overlay(void)
{
    /* Blink the complete label at about 1 Hz. Clear its fixed 16x6 corner so
     * world lines cannot make the recording indicator unreadable. */
    for(uint8_t y=58u;y<64u;++y) ArduboyDrawLine(0,y,17,y,0u);
    if(!(render_phase&16u)) doom_draw_text_P(1,58,build_rec_label);
}
#endif

static void doom_draw_status_overlay(void)
{
    DoomPlayer *p=&players[local_slot];
    doom_draw_plus(2,2);doom_draw_uint(6,2,p->health);
    doom_draw_x(2,9);doom_draw_uint(6,9,p->ammo[p->weapon]);
    doom_draw_char(2,16,'A');doom_draw_uint(6,16,p->armor);
    doom_draw_scoreboard();
    if(game_mode==DOOM_MODE_CONNECT){
        ArduboyDrawLine(58,4,62,8,1);ArduboyDrawLine(62,8,58,12,1);
        ArduboyDrawLine(70,4,66,8,1);ArduboyDrawLine(66,8,70,12,1);
        if(link_phase) ArduboyDrawLine(62,8,66,8,1);
    }
}


static const char *doom_pickup_notice_text(uint8_t kind)
{
    switch(kind){
    case DOOM_PICKUP_SSG:return doom_notice_ssg;
    case DOOM_PICKUP_ROCKET_WEAPON:return doom_notice_rocket;
    case DOOM_PICKUP_PLASMA_WEAPON:return doom_notice_plasma;
    case DOOM_PICKUP_CHAINGUN:return doom_notice_chaingun;
    case DOOM_PICKUP_SHELLS:case DOOM_PICKUP_SHELL_BOX:return doom_notice_shells;
    case DOOM_PICKUP_ROCKET:case DOOM_PICKUP_ROCKET_BOX:return doom_notice_rockets;
    case DOOM_PICKUP_CELL:case DOOM_PICKUP_CELL_PACK:return doom_notice_cells;
    case DOOM_PICKUP_BULLETS:case DOOM_PICKUP_BULLET_BOX:return doom_notice_bullets;
    case DOOM_PICKUP_STIM:return doom_notice_stim;
    case DOOM_PICKUP_MEDI:return doom_notice_medikit;
    case DOOM_PICKUP_ARMOR:return doom_notice_armor;
    case DOOM_PICKUP_MEGA_ARMOR:return doom_notice_mega;
    default:return NULL;
    }
}

static void doom_draw_pickup_notice(void)
{
    const char *txt;
    uint8_t len=0u;
    if(!pickup_notice_ticks) return;
    txt=doom_pickup_notice_text(pickup_notice_kind);
    if(!txt) return;
    while(pgm_read_byte(txt+len) && len<15u) len++;
    /* Reserve only the top-center strip. Direct clearing keeps the notice
     * legible over wireframe/stipple geometry at negligible cost. */
    for(uint8_t x=36u;x<100u;++x) sBuffer[(uint16_t)2u*DOOM_SCREEN_W+x]=0u;
    doom_draw_text_P((int16_t)(68-(int16_t)len*2),17,txt);
}

static void doom_draw_match_end(void)
{
    doom_draw_text_scaled2_P(32,4,doom_winner_label);
    if(match_winner<DOOM_MAX_PLAYERS){
        doom_draw_char(56,19,'P');
        doom_draw_digit(64,19,(uint8_t)(match_winner+1u));
    }
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        if(!players[i].active) continue;
        const int16_t y=(int16_t)(28+i*6u);
        doom_draw_char(44,y,'P');doom_draw_digit(48,y,(uint8_t)(i+1u));
        doom_draw_char(52,y,':');doom_draw_signed(56,y,players[i].frags);
    }
    doom_draw_text_P(44,54,doom_rematch_label);
    doom_draw_text_P(40,59,doom_title_return_label);
}


/* A very sparse screen-space stipple gives the otherwise empty 1bpp view a
 * stable ceiling/floor cue without filling polygons or touching the BSP. The
 * patterns intentionally slope in opposite directions and move with Y-shear.
 * Direct Mode-23 buffer writes avoid hundreds of DrawPixel() call overheads. */
static void doom_draw_surface_stipple(void)
{
#if DOOM_SURFACE_STIPPLE
    uint8_t *const buf=sBuffer;
    int16_t horizon=(int16_t)(DOOM_HALF_H + view_shear_q4/4);
    uint8_t y;
    if(horizon<0) horizon=0;
    else if(horizon>=DOOM_SCREEN_H) horizon=DOOM_SCREEN_H-1;
    for(y=0u;y<DOOM_SCREEN_H;y=(uint8_t)(y+4u)){
        const uint16_t base=(uint16_t)(y>>3)*DOOM_SCREEN_W;
        const uint8_t bit=(uint8_t)(1u<<(y&7u));
        uint8_t x;
        if((int16_t)y<horizon){
            /* ceiling: sparse down-right diagonal dots */
            x=(uint8_t)(((y>>2)&3u)+1u);
        }else if((int16_t)y>horizon){
            /* floor: sparse down-left diagonal dots, offset from ceiling */
            x=(uint8_t)(7u-((y>>2)&3u));
        }else continue;
        for(;x<DOOM_SCREEN_W;x=(uint8_t)(x+8u))
            buf[base+x]|=bit;
    }
#else
    (void)sBuffer;
#endif
}

static void doom_draw_crosshair_overlay(void)
{
    if(players[local_slot].respawn_ticks) return;
    if(hitmarker_ticks){
        /* Confirmed local damage overrides the normal blink phase briefly. */
        ArduboyDrawLine((int16_t)(DOOM_HALF_W-3),(int16_t)(DOOM_HALF_H-3),
                        (int16_t)(DOOM_HALF_W-1),(int16_t)(DOOM_HALF_H-1),1u);
        ArduboyDrawLine((int16_t)(DOOM_HALF_W+1),(int16_t)(DOOM_HALF_H+1),
                        (int16_t)(DOOM_HALF_W+3),(int16_t)(DOOM_HALF_H+3),1u);
        ArduboyDrawLine((int16_t)(DOOM_HALF_W+3),(int16_t)(DOOM_HALF_H-3),
                        (int16_t)(DOOM_HALF_W+1),(int16_t)(DOOM_HALF_H-1),1u);
        ArduboyDrawLine((int16_t)(DOOM_HALF_W-1),(int16_t)(DOOM_HALF_H+1),
                        (int16_t)(DOOM_HALF_W-3),(int16_t)(DOOM_HALF_H+3),1u);
        return;
    }
#if DOOM_BLINK_CROSSHAIR
    if(render_phase & 1u) return;
#endif
    /* Five-pixel center cross. It remains screen-centered while Y-shear moves
     * the world, matching the pitched weapon trajectory. */
    ArduboyDrawPixel(DOOM_HALF_W,DOOM_HALF_H,1u);
    ArduboyDrawPixel((int16_t)(DOOM_HALF_W-2),DOOM_HALF_H,1u);
    ArduboyDrawPixel((int16_t)(DOOM_HALF_W+2),DOOM_HALF_H,1u);
    ArduboyDrawPixel(DOOM_HALF_W,(int16_t)(DOOM_HALF_H-2),1u);
    ArduboyDrawPixel(DOOM_HALF_W,(int16_t)(DOOM_HALF_H+2),1u);
}

#if WITH_LINK_CHAT
static void doom_draw_text_ram(int16_t x,int16_t y,const char *s,uint8_t maxchars)
{
    uint8_t n=0u;
    while(*s && n<maxchars){
        if(*s!=' ') doom_draw_char(x,y,*s);
        x=(int16_t)(x+4);++s;++n;
    }
}
#endif

static void doom_draw_chat_overlay(void)
{
#if WITH_LINK_CHAT
    if(!chat_active && !chat_remote_ttl) return;
    {
        const int16_t first=chat_active?51:57;
        for(int16_t y=first;y<64;++y) ArduboyDrawLine(0,y,127,y,0u);
    }
    if(chat_active){
        doom_draw_char(0,52,'>');
        doom_draw_text_ram(4,52,chat_local,DOOM_CHAT_CHARS);
    }
    if(chat_remote_ttl){
        doom_draw_char(0,58,'P');
        doom_draw_digit(4,58,(uint8_t)((local_slot^1u)+1u));
        doom_draw_char(8,58,'>');
        doom_draw_text_ram(12,58,chat_remote,(uint8_t)(DOOM_CHAT_CHARS-2u));
    }
#endif
}

int main(void)
{
    uint16_t last_tick;
    uint8_t pending_ticks=0u;
    uint8_t render_ticks=0u;
    local_slot=0u;game_mode=DOOM_MODE_TITLE;desired_weapon=DOOM_WEAPON_SSG;
    title_choice=0u;frag_limit_index=1u;match_over=0u;match_winner=0xffu;bot_skill=DOOM_BOT_SKILL_NORMAL;
#if DOOM_ENABLE_BOTS
    bot_count=1u;
#endif
    link_seed=DOOM_PRACTICE_SEED;view_shear_q4=0;render_phase=0u;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){players[i].frags=0u;prev_input[i]=0u;prev_aux[i]=0u;}
    doom_chat_reset();doom_reset_match();doom_bot_reset();
    SetPalette(DOOM_COLOR_WHITE,DOOM_COLOR_BLACK);
    DoomSound_Init();
    last_tick=GetVsyncCounter();
    for(;;){
        uint16_t now,elapsed,pad,pressed;
        uint16_t kbstate=0u;
        uint8_t key_event=0u;
#if WITH_KEYBOARD
        uint8_t keyboard_key=0u,key_consumed=0u;
#endif
        int8_t fine_turn=0;
        WaitVsync(1); /* also protects the Mode 23 buffer returned by Display() */
        now=GetVsyncCounter();
        elapsed=(uint16_t)(now-last_tick);last_tick=now;
        if(elapsed==0u) elapsed=1u;
        if(elapsed>DOOM_MAX_SIM_TICKS) elapsed=DOOM_MAX_SIM_TICKS;
        pending_ticks=(uint8_t)(pending_ticks+(uint8_t)elapsed);
        if(pending_ticks>DOOM_MAX_SIM_TICKS) pending_ticks=DOOM_MAX_SIM_TICKS;
        render_ticks=(uint8_t)(render_ticks+(uint8_t)elapsed);

        /* Default input path: one P1 joypad/Super Mouse transaction.
         * Keyboard/UzeBus polling is compiled out unless WITH_KEYBOARD=1. */
        pad=doom_poll_controller();
#if WITH_KEYBOARD
        KeyboardPoll();
        keyboard_key=KeyboardHasKey()?KeyboardGetKey(true):0u;
        kbstate=DoomKeyboardGetState();
#if WITH_LINK_CHAT
        key_consumed=doom_chat_handle_key(keyboard_key);
        if(!key_consumed) key_event=keyboard_key;
        if(chat_active) kbstate=0u;
#else
        key_event=keyboard_key;
#endif
#endif
        pressed=(uint16_t)(pad & (uint16_t)~old_pad);old_pad=pad;

#if DOOM_BUILD_MAP
        build_jetpack_up=build_jetpack_down=0u;
#if BUILD_SECURITY_CAMERA_COUNT > 0
        if(build_camera_active){
            uint8_t camera_changed=0u;
            if(pressed&BTN_LEFT){
                build_camera_index=(uint8_t)(build_camera_index?build_camera_index-1u:BUILD_SECURITY_CAMERA_COUNT-1u);
                camera_changed=1u;
            }
            if(pressed&BTN_RIGHT){
                build_camera_index=(uint8_t)((build_camera_index+1u)%BUILD_SECURITY_CAMERA_COUNT);
                camera_changed=1u;
            }
            if(camera_changed) DoomSound_Play(DOOM_SFX_UI,135u);
            if(pressed&(BTN_A|BTN_B|BTN_START|BTN_SELECT)){
                build_camera_active=0u;DoomSound_Play(DOOM_SFX_UI,165u);
            }
            build_inventory_open=0u;pad=0u;kbstate=0u;pressed=0u;
        }
#endif
        if(game_mode==DOOM_MODE_BOT && !players[local_slot].respawn_ticks &&
#if BUILD_SECURITY_CAMERA_COUNT > 0
           !build_camera_active
#else
           1
#endif
          ){
            uint8_t inventory_frame=0u;
            if(pressed&BTN_START){build_inventory_open^=1u;inventory_frame=1u;}
            if(build_inventory_open){
                inventory_frame=1u;
                if(pressed&(BTN_UP|BTN_DOWN)) build_inventory_choice^=1u;
                if(pressed&BTN_A){
                    if(build_inventory_choice==0u){
                        if(build_jetpack_fuel){
                            build_jetpack_active^=1u;
                            DoomSound_Play(build_jetpack_active?DOOM_SFX_JET:DOOM_SFX_UI,190u);
                        }
                    }else if(build_medipack_charge && players[local_slot].health<100u){
                        uint8_t need=(uint8_t)(100u-players[local_slot].health);
                        if(need>build_medipack_charge) need=build_medipack_charge;
                        players[local_slot].health=(uint8_t)(players[local_slot].health+need);
                        build_medipack_charge=(uint8_t)(build_medipack_charge-need);
                        DoomSound_Play(DOOM_SFX_PICKUP,220u);
                    }
                }
                if((pressed&BTN_B) || ((pressed&BTN_START) && !build_inventory_open)) build_inventory_open=0u;
                /* Menu is modal for local controls, but the world may keep ticking. */
                pad=0u;kbstate=0u;
            }
            if(!inventory_frame && build_jetpack_active){
                build_jetpack_up=(uint8_t)((pad&BTN_X)!=0u);
                build_jetpack_down=(uint8_t)((pad&BTN_Y)!=0u);
            }
        }else build_inventory_open=0u;
#endif

        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT){
            /* Vertical aim is intentionally mouse-only while alive. During the
             * death camera, ignore mouse pitch and gently recenter the shear so
             * the sinking view stays level while yaw follows the killer. */
            if(players[local_slot].respawn_ticks){
                if(view_shear_q4>0) view_shear_q4=(view_shear_q4>2)?(int16_t)(view_shear_q4-2):0;
                else if(view_shear_q4<0) view_shear_q4=(view_shear_q4<-2)?(int16_t)(view_shear_q4+2):0;
                fine_turn=0;
            }else{
#if DOOM_BUILD_MAP && BUILD_SECURITY_CAMERA_COUNT > 0
                if(build_camera_active) fine_turn=0;
                else
#endif
                {
                    if(mouse_present && mouse_dy)
                        doom_adjust_view_shear((int16_t)-mouse_dy*DOOM_LOOK_MOUSE_QUARTERS);
                    fine_turn=doom_mouse_turn_code();
                }
            }
        }

        if(game_mode==DOOM_MODE_TITLE){
            pending_ticks=0u;
            if(pressed&(BTN_UP|BTN_DOWN)) title_choice^=1u;
            if(pressed&BTN_SELECT) frag_limit_index=(uint8_t)((frag_limit_index+1u)&3u);
            if(title_choice==0u){
#if DOOM_ENABLE_BOTS
                if(pressed&BTN_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_X) bot_count=(uint8_t)(bot_count>=DOOM_MAX_BOTS?1u:bot_count+1u);
                if(pressed&BTN_Y) bot_count=(uint8_t)(bot_count<=1u?DOOM_MAX_BOTS:bot_count-1u);
#endif
            }else{
                if(pressed&BTN_LEFT) frag_limit_index=(uint8_t)((frag_limit_index+3u)&3u);
                if(pressed&BTN_RIGHT) frag_limit_index=(uint8_t)((frag_limit_index+1u)&3u);
            }
#if WITH_KEYBOARD
            if(keyboard_key==KB_UP || keyboard_key==KB_DOWN) title_choice^=1u;
#if DOOM_ENABLE_BOTS
            if(title_choice==0u){
                if(keyboard_key==KB_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(keyboard_key==KB_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
            }
#endif
#endif
            if(pressed&(BTN_A|BTN_B|BTN_START)
#if WITH_KEYBOARD
               || keyboard_key==KB_ENTER
#endif
              ){
                for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=0u;
                desired_weapon=DOOM_WEAPON_SSG;view_shear_q4=0;
                local_slot=0u;
                if(title_choice==0u){
                    game_mode=DOOM_MODE_BOT;
                    link_seed=(uint16_t)(GetTrueRandomSeed()^0xb07u);
                    doom_reset_match();doom_bot_reset();
                }else doom_begin_link();
                pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;
            }
        }else{
#if DOOM_BUILD_MAP
            if((pressed&BTN_Y) && !build_jetpack_active && !build_inventory_open)
                desired_weapon=doom_next_owned_weapon(&players[local_slot],desired_weapon);
#else
            if(pressed&BTN_Y) desired_weapon=doom_next_owned_weapon(&players[local_slot],desired_weapon);
#endif
#if WITH_KEYBOARD
#if WITH_LINK_CHAT
            if(!chat_active && !key_consumed){
#endif
                if(keyboard_key>='1' && keyboard_key<='4'){
                    const uint8_t w=(uint8_t)(keyboard_key-'1');
                    if(doom_weapon_usable(&players[local_slot],w)) desired_weapon=w;
                    else desired_weapon=doom_best_usable_weapon(&players[local_slot],w);
                }
#if WITH_LINK_CHAT
            }
#endif
#endif
            if(match_over && (pressed&BTN_SELECT)) {
                if(game_mode==DOOM_MODE_LINK) doom_cancel_link();
                else if(game_mode==DOOM_MODE_BOT){game_mode=DOOM_MODE_TITLE;pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;}
            }
            if(game_mode==DOOM_MODE_CONNECT && (pressed&BTN_SELECT
#if WITH_KEYBOARD
               || keyboard_key==KB_ESC
#endif
              )) doom_cancel_link();
            if(!match_over && game_mode==DOOM_MODE_BOT && ((pressed&BTN_SELECT)
#if WITH_KEYBOARD
               || keyboard_key==KB_ESC
#endif
              ) && !players[local_slot].respawn_ticks){
                game_mode=DOOM_MODE_TITLE;pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;
            }

            /* The outer loop samples controls at 60 Hz, but gameplay itself is
             * one deterministic 30 Hz tick per two VSYNCs. This is the cadence
             * the renderer and Catacombs-derived direct link can realistically
             * sustain. Short actions and mouse motion are accumulated between
             * game ticks so input responsiveness is not quantized to polling. */
            if(game_mode==DOOM_MODE_CONNECT){
                while(pending_ticks){doom_connect_tick();pending_ticks--;}
            }else if(game_mode==DOOM_MODE_BOT){
                uint8_t raw=doom_encode_input(pad,kbstate);
                uint8_t state_aux=doom_encode_aux(pad,pressed,kbstate,key_event,0);
                int16_t mp=(int16_t)(bot_mouse_turn_pending+fine_turn);
                if(mp>127) mp=127; else if(mp<-128) mp=-128;
                bot_mouse_turn_pending=mp;
                bot_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));
                bot_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));
                while(pending_ticks>=DOOM_GAME_VSYNC_TICKS){
                    int8_t mt=doom_clamp_turn_code(bot_mouse_turn_pending);
                    uint8_t in=(uint8_t)(raw|bot_pending_input_actions);
                    uint8_t aux=(uint8_t)((state_aux&DA_STATE_MASK)|bot_pending_aux_actions|
                                (((uint8_t)mt&0x0fu)<<DA_TURN_SHIFT));
                    bot_mouse_turn_pending=(int16_t)(bot_mouse_turn_pending-mt);
                    bot_pending_input_actions=bot_pending_aux_actions=0u;
                    doom_bot_tick();
                    doom_sim_tick_bots(in,aux,doom_clamp_pitch_q4(view_shear_q4));
                    pending_ticks=(uint8_t)(pending_ticks-DOOM_GAME_VSYNC_TICKS);sim_frame++;
                }
            }else if(game_mode==DOOM_MODE_LINK){
                uint8_t raw=doom_encode_input(pad,kbstate);
                uint8_t state_aux=doom_encode_aux(pad,pressed,kbstate,key_event,0);
                int16_t mp=(int16_t)(link_mouse_turn_pending+fine_turn);
                if(mp>127) mp=127; else if(mp<-128) mp=-128;
                link_mouse_turn_pending=mp;
                link_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));
                link_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));

                while(pending_ticks>=DOOM_GAME_VSYNC_TICKS){
                    uint8_t li,ri;int8_t lw,rw,lp,rp;
                    const uint16_t target=(uint16_t)(link_frame+1u);
                    if(target!=link_sample_target){
                        if(target!=link_mouse_turn_target){
                            link_mouse_turn_code=doom_clamp_turn_code(link_mouse_turn_pending);
                            link_mouse_turn_pending=(int16_t)(link_mouse_turn_pending-link_mouse_turn_code);
                            link_mouse_turn_target=target;
                        }
                        link_sample_raw=(uint8_t)(raw|link_pending_input_actions);
                        link_sample_aux=(uint8_t)((state_aux&DA_STATE_MASK)|link_pending_aux_actions|
                             (((uint8_t)link_mouse_turn_code&0x0fu)<<DA_TURN_SHIFT));
                        link_sample_pitch=doom_clamp_pitch_q4(view_shear_q4);
                        link_pending_input_actions=0u;link_pending_aux_actions=0u;
                        link_sample_target=target;
                    }
                    if(!SerialLink_ExchangeInputs(link_frame,link_sample_raw,(int8_t)link_sample_aux,
                                                  link_sample_pitch,
                                                  &li,&lw,&lp,&ri,&rw,&rp)){
                        if(link_wait_ticks<255u) link_wait_ticks++;
                        if(link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
                        break;
                    }
                    link_wait_ticks=0u;
                    if(local_slot==0u)
                        doom_sim_tick(li,(uint8_t)lw,lp,ri,(uint8_t)rw,rp);
                    else
                        doom_sim_tick(ri,(uint8_t)rw,rp,li,(uint8_t)lw,lp);
                    link_frame++;sim_frame++;
                    pending_ticks=(uint8_t)(pending_ticks-DOOM_GAME_VSYNC_TICKS);
                }
            }
        }

        /* If an expensive render left a complete 30 Hz game tick in backlog,
         * skip presentation until simulation catches up. This trades visual FPS
         * for constant world speed instead of turning complex views into slow motion. */
        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT &&
           pending_ticks>=DOOM_GAME_VSYNC_TICKS) continue;
        if(render_ticks<DOOM_FRAME_TICKS) continue;
        render_ticks=0u;
#if DOOM_BUILD_MAP && DOOM_BUILD_RENDER_BSP
        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT && !match_over)
            build_bsp_prepare_frame_pvs();
#endif
        ArduboyClear();
        if(game_mode==DOOM_MODE_TITLE){
            doom_draw_title();
        }else if(game_mode==DOOM_MODE_CONNECT){
            doom_draw_title();
            doom_draw_status_overlay();
        }else if(match_over){
            doom_draw_match_end();
        }else{
#if DOOM_BUILD_MAP && BUILD_SECURITY_CAMERA_COUNT > 0
            if(build_camera_active){
                doom_render_world();
                doom_draw_status_overlay();
                build_draw_camera_overlay();
            }else{
                doom_draw_surface_stipple();
                doom_render_world();
                doom_draw_status_overlay();
                doom_draw_pickup_notice();
                if(build_inventory_open) build_draw_inventory_overlay();
                else {doom_draw_weapon_overlay();doom_draw_crosshair_overlay();}
                doom_draw_chat_overlay();
            }
#else
            doom_draw_surface_stipple();
            doom_render_world();
            doom_draw_status_overlay();
            doom_draw_pickup_notice();
            doom_draw_weapon_overlay();doom_draw_crosshair_overlay();
            doom_draw_chat_overlay();
#endif
        }
        ArduboyDisplay();
        render_phase++;
    }
}
