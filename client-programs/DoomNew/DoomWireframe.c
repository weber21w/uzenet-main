/* MegaDoom: Mode 23 wireframe rendering and deathmatch gameplay. */
#include <avr/pgmspace.h>
#include <string.h>
#include <avr/io.h>
#include <stdint.h>
#include <stddef.h>
#include <uzebox.h>

#ifndef DOOM_CHAINLOAD
#define DOOM_CHAINLOAD 0
#endif
#if DOOM_CHAINLOAD
#include <spiram.h>
#include "DoomChain.h"
#define DOOM_SPI_BSP_SPILL_BASE DOOM_CHAIN_BSP_SPILL_ADDR
#endif

#ifndef DOOM_EXTERNAL_SUPPORT
#define DOOM_EXTERNAL_SUPPORT 0
#endif
#if DOOM_EXTERNAL_SUPPORT
#include <spiram.h>
#include <petitfatfs/pff.h>
#endif

#ifndef WITH_KEYBOARD
#define WITH_KEYBOARD 0
#endif
#if WITH_KEYBOARD
#include "keyboard.h"
#endif

#ifndef DOOM_EXTERNAL_MAP
#define DOOM_EXTERNAL_MAP 0
#endif
#include "doom_runtime_map.h"
#ifndef DOOM_BSP_PVS_PRUNE
#define DOOM_BSP_PVS_PRUNE 0
#endif
#if DOOM_BSP_PVS_PRUNE
#if !DOOM_EXTERNAL_SUPPORT
#error "DOOM_BSP_PVS_PRUNE requires DOOM_EXTERNAL_SUPPORT"
#endif
#include "doom_bsp_pvs.h"
#ifndef DOOM_BSP_PVS_AVAILABLE
#error "DOOM_BSP_PVS_PRUNE requires generated doom_bsp_pvs.h"
#endif
#endif
#if DOOM_EXTERNAL_MAP
#ifndef DOOM_EXTERNAL_MAP_AVAILABLE
#error "DOOM_EXTERNAL_MAP requires generated doom_map_external.h"
#endif
#undef DOOM_SUPPORT_SIZE
#define DOOM_SUPPORT_SIZE DOOM_EXTERNAL_MAP_SUPPORT_SIZE
static uint8_t doom_ext_map_read8(const void *p);
static uint16_t doom_ext_map_read16(const void *p);
static __attribute__((unused)) uint32_t doom_ext_map_read32(const void *p);
#define DOOM_MAP_BYTE(p) doom_ext_map_read8((const void *)(p))
#define DOOM_MAP_WORD(p) doom_ext_map_read16((const void *)(p))
#define DOOM_MAP_DWORD(p) doom_ext_map_read32((const void *)(p))
#else
#define DOOM_MAP_BYTE(p) pgm_read_byte(p)
#define DOOM_MAP_WORD(p) pgm_read_word(p)
#define DOOM_MAP_DWORD(p) pgm_read_dword(p)
#endif
#ifndef DOOM_FLASH_BSP_HOT
#define DOOM_FLASH_BSP_HOT 0
#endif
#if DOOM_FLASH_BSP_HOT
#include "doom_flash_bsp_hot.h"
#ifndef DOOM_FLASH_BSP_HOT_AVAILABLE
#error "DOOM_FLASH_BSP_HOT requires generated doom_flash_bsp_hot.h"
#endif
#endif
#ifndef DOOM_FAST_SEG_HOTPATH
#define DOOM_FAST_SEG_HOTPATH 0
#endif
#if DOOM_FAST_SEG_HOTPATH
#include "doom_hot_map.h"
#ifndef DOOM_FAST_SEG_HOTPATH_AVAILABLE
#error "DOOM_FAST_SEG_HOTPATH requires generated doom_hot_map.h"
#endif
#endif
#ifndef DOOM_SECTOR_PVS_CULL
#define DOOM_SECTOR_PVS_CULL 0
#endif
#if DOOM_SECTOR_PVS_CULL
#include "doom_sector_pvs.h"
#ifndef DOOM_SECTOR_PVS_AVAILABLE
#error "DOOM_SECTOR_PVS_CULL requires generated doom_sector_pvs.h"
#endif
#endif
#ifndef DOOM_SUBSECTOR_PVS_CULL
#define DOOM_SUBSECTOR_PVS_CULL 0
#endif
#if DOOM_SUBSECTOR_PVS_CULL
#include "doom_subsector_pvs.h"
#ifndef DOOM_SUBSECTOR_PVS_AVAILABLE
#error "DOOM_SUBSECTOR_PVS_CULL requires generated doom_subsector_pvs.h"
#endif
#endif
#if DOOM_EXTERNAL_SUPPORT
#ifndef DOOM_SUPPORT_AVAILABLE
#define DOOM_SUPPORT_AVAILABLE 0
#endif
#if !DOOM_SUPPORT_AVAILABLE
#error "DOOM_EXTERNAL_SUPPORT requires a generated support blob/header"
#endif
#endif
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
#ifndef DOOM_VERTEX_NIBBLE_PACKED
#define DOOM_VERTEX_NIBBLE_PACKED 0
#endif
#ifndef DOOM_DERIVE_NOVT
#define DOOM_DERIVE_NOVT 0
#endif
#ifndef DOOM_NODE_DIR8
#define DOOM_NODE_DIR8 0
#endif
#ifndef DOOM_NODE_VREF_PACKED
#define DOOM_NODE_VREF_PACKED 0
#endif
#ifndef DOOM_NODE_DIR_PROFILED
#define DOOM_NODE_DIR_PROFILED 0
#endif
#ifndef DOOM_NODE_ORIGIN_EXCEPTION_COUNT
#define DOOM_NODE_ORIGIN_EXCEPTION_COUNT 0u
#endif
#ifndef DOOM_NODE_DIR_SPARSE_WIDE
#define DOOM_NODE_DIR_SPARSE_WIDE 0
#endif
#ifndef DOOM_SEG_STATE_PROFILED
#define DOOM_SEG_STATE_PROFILED 0
#endif
#ifndef DOOM_SEG_STATE_NIBBLE_PACKED
#define DOOM_SEG_STATE_NIBBLE_PACKED 0
#endif
#ifndef DOOM_SEG_STATE_HI3_PACKED
#define DOOM_SEG_STATE_HI3_PACKED 0
#endif
#ifndef DOOM_NODE_DIR_NIBBLE_PACKED
#define DOOM_NODE_DIR_NIBBLE_PACKED 0
#endif
#ifndef DOOM_SEG_PROFILE_SHARED
#define DOOM_SEG_PROFILE_SHARED 0
#endif
#ifndef DOOM_SS_PROFILED
#define DOOM_SS_PROFILED 0
#endif
#ifndef DOOM_SS_META_SPARSE
#define DOOM_SS_META_SPARSE 0
#endif
#ifndef DOOM_SS_SECTOR_PROFILED
#define DOOM_SS_SECTOR_PROFILED 0
#endif
#ifndef DOOM_COLLISION_SEGREF_PACKED
#define DOOM_COLLISION_SEGREF_PACKED 0
#endif
#ifndef DOOM_COLLISION_NIBBLE_PACKED
#define DOOM_COLLISION_NIBBLE_PACKED 0
#endif
#ifndef DOOM_COLLISION_DELTA_PACKED
#define DOOM_COLLISION_DELTA_PACKED 0
#endif
#ifndef DOOM_COLLISION_PAIR_PACKED
#define DOOM_COLLISION_PAIR_PACKED 0
#endif
#ifndef DOOM_COLLISION_QUAD_PACKED
#define DOOM_COLLISION_QUAD_PACKED 0
#endif
#ifndef DOOM_ACTOR_BLOCK_COUNT
#define DOOM_ACTOR_BLOCK_COUNT 0u
#endif
#ifndef DOOM_ACTOR_BLOCK_BYTES
#define DOOM_ACTOR_BLOCK_BYTES 0u
#endif
#ifndef DOOM_SSECTOR_COUNT_PACKED
#define DOOM_SSECTOR_COUNT_PACKED 0
#endif
#ifndef DOOM_SSECTOR_CHECKPOINT_SHIFT
#define DOOM_SSECTOR_CHECKPOINT_SHIFT 2
#endif
#ifndef DOOM_MOVER_SECTOR_DERIVED
#define DOOM_MOVER_SECTOR_DERIVED 0
#endif
#ifndef DOOM_NAV_SEGREF_PACKED
#define DOOM_NAV_SEGREF_PACKED 0
#endif
#ifndef DOOM_NAV_REF_NIBBLE_PACKED
#define DOOM_NAV_REF_NIBBLE_PACKED 0
#endif
#ifndef DOOM_NAV_OFFSET_PACKED
#define DOOM_NAV_OFFSET_PACKED 0
#endif
#ifndef DOOM_NAV_DEGREE_PACKED
#define DOOM_NAV_DEGREE_PACKED 0
#endif
#ifndef DOOM_NAV_CHECKPOINT_SHIFT
#define DOOM_NAV_CHECKPOINT_SHIFT 3
#endif
#ifndef DOOM_NAV_OFFSET_HI
#define DOOM_NAV_OFFSET_HI 0
#endif
#ifndef DOOM_TRIGGER_SEGREF_PACKED
#define DOOM_TRIGGER_SEGREF_PACKED 0
#endif
#ifndef DOOM_TELEPORT_POINT_PACKED
#define DOOM_TELEPORT_POINT_PACKED 0
#endif
#ifndef DOOM_NAV_EXCEPTION_COUNT
#define DOOM_NAV_EXCEPTION_COUNT 0u
#endif
#ifndef DOOM_PICKUP_PACKED
#define DOOM_PICKUP_PACKED 0
#endif
#ifndef DOOM_PICKUP_NIBBLE_PACKED
#define DOOM_PICKUP_NIBBLE_PACKED 0
#endif
#ifndef DOOM_SWITCH_COUNT
#define DOOM_SWITCH_COUNT 0u
#endif
#ifndef DOOM_COMPACT_SIN_Q
#define DOOM_COMPACT_SIN_Q 0
#endif
#ifndef DOOM_DIRECT_SINE256
#define DOOM_DIRECT_SINE256 0
#endif
#ifndef DOOM_FINE_ANGLE1024
#define DOOM_FINE_ANGLE1024 1
#endif
#ifndef DOOM_SPLIT_RECIP_NEAR
#define DOOM_SPLIT_RECIP_NEAR 0
#endif
#if DOOM_UZENET
#include "DoomUzenet.h"
#else
#include "SerialLink.h"
#endif
#include "DoomSounds.h"
#if DOOM_ADPCM4
#include "audio/DoomSpi.h"
#endif

extern void ArduboyClear(void);
extern void ArduboyDisplay(void);
extern void ArduboyDrawLine(int16_t x0, int16_t y0,
                            int16_t x1, int16_t y1,
                            uint8_t color);
extern void ArduboyDrawPixel(int16_t x, int16_t y, uint8_t color);
extern void SetPalette(uint8_t fg, uint8_t bg);

/* Doom uses Mode 23's C-visible draw pointer both for rendering and as temporary
 * scratch space. Refuse to compile against the stock array-declaration kernel:
 * the Makefile must prepare the private pointer-flip kernel shadow first. */
#ifndef VM23_POINTER_FLIP
#error "DoomWireframe requires the project-local Mode 23 pointer-flip kernel"
#endif

#define DOOM_COLOR_BLACK 0x00u
#define DOOM_COLOR_WHITE 0xffu
#define DOOM_LINE_WHITE  1u
#define DOOM_SCREEN_W 128
#define DOOM_SCREEN_H 64
#define DOOM_HALF_W 64
#define DOOM_HALF_H 32
#define DOOM_NEAR 1


#define DOOM_BSP_STACK 64u


#ifndef DOOM_BSP_FAST_STACK
#if DOOM_MULTI_LEVEL || DOOM_CHAINLOAD
#define DOOM_BSP_FAST_STACK 16u
#else
#define DOOM_BSP_FAST_STACK DOOM_BSP_STACK
#endif
#endif
#define DOOM_ANGLE_MASK 1023u
#define DOOM_ANGLE_QUARTER 256u
#define DOOM_PAD_TURN_FINE_TICKS 4u
#define DOOM_PAD_TURN_MED_TICKS  8u
#define DOOM_PAD_TURN_FAST_TICKS 12u
#define DOOM_PAD_TURN_MAX10 8u
#define DOOM_DEATH_TURN_STEP10 8u
#define DOOM_LOOK_LIMIT_PX 16
#define DOOM_LOOK_MOUSE_QUARTERS 4
#define DOOM_MOUSE_TURN_SHIFT 2
#define DOOM_MOUSE_PENDING_MAX 255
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
#ifndef DOOM_FPS_COUNTER
#define DOOM_FPS_COUNTER 0
#endif
#ifndef DOOM_RENDER_PROFILE
#define DOOM_RENDER_PROFILE 0
#endif
#ifndef DOOM_PROFILE_RASTER
#define DOOM_PROFILE_RASTER 1
#endif
#ifndef DOOM_SEG_PROFILE_DETAIL
#define DOOM_SEG_PROFILE_DETAIL 0
#endif
#ifndef DOOM_LAZY_SEG_DECODE
#define DOOM_LAZY_SEG_DECODE 1
#endif
#ifndef DOOM_APERTURE_BITSET
#define DOOM_APERTURE_BITSET 1
#endif
#ifndef DOOM_SUBSECTOR_ORDER_CACHE


#define DOOM_SUBSECTOR_ORDER_CACHE 0
#endif
#if DOOM_SUBSECTOR_ORDER_CACHE && ((DOOM_MULTI_LEVEL && (DOOM_SSECTOR_COUNT_MAX >= 255u || DOOM_NODE_COUNT_MAX > 255u)) || (!DOOM_MULTI_LEVEL && (DOOM_SSECTOR_COUNT >= 255u || DOOM_NODE_COUNT > 255u)))
#error "DOOM_SUBSECTOR_ORDER_CACHE currently requires <255 subsectors and <=255 nodes"
#endif
#if DOOM_SUBSECTOR_ORDER_CACHE


#if DOOM_MULTI_LEVEL
#define DOOM_ORDER_SIDE_BYTES ((DOOM_NODE_COUNT_MAX+7u)/8u)
#else
#define DOOM_ORDER_SIDE_BYTES ((DOOM_NODE_COUNT+7u)/8u)
#endif
#define DOOM_ORDER_WATCH_MAX 48u
#define DOOM_ORDER_GUARD_WAD 128
#endif

#ifndef DOOM_RAM_RENDER_ORDER
#define DOOM_RAM_RENDER_ORDER 0
#endif
#if DOOM_RAM_RENDER_ORDER
#if !DOOM_BSP_PVS_PRUNE || !DOOM_EXTERNAL_MAP
#error "DOOM_RAM_RENDER_ORDER requires external-map BSP PVS pruning"
#endif
#if (DOOM_MULTI_LEVEL && (DOOM_SSECTOR_COUNT_MAX > 255u || DOOM_NODE_COUNT_MAX > 255u)) || (!DOOM_MULTI_LEVEL && (DOOM_SSECTOR_COUNT > 255u || DOOM_NODE_COUNT > 255u))
#error "DOOM_RAM_RENDER_ORDER currently requires byte-sized leaf/node IDs"
#endif


#define DOOM_RAM_RENDER_ORDER_MAX 144u
#define DOOM_RAM_ORDER_WATCH_MAX 48u
#define DOOM_RAM_ORDER_WATCH_SIDE_BYTES ((DOOM_RAM_ORDER_WATCH_MAX+7u)/8u)
#define DOOM_RAM_ORDER_GUARD_WAD 128
#endif
#ifndef DOOM_SPI_PROJECTILES
#define DOOM_SPI_PROJECTILES 0
#endif
#if DOOM_SPI_PROJECTILES && !DOOM_EXTERNAL_SUPPORT && !DOOM_CHAINLOAD
#error "DOOM_SPI_PROJECTILES requires external SPI RAM support"
#endif
#ifndef DOOM_SKY_SPECIAL


#define DOOM_SKY_SPECIAL 0
#endif
#ifndef DOOM_MAX_SIM_TICKS
#define DOOM_MAX_SIM_TICKS 6u
#endif
#ifndef DOOM_BLINK_CROSSHAIR
#define DOOM_BLINK_CROSSHAIR 1
#endif
#ifndef DOOM_ENEMY_STIPPLE
#define DOOM_ENEMY_STIPPLE 1
#endif
#ifndef DOOM_ENABLE_TELEPORTS
#define DOOM_ENABLE_TELEPORTS 0
#endif
#ifndef DOOM_VERTICAL_AUTOAIM
#define DOOM_VERTICAL_AUTOAIM 1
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
#ifndef DOOM_WIDE_DOORS
#define DOOM_WIDE_DOORS 0
#endif
#ifndef DOOM_RF_FRONT_CEIL_SKY
#define DOOM_RF_FRONT_CEIL_SKY 0x01u
#define DOOM_RF_BACK_CEIL_SKY  0x02u
#define DOOM_RF_UPPER_SKY      0x04u
#define DOOM_RF_MID_SKY        0x08u
#define DOOM_RF_LOWER_SKY      0x10u
#endif
#if DOOM_WIDE_DOORS
typedef uint32_t DoomDoorMask;
#define DOOM_DOOR_BIT(i) ((uint32_t)1UL<<(i))
#define DOOM_READ_DOOR_MASK(p) DOOM_MAP_DWORD(p)
#else
typedef uint16_t DoomDoorMask;
#define DOOM_DOOR_BIT(i) ((uint16_t)1u<<(i))
#define DOOM_READ_DOOR_MASK(p) DOOM_MAP_WORD(p)
#endif

#define DOOM_DOOR_CLOSED  0u
#define DOOM_DOOR_OPENING 1u
#define DOOM_DOOR_OPEN    2u
#define DOOM_DOOR_CLOSING 3u
#define DOOM_DOOR_SPEED88 96
#define DOOM_DOOR_WAIT_TICKS 120u
#define DOOM_DOOR_USE_RANGE 96

#define DOOM_LIFT_IDLE        0u
#define DOOM_LIFT_DOWN        1u
#define DOOM_LIFT_WAIT_BOTTOM 2u
#define DOOM_LIFT_UP          3u
#define DOOM_LIFT_STAY_BOTTOM 4u
#define DOOM_LIFT_CFG_STAY_BOTTOM 0x01u
#define DOOM_LIFT_CFG_FAST        0x02u
/* Classic slow lift ~= 1 WAD unit per 35 Hz Doom tic.  After the renderer's
 * 0.15 Z scale and our 30 Hz game tick, that is about 45/256 Z units/tick. */
#define DOOM_LIFT_SPEED88 45
#define DOOM_LIFT_FAST_SPEED88 (DOOM_LIFT_SPEED88*4)
#define DOOM_LIFT_WAIT_TICKS 90u
#define DOOM_LIFT_TRIGGER_USE 0x80u

#define DOOM_PLAYER_HEIGHT_PS 8
/* Original Doom permits a 24-WAD-unit step. Height projection uses a 0.15
 * scale, so 24 WAD -> 3.6 prescaled units and must round to 4, not 3. The old
 * value incorrectly made legitimate 24-unit rises (notably E1M1's zig-zag
 * walkway from the nukage) require a jump. Taller window ledges still block. */
#define DOOM_MAX_STEP_PS 4
#define DOOM_JUMP_VEL88 512
#define DOOM_GRAVITY88 48
#define DOOM_PLAYER_RADIUS_WAD 16
#define DOOM_PLAYER_DIAMETER_WAD (DOOM_PLAYER_RADIUS_WAD*2)

#define DOOM_WEAPON_SSG 0u
#define DOOM_WEAPON_ROCKET 1u
#define DOOM_WEAPON_PLASMA 2u
#define DOOM_WEAPON_CHAINGUN 3u
#define DOOM_WEAPON_COUNT 4u
#define DOOM_MAX_PLAYERS 4u
#define DOOM_MAX_BOTS 3u
#define DOOM_MAX_PROJECTILES 8u
#define DOOM_MAX_PUFFS 10u
#define DOOM_FX_PUFF 1u
#define DOOM_FX_ROCKET 2u
#define DOOM_FX_PLASMA 3u
#define DOOM_FX_PLAYER_HIT 4u
#define DOOM_PROJECTILE_ROCKET 1u
#define DOOM_PROJECTILE_PLASMA 2u
#define DOOM_SSG_COOLDOWN 100u
/* Legacy cooldown units are 60 Hz while simulation runs at 30 Hz and subtracts
 * two per game tick. 100 units therefore gives the classic ~1.67 s SSG cycle.
 * The three mechanical events divide that cycle into fire/open/load/close. */
#define DOOM_SSG_OPEN_AT 48u
#define DOOM_SSG_LOAD_AT 30u
#define DOOM_SSG_CLOSE_AT 4u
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

#ifndef DOOM_FIRST_LOCAL_DM_START
#define DOOM_FIRST_LOCAL_DM_START 0u
#endif
#define DOOM_MAX_SHELLS 100u
#define DOOM_MAX_ROCKETS 100u
#define DOOM_MAX_CELLS 600u
#define DOOM_MAX_BULLETS 400u
#define DOOM_PICKUP_RESPAWN_SECONDS 15u
#define DOOM_PICKUP_RENDER_MAX 6u
#define DOOM_PICKUP_RENDER_RANGE 640
#define DOOM_PICKUP_RADIUS_WAD 32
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

/* title_choice low bits select the title row. Bit 7 is deliberately reused as
 * the persistent controls mode so SUPER MOUSE costs no additional SRAM. */
#define DOOM_TITLE_ROW_MASK      0x03u
#define DOOM_CONTROLS_SUPERMOUSE 0x80u
#define DOOM_CONTROL_JOYPAD      0u
#define DOOM_CONTROL_SUPERMOUSE  1u

#ifndef DOOM_PORTAL_HLR
#define DOOM_PORTAL_HLR 1
#endif

/* E1M1 has only 204 subsectors. Keep entity leaf IDs byte-sized whenever a
 * map has at most 255 leaves; larger maps automatically retain 16-bit IDs. */
#if !DOOM_MULTI_LEVEL && DOOM_SSECTOR_COUNT <= 255u
typedef uint8_t DoomSsId;
#define DOOM_SS_INVALID ((DoomSsId)0xffu)
#else
typedef uint16_t DoomSsId;
#define DOOM_SS_INVALID ((DoomSsId)0xffffu)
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
    uint8_t ammo[DOOM_WEAPON_COUNT]; /* Low bytes; cells/bullets high bits share owned bits 4..7. */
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

typedef struct {
    int32_t x88,y88;
    uint16_t angle;
    int16_t z88;
    int8_t pitch_q4;
    uint8_t type;
    uint8_t owner;
    uint8_t ttl;
    uint8_t active;
    DoomSsId ss;
} DoomProjectile;

typedef struct {
    int32_t x88,y88;
    int16_t z88;
    uint8_t ttl;
    uint8_t active;
} DoomPuff;

static DoomPlayer players[DOOM_MAX_PLAYERS];
#if !DOOM_SPI_PROJECTILES
static DoomProjectile projectiles[DOOM_MAX_PROJECTILES];
#else
/* Keep only the hot visibility metadata internally. The 18-byte projectile
 * records themselves live in SPI RAM and are burst-loaded once per active
 * projectile update/render, recovering about 135 bytes of AVR SRAM on E1M1. */
static uint8_t projectile_active_mask;
static DoomSsId projectile_ss[DOOM_MAX_PROJECTILES];
#endif
#if !DOOM_EXTERNAL_SUPPORT && !DOOM_CHAINLOAD
static DoomPuff puffs[DOOM_MAX_PUFFS];
#endif
static uint8_t local_slot;
static uint8_t game_mode;
static uint8_t link_phase;
#if !DOOM_UZENET
static uint8_t link_local_token,link_remote_token;
static uint8_t link_clash_counter;
#endif
static uint8_t link_wait_ticks;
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
/* Direct-link transport and deterministic gameplay share one 30 Hz tick.
 * The 60 Hz outer loop only samples/latches controls and services presentation. */
static uint16_t link_frame;
static uint8_t bot_pending_input_actions,bot_pending_aux_actions;
static int16_t bot_mouse_turn_pending;
static uint8_t bot_count=1u;
static uint8_t bot_decision_cursor;
/* Bit 0: previous presentation took >5 VSyncs; bit 1: decision deferred. */
static uint8_t bot_ai_budget;
static uint16_t doom_dist_approx(int16_t dx,int16_t dy);
static uint8_t doom_pickup_cooldown_get(uint8_t id);
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by);
static void doom_check_walk_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by);
#if DOOM_MULTI_LEVEL || DOOM_LIFT_TRIGGER_COUNT > 0 || DOOM_DOOR_WALK_GROUP_COUNT > 0 || DOOM_DOOR_SHOOT_GROUP_COUNT > 0 || (DOOM_ENABLE_TELEPORTS && DOOM_TELEPORT_COUNT > 0)
static uint8_t doom_path_crosses_trigger(int16_t ax,int16_t ay,int16_t bx,int16_t by,uint16_t v1,uint16_t v2);
#endif
static void doom_check_walk_teleports(uint8_t slot,int16_t ax,int16_t ay,int16_t bx,int16_t by);
static void doom_damage_player(uint8_t victim,uint8_t damage,uint8_t attacker);
static inline void doom_video_ddr_write(uint8_t mask);
static void doom_video_tint_hit(uint8_t damage);
static void doom_video_tint_update(uint8_t elapsed_vsyncs);
static void doom_spawn_puff_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl);
static void doom_spawn_effect_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl,uint8_t kind);
static uint16_t old_pad;
static int16_t view_shear_q4;
static uint8_t desired_weapon;
static uint8_t mouse_present;
static int8_t mouse_dx,mouse_dy;


#define DOOM_MOUSE_SENS_DEFAULT 4u
static uint8_t mouse_sens=DOOM_MOUSE_SENS_DEFAULT;
/* A true-random ADC sampler costs useful kernel flash. Deathmatch only needs a
 * varying gameplay seed, so mix the free-running sync timer with the frame
 * counter instead. P1 still owns the negotiated link seed. */
static __attribute__((noinline)) uint16_t doom_seed_now(void)
{
#ifdef __AVR__
    return (uint16_t)(TCNT1 ^ ((uint16_t)GetVsyncCounter()<<8) ^ 0xa5c3u);
#else
    return (uint16_t)(GetVsyncCounter() ^ 0xa5c3u);
#endif
}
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
#if DOOM_MULTI_LEVEL


DoomLevelMeta doom_meta;
uint16_t doom_level_ssector_count,doom_level_node_count,doom_level_actor_block_bytes;
uint8_t doom_level_door_count,doom_level_door_trigger_count,doom_level_door_use_group_count;
uint8_t doom_level_door_walk_group_count,doom_level_door_shoot_group_count;
uint8_t doom_level_lift_count,doom_level_lift_trigger_count,doom_level_pickup_count;
uint8_t doom_level_teleport_count,doom_level_switch_count;
static uint8_t doom_selected_level;
static uint8_t doom_loaded_level=0xffu;
static uint8_t doom_preview_level=0xffu,doom_preview_valid;
#endif
static uint8_t title_choice;
static inline uint8_t doom_title_row(void){return (uint8_t)(title_choice&DOOM_TITLE_ROW_MASK);}
static inline uint8_t doom_super_mouse_mode(void){return (uint8_t)((title_choice&DOOM_CONTROLS_SUPERMOUSE)!=0u);}
static inline void doom_title_set_row(uint8_t row){title_choice=(uint8_t)((title_choice&DOOM_CONTROLS_SUPERMOUSE)|(row&DOOM_TITLE_ROW_MASK));}
static inline void doom_controls_toggle(void){title_choice^=DOOM_CONTROLS_SUPERMOUSE;}
static uint8_t game_menu;
static uint8_t doom_draw_pending;
static uint16_t doom_draw_release_tick;

/* Display returns the old scanout buffer. Input and most logic can proceed
 * immediately, but rendering and the bot's framebuffer-backed BFS must wait
 * until the video ISR has started scanning the newly published buffer. */
static void doom_acquire_draw_buffer(void)
{
    if(!doom_draw_pending) return;
    while(GetVsyncCounter()==doom_draw_release_tick) DoomSound_Pump();
    doom_draw_pending=0u;
}
static uint8_t frag_limit_index=1u; /* 0=5, 1=10, 2=20, 3=none */
static uint8_t match_over;
static uint8_t match_winner=0xffu;
static uint8_t bot_skill;
static uint8_t bot_input[DOOM_MAX_BOTS],bot_aux[DOOM_MAX_BOTS];
static int8_t bot_pitch_q4[DOOM_MAX_BOTS];
static uint8_t bot_waypoint[DOOM_MAX_BOTS],bot_stuck[DOOM_MAX_BOTS],bot_decision_ticks[DOOM_MAX_BOTS];
static uint8_t bot_has_los[DOOM_MAX_BOTS],bot_los_ticks[DOOM_MAX_BOTS],bot_rng[DOOM_MAX_BOTS];
/* Packed combat-strafe phase: low nibble = remaining AI decisions, bit 4 =
 * strafing, bit 5 = right.  This keeps humanization to one byte per bot. */
static uint8_t bot_strafe_state[DOOM_MAX_BOTS];
static int16_t bot_goal_x[DOOM_MAX_BOTS],bot_goal_y[DOOM_MAX_BOTS];
static uint8_t bot_goal_sector[DOOM_MAX_BOTS],bot_goal_ttl[DOOM_MAX_BOTS];
static int8_t bot_aim_yaw_q8[DOOM_MAX_BOTS],bot_aim_pitch_q4[DOOM_MAX_BOTS];
static int16_t bot_last_x[DOOM_MAX_BOTS],bot_last_y[DOOM_MAX_BOTS];
static uint8_t prev_input[DOOM_MAX_PLAYERS];
static uint8_t prev_aux[DOOM_MAX_PLAYERS];
static uint8_t turn_hold[DOOM_MAX_PLAYERS];
static uint8_t spawn_serial[DOOM_MAX_PLAYERS];
/* Local-player VGA DAC output-enable tint. A hit holds full red longer as
 * damage rises, then the final seven VSyncs restore RGB332 bits toward white. */
static uint8_t damage_tint_vsyncs;
static DoomSsId player_ss[DOOM_MAX_PLAYERS];
static DoomSsId puff_ss[DOOM_MAX_PUFFS];
static uint8_t pickup_render_id[DOOM_PICKUP_RENDER_MAX];
static uint8_t pickup_render_count;
static uint8_t pickup_cooldown[(DOOM_PICKUP_STORAGE_COUNT+1u)/2u];
static uint8_t pickup_second_ticks;
static uint8_t pickup_notice_kind;
static uint8_t pickup_notice_ticks;
static uint8_t hitmarker_ticks;
#if DOOM_EXTERNAL_SUPPORT
static uint8_t doom_support_ready;
static uint8_t doom_support_flags;
#define DOOM_SUPPORT_FLAG_NATIVE_NAV 0x08u
#endif
#if DOOM_EXTERNAL_SUPPORT || DOOM_CHAINLOAD
/* Puff/explosion records are stationary, short-lived visual state. Keeping the
 * ten records in SPI RAM saves 120 bytes of permanent AVR SRAM. The compact
 * per-frame subsector IDs above stay internal so subsector rendering does not
 * scan SPI RAM for every visited leaf. Runtime state starts immediately after
 * the packrom-loaded dependency, rounded to a 16-byte boundary. */
#if DOOM_CHAINLOAD
#define DOOM_SPI_RUNTIME_BASE DOOM_CHAIN_EFFECTS_ADDR
#else
#define DOOM_SPI_RUNTIME_BASE ((uint16_t)(((uint32_t)DOOM_SUPPORT_SIZE + 15UL) & 0xfff0UL))
#endif
#define DOOM_SPI_PUFF_BASE DOOM_SPI_RUNTIME_BASE
#define DOOM_SPI_PUFF_ADDR(i) ((uint16_t)(DOOM_SPI_PUFF_BASE + (uint16_t)(i) * (uint16_t)sizeof(DoomPuff)))
#define DOOM_SPI_PUFF_END ((uint16_t)(DOOM_SPI_PUFF_BASE + (uint16_t)DOOM_MAX_PUFFS * (uint16_t)sizeof(DoomPuff)))
#if DOOM_SPI_PROJECTILES
#define DOOM_SPI_PROJECTILE_BASE DOOM_SPI_PUFF_END
#define DOOM_SPI_PROJECTILE_ADDR(i) ((uint16_t)(DOOM_SPI_PROJECTILE_BASE + (uint16_t)(i) * (uint16_t)sizeof(DoomProjectile)))
#define DOOM_SPI_RUNTIME_END ((uint32_t)DOOM_SPI_PROJECTILE_BASE + (uint32_t)DOOM_MAX_PROJECTILES * sizeof(DoomProjectile))
#else
#define DOOM_SPI_RUNTIME_END ((uint32_t)DOOM_SPI_PUFF_END)
#endif
typedef char DoomSpiRuntimeFitsBank[(DOOM_SPI_RUNTIME_END <= 65536UL) ? 1 : -1];
#if DOOM_CHAINLOAD
typedef char DoomChainEffectsFitScratch[(DOOM_SPI_RUNTIME_END<=DOOM_CHAIN_BSP_SPILL_ADDR)?1:-1];
#endif
#if DOOM_MULTI_LEVEL
/* doom_meta is dead while a new level is being loaded, so borrow its storage as
 * PFF's live FATFS object.  Between loads the mounted-volume state is kept in
 * bank-0 scratch, after the map and runtime puff/projectile records. */
#define DOOM_SPI_FS_STATE_BASE ((uint16_t)(((DOOM_SPI_RUNTIME_END + 15UL) & 0xfff0UL)))
#define DOOM_SPI_FS_STATE_END ((uint32_t)DOOM_SPI_FS_STATE_BASE + (uint32_t)sizeof(FATFS))
#define DOOM_SPI_BSP_SPILL_BASE ((uint16_t)((DOOM_SPI_FS_STATE_END + 1UL) & ~1UL))
#define DOOM_SPI_BSP_SPILL_END ((uint32_t)DOOM_SPI_BSP_SPILL_BASE + (uint32_t)(DOOM_BSP_STACK-DOOM_BSP_FAST_STACK)*2UL)
typedef char DoomPffFitsMeta[(sizeof(FATFS)<=sizeof(DoomLevelMeta))?1:-1];
typedef char DoomSpiFsAndBspFitsBank[(DOOM_SPI_BSP_SPILL_END<=65536UL)?1:-1];
#define DOOM_PFF_FS_WORK ((FATFS *)(void *)&doom_meta)
static uint8_t doom_fs_mounted;
extern void DoomPffAttach(FATFS *fs);
#endif

static void doom_puff_read(uint8_t i,DoomPuff *pf)
{
    SpiRamReadInto(0u,DOOM_SPI_PUFF_ADDR(i),(uint8_t *)(void *)pf,(uint16_t)sizeof(*pf));
}
static void doom_puff_write(uint8_t i,const DoomPuff *pf)
{
    /* Kernel API predates const-correctness; SpiRamWriteFrom does not modify src. */
    SpiRamWriteFrom(0u,DOOM_SPI_PUFF_ADDR(i),(void *)(uintptr_t)pf,(uint16_t)sizeof(*pf));
}
static void doom_puff_clear(uint8_t i)
{
    SpiRamWriteU8(0u,(uint16_t)(DOOM_SPI_PUFF_ADDR(i)+offsetof(DoomPuff,active)),0u);
}
#else
static void doom_puff_read(uint8_t i,DoomPuff *pf){*pf=puffs[i];}
static void doom_puff_write(uint8_t i,const DoomPuff *pf){puffs[i]=*pf;}
static void doom_puff_clear(uint8_t i){puffs[i].active=0u;}
#endif

#if DOOM_SPI_PROJECTILES
static uint8_t doom_projectile_is_active(uint8_t i)
{
    return (uint8_t)((projectile_active_mask>>i)&1u);
}
static DoomSsId doom_projectile_ss_get(uint8_t i){return projectile_ss[i];}
static void doom_projectile_read(uint8_t i,DoomProjectile *pr)
{
    SpiRamReadInto(0u,DOOM_SPI_PROJECTILE_ADDR(i),(uint8_t *)(void *)pr,(uint16_t)sizeof(*pr));
}
static void doom_projectile_write(uint8_t i,const DoomProjectile *pr)
{
    /* Kernel API predates const-correctness; SpiRamWriteFrom does not modify src. */
    SpiRamWriteFrom(0u,DOOM_SPI_PROJECTILE_ADDR(i),(void *)(uintptr_t)pr,(uint16_t)sizeof(*pr));
    if(pr->active){
        projectile_active_mask|=(uint8_t)(1u<<i);
        projectile_ss[i]=pr->ss;
    }else{
        projectile_active_mask&=(uint8_t)~(1u<<i);
        projectile_ss[i]=DOOM_SS_INVALID;
    }
}
static void doom_projectile_clear(uint8_t i)
{
    projectile_active_mask&=(uint8_t)~(1u<<i);
    projectile_ss[i]=DOOM_SS_INVALID;
}
#else
static uint8_t doom_projectile_is_active(uint8_t i){return projectiles[i].active;}
static DoomSsId doom_projectile_ss_get(uint8_t i){return projectiles[i].ss;}
static void doom_projectile_read(uint8_t i,DoomProjectile *pr){*pr=projectiles[i];}
static void doom_projectile_write(uint8_t i,const DoomProjectile *pr){projectiles[i]=*pr;}
static void doom_projectile_clear(uint8_t i){projectiles[i].active=0u;}
#endif

#define player_x88 (players[local_slot].x88)
#define player_y88 (players[local_slot].y88)
#define player_angle (players[local_slot].angle)

static int16_t door_ceil88[DOOM_DOOR_STORAGE_COUNT];
static int16_t lift_floor88[DOOM_LIFT_STORAGE_COUNT];
#if DOOM_MULTI_LEVEL || DOOM_DOOR_COUNT > 0
static uint8_t door_state[DOOM_DOOR_STORAGE_COUNT];
#if DOOM_ADPCM4
static uint8_t audible_door;
#endif
static uint8_t door_timer[DOOM_DOOR_STORAGE_COUNT];
#endif
#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
static uint8_t lift_state[DOOM_LIFT_STORAGE_COUNT];
static uint8_t lift_timer[DOOM_LIFT_STORAGE_COUNT];
#endif
#if DOOM_ENABLE_TELEPORTS && (DOOM_MULTI_LEVEL || DOOM_TELEPORT_COUNT > 0)
#if DOOM_MULTI_LEVEL
static uint8_t teleport_used_bits[(DOOM_TELEPORT_COUNT_MAX+7u)/8u];
#else
static uint16_t teleport_used_mask;
#endif
#endif
#if DOOM_UZENET
static void doom_online_roster(void);
#include "DoomNetState.h"
#endif

/* Current visible vertical aperture for each screen column.  Open when
 * clip_top[x] <= clip_bottom[x], closed otherwise. */
static uint8_t clip_top[DOOM_SCREEN_W];
static uint8_t clip_bottom[DOOM_SCREEN_W];
#if DOOM_APERTURE_BITSET
/* One bit per screen column: 1 while that column still has any visible
 * aperture.  Portal clipping can only close columns within a frame, never
 * reopen them, so this is an exact monotonic summary of clip_top/bottom. */
static uint8_t clip_open[(DOOM_SCREEN_W+7u)/8u];
#endif
#if DOOM_BSP_PVS_PRUNE && !DOOM_RAM_RENDER_ORDER


static uint8_t doom_bsp_pvs_row[DOOM_BSP_PVS_ROW_BYTES];
static uint16_t doom_bsp_pvs_source_ss=0xffffu;
#endif
#if DOOM_RAM_RENDER_ORDER
/* The actual frame-to-frame cache: visible subsector IDs in exact BSP order.
 * The 144-byte arena covers 203 of E1M1's 204 source leaves. Only watched BSP
 * partitions are re-read from SPI RAM while the player moves inside the guard
 * square; rotation alone incurs no BSP traffic. */
static uint8_t doom_ram_render_order[DOOM_RAM_RENDER_ORDER_MAX];
static uint8_t doom_ram_render_count;
static uint8_t doom_ram_order_watch_nodes[DOOM_RAM_ORDER_WATCH_MAX];
static uint8_t doom_ram_order_watch_sides[DOOM_RAM_ORDER_WATCH_SIDE_BYTES];
static uint8_t doom_ram_order_watch_count;
static uint8_t doom_ram_order_source_ss;
static uint8_t doom_ram_order_state; /* 0 unbuilt, 1 valid, 2 source bypass */
static int16_t doom_ram_order_center_x,doom_ram_order_center_y;
static int16_t doom_ram_order_last_x,doom_ram_order_last_y;
#endif
#if DOOM_SUBSECTOR_ORDER_CACHE


static uint8_t doom_order_side_bits[DOOM_ORDER_SIDE_BYTES];
static uint8_t doom_order_watch_nodes[DOOM_ORDER_WATCH_MAX];
static uint8_t doom_order_watch_count;
static uint8_t doom_order_source_ss;
/* 0=unbuilt, 1=valid cached sides, 2=bypass until source/guard changes. */
static uint8_t doom_order_state;
static int16_t doom_order_center_x,doom_order_center_y;
#endif
/* Bot BFS borrows the non-visible draw buffer before the frame is cleared. */
#if DOOM_MULTI_LEVEL
typedef char DoomNavScratchFitsMode23[((DOOM_SECTOR_COUNT_MAX*2u)<=VM23_BUFFER_SIZE)?1:-1];
#else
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


#ifndef DOOM_VIEW_CACHE_SIZE
#define DOOM_VIEW_CACHE_SIZE 0u
#endif
#ifndef DOOM_VIEW_CACHE_PROJECT
#define DOOM_VIEW_CACHE_PROJECT 0
#endif
#if DOOM_VIEW_CACHE_SIZE > 0
typedef struct {
    uint16_t vertex;
    ViewPoint view;
#if DOOM_VIEW_CACHE_PROJECT
    uint16_t scale;
    int16_t sx;
#endif
} DoomViewCacheEntry;
static DoomViewCacheEntry doom_view_cache[DOOM_VIEW_CACHE_SIZE];
#endif

#if DOOM_RENDER_PROFILE
#ifdef __AVR__
extern unsigned char sync_pulse;
extern unsigned char sync_phase;
#endif
#if DOOM_SEG_PROFILE_DETAIL
enum {
    DOOM_PROF_PREP=0u, DOOM_PROF_BSP=1u, DOOM_PROF_DECODE=2u,
    DOOM_PROF_XFORM=3u, DOOM_PROF_HLR=4u, DOOM_PROF_ENTITY=5u,
    DOOM_PROF_OVERLAY=6u, DOOM_PROF_COUNT=7u
};
#else
enum {
    DOOM_PROF_PREP=0u, DOOM_PROF_BSP=1u, DOOM_PROF_SEG=2u,
    DOOM_PROF_ENTITY=3u, DOOM_PROF_OVERLAY=4u, DOOM_PROF_COUNT=5u
};
#endif
static uint16_t doom_prof_time[DOOM_PROF_COUNT];
static uint16_t doom_prof_cache_hit;
static uint16_t doom_prof_cache_miss;
#if DOOM_SEG_PROFILE_DETAIL
static uint16_t doom_prof_seg_tested;
static uint16_t doom_prof_seg_accepted;
#endif

/* Timer1 is already the Uzebox sync generator. This samples it without
 * reconfiguring any timer. One unit is about 128 CPU clocks (~4.5 us). */
static uint16_t doom_profile_stamp(void)
{
#ifdef __AVR__
    uint16_t f1,f2,t;
    uint8_t ph1,ph2,p1,p2,sub;
    do{
        f1=GetVsyncCounter();
        ph1=sync_phase; p1=sync_pulse; t=TCNT1;
        ph2=sync_phase; p2=sync_pulse;
        f2=GetVsyncCounter();
    }while(f1!=f2 || ph1!=ph2 || p1!=p2);
    if(ph1){
        sub=(uint8_t)(t>>7); if(sub>15u) sub=15u;
        return (uint16_t)((uint16_t)(f1*4192u)+144u+
               (uint16_t)((uint16_t)(253u-p1)*16u)+sub);
    }
    sub=(uint8_t)(t>>7); if(sub>7u) sub=7u;
    return (uint16_t)((uint16_t)(f1*4192u)+
           (uint16_t)((uint16_t)(18u-p1)*8u)+sub);
#else
    return 0u;
#endif
}
static uint16_t doom_profile_elapsed(uint16_t a,uint16_t b){return (uint16_t)(b-a);}
#if DOOM_SEG_PROFILE_DETAIL
static void doom_profile_split(uint8_t bucket,uint16_t *stamp)
{
    const uint16_t now=doom_profile_stamp();
    doom_prof_time[bucket]=(uint16_t)(doom_prof_time[bucket]+doom_profile_elapsed(*stamp,now));
    *stamp=now;
}
#endif
#endif

#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
/* SNES mouse report: bit 8 (A slot) is the right button, bit 9 (X slot) the left. */
#define DOOM_MOUSE_LEFT  0x0200u
#define DOOM_MOUSE_RIGHT 0x0100u

#ifdef __AVR__
static int8_t doom_mouse_axis(uint8_t raw)
{
    int8_t amount=(int8_t)(raw&0x7fu);
    return (raw&0x80u)?(int8_t)-amount:amount;
}
#endif

/* JOYPAD mode accepts either port and never clocks a mouse extension.
 * SUPER MOUSE mode manually samples both controller data pins during one shared
 * 16-bit transaction, then clocks the UzeVBP extension only on the detected
 * mouse port. This permits joypad+mouse simultaneously without two full polls. */
static uint16_t doom_poll_controller(void)
{
    uint16_t keys;
    mouse_present=0u;mouse_dx=0;mouse_dy=0;

#ifdef __AVR__
    uint16_t lo1=0u,lo2=0u,hi=0u;
    uint8_t i,j,mouse_port=0u;
#define DOOM_WAIT200NS() asm volatile("lpm\n\tlpm\n\t")

    /* CONTROLLERS_VSYNC_READ is deliberately zero, so ReadJoypad() alone only
     * returns the kernel's cached word.  Clock the ordinary 16 SNES bits here
     * for both modes. JOYPAD returns immediately after this minimal transfer;
     * SUPER MOUSE alone continues into the expensive 16-bit mouse extension. */
    /* Use UzeVBP/Super-Mouse timing for the base SNES transfer.
     * JOYPAD skips the second 16-bit mouse-extension transaction. */
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for(i=0u;i<9u;++i) DOOM_WAIT200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for(i=0u;i<16u;++i){
        lo1>>=1;lo2>>=1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0u) lo1|=0x8000u;
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))==0u) lo2|=0x8000u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0u;j<34u;++j) DOOM_WAIT200NS();
    }

    /* Ignore mouse packets when combining the two joypad ports. */
    if(!doom_super_mouse_mode()){
        if(lo1&MOUSE_SIGNATURE) lo1=0u;
        if(lo2&MOUSE_SIGNATURE) lo2=0u;
        return lo1|lo2;
    }

    if(lo1&MOUSE_SIGNATURE) mouse_port=1u;
    else if(lo2&MOUSE_SIGNATURE) mouse_port=2u;

    if(mouse_port==1u) keys=(uint16_t)(lo2&~MOUSE_SIGNATURE);
    else if(mouse_port==2u) keys=(uint16_t)(lo1&~MOUSE_SIGNATURE);
    else{
        /* No mouse found: allow a joypad in either port rather than making the
         * selected mode unusable. There is simply no fine mouse yaw this frame. */
        keys=(uint16_t)((lo1|lo2)&~MOUSE_SIGNATURE);
        return keys;
    }

    /* Exact hardware-verified UzeVBP slow extension. Clock is shared by both
     * ports; sample only the port that advertised the mouse signature. */
    for(i=0u;i<9u;++i) DOOM_WAIT200NS();
    for(i=0u;i<16u;++i){
        hi<<=1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if(mouse_port==1u){
            if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0u) hi|=1u;
        }else{
            if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))==0u) hi|=1u;
        }
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0u;j<34u;++j) DOOM_WAIT200NS();
    }

    mouse_present=1u;
    mouse_dx=doom_mouse_axis((uint8_t)hi);
    mouse_dy=doom_mouse_axis((uint8_t)(hi>>8));
    {
        const uint16_t ml=(mouse_port==1u)?lo1:lo2;
        if(ml&DOOM_MOUSE_LEFT) keys|=BTN_B;   /* fire */
        if(ml&DOOM_MOUSE_RIGHT) keys|=BTN_A; /* use */
    }
#undef DOOM_WAIT200NS
#else
    /* Host/emulator fallback cannot expose the raw second controller data pin;
     * retain ordinary pad input while SUPER MOUSE hardware uses the path above. */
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

static int16_t doom_mouse_turn_code(void)
{
    /* Positive world angle is left/counter-clockwise; positive mouse X is
     * rightward, hence the sign inversion. One encoded count is one 10-bit
     * angle unit (0.3515625 degrees), with the signed nibble saturating only
     * on fast flicks. */
    return (int16_t)(-(int16_t)mouse_dx*(int16_t)mouse_sens);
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
    const int8_t floor=(int8_t)DOOM_MAP_BYTE(&doom_doors[door].floor);
    return (int16_t)doom_door_ceil_ps(door) - floor >= DOOM_PLAYER_HEIGHT_PS;
}

#if DOOM_MULTI_LEVEL || DOOM_DOOR_COUNT > 0
static void doom_reset_doors(void)
{
#if DOOM_ADPCM4
    audible_door=255u;
#endif
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i){
        const int8_t closed=(int8_t)DOOM_MAP_BYTE(&doom_doors[i].closed);
        door_ceil88[i]=(int16_t)((int16_t)closed * 256);
        door_state[i]=DOOM_DOOR_CLOSED;
        door_timer[i]=0u;
    }
}

static void doom_open_door(uint8_t door)
{
    if(door>=DOOM_DOOR_COUNT) return;
    if(door_state[door]==DOOM_DOOR_OPEN){
        if(DOOM_DOOR_STAY_MASK & DOOM_DOOR_BIT(door)) return;
        door_timer[door]=DOOM_DOOR_WAIT_TICKS;
    }else{
        door_state[door]=DOOM_DOOR_OPENING;
        door_timer[door]=0u;
    }
}

static void doom_open_doors_mask(DoomDoorMask mask)
{
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i)
        if(mask&DOOM_DOOR_BIT(i)) doom_open_door(i);
}

static void doom_update_doors(uint8_t ticks)
{
    if(ticks==0u) return;
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i){
        const int16_t closed=(int16_t)((int16_t)(int8_t)DOOM_MAP_BYTE(&doom_doors[i].closed) * 256);
        const int16_t opened=(int16_t)((int16_t)(int8_t)DOOM_MAP_BYTE(&doom_doors[i].opened) * 256);
        const int16_t step=(int16_t)(DOOM_DOOR_SPEED88 * ticks);
        switch(door_state[i]){
        case DOOM_DOOR_OPENING:
            door_ceil88[i]=(int16_t)(door_ceil88[i]+step);
            if(door_ceil88[i]>=opened){
                door_ceil88[i]=opened;
                door_state[i]=DOOM_DOOR_OPEN;
                door_timer[i]=(DOOM_DOOR_STAY_MASK&DOOM_DOOR_BIT(i))?0u:DOOM_DOOR_WAIT_TICKS;
            }
            break;
        case DOOM_DOOR_OPEN:
            if(DOOM_DOOR_STAY_MASK&DOOM_DOOR_BIT(i)){
                door_ceil88[i]=opened;
                break;
            }
            if(ticks>=door_timer[i]){
                door_timer[i]=0u;
                door_state[i]=DOOM_DOOR_CLOSING;
#if DOOM_ADPCM4
                if(i==audible_door){DoomSound_Play(DOOM_SFX_DOOR_CLOSE,180u);audible_door=255u;}
#endif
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
static void doom_open_doors_mask(DoomDoorMask mask) { (void)mask; }
#endif

static int8_t doom_lift_floor_ps(uint8_t lift)
{
    return (int8_t)doom_round_shift8(lift_floor88[lift]);
}

#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
static uint8_t doom_subsector_sector_id(uint16_t ss);
static uint8_t doom_bot_lift_for_sector(uint8_t sector);
static __attribute__((noinline)) void doom_lift_sound(uint8_t lift,uint8_t id)
{
#if DOOM_ADPCM4
    const uint16_t ss=player_ss[local_slot];
    if(ss<DOOM_SSECTOR_COUNT && doom_bot_lift_for_sector(doom_subsector_sector_id(ss))==lift)DoomSound_Play(id,200u);
#else
    (void)lift;(void)id;
#endif
}

static void doom_reset_lifts(void)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        const int8_t top=(int8_t)DOOM_MAP_BYTE(&doom_lifts[i].top);
        lift_floor88[i]=(int16_t)((int16_t)top<<8);
        lift_state[i]=DOOM_LIFT_IDLE;
        lift_timer[i]=0u;
    }
}

static void doom_activate_lifts(uint32_t mask)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        if(!(mask&(1UL<<i))) continue;
        if(lift_state[i]==DOOM_LIFT_IDLE){
            lift_state[i]=DOOM_LIFT_DOWN;
            lift_timer[i]=0u;
        }
    }
}

static void doom_update_lifts(void)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        const int16_t top=(int16_t)((int16_t)(int8_t)DOOM_MAP_BYTE(&doom_lifts[i].top)<<8);
        const int16_t bottom=(int16_t)((int16_t)(int8_t)DOOM_MAP_BYTE(&doom_lifts[i].bottom)<<8);
        const uint8_t cfg=DOOM_MAP_BYTE(&doom_lifts[i].flags);
        const int16_t speed=(cfg&DOOM_LIFT_CFG_FAST)?DOOM_LIFT_FAST_SPEED88:DOOM_LIFT_SPEED88;
        switch(lift_state[i]){
        case DOOM_LIFT_DOWN:
#if DOOM_ADPCM4
            if(lift_floor88[i]==top)doom_lift_sound(i,DOOM_SFX_PLATFORM_START);
#endif
            lift_floor88[i]=(int16_t)(lift_floor88[i]-speed);
            if(lift_floor88[i]<=bottom){
                lift_floor88[i]=bottom;
#if DOOM_ADPCM4
                doom_lift_sound(i,DOOM_SFX_PLATFORM_STOP);
#endif
                if(cfg&DOOM_LIFT_CFG_STAY_BOTTOM){
                    /* W1 lower-floor actions (E1M1 special 36) are one-shot:
                     * once the tagged floor reaches its destination it stays. */
                    lift_state[i]=DOOM_LIFT_STAY_BOTTOM;
                    lift_timer[i]=0u;
                }else{
                    lift_state[i]=DOOM_LIFT_WAIT_BOTTOM;
                    lift_timer[i]=DOOM_LIFT_WAIT_TICKS;
                }
            }
            break;
        case DOOM_LIFT_STAY_BOTTOM:
            lift_floor88[i]=bottom;
            break;
        case DOOM_LIFT_WAIT_BOTTOM:
            if(lift_timer[i]) --lift_timer[i];
            else{lift_state[i]=DOOM_LIFT_UP;
#if DOOM_ADPCM4
                doom_lift_sound(i,DOOM_SFX_PLATFORM_START);
#endif
            }
            break;
        case DOOM_LIFT_UP:
            lift_floor88[i]=(int16_t)(lift_floor88[i]+speed);
            if(lift_floor88[i]>=top){
                lift_floor88[i]=top;
#if DOOM_ADPCM4
                doom_lift_sound(i,DOOM_SFX_PLATFORM_STOP);
#endif
                lift_state[i]=DOOM_LIFT_IDLE;
            }
            break;
        default:
            lift_floor88[i]=top;
            break;
        }
    }
}
#else
static void doom_reset_lifts(void) { lift_floor88[0]=0; }
static void doom_update_lifts(void) {}
static void doom_activate_lifts(uint32_t mask) { (void)mask; }
#endif

#if DOOM_COMPACT_MAP
#if DOOM_EXTERNAL_SUPPORT
/* packrom layout: 512-byte UZE header + 61,440-byte padded application,
 * followed immediately by dependency bytes. Petit FatFs follows FAT chains
 * for us, so this remains correct even if the .UZE itself is fragmented.
 * The private Doom kernel shadow enables stock pf_lseek(), so large catalog
 * jumps follow FAT links instead of reading every preceding data sector. */
#define DOOM_UZE_DEPENDENCY_SECTOR 121u
#define DOOM_UZE_DEPENDENCY_OFFSET ((uint32_t)DOOM_UZE_DEPENDENCY_SECTOR * 512UL)

enum {
    DOOM_SUPPORT_OK=0u,
    DOOM_SUPPORT_ERR_FAT_INIT=1u,
    DOOM_SUPPORT_ERR_SPIRAM=2u,
    DOOM_SUPPORT_ERR_UZE_OPEN=3u,
    DOOM_SUPPORT_ERR_DEP_SEEK=4u,
    DOOM_SUPPORT_ERR_DEP_READ=5u,
    DOOM_SUPPORT_ERR_MAGIC=6u,
    DOOM_SUPPORT_ERR_SIZE=7u
};

#if !DOOM_CHAINLOAD
static uint8_t doom_pff_read_exact(void *dst,uint16_t len)
{
    UINT br=0u;
    const FRESULT fr=pf_read(dst,(UINT)len,&br);
    return (uint8_t)(fr==FR_OK && br==(UINT)len);
}
#endif

#if DOOM_MULTI_LEVEL
static uint8_t doom_level_read_metadata(uint8_t level)
{
    SpiRamReadInto(0u,DOOM_LEVEL_META_OFS,(void *)&doom_meta,(uint16_t)sizeof(doom_meta));
    if(doom_meta.magic[0]!='D' || doom_meta.magic[1]!='M' || doom_meta.magic[2]!='L' || doom_meta.magic[3]!='2' ||
       doom_meta.version!=2u || doom_meta.index!=level) return DOOM_SUPPORT_ERR_MAGIC;
    if(!doom_meta.dm_start_count || doom_meta.ssector_count>DOOM_SSECTOR_COUNT_MAX || doom_meta.node_count>DOOM_NODE_COUNT_MAX ||
       doom_meta.vertex_count>DOOM_VERTEX_COUNT_MAX || doom_meta.seg_count>DOOM_SEG_COUNT_MAX || doom_meta.sector_count>DOOM_SECTOR_COUNT_MAX ||
       doom_meta.door_count>DOOM_DOOR_STORAGE_COUNT || doom_meta.lift_count>DOOM_LIFT_STORAGE_COUNT || doom_meta.pickup_count>DOOM_PICKUP_STORAGE_COUNT ||
       doom_meta.teleport_count>DOOM_TELEPORT_COUNT_MAX)
        return DOOM_SUPPORT_ERR_SIZE;
    doom_level_ssector_count=doom_meta.ssector_count;doom_level_node_count=doom_meta.node_count;
    doom_level_actor_block_bytes=doom_meta.actor_block_bytes;
    doom_level_door_count=doom_meta.door_count;doom_level_door_trigger_count=doom_meta.door_trigger_count;
    doom_level_door_use_group_count=doom_meta.door_use_group_count;doom_level_door_walk_group_count=doom_meta.door_walk_group_count;
    doom_level_door_shoot_group_count=doom_meta.door_shoot_group_count;doom_level_lift_count=doom_meta.lift_count;
    doom_level_lift_trigger_count=doom_meta.lift_trigger_count;doom_level_pickup_count=doom_meta.pickup_count;
    doom_level_teleport_count=doom_meta.teleport_count;doom_level_switch_count=doom_meta.switch_count;
    return DOOM_SUPPORT_OK;
}

static uint8_t doom_catalog_seek(DWORD target_offset)
{
    FATFS *fs=DOOM_PFF_FS_WORK;
    SpiRamReadInto(0u,DOOM_SPI_FS_STATE_BASE,(void *)fs,(uint16_t)sizeof(*fs));
    DoomPffAttach(fs);
    if(pf_open(DOOM_SUPPORT_UZE_FILENAME)!=FR_OK) return DOOM_SUPPORT_ERR_UZE_OPEN;
    if(pf_lseek(target_offset)!=FR_OK) return DOOM_SUPPORT_ERR_DEP_SEEK;
    return DOOM_SUPPORT_OK;
}

static uint8_t doom_load_level(uint8_t level)
{
    doom_acquire_draw_buffer();
    FATFS *fs=DOOM_PFF_FS_WORK;
    uint8_t mount_try,banks;uint16_t pos=0u;
    DWORD target_offset;
    if(level>=DOOM_LEVEL_COUNT) level=0u;

    if(!doom_fs_mounted){
        FRESULT mount_res=FR_NOT_READY;
        for(mount_try=0u;mount_try<10u;++mount_try){
            mount_res=pf_mount(fs);
            if(mount_res==FR_OK) break;
            if(mount_try<9u) WaitVsync(30);
        }
        if(mount_res!=FR_OK) return DOOM_SUPPORT_ERR_FAT_INIT;
        banks=SpiRamInitGetSize();
        if(!banks) return DOOM_SUPPORT_ERR_SPIRAM;
        /* Snapshot the mounted volume before pf_open adds current-file state. */
        SpiRamWriteFrom(0u,DOOM_SPI_FS_STATE_BASE,fs,(uint16_t)sizeof(*fs));
        doom_fs_mounted=1u;
    }

    target_offset=((DWORD)DOOM_UZE_DEPENDENCY_SECTOR +
                   (DWORD)level*(DWORD)DOOM_LEVEL_SLOT_SECTORS) << 9;
    {
        const uint8_t e=doom_catalog_seek(target_offset);
        if(e!=DOOM_SUPPORT_OK) return e;
    }

    while(pos<DOOM_LEVEL_IMAGE_BYTES){
        if(!doom_pff_read_exact(sBuffer,512u)) return DOOM_SUPPORT_ERR_DEP_READ;
        SpiRamWriteFrom(0u,pos,sBuffer,512u);pos=(uint16_t)(pos+512u);
    }
    {
        const uint8_t e=doom_level_read_metadata(level);
        if(e!=DOOM_SUPPORT_OK) return e;
    }
    if(SpiRamReadU8(0u,0u)!='D' || SpiRamReadU8(0u,1u)!='W' ||
       SpiRamReadU8(0u,2u)!='S' || SpiRamReadU8(0u,3u)!='1') return DOOM_SUPPORT_ERR_MAGIC;
    doom_support_flags=SpiRamReadU8(0u,5u);
    doom_loaded_level=level;doom_support_ready=1u;
    DoomSound_LevelLoaded();
    return DOOM_SUPPORT_OK;
}

/* Load only the tiny pre-baked title animation for a newly highlighted map.
 * The proven map+music slot layout is untouched; previews live in a separate
 * table after all gameplay slots and are cached above the music slot in bank 1.
 * doom_meta doubles as the FATFS work area, so restore the resident map's
 * metadata before returning. Preview failure is deliberately non-fatal. */
static uint8_t doom_load_preview(uint8_t level)
{
    doom_acquire_draw_buffer();
    uint16_t pos=0u;uint8_t ok=0u;DWORD target_offset;
    if(level>=DOOM_LEVEL_COUNT) level=0u;
    doom_preview_level=level;doom_preview_valid=0u;
    if(!doom_fs_mounted) goto done;
    target_offset=DOOM_UZE_DEPENDENCY_OFFSET+(DWORD)DOOM_PREVIEW_TABLE_OFS+
                  (DWORD)level*(DWORD)DOOM_PREVIEW_SLOT_BYTES;
    if(doom_catalog_seek(target_offset)!=DOOM_SUPPORT_OK) goto done;
    while(pos<DOOM_PREVIEW_SLOT_BYTES){
        if(!doom_pff_read_exact(sBuffer,512u)) goto done;
        SpiRamWriteFrom(DOOM_PREVIEW_SPI_BANK,(uint16_t)(DOOM_PREVIEW_SPI_OFS+pos),sBuffer,512u);
        pos=(uint16_t)(pos+512u);
    }
    ok=1u;
done:
    if(doom_loaded_level<DOOM_LEVEL_COUNT) (void)doom_level_read_metadata(doom_loaded_level);
    doom_preview_valid=ok;
    return ok;
}

static uint8_t doom_support_init(void){return doom_load_level(0u);}
#else
static uint8_t doom_support_init(void)
{
#if DOOM_CHAINLOAD
    /* The launcher loaded support before flashing this ROM. Never probe RAM
     * or reinitialize the SD card here: music and handoff data are resident. */
    if(SpiRamReadU8(0u,0u)!='D' || SpiRamReadU8(0u,1u)!='W' ||
       SpiRamReadU8(0u,2u)!='S' || SpiRamReadU8(0u,3u)!='1') return DOOM_SUPPORT_ERR_MAGIC;
    doom_support_flags=SpiRamReadU8(0u,5u);
    doom_support_ready=1u;
    return DOOM_SUPPORT_OK;
#else
    FATFS doom_fs; /* startup-only; PFF is not used after the dependency copy */
    uint16_t pos=0u;
    uint8_t sector;
    uint8_t mount_try;
    FRESULT mount_res=FR_NOT_READY;

    if(DOOM_SUPPORT_SIZE==0u || DOOM_SUPPORT_SIZE>65535u) return DOOM_SUPPORT_ERR_SIZE;
    for(mount_try=0u;mount_try<10u;++mount_try){
        mount_res=pf_mount(&doom_fs);
        if(mount_res==FR_OK) break;
        if(mount_try<9u) WaitVsync(30);
    }
    if(mount_res!=FR_OK) return DOOM_SUPPORT_ERR_FAT_INIT;
    if(SpiRamInitGetSize()==0u) return DOOM_SUPPORT_ERR_SPIRAM;
    if(pf_open(DOOM_SUPPORT_UZE_FILENAME)!=FR_OK) return DOOM_SUPPORT_ERR_UZE_OPEN;
    for(sector=0u;sector<DOOM_UZE_DEPENDENCY_SECTOR;++sector){
        if(!doom_pff_read_exact(sBuffer,512u)) return DOOM_SUPPORT_ERR_DEP_SEEK;
    }
    while(pos<DOOM_SUPPORT_SIZE){
        uint16_t want=(uint16_t)(DOOM_SUPPORT_SIZE-pos);
        if(want>512u) want=512u;
        if(!doom_pff_read_exact(sBuffer,want)) return DOOM_SUPPORT_ERR_DEP_READ;
        SpiRamWriteFrom(0u,pos,sBuffer,want);
        pos=(uint16_t)(pos+want);
    }
    if(SpiRamReadU8(0u,0u)!='D' || SpiRamReadU8(0u,1u)!='W' || SpiRamReadU8(0u,2u)!='S' || SpiRamReadU8(0u,3u)!='1') return DOOM_SUPPORT_ERR_MAGIC;
    doom_support_flags=SpiRamReadU8(0u,5u);
#if DOOM_EXTERNAL_MAP
    if(SpiRamReadU8(0u,DOOM_EXTERNAL_MAP_OFS+0u)!='D' || SpiRamReadU8(0u,DOOM_EXTERNAL_MAP_OFS+1u)!='W' ||
       SpiRamReadU8(0u,DOOM_EXTERNAL_MAP_OFS+2u)!='M' || SpiRamReadU8(0u,DOOM_EXTERNAL_MAP_OFS+3u)!='1') return DOOM_SUPPORT_ERR_MAGIC;
#endif
    doom_support_ready=1u;
    return DOOM_SUPPORT_OK;
#endif
}
#endif

static void doom_support_fail(uint8_t code)
{
    uint8_t x;
    /* Large boxed X plus a short tally identifying the failed PFF/SPI stage. */
    ArduboyClear();
    ArduboyDrawLine(32,8,95,8,1u);ArduboyDrawLine(95,8,95,55,1u);
    ArduboyDrawLine(95,55,32,55,1u);ArduboyDrawLine(32,55,32,8,1u);
    ArduboyDrawLine(38,14,89,46,1u);ArduboyDrawLine(89,14,38,46,1u);
    x=37u;
    while(code--){
        ArduboyDrawLine(x,50,x,53,1u);
        x=(uint8_t)(x+7u);
    }
    ArduboyDisplay();
    for(;;) WaitVsync(1);
}

static uint16_t doom_support_read16(uint16_t addr)
{
    return SpiRamReadU16(0u,addr);
}
#endif

#if DOOM_EXTERNAL_MAP
static uint8_t doom_ext_map_read8(const void *p)
{
    const uint16_t rel=(uint16_t)((uintptr_t)p-(uintptr_t)DOOM_EXT_VBASE);
    return SpiRamReadU8(0u,(uint16_t)(DOOM_EXTERNAL_MAP_OFS+rel));
}
static uint16_t doom_ext_map_read16(const void *p)
{
    const uint16_t rel=(uint16_t)((uintptr_t)p-(uintptr_t)DOOM_EXT_VBASE);
    return SpiRamReadU16(0u,(uint16_t)(DOOM_EXTERNAL_MAP_OFS+rel));
}
static __attribute__((unused)) uint32_t doom_ext_map_read32(const void *p)
{
    const uint16_t rel=(uint16_t)((uintptr_t)p-(uintptr_t)DOOM_EXT_VBASE);
    const uint16_t a=(uint16_t)(DOOM_EXTERNAL_MAP_OFS+rel);
    return (uint32_t)SpiRamReadU16(0u,a) | ((uint32_t)SpiRamReadU16(0u,(uint16_t)(a+2u))<<16);
}
#endif

static int16_t doom_sign10(uint16_t v)
{
    v&=0x03ffu;
    return (v&0x0200u)?(int16_t)(v|0xfc00u):(int16_t)v;
}

#if DOOM_PICKUP_PACKED || DOOM_TELEPORT_POINT_PACKED || (DOOM_NAV_SEGREF_PACKED && DOOM_NAV_EXCEPTION_COUNT > 0)
static void doom_load_point20_full(const uint8_t *src,int16_t *x,int16_t *y)
{
    const uint32_t p=(uint32_t)DOOM_MAP_BYTE(src) |
                     ((uint32_t)DOOM_MAP_BYTE(src+1)<<8) |
                     ((uint32_t)DOOM_MAP_BYTE(src+2)<<16);
    *x=(int16_t)(DOOM_MAP_CENTER_X + doom_sign10((uint16_t)p)*DOOM_RUNTIME_PRESCALE);
    *y=(int16_t)(DOOM_MAP_CENTER_Y + doom_sign10((uint16_t)(p>>10))*DOOM_RUNTIME_PRESCALE);
}
#endif
#endif

static void doom_load_vertex(uint16_t index, int16_t *x, int16_t *y)
{
#if DOOM_EPISODE_NATIVE_HOT
    DoomVertex v;
    SpiRamReadInto(0u,(uint16_t)(DOOM_EXT_VERTICES_OFS+(index<<2)),(void *)&v,(uint16_t)sizeof(v));
    *x=v.x;*y=v.y;
#elif DOOM_COMPACT_MAP && DOOM_VERTEX_NIBBLE_PACKED
    {
        uint8_t h=DOOM_MAP_BYTE(&doom_vertex_hi[index>>1]);
        if(index&1u) h>>=4;
        *x=doom_sign10((uint16_t)DOOM_MAP_BYTE(&doom_vertices[index].xlo)|((uint16_t)(h&3u)<<8));
        *y=doom_sign10((uint16_t)DOOM_MAP_BYTE(&doom_vertices[index].ylo)|((uint16_t)((h>>2)&3u)<<8));
    }
#elif DOOM_COMPACT_MAP
  #if DOOM_EXTERNAL_MAP
    const uint16_t a=(uint16_t)(DOOM_EXTERNAL_MAP_OFS+DOOM_EXT_VERTICES_OFS+(uint16_t)(index*3u));
    uint8_t b0,b1,b2;
    SpiRamSeqReadStart(0u,a);
    b0=SpiRamSeqReadU8();b1=SpiRamSeqReadU8();b2=SpiRamSeqReadU8();
    SpiRamSeqReadEnd();
    const uint32_t p=(uint32_t)b0|((uint32_t)b1<<8)|((uint32_t)b2<<16);
  #else
    const uint32_t p=(uint32_t)DOOM_MAP_BYTE(&doom_vertices[index].b0) |
                     ((uint32_t)DOOM_MAP_BYTE(&doom_vertices[index].b1)<<8) |
                     ((uint32_t)DOOM_MAP_BYTE(&doom_vertices[index].b2)<<16);
  #endif
    *x=doom_sign10((uint16_t)p);
    *y=doom_sign10((uint16_t)(p>>10));
#else
    *x = (int16_t)DOOM_MAP_WORD(&doom_vertices[index].x);
    *y = (int16_t)DOOM_MAP_WORD(&doom_vertices[index].y);
#endif
}

static void doom_load_vertex_full(uint16_t index, int16_t *x, int16_t *y)
{
    doom_load_vertex(index,x,y);
    *x=(int16_t)(DOOM_MAP_CENTER_X + (*x)*DOOM_RUNTIME_PRESCALE);
    *y=(int16_t)(DOOM_MAP_CENTER_Y + (*y)*DOOM_RUNTIME_PRESCALE);
}

#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
static uint16_t doom_pickup_ss(uint8_t id)
{
#if DOOM_PICKUP_PACKED && DOOM_PICKUP_NIBBLE_PACKED
    return (uint16_t)DOOM_MAP_BYTE(&doom_pickups[id].sslo) |
           (uint16_t)(((DOOM_MAP_BYTE(&doom_pickup_ss_hi[id>>3])>>(id&7u))&1u)<<8);
#elif DOOM_PICKUP_PACKED
    return (uint16_t)(DOOM_MAP_WORD(&doom_pickups[id].sk)&0x01ffu);
#else
    return DOOM_MAP_WORD(&doom_pickups[id].ss);
#endif
}

static uint8_t doom_pickup_kind(uint8_t id)
{
#if DOOM_PICKUP_PACKED && DOOM_PICKUP_NIBBLE_PACKED
    uint8_t kind=(uint8_t)(DOOM_MAP_BYTE(&doom_pickups[id].b2)>>4);
#if defined(DOOM_PICKUP_KIND_EXTENDED) && DOOM_PICKUP_KIND_EXTENDED
    kind|=(uint8_t)((((DOOM_MAP_BYTE(&doom_pickup_kind_hi[id>>2]))>>((id&3u)*2u))&3u)<<4);
#endif
    return kind;
#elif DOOM_PICKUP_PACKED
    return (uint8_t)(DOOM_MAP_WORD(&doom_pickups[id].sk)>>9);
#else
    return DOOM_MAP_BYTE(&doom_pickups[id].kind);
#endif
}

static void doom_pickup_xy(uint8_t id,int16_t *x,int16_t *y)
{
#if DOOM_PICKUP_PACKED
    doom_load_point20_full(&doom_pickups[id].b0,x,y);
#else
    *x=(int16_t)DOOM_MAP_WORD(&doom_pickups[id].x);
    *y=(int16_t)DOOM_MAP_WORD(&doom_pickups[id].y);
#endif
}
#endif

#if DOOM_EPISODE_NATIVE_HOT && DOOM_SKY_SPECIAL
#error "Native-hot seg records currently require DOOM_SKY_SPECIAL=0"
#endif
typedef struct {
    uint16_t v1,v2; int8_t ff,fc,bf,bc; uint8_t flags;
#if DOOM_SKY_SPECIAL
    uint8_t render_flags;
#endif
#if DOOM_WIDE_DOORS
    uint8_t front_door,back_door;
#else
    uint8_t door_roles;
#endif
#if DOOM_EPISODE_NATIVE_HOT
    uint8_t front_lift,back_lift,native_pad;
#endif
} DoomSegRuntime;
#if DOOM_CHAINLOAD && DOOM_CHAIN_SPI_SEGS
typedef char DoomChainPackedSegSize[(sizeof(DoomSeg)==4u)?1:-1];
static DoomSeg doom_chain_seg_cache;
static uint16_t doom_chain_seg_index=0xffffu;
static const DoomSeg *doom_chain_seg_for(uint16_t index)
{
    if(index!=doom_chain_seg_index){
        SpiRamReadInto(0u,(uint16_t)(DOOM_CHAIN_SEGS_ADDR+index*4u),&doom_chain_seg_cache,4u);
        doom_chain_seg_index=index;
    }
    return &doom_chain_seg_cache;
}
#define DOOM_SEG_BYTE(index,field) (doom_chain_seg_for(index)->field)
#else
#define DOOM_SEG_BYTE(index,field) DOOM_MAP_BYTE(&doom_segs[index].field)
#endif
#if DOOM_EPISODE_NATIVE_HOT
typedef char DoomNativeSegSizeMustBe14[(sizeof(DoomSegRuntime)==14u)?1:-1];
#endif

#if DOOM_SS_PROFILED
static uint8_t __attribute__((unused)) doom_ss_profile_for(uint16_t ss)
{
#if DOOM_SS_SECTOR_PROFILED
    const uint8_t sec=DOOM_MAP_BYTE(&doom_ss_sector[ss]);
    return DOOM_MAP_BYTE(&doom_sector_profile_id[sec]);
#else
    return doom_ss_profile_for(ss);
#endif
}

static uint8_t __attribute__((unused)) doom_ss_profile_mover_for(uint8_t pi)
{
#if DOOM_SS_META_SPARSE
    return (pi<DOOM_SS_DYNAMIC_PROFILE_COUNT)?DOOM_MAP_BYTE(&doom_ss_profile_mover[pi]):0u;
#else
    return doom_ss_profile_mover_for(pi);
#endif
}

#if DOOM_WIDE_DOORS
static uint8_t __attribute__((unused)) doom_ss_profile_door_for(uint8_t pi)
{
#if DOOM_SS_META_SPARSE
    return (pi<DOOM_SS_DYNAMIC_PROFILE_COUNT)?DOOM_MAP_BYTE(&doom_ss_profile_door[pi]):0u;
#else
    return doom_ss_profile_door_for(pi);
#endif
}
#endif
#endif


static void doom_load_seg(uint16_t index,uint16_t ssid,DoomSegRuntime *s)
{
#if DOOM_EPISODE_NATIVE_HOT
    const uint16_t a=(uint16_t)(DOOM_EXT_SEGS_OFS+(uint16_t)(index*14u));
    (void)ssid;
    SpiRamReadInto(0u,a,(void *)s,(uint16_t)sizeof(*s));
#elif DOOM_FAST_SEG_HOTPATH
    const uint32_t p=(uint32_t)DOOM_SEG_BYTE(index,vb0) |
                     ((uint32_t)DOOM_SEG_BYTE(index,vb1)<<8) |
                     ((uint32_t)DOOM_SEG_BYTE(index,vb2)<<16);
    const uint8_t sti=DOOM_SEG_BYTE(index,state);
    const uint8_t fm=(uint8_t)(DOOM_MAP_BYTE(&doom_hot_ssectors[ssid].mover)&0x7fu);
    const uint8_t bm=DOOM_MAP_BYTE(&doom_hot_seg_states[sti].mover);
    const uint8_t sf=DOOM_MAP_BYTE(&doom_hot_seg_states[sti].flags);
    const uint8_t fl=(uint8_t)((fm>>4)&0x07u);
    const uint8_t bl=(uint8_t)((bm>>4)&0x07u);
    s->v1=(uint16_t)(p&0x03ffu);
    s->v2=(uint16_t)((p>>10)&0x03ffu);
    s->ff=(int8_t)DOOM_MAP_BYTE(&doom_hot_ssectors[ssid].floor);
    s->fc=(int8_t)DOOM_MAP_BYTE(&doom_hot_ssectors[ssid].ceil);
    s->bf=(int8_t)DOOM_MAP_BYTE(&doom_hot_seg_states[sti].bf);
    s->bc=(int8_t)DOOM_MAP_BYTE(&doom_hot_seg_states[sti].bc);
    s->flags=(uint8_t)(sf&0x0fu);
#if DOOM_DERIVE_NOVT
    if(s->v1>=DOOM_LINE_VERTEX_COUNT) s->flags|=DOOM_SEG_NOVT1;
    if(s->v2>=DOOM_LINE_VERTEX_COUNT) s->flags|=DOOM_SEG_NOVT2;
#endif
#if DOOM_SKY_SPECIAL
    s->render_flags=(uint8_t)((sf>>4) | ((p&0x00100000UL)?DOOM_RF_LOWER_SKY:0u));
#endif
#if DOOM_WIDE_DOORS
    s->front_door=DOOM_MAP_BYTE(&doom_hot_ssectors[ssid].door);
    s->back_door=DOOM_MAP_BYTE(&doom_hot_seg_states[sti].door);
#else
    s->door_roles=(uint8_t)((fm&0x0fu)|((bm&0x0fu)<<4));
#endif
    if(fl) s->flags|=(uint8_t)(fl<<4);
    else if(bl) s->flags|=(uint8_t)(0x80u|(bl<<4));
#elif DOOM_COMPACT_MAP
  #if DOOM_EXTERNAL_MAP
    const uint16_t sega=(uint16_t)(DOOM_EXTERNAL_MAP_OFS+DOOM_EXT_SEGS_OFS+(uint16_t)(index*4u));
    uint8_t sb0,sb1,sb2,seg_state_raw;
    SpiRamSeqReadStart(0u,sega);
    sb0=SpiRamSeqReadU8();sb1=SpiRamSeqReadU8();sb2=SpiRamSeqReadU8();seg_state_raw=SpiRamSeqReadU8();
    SpiRamSeqReadEnd();
    const uint32_t p=(uint32_t)sb0|((uint32_t)sb1<<8)|((uint32_t)sb2<<16);
  #else
    const uint32_t p=(uint32_t)DOOM_SEG_BYTE(index,vb0) |
                     ((uint32_t)DOOM_SEG_BYTE(index,vb1)<<8) |
                     ((uint32_t)DOOM_SEG_BYTE(index,vb2)<<16);
#if DOOM_SEG_STATE_PROFILED
    const uint8_t seg_state_raw=DOOM_SEG_BYTE(index,state);
#endif
  #endif
#if DOOM_SEG_STATE_PROFILED
  #if DOOM_SEG_STATE_NIBBLE_PACKED
   #if DOOM_SEG_STATE_HI3_PACKED
    const uint16_t sb=(uint16_t)(index*3u);
    const uint16_t sbyte=(uint16_t)(sb>>3);
    const uint8_t soff=(uint8_t)(sb&7u);
    uint8_t sh=(uint8_t)(DOOM_MAP_BYTE(&doom_seg_state_hi[sbyte])>>soff);
    if(soff>5u) sh|=(uint8_t)(DOOM_MAP_BYTE(&doom_seg_state_hi[sbyte+1u])<<(8u-soff));
    const uint8_t sti=(uint8_t)((p>>20)|((uint8_t)(sh&7u)<<4));
   #else
    uint8_t sh=DOOM_MAP_BYTE(&doom_seg_state_hi[index>>1]);
    if(index&1u) sh>>=4;
    const uint8_t sti=(uint8_t)((p>>20)|((uint8_t)(sh&0x0fu)<<4));
   #endif
    const uint8_t spi_raw=DOOM_MAP_BYTE(&doom_seg_states[sti].profile);
    const uint8_t pi=(uint8_t)(spi_raw&0x7fu);
  #else
    const uint8_t sti=seg_state_raw;
    const uint8_t pi=DOOM_MAP_BYTE(&doom_seg_states[sti].profile);
  #endif
    const uint8_t sf=DOOM_MAP_BYTE(&doom_seg_states[sti].flags);
#else
    const uint8_t pi=DOOM_MAP_BYTE(&doom_segs[index].profile);
    const uint8_t sf=DOOM_MAP_BYTE(&doom_segs[index].flags);
#endif
#if DOOM_SS_PROFILED
    const uint8_t spi=doom_ss_profile_for(ssid);
    const uint8_t fm=(uint8_t)(doom_ss_profile_mover_for(spi)&0x7fu);
#else
    const uint8_t fm=(uint8_t)(DOOM_MAP_BYTE(&doom_ss_mover_hurt[ssid])&0x7fu);
#endif
#if DOOM_SEG_PROFILE_SHARED
    const uint8_t bm=(uint8_t)(doom_ss_profile_mover_for(pi)&0x7fu);
#else
    const uint8_t bm=DOOM_MAP_BYTE(&doom_seg_profiles[pi].mover);
#endif
    const uint8_t fl=(uint8_t)((fm>>4)&0x07u);
    const uint8_t bl=(uint8_t)((bm>>4)&0x07u);
    s->v1=(uint16_t)(p&0x03ffu);
    s->v2=(uint16_t)((p>>10)&0x03ffu);
#if DOOM_SS_PROFILED
    s->ff=(int8_t)DOOM_MAP_BYTE(&doom_ss_profiles[spi].floor);
    s->fc=(int8_t)DOOM_MAP_BYTE(&doom_ss_profiles[spi].ceil);
#else
    s->ff=(int8_t)DOOM_MAP_BYTE(&doom_ss_floor[ssid]);
    s->fc=(int8_t)DOOM_MAP_BYTE(&doom_ss_ceil[ssid]);
#endif
#if DOOM_SEG_PROFILE_SHARED
    s->bf=(int8_t)DOOM_MAP_BYTE(&doom_ss_profiles[pi].floor);
    s->bc=(int8_t)DOOM_MAP_BYTE(&doom_ss_profiles[pi].ceil);
#else
    s->bf=(int8_t)DOOM_MAP_BYTE(&doom_seg_profiles[pi].floor);
    s->bc=(int8_t)DOOM_MAP_BYTE(&doom_seg_profiles[pi].ceil);
#endif
    s->flags=(uint8_t)(sf&0x0fu);
#if DOOM_DERIVE_NOVT
    if(s->v1>=DOOM_LINE_VERTEX_COUNT) s->flags|=DOOM_SEG_NOVT1;
    if(s->v2>=DOOM_LINE_VERTEX_COUNT) s->flags|=DOOM_SEG_NOVT2;
#endif
#if DOOM_SEG_STATE_PROFILED && DOOM_SEG_STATE_NIBBLE_PACKED
#if DOOM_SKY_SPECIAL
    s->render_flags=(uint8_t)((sf>>4) | ((spi_raw&0x80u)?DOOM_RF_LOWER_SKY:0u));
#endif
#else
#if DOOM_SKY_SPECIAL
    s->render_flags=(uint8_t)((sf>>4) | ((p&0x00100000UL)?DOOM_RF_LOWER_SKY:0u));
#endif
#endif
#if DOOM_WIDE_DOORS
  #if DOOM_SS_PROFILED
    s->front_door=doom_ss_profile_door_for(spi);
  #else
    s->front_door=DOOM_MAP_BYTE(&doom_ss_door[ssid]);
  #endif
  #if DOOM_SEG_PROFILE_SHARED
    s->back_door=doom_ss_profile_door_for(pi);
  #else
    s->back_door=DOOM_MAP_BYTE(&doom_seg_profile_door[pi]);
  #endif
#else
    s->door_roles=(uint8_t)((fm&0x0fu)|((bm&0x0fu)<<4));
#endif
    if(fl) s->flags|=(uint8_t)(fl<<4);
    else if(bl) s->flags|=(uint8_t)(0x80u|(bl<<4));
#else
    (void)ssid;
    s->v1 = DOOM_MAP_WORD(&doom_segs[index].v1);
    s->v2 = DOOM_MAP_WORD(&doom_segs[index].v2);
    s->ff = (int8_t)DOOM_MAP_BYTE(&doom_segs[index].ff);
    s->fc = (int8_t)DOOM_MAP_BYTE(&doom_segs[index].fc);
    s->bf = (int8_t)DOOM_MAP_BYTE(&doom_segs[index].bf);
    s->bc = (int8_t)DOOM_MAP_BYTE(&doom_segs[index].bc);
    s->flags = DOOM_MAP_BYTE(&doom_segs[index].flags);
#if DOOM_SKY_SPECIAL
    s->render_flags=0u;
#endif
#if DOOM_WIDE_DOORS
    s->front_door=0u;s->back_door=0u;
#else
    s->door_roles = DOOM_MAP_BYTE(&doom_segs[index].door_roles);
#endif
#endif
}

static void doom_load_seg_vertices(uint16_t index,uint16_t *v1,uint16_t *v2)
{
#if DOOM_EPISODE_NATIVE_HOT
    uint16_t vv[2];
    SpiRamReadInto(0u,(uint16_t)(DOOM_EXT_SEGS_OFS+(uint16_t)(index*14u)),(void *)vv,4u);
    *v1=vv[0];*v2=vv[1];
#elif DOOM_COMPACT_MAP
  #if DOOM_EXTERNAL_MAP
    const uint16_t a=(uint16_t)(DOOM_EXTERNAL_MAP_OFS+DOOM_EXT_SEGS_OFS+(uint16_t)(index*4u));
    uint8_t b0,b1,b2;
    SpiRamSeqReadStart(0u,a);
    b0=SpiRamSeqReadU8();b1=SpiRamSeqReadU8();b2=SpiRamSeqReadU8();
    SpiRamSeqReadEnd();
    const uint32_t p=(uint32_t)b0|((uint32_t)b1<<8)|((uint32_t)b2<<16);
  #else
    const uint32_t p=(uint32_t)DOOM_SEG_BYTE(index,vb0) |
                     ((uint32_t)DOOM_SEG_BYTE(index,vb1)<<8) |
                     ((uint32_t)DOOM_SEG_BYTE(index,vb2)<<16);
  #endif
    *v1=(uint16_t)(p&0x03ffu);
    *v2=(uint16_t)((p>>10)&0x03ffu);
#else
    *v1=DOOM_MAP_WORD(&doom_segs[index].v1);
    *v2=DOOM_MAP_WORD(&doom_segs[index].v2);
#endif
}

#if DOOM_TRIGGER_SEGREF_PACKED
static void doom_load_trigger_vertices(uint16_t ref,uint16_t *v1,uint16_t *v2)
{
    if(ref&0x0800u){
        const uint16_t ei=(uint16_t)(ref&0x07ffu);
        const uint32_t p=(uint32_t)DOOM_MAP_BYTE(&doom_trigger_line_exceptions[ei].b0) |
                         ((uint32_t)DOOM_MAP_BYTE(&doom_trigger_line_exceptions[ei].b1)<<8) |
                         ((uint32_t)DOOM_MAP_BYTE(&doom_trigger_line_exceptions[ei].b2)<<16);
        *v1=(uint16_t)(p&0x03ffu);*v2=(uint16_t)((p>>10)&0x03ffu);
    }else{
        doom_load_seg_vertices((uint16_t)(ref&0x07ffu),v1,v2);
        if(ref&0x1000u){const uint16_t t=*v1;*v1=*v2;*v2=t;}
    }
}
#define DOOM_LOAD_TRIGGER_VERTICES(row,pv1,pv2) \
    doom_load_trigger_vertices(DOOM_MAP_WORD(&(row).ref),(pv1),(pv2))
#else
#define DOOM_LOAD_TRIGGER_VERTICES(row,pv1,pv2) do{ \
    *(pv1)=DOOM_MAP_WORD(&(row).v1); *(pv2)=DOOM_MAP_WORD(&(row).v2); \
}while(0)
#endif

static void doom_apply_dynamic_seg(DoomSegRuntime *s)
{
#if DOOM_WIDE_DOORS
    const uint8_t fd=s->front_door;
    const uint8_t bd=s->back_door;
#else
    const uint8_t fd=(uint8_t)(s->door_roles & 0x0fu);
    const uint8_t bd=(uint8_t)(s->door_roles >> 4);
#endif
    if(fd) s->fc=doom_door_ceil_ps((uint8_t)(fd-1u));
    if(bd) s->bc=doom_door_ceil_ps((uint8_t)(bd-1u));
#if DOOM_EPISODE_NATIVE_HOT
    if(s->front_lift) s->ff=doom_lift_floor_ps((uint8_t)(s->front_lift-1u));
    if(s->back_lift) s->bf=doom_lift_floor_ps((uint8_t)(s->back_lift-1u));
#else
    {
        const uint8_t lr=(uint8_t)((s->flags&DOOM_SEG_LIFT_ID_MASK)>>4);
        if(lr){
            const int8_t floor=doom_lift_floor_ps((uint8_t)(lr-1u));
            if(s->flags&DOOM_SEG_LIFT_BACK) s->bf=floor;
            else s->ff=floor;
        }
    }
#endif
}

static uint8_t doom_seg_blocking(const DoomSegRuntime *s)
{
    uint8_t solid=(uint8_t)(s->flags & DOOM_SEG_SOLID);
    if((s->flags & DOOM_SEG_TWOSIDED) &&
#if DOOM_WIDE_DOORS
       (s->front_door || s->back_door
#if DOOM_EPISODE_NATIVE_HOT
        || s->front_lift || s->back_lift
#else
        || (s->flags&DOOM_SEG_LIFT_ID_MASK)
#endif
       ))
#else
       (s->door_roles || (s->flags&DOOM_SEG_LIFT_ID_MASK)))
#endif
        solid=(uint8_t)(s->bc <= s->ff || s->bf >= s->fc);
    return solid!=0u;
}

static uint8_t doom_seg_actor_blocked(uint16_t seg)
{
#if DOOM_MULTI_LEVEL || DOOM_ACTOR_BLOCK_BYTES > 0
    return (uint8_t)(DOOM_MAP_BYTE(&doom_actor_block_bits[seg>>3]) & (uint8_t)(1u<<(seg&7u)));
#else
    (void)seg;return 0u;
#endif
}

/* Movement collision is vertical-aware. Most two-sided lines use their actual
 * floor/ceiling aperture, but original ML_BLOCKING lines are actor-only walls:
 * players/bots cannot cross them even though shots and LOS can use the visible
 * opening. doom_seg_actor_blocked() is checked by the caller before this test. */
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
        if(p->z88<((int16_t)high_floor*256)){
            if(p->on_ground && rise<=DOOM_MAX_STEP_PS)
                fit_z88=(int16_t)((int16_t)high_floor*256);
            else
                return 1u;
        }
    }
    if((int32_t)fit_z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) >
       ((int16_t)low_ceil*256)) return 1u;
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
#if DOOM_CHAINLOAD && DOOM_CHAIN_SPI_NODES
    SpiRamReadInto(0u,(uint16_t)(DOOM_CHAIN_NODES_ADDR+index*12u),n,sizeof(*n));
#elif DOOM_EPISODE_NATIVE_HOT
    SpiRamReadInto(0u,(uint16_t)(DOOM_EXT_NODES_OFS+(uint16_t)(index*12u)),(void *)n,(uint16_t)sizeof(*n));
#elif DOOM_FLASH_BSP_HOT


    const DoomFlashBspNode *h=&doom_flash_bsp_nodes[index];
    const uint32_t p=(uint32_t)pgm_read_byte(&h->cb0) |
                     ((uint32_t)pgm_read_byte(&h->cb1)<<8) |
                     ((uint32_t)pgm_read_byte(&h->cb2)<<16);
    n->x=(int16_t)pgm_read_word(&h->x);
    n->y=(int16_t)pgm_read_word(&h->y);
    n->dx=(int8_t)pgm_read_byte(&h->dx);
    n->dy=(int8_t)pgm_read_byte(&h->dy);
    n->child0=doom_unpack_child10((uint16_t)(p&0x03ffu));
    n->child1=doom_unpack_child10((uint16_t)((p>>10)&0x03ffu));
#elif DOOM_COMPACT_MAP && DOOM_NODE_VREF_PACKED
  #if DOOM_EXTERNAL_MAP
    const uint16_t na=(uint16_t)(DOOM_EXTERNAL_MAP_OFS+DOOM_EXT_NODES_OFS+(uint16_t)(index*5u));
    uint8_t nb0,nb1,nb2,nb3,node_dir_raw;
    SpiRamSeqReadStart(0u,na);
    nb0=SpiRamSeqReadU8();nb1=SpiRamSeqReadU8();nb2=SpiRamSeqReadU8();nb3=SpiRamSeqReadU8();node_dir_raw=SpiRamSeqReadU8();
    SpiRamSeqReadEnd();
    const uint32_t p=(uint32_t)nb0|((uint32_t)nb1<<8)|((uint32_t)nb2<<16)|((uint32_t)nb3<<24);
  #else
    const uint32_t p=(uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].rb0) |
                     ((uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].rb1)<<8) |
                     ((uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].rb2)<<16) |
                     ((uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].rb3)<<24);
    const uint8_t node_dir_raw=DOOM_MAP_BYTE(&doom_nodes[index].dir);
  #endif
    const uint16_t origin=(uint16_t)(p&0x03ffu);
    if(origin<DOOM_VERTEX_COUNT){
        doom_load_vertex_full(origin,&n->x,&n->y);
    }else{
        const uint16_t ei=(uint16_t)(origin-DOOM_VERTEX_COUNT);
        n->x=(int16_t)DOOM_MAP_WORD(&doom_node_origin_exceptions[ei].x);
        n->y=(int16_t)DOOM_MAP_WORD(&doom_node_origin_exceptions[ei].y);
    }
  #if DOOM_NODE_DIR_PROFILED
    {
    #if DOOM_NODE_DIR_NIBBLE_PACKED
        uint8_t dh=DOOM_MAP_BYTE(&doom_node_dir_hi[index>>1]);
        if(index&1u) dh>>=4;
        const uint8_t di=(uint8_t)(((p>>30)&0x03u)|((uint8_t)(dh&0x0fu)<<2));
    #else
        const uint8_t di=node_dir_raw;
    #endif
    #if DOOM_NODE_DIR_SPARSE_WIDE
        {
            const int8_t dx8=(int8_t)DOOM_MAP_BYTE(&doom_node_dirs[di].dx);
            const int8_t dy8=(int8_t)DOOM_MAP_BYTE(&doom_node_dirs[di].dy);
            if(dx8==DOOM_NODE_DIR_WIDE_SENTINEL){
                const uint8_t wi=(uint8_t)dy8;
                n->dx=(int16_t)DOOM_MAP_WORD(&doom_node_dir_wide[wi].dx);
                n->dy=(int16_t)DOOM_MAP_WORD(&doom_node_dir_wide[wi].dy);
            }else{ n->dx=dx8;n->dy=dy8; }
        }
    #elif DOOM_NODE_DIR8
        n->dx=(int8_t)DOOM_MAP_BYTE(&doom_node_dirs[di].dx);
        n->dy=(int8_t)DOOM_MAP_BYTE(&doom_node_dirs[di].dy);
    #else
        n->dx=(int16_t)DOOM_MAP_WORD(&doom_node_dirs[di].dx);
        n->dy=(int16_t)DOOM_MAP_WORD(&doom_node_dirs[di].dy);
    #endif
    }
  #elif DOOM_NODE_DIR8
    n->dx=(int8_t)DOOM_MAP_BYTE(&doom_nodes[index].dx);
    n->dy=(int8_t)DOOM_MAP_BYTE(&doom_nodes[index].dy);
  #else
    n->dx=(int16_t)DOOM_MAP_WORD(&doom_nodes[index].dx);
    n->dy=(int16_t)DOOM_MAP_WORD(&doom_nodes[index].dy);
  #endif
    n->child0=doom_unpack_child10((uint16_t)((p>>10)&0x03ffu));
    n->child1=doom_unpack_child10((uint16_t)((p>>20)&0x03ffu));
#else
    n->x = (int16_t)DOOM_MAP_WORD(&doom_nodes[index].x);
    n->y = (int16_t)DOOM_MAP_WORD(&doom_nodes[index].y);
  #if DOOM_COMPACT_MAP
    #if DOOM_NODE_DIR8
    n->dx = (int8_t)DOOM_MAP_BYTE(&doom_nodes[index].dx);
    n->dy = (int8_t)DOOM_MAP_BYTE(&doom_nodes[index].dy);
    #else
    n->dx = (int16_t)DOOM_MAP_WORD(&doom_nodes[index].dx);
    n->dy = (int16_t)DOOM_MAP_WORD(&doom_nodes[index].dy);
    #endif
    {
        const uint32_t p=(uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].cb0) |
                         ((uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].cb1)<<8) |
                         ((uint32_t)DOOM_MAP_BYTE(&doom_nodes[index].cb2)<<16);
        n->child0=doom_unpack_child10((uint16_t)(p&0x03ffu));
        n->child1=doom_unpack_child10((uint16_t)((p>>10)&0x03ffu));
    }
  #else
    n->dx = (int16_t)DOOM_MAP_WORD(&doom_nodes[index].dx);
    n->dy = (int16_t)DOOM_MAP_WORD(&doom_nodes[index].dy);
    n->child0 = DOOM_MAP_WORD(&doom_nodes[index].child0);
    n->child1 = DOOM_MAP_WORD(&doom_nodes[index].child1);
  #endif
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

static uint16_t doom_find_subsector_xy(int16_t px,int16_t py)
{
    uint16_t nid = DOOM_BSP_ROOT;
    while((nid & DOOM_NF_SUBSECTOR) == 0u){
        DoomNodeRuntime n;
        doom_load_node(nid, &n);
        nid = doom_point_side(px, py, &n) ? n.child1 : n.child0;
    }
    return (uint16_t)(nid & 0x7fffu);
}

static void doom_load_subsector(uint16_t ss,uint8_t *count,uint16_t *first)
{
#if DOOM_COMPACT_MAP && DOOM_SSECTOR_COUNT_PACKED
    const uint16_t mask=(uint16_t)((1u<<DOOM_SSECTOR_CHECKPOINT_SHIFT)-1u);
    const uint16_t base=(uint16_t)(ss&~mask);
    uint16_t f=DOOM_MAP_WORD(&doom_ssector_first[ss>>DOOM_SSECTOR_CHECKPOINT_SHIFT]);
    uint16_t i=base;
    while(i<ss){
        uint8_t c=DOOM_MAP_BYTE(&doom_ssector_counts[i>>1]);
        if(i&1u) c>>=4;
        f=(uint16_t)(f+(c&0x0fu));
        ++i;
    }
    {
        uint8_t c=DOOM_MAP_BYTE(&doom_ssector_counts[ss>>1]);
        if(ss&1u) c>>=4;
        *count=(uint8_t)(c&0x0fu);
    }
    *first=f;
#elif DOOM_COMPACT_MAP
    const uint16_t p=DOOM_MAP_WORD(&doom_ssectors[ss]);
    *first=(uint16_t)(p&0x07ffu);
    *count=(uint8_t)(p>>11);
#else
    *count=DOOM_MAP_BYTE(&doom_ssectors[ss].count);
    *first=DOOM_MAP_WORD(&doom_ssectors[ss].first);
#endif
}

static int8_t doom_subsector_floor(uint16_t ss)
{
#if DOOM_FAST_SEG_HOTPATH
    const uint8_t m=DOOM_MAP_BYTE(&doom_hot_ssectors[ss].mover);
    const uint8_t l=(uint8_t)((m>>4)&0x07u);
    if(l) return doom_lift_floor_ps((uint8_t)(l-1u));
    return (int8_t)DOOM_MAP_BYTE(&doom_hot_ssectors[ss].floor);
#else
  #if DOOM_SS_PROFILED
    const uint8_t pi=doom_ss_profile_for(ss);
    const uint8_t m=doom_ss_profile_mover_for(pi);
  #else
    const uint8_t m=DOOM_MAP_BYTE(&doom_ss_mover_hurt[ss]);
  #endif
  #if DOOM_EPISODE_NATIVE_HOT
    const uint8_t l=(uint8_t)(m&0x7fu);
  #else
    const uint8_t l=(uint8_t)((m>>4)&0x07u);
  #endif
    if(l) return doom_lift_floor_ps((uint8_t)(l-1u));
  #if DOOM_SS_PROFILED
    return (int8_t)DOOM_MAP_BYTE(&doom_ss_profiles[pi].floor);
  #else
    return (int8_t)DOOM_MAP_BYTE(&doom_ss_floor[ss]);
  #endif
#endif
}

static int8_t doom_subsector_ceil(uint16_t ss)
{
#if DOOM_FAST_SEG_HOTPATH
  #if DOOM_WIDE_DOORS
    const uint8_t d=DOOM_MAP_BYTE(&doom_hot_ssectors[ss].door);
  #else
    const uint8_t d=(uint8_t)(DOOM_MAP_BYTE(&doom_hot_ssectors[ss].mover)&0x0fu);
  #endif
    if(d) return doom_door_ceil_ps((uint8_t)(d-1u));
    return (int8_t)DOOM_MAP_BYTE(&doom_hot_ssectors[ss].ceil);
#else
  #if DOOM_SS_PROFILED
    const uint8_t pi=doom_ss_profile_for(ss);
    #if DOOM_WIDE_DOORS
    const uint8_t d=doom_ss_profile_door_for(pi);
    #else
    const uint8_t d=(uint8_t)(doom_ss_profile_mover_for(pi)&0x0fu);
    #endif
  #else
    #if DOOM_WIDE_DOORS
    const uint8_t d=DOOM_MAP_BYTE(&doom_ss_door[ss]);
    #else
    const uint8_t d=(uint8_t)(DOOM_MAP_BYTE(&doom_ss_mover_hurt[ss])&0x0fu);
    #endif
  #endif
    if(d) return doom_door_ceil_ps((uint8_t)(d-1u));
  #if DOOM_SS_PROFILED
    return (int8_t)DOOM_MAP_BYTE(&doom_ss_profiles[pi].ceil);
  #else
    return (int8_t)DOOM_MAP_BYTE(&doom_ss_ceil[ss]);
  #endif
#endif
}

static uint8_t doom_subsector_hurt(uint16_t ss)
{
#if DOOM_FAST_SEG_HOTPATH
    return (uint8_t)(DOOM_MAP_BYTE(&doom_hot_ssectors[ss].mover)>>7);
#elif DOOM_SS_PROFILED
    const uint8_t pi=doom_ss_profile_for(ss);
    return (uint8_t)(doom_ss_profile_mover_for(pi)>>7);
#else
    return (uint8_t)(DOOM_MAP_BYTE(&doom_ss_mover_hurt[ss])>>7);
#endif
}

static uint8_t doom_subsector_sector_id(uint16_t ss)
{
#if DOOM_SS_SECTOR_PROFILED
    return DOOM_MAP_BYTE(&doom_ss_sector[ss]);
#elif DOOM_SS_PROFILED
    const uint8_t pi=doom_ss_profile_for(ss);
    return DOOM_MAP_BYTE(&doom_ss_profiles[pi].sector);
#else
    return DOOM_MAP_BYTE(&doom_ss_sector[ss]);
#endif
}

#if DOOM_BSP_PVS_PRUNE
static void doom_bsp_pvs_read_row(uint16_t source_ss,uint8_t *row)
{
    uint16_t addr;
    if(source_ss>=DOOM_SSECTOR_COUNT) source_ss=0u;
    addr=(uint16_t)(DOOM_BSP_PVS_OFS+(uint16_t)(source_ss*DOOM_BSP_PVS_ROW_BYTES));
    SpiRamSeqReadStart(0u,addr);
    for(uint8_t i=0u;i<DOOM_BSP_PVS_ROW_BYTES;++i) row[i]=SpiRamSeqReadU8();
    SpiRamSeqReadEnd();
}

static inline uint8_t doom_bsp_pvs_child_mask_row(const uint8_t *row,uint16_t node)
{
    const uint8_t b=row[node>>2];
    return (uint8_t)((b>>((node&3u)<<1))&3u);
}

#if !DOOM_RAM_RENDER_ORDER
static void doom_bsp_pvs_prepare(uint16_t source_ss)
{
    if(source_ss==doom_bsp_pvs_source_ss) return;
    doom_bsp_pvs_read_row(source_ss,doom_bsp_pvs_row);
    doom_bsp_pvs_source_ss=source_ss;
}
static inline uint8_t doom_bsp_pvs_child_mask(uint16_t node)
{
    return doom_bsp_pvs_child_mask_row(doom_bsp_pvs_row,node);
}
#endif
#endif

#if DOOM_RAM_RENDER_ORDER
static uint8_t doom_ram_watch_side_get(uint8_t wi)
{
    return (uint8_t)((doom_ram_order_watch_sides[wi>>3]>>(wi&7u))&1u);
}
static void doom_ram_watch_side_set(uint8_t wi,uint8_t side)
{
    const uint8_t mask=(uint8_t)(1u<<(wi&7u));
    uint8_t *p=&doom_ram_order_watch_sides[wi>>3];
    if(side) *p|=mask; else *p&=(uint8_t)~mask;
}
static uint8_t doom_ram_node_crosses_bbox(const DoomNodeRuntime *n,
                                           int16_t minx,int16_t miny,
                                           int16_t maxx,int16_t maxy)
{
    const uint8_t s=doom_point_side(minx,miny,n);
    if(doom_point_side(maxx,miny,n)!=s) return 1u;
    if(doom_point_side(minx,maxy,n)!=s) return 1u;
    if(doom_point_side(maxx,maxy,n)!=s) return 1u;
    return 0u;
}

/* Build a PVS-pruned, exact front-to-back leaf list once, then render from the
 * 144-byte SRAM list on steady frames. Only branch nodes whose partition can
 * actually flip inside the guard square are watched. The PVS row and traversal
 * stack are temporary rebuild stack data rather than permanent SRAM. */
static uint8_t doom_ram_render_order_build(uint8_t source_ss,int16_t px,int16_t py)
{
    uint8_t pvs_row[DOOM_BSP_PVS_ROW_BYTES];
    uint16_t stack[DOOM_BSP_STACK];
    uint8_t sp=0u,count=0u,watch=0u;
    uint16_t nid=DOOM_BSP_ROOT;
    const int16_t minx=(int16_t)(px-DOOM_RAM_ORDER_GUARD_WAD);
    const int16_t maxx=(int16_t)(px+DOOM_RAM_ORDER_GUARD_WAD);
    const int16_t miny=(int16_t)(py-DOOM_RAM_ORDER_GUARD_WAD);
    const int16_t maxy=(int16_t)(py+DOOM_RAM_ORDER_GUARD_WAD);

    doom_bsp_pvs_read_row(source_ss,pvs_row);
    for(uint8_t i=0u;i<DOOM_RAM_ORDER_WATCH_SIDE_BYTES;++i) doom_ram_order_watch_sides[i]=0u;

    for(;;){
        DoomSound_Pump();
        if(nid & DOOM_NF_SUBSECTOR){
            if(count>=DOOM_RAM_RENDER_ORDER_MAX) goto bypass;
            doom_ram_render_order[count++]=(uint8_t)(nid&0x7fffu);
            if(sp==0u) break;
            nid=stack[--sp];
            continue;
        }
        {
            DoomNodeRuntime n;
            const uint8_t child_mask=doom_bsp_pvs_child_mask_row(pvs_row,nid);
            uint8_t side;
            if(child_mask==0u){
                if(sp==0u) break;
                nid=stack[--sp];
                continue;
            }
            doom_load_node(nid,&n);
            if(child_mask==1u){nid=n.child0;continue;}
            if(child_mask==2u){nid=n.child1;continue;}

            side=doom_point_side(px,py,&n);
            if(doom_ram_node_crosses_bbox(&n,minx,miny,maxx,maxy)){
                if(watch>=DOOM_RAM_ORDER_WATCH_MAX) goto bypass;
                doom_ram_order_watch_nodes[watch]=(uint8_t)nid;
                doom_ram_watch_side_set(watch,side);
                ++watch;
            }
            if(sp>=DOOM_BSP_STACK) goto bypass;
            stack[sp++]=side?n.child0:n.child1; /* far */
            nid=side?n.child1:n.child0;         /* near */
        }
    }

    doom_ram_render_count=count;
    doom_ram_order_watch_count=watch;
    doom_ram_order_source_ss=source_ss;
    doom_ram_order_center_x=px;doom_ram_order_center_y=py;
    doom_ram_order_last_x=px;doom_ram_order_last_y=py;
    doom_ram_order_state=1u;
    return 1u;

bypass:
    doom_ram_render_count=0u;
    doom_ram_order_watch_count=0u;
    doom_ram_order_source_ss=source_ss;
    doom_ram_order_state=2u;
    return 0u;
}

static uint8_t doom_ram_order_outside_guard(int16_t px,int16_t py)
{
    return (uint8_t)(px<(int16_t)(doom_ram_order_center_x-DOOM_RAM_ORDER_GUARD_WAD) ||
                     px>(int16_t)(doom_ram_order_center_x+DOOM_RAM_ORDER_GUARD_WAD) ||
                     py<(int16_t)(doom_ram_order_center_y-DOOM_RAM_ORDER_GUARD_WAD) ||
                     py>(int16_t)(doom_ram_order_center_y+DOOM_RAM_ORDER_GUARD_WAD));
}

static uint8_t doom_ram_order_watch_changed(int16_t px,int16_t py)
{
    if(px==doom_ram_order_last_x && py==doom_ram_order_last_y) return 0u;
    doom_ram_order_last_x=px;doom_ram_order_last_y=py;
    for(uint8_t wi=0u;wi<doom_ram_order_watch_count;++wi){
        DoomNodeRuntime n;
        doom_load_node(doom_ram_order_watch_nodes[wi],&n);
        if(doom_point_side(px,py,&n)!=doom_ram_watch_side_get(wi)) return 1u;
    }
    return 0u;
}
#endif

#if DOOM_SECTOR_PVS_CULL


static uint8_t doom_pvs_allows_subsector(uint8_t source_sector,uint16_t ss)
{
    const uint8_t target_sector=doom_subsector_sector_id(ss);
    const uint16_t row=(uint16_t)source_sector*DOOM_SECTOR_PVS_ROW_BYTES;
    return (uint8_t)((pgm_read_byte(&doom_sector_pvs[row+(target_sector>>3)]) >>
                      (target_sector&7u)) & 1u);
}
#endif

#if DOOM_SUBSECTOR_PVS_CULL


static uint8_t doom_subsector_pvs_allows(uint16_t source_ss,uint16_t target_ss)
{
    const uint16_t row=(uint16_t)(source_ss*DOOM_SUBSECTOR_PVS_ROW_BYTES);
    return (uint8_t)((pgm_read_byte(&doom_subsector_pvs[row+(target_ss>>3)]) >>
                      (target_ss&7u)) & 1u);
}
#endif

#if DOOM_EXTERNAL_SUPPORT
static uint8_t doom_support_rejects_subsectors(uint16_t a,uint16_t b)
{
    const uint8_t sa=doom_subsector_sector_id(a),sb=doom_subsector_sector_id(b);
    const uint16_t bit=(uint16_t)((uint16_t)sa*DOOM_SECTOR_COUNT+sb);
    if(!DOOM_SUPPORT_REJECT_BYTES) return 0u;
    return (uint8_t)((SpiRamReadU8(0u,(uint16_t)(DOOM_SUPPORT_REJECT_OFS+(bit>>3)))>>(bit&7u))&1u);
}
#else
#define doom_support_rejects_subsectors(a,b) 0u
#endif

static int8_t doom_player_z_ps(const DoomPlayer *p)
{
    return (int8_t)doom_round_shift8(p->z88);
}


#if DOOM_DIRECT_SINE256


static const int8_t doom_fast_sin256_q1[256] PROGMEM = {
    0, 3, 6, 10, 12, 16, 19, 22, 25, 28, 31, 34, 37, 40, 43, 46,
    49, 52, 54, 58, 60, 63, 66, 68, 71, 74, 76, 78, 81, 84, 86, 88,
    90, 92, 95, 97, 99, 101, 103, 104, 106, 108, 110, 112, 113, 114, 116, 117,
    118, 120, 120, 122, 122, 124, 124, 125, 126, 126, 126, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 126, 126, 126, 125, 124, 124, 122, 122, 120, 120,
    118, 117, 116, 114, 113, 112, 110, 108, 106, 104, 103, 101, 99, 97, 95, 92,
    90, 88, 86, 84, 81, 78, 76, 74, 71, 68, 66, 63, 60, 58, 54, 52,
    49, 46, 43, 40, 37, 34, 31, 28, 25, 22, 19, 16, 12, 10, 6, 3,
    0, -3, -6, -10, -12, -16, -19, -22, -25, -28, -31, -34, -37, -40, -43, -46,
    -49, -52, -54, -58, -60, -63, -66, -68, -71, -74, -76, -78, -81, -84, -86, -88,
    -90, -92, -95, -97, -99, -101, -103, -104, -106, -108, -110, -112, -113, -114, -116, -117,
    -118, -120, -120, -122, -122, -124, -124, -125, -126, -126, -126, -127, -128, -128, -128, -128,
    -128, -128, -128, -128, -128, -127, -126, -126, -126, -125, -124, -124, -122, -122, -120, -120,
    -118, -117, -116, -114, -113, -112, -110, -108, -106, -104, -103, -101, -99, -97, -95, -92,
    -90, -88, -86, -84, -81, -78, -76, -74, -71, -68, -66, -63, -60, -58, -54, -52,
    -49, -46, -43, -40, -37, -34, -31, -28, -25, -22, -19, -16, -12, -10, -6, -3,
};
#endif

static int16_t doom_sin8(uint8_t a)
{
#if DOOM_DIRECT_SINE256
    return (int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_fast_sin256_q1[a])*2);
#elif DOOM_COMPACT_MAP && DOOM_COMPACT_SIN_Q
    const uint8_t q=(uint8_t)(a>>6);
    uint8_t i=(uint8_t)(a&63u);
    int16_t v;
    if(q&1u) i=(uint8_t)(64u-i);
    v=(i>=62u)?256:(int16_t)pgm_read_byte(&doom_sin_q[i]);
    return (q&2u)?(int16_t)-v:v;
#elif DOOM_COMPACT_MAP
    const uint8_t q=(uint8_t)(a>>6);
    uint8_t i=(uint8_t)(a&63u);
    if(q&1u)i=64u-i;
    const int16_t v=(int16_t)pgm_read_word(&doom_sin_q[i]);
    return (q&2u)?-v:v;
#else
    return (int16_t)pgm_read_word(&doom_sin256[a]);
#endif
}

/* 10-bit angle lookup (1024 steps/turn) interpolated from the compact 256-step
 * sine source. This costs two table reads only when the low two angle bits are
 * non-zero; exact quarter-byte angles use the direct lookup path. */
static int16_t doom_sin10(uint16_t a)
{
#if !DOOM_FINE_ANGLE1024


    return doom_sin8((uint8_t)((a+2u)>>2));
#else
    const uint8_t base=(uint8_t)((a>>2)&0xffu);
    const uint8_t frac=(uint8_t)(a&3u);
    int16_t v0;
    if(!frac) return doom_sin8(base);
    v0=doom_sin8(base);
    {
        const int16_t v1=doom_sin8((uint8_t)(base+1u));
        /* Adjacent source samples differ by at most eight. Preserve the exact
         * 1024-angle interpolation using one unsigned rounding operation. */
        const int8_t d=(int8_t)(v1-v0);
        const uint8_t magnitude=d<0?(uint8_t)-d:(uint8_t)d;
        const uint8_t step=(uint8_t)(magnitude*frac+2u)>>2;
        return d<0?(int16_t)(v0-step):(int16_t)(v0+step);
    }
#endif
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

#if DOOM_VIEW_CACHE_PROJECT
static uint16_t doom_depth_scale(int16_t vy);
static int16_t doom_project_x(int16_t vx,uint16_t scale);
#endif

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

#if DOOM_VIEW_CACHE_SIZE > 0
static ViewPoint doom_cached_vertex_view(uint16_t index,int16_t wx,int16_t wy)
{
    DoomViewCacheEntry *e=&doom_view_cache[index&(DOOM_VIEW_CACHE_SIZE-1u)];
#if DOOM_VIEW_CACHE_PROJECT
    const uint16_t key=(uint16_t)(e->vertex&0x7fffu);
#else
    const uint16_t key=e->vertex;
#endif
    if(key!=index){
#if DOOM_RENDER_PROFILE
        doom_prof_cache_miss++;
#endif
        e->vertex=index;
        e->view=doom_to_view(wx,wy);
    }else{
#if DOOM_RENDER_PROFILE
        doom_prof_cache_hit++;
#endif
    }
    return e->view;
}
#if DOOM_VIEW_CACHE_PROJECT
static void doom_cached_vertex_projection(uint16_t index,int16_t vx,int16_t vy,
                                          uint16_t *scale,int16_t *sx)
{
    DoomViewCacheEntry *e=&doom_view_cache[index&(DOOM_VIEW_CACHE_SIZE-1u)];
    if((e->vertex&0x7fffu)!=index){
        /* The other endpoint can occupy the same slot. Its caller retains
         * this vertex's exact view coordinates, so no transform is needed. */
        e->vertex=index;
        e->view.vx=vx;
        e->view.vy=vy;
    }
    if(!(e->vertex&0x8000u)){
        e->scale=doom_depth_scale(e->view.vy);
        e->sx=doom_project_x(e->view.vx,e->scale);
        e->vertex|=0x8000u;
    }
    *scale=e->scale; *sx=e->sx;
}
#endif
#endif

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
#if DOOM_COMPACT_MAP && DOOM_SPLIT_RECIP_NEAR
    if(vy<128){
        if(vy<=64) return pgm_read_word(&doom_recip_near16[(uint8_t)vy-1u]);
        return pgm_read_byte(&doom_recip_mid8[(uint8_t)vy-65u]);
    }
    return pgm_read_byte(&doom_recip_far[(uint8_t)(((uint16_t)vy-128u)>>2)]);
#elif DOOM_COMPACT_MAP
    if(vy<128) return pgm_read_word(&doom_recip_near[(uint8_t)vy]);
    return pgm_read_byte(&doom_recip_far[(uint8_t)(((uint16_t)vy-128u)>>2)]);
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


    const uint16_t a=(uint16_t)(q>=0?q:-q);
    const int16_t t=(int16_t)(uint16_t)(a*4u+2u);
    const uint16_t u=(uint16_t)(t<0?-t:t);
    const int16_t d=(int16_t)(uint16_t)(((uint32_t)u*52429u)>>18);
    int16_t yoff=(t<0)?(int16_t)-d:d;
    if(q<0) yoff=(int16_t)-yoff;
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
    int16_t whole;
    uint8_t den;
    uint8_t rem;
    uint8_t err;
    int8_t sign;
} DoomYStep;

/* Set up a linearly interpolated integer Y walk over `dx` X intervals.
 * The expensive divide is 16-bit and happens once; stepping is add/compare. */
static void doom_ystep_init(DoomYStep *st, int16_t y0, int16_t y1, uint16_t dx)
{
    int16_t dy = (int16_t)(y1 - y0);
    uint16_t ady;
    st->y = y0;
    /* Both callers clip X to 0..127 first. The denominator and the sum
     * of error plus remainder therefore fit in one byte. */
    st->den = (uint8_t)dx;
    st->err = (uint8_t)(dx >> 1);
    if(dy < 0){
        st->sign = -1;
        ady = (uint16_t)(-dy);
    }else{
        st->sign = 1;
        ady = (uint16_t)dy;
    }
    if(dx == 0u){
        st->whole = 0u;
        st->rem = 0u;
    }else{
        st->whole = (int16_t)(ady / dx);
        if(st->sign<0) st->whole=(int16_t)-st->whole;
        st->rem = (uint8_t)(ady % dx);
    }
}

static inline __attribute__((always_inline)) void doom_ystep_next(DoomYStep *st)
{
    if(st->den == 0u) return;
    st->y = (int16_t)(st->y + st->whole);
    st->err = (uint8_t)(st->err + st->rem);
    if(st->err >= st->den){
        st->err = (uint8_t)(st->err - st->den);
        st->y = (int16_t)(st->y + st->sign);
    }
}

static void doom_clip_reset(void)
{
    for(uint8_t x=0u;x<DOOM_SCREEN_W;++x){
        clip_top[x]=0u;
        clip_bottom[x]=(uint8_t)(DOOM_SCREEN_H-1);
    }
#if DOOM_APERTURE_BITSET
    for(uint8_t i=0u;i<(uint8_t)sizeof(clip_open);++i) clip_open[i]=0xffu;
#endif
}

#if DOOM_APERTURE_BITSET
static void doom_open_clear_range(uint8_t lo,uint8_t hi)
{
    uint8_t lb=(uint8_t)(lo>>3);
    const uint8_t hb=(uint8_t)(hi>>3);
    const uint8_t lmask=(uint8_t)(0xffu << (lo&7u));
    const uint8_t hmask=(uint8_t)(0xffu >> (7u-(hi&7u)));
    if(lb==hb){
        clip_open[lb]=(uint8_t)(clip_open[lb] & (uint8_t)~(lmask&hmask));
        return;
    }
    clip_open[lb]=(uint8_t)(clip_open[lb] & (uint8_t)~lmask);
    while(++lb<hb) clip_open[lb]=0u;
    clip_open[hb]=(uint8_t)(clip_open[hb] & (uint8_t)~hmask);
}

static void doom_open_clear_column(uint8_t x)
{
    clip_open[x>>3]=(uint8_t)(clip_open[x>>3] &
                              (uint8_t)~(uint8_t)(1u<<(x&7u)));
}
#endif

static uint8_t doom_range_has_gap(int16_t x0,int16_t x1)
{
    int16_t lo=x0<x1?x0:x1;
    int16_t hi=x0<x1?x1:x0;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    if(lo>hi) return 0u;
#if DOOM_APERTURE_BITSET
    {
        uint8_t lb=(uint8_t)((uint8_t)lo>>3);
        const uint8_t hb=(uint8_t)((uint8_t)hi>>3);
        const uint8_t lmask=(uint8_t)(0xffu << ((uint8_t)lo&7u));
        const uint8_t hmask=(uint8_t)(0xffu >> (7u-((uint8_t)hi&7u)));
        if(lb==hb) return (uint8_t)((clip_open[lb]&lmask&hmask)!=0u);
        if(clip_open[lb]&lmask) return 1u;
        while(++lb<hb) if(clip_open[lb]) return 1u;
        return (uint8_t)((clip_open[hb]&hmask)!=0u);
    }
#else
    for(;lo<=hi;++lo)
        if(clip_top[(uint8_t)lo] <= clip_bottom[(uint8_t)lo]) return 1u;
    return 0u;
#endif
}

#ifndef DOOM_ENTITY_INDEX
#define DOOM_ENTITY_INDEX 0
#endif
#ifndef DOOM_FAST_BOUNDS_DEPTH
#define DOOM_FAST_BOUNDS_DEPTH 0
#endif
#ifndef DOOM_HORIZONTAL_CLIP
#define DOOM_HORIZONTAL_CLIP 1
#endif

#ifndef DOOM_WALL_STIPPLE
#define DOOM_WALL_STIPPLE 1
#endif

#ifndef DOOM_BSP_BOUNDS_CULL
#define DOOM_BSP_BOUNDS_CULL 0
#endif
#if DOOM_BSP_BOUNDS_CULL && DOOM_CHAINLOAD
#if DOOM_FAST_BOUNDS_DEPTH
static __attribute__((noinline)) int16_t doom_bounds_depth(int16_t wx,int16_t wy)
{
    const int16_t dx=(int16_t)(wx-player_x_int),dy=(int16_t)(wy-player_y_int);
    return doom_round_shift8((int32_t)dx*view_cos+(int32_t)dy*view_sin+frac_vy);
}
#else
#define doom_bounds_depth(wx,wy) (doom_to_view((wx),(wy)).vy)
#endif

/* Tested only when popping a farther child: near geometry has already updated
 * the aperture. Conservative XY expansion in the asset and screen padding
 * cover actor widths, icons, rounding and reciprocal-table quantization. */
static __attribute__((noinline)) uint8_t doom_bsp_bounds_visible(uint16_t child)
{
    static const uint8_t corners[9] PROGMEM={7u,12u,8u,4u,0u,11u,8u,9u,7u};
    int16_t box[4],sx0,sx1;
    uint8_t pair,corner;
    ViewPoint v;
    const uint16_t index=(child&DOOM_NF_SUBSECTOR)?
        (uint16_t)(DOOM_NODE_COUNT+(child&0x7fffu)):child;
    SpiRamReadInto(0u,(uint16_t)(DOOM_CHAIN_BOUNDS_ADDR+index*8u),box,sizeof(box));
    if(player_x_int>=box[0] && player_x_int<=box[1] &&
       player_y_int>=box[2] && player_y_int<=box[3]) return 1u;
    if(doom_bounds_depth(box[view_cos<0?0u:1u],box[view_sin<0?2u:3u]) < -DOOM_NEAR) return 0u;
    /* The closest depth corner bounds the entire rectangle. Do not attempt
     * silhouette projection if any part crosses the near plane. */
    if(doom_bounds_depth(box[view_cos<0?1u:0u],box[view_sin<0?3u:2u])<=DOOM_NEAR) return 1u;
    pair=pgm_read_byte(&corners[(player_x_int<box[0]?0u:player_x_int>box[1]?6u:3u)+
                               (player_y_int<box[2]?0u:player_y_int>box[3]?2u:1u)]);
    corner=(uint8_t)(pair&3u);
    v=doom_to_view(box[(corner==1u || corner==2u)?1u:0u],box[(corner&2u)?3u:2u]);
    sx0=doom_project_x(v.vx,doom_depth_scale(v.vy));
    corner=(uint8_t)(pair>>2);
    v=doom_to_view(box[(corner==1u || corner==2u)?1u:0u],box[(corner&2u)?3u:2u]);
    sx1=doom_project_x(v.vx,doom_depth_scale(v.vy));
    return doom_range_has_gap((int16_t)((sx0<sx1?sx0:sx1)-8),
                             (int16_t)((sx0>sx1?sx0:sx1)+8));
}
#endif

/* Draw a projected line only where it falls inside the current portal
 * aperture. X is sampled once per screen column; vertical lines are clipped
 * exactly. In-bounds runs use the specialized white Bresenham entry. */
/* Private entry requires in-bounds endpoints with x0<=x1. */
extern void DoomDrawClippedWhiteLine(int16_t x0,int16_t y0,int16_t x1,int16_t y1);
static void doom_draw_visible_line(int16_t x0,int16_t y0,
                                   int16_t x1,int16_t y1)
{
#if DOOM_RENDER_PROFILE && (!DOOM_PROFILE_RASTER || DOOM_SEG_PROFILE_DETAIL)
    (void)x0;(void)y0;(void)x1;(void)y1;
    return;
#endif
    int16_t lo,hi,ylo,yhi;
    DoomYStep ys;

    if(x0==x1){
        int16_t t,b,a,c;
        if(x0<0 || x0>=DOOM_SCREEN_W) return;
        t=clip_top[(uint8_t)x0];
        b=clip_bottom[(uint8_t)x0];
        if(t>b) return;
        a=y0<y1?y0:y1;
        c=y0<y1?y1:y0;
        if(a<t) a=t;
        if(c>b) c=b;
        if(a<=c) DoomDrawClippedWhiteLine(x0,a,x0,c);
        return;
    }

    if(x0>x1){
        int16_t t;
        t=x0;x0=x1;x1=t;
        t=y0;y0=y1;y1=t;
    }
    lo=x0<0?0:x0;
    hi=x1>=DOOM_SCREEN_W?DOOM_SCREEN_W-1:x1;
    if(lo>hi) return;
#if DOOM_HORIZONTAL_CLIP
    if(y0==y1){
        if((uint16_t)y0>=DOOM_SCREEN_H) return;
        const uint8_t y=(uint8_t)y0,mask=(uint8_t)(1u<<(y&7u));
        uint8_t *dst=sBuffer+(uint16_t)(y>>3)*DOOM_SCREEN_W;
        for(uint8_t x=(uint8_t)lo;x<=(uint8_t)hi;++x)
            if(clip_top[x]<=y && clip_bottom[x]>=y) dst[x]|=mask;
        return;
    }
#endif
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
                DoomDrawClippedWhiteLine(run_x,run_y,prev_x,prev_y);
                in_run=0u;
            }
            doom_ystep_next(&ys);
        }
        if(in_run) DoomDrawClippedWhiteLine(run_x,run_y,prev_x,prev_y);
    }
}

static void doom_mark_solid(int16_t x0,int16_t x1)
{
    int16_t lo=x0<x1?x0:x1;
    int16_t hi=x0<x1?x1:x0;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    if(lo>hi) return;
#if DOOM_APERTURE_BITSET
    doom_open_clear_range((uint8_t)lo,(uint8_t)hi);
#endif
    for(;lo<=hi;++lo){
        clip_top[(uint8_t)lo]=DOOM_SCREEN_H;
        clip_bottom[(uint8_t)lo]=0u;
    }
}

#if DOOM_WALL_STIPPLE
/* 3 non-zero ordered 4x4 stipple patterns (12.5%, 25%, 50%) packed as vertical
 * Mode 23 page bytes indexed by [shade-1][x & 3], plus barrel-shift-free masks. */
static const uint8_t doom_wall_stipple_lut[3][4] PROGMEM={
    {0x11u,0x00u,0x44u,0x00u},
    {0x11u,0x44u,0x22u,0x88u},
    {0x55u,0xAAu,0x55u,0xAAu}
};
static const uint8_t doom_page_top_mask[8] PROGMEM={
    0xFFu,0xFEu,0xFCu,0xF8u,0xF0u,0xE0u,0xC0u,0x80u
};
static const uint8_t doom_page_bot_mask[8] PROGMEM={
    0x01u,0x03u,0x07u,0x0Fu,0x1Fu,0x3Fu,0x7Fu,0xFFu
};
static __attribute__((noinline)) void doom_or_col_span(uint8_t ux,int16_t a,int16_t b,uint8_t pat)
{
    if(clip_top[ux]>clip_bottom[ux]) return;
    if(a<(int16_t)clip_top[ux]) a=(int16_t)clip_top[ux];
    if(b>(int16_t)clip_bottom[ux]) b=(int16_t)clip_bottom[ux];
    if(a>b || !pat) return;
    const uint8_t p0=(uint8_t)((uint8_t)a>>3);
    const uint8_t p1=(uint8_t)((uint8_t)b>>3);
    uint8_t *col=sBuffer+(uint16_t)p0*DOOM_SCREEN_W+ux;
    for(uint8_t p=p0;p<=p1;++p,col+=DOOM_SCREEN_W){
        uint8_t m=0xFFu;
        if(p==p0) m&=pgm_read_byte(&doom_page_top_mask[(uint8_t)a&7u]);
        if(p==p1) m&=pgm_read_byte(&doom_page_bot_mask[(uint8_t)b&7u]);
        *col|=(uint8_t)(pat&m);
    }
}
#endif

#if DOOM_PORTAL_HLR || DOOM_WALL_STIPPLE
/* Shared portal-tighten (mode==0) and vertical-byte wall stipple fill
 * (mode==1..3) over a screen quad [x0..x1] x [top..bottom]. Sharing the
 * clipping + DoomYStep walk keeps the tight 60 KiB map ROMs under budget. */
static __attribute__((noinline)) void doom_quad_op(
    int16_t x0,int16_t x1,int16_t top0,int16_t top1,
    int16_t bottom0,int16_t bottom1,uint8_t mode)
{
    int16_t lo,hi,tlo,thi,blo,bhi;
    DoomYStep ts,bs;
#if DOOM_RENDER_PROFILE && (!DOOM_PROFILE_RASTER || DOOM_SEG_PROFILE_DETAIL)
    if(mode) return;
#endif
    if(x0>x1){
        int16_t t;
        t=x0;x0=x1;x1=t;
        t=top0;top0=top1;top1=t;
        t=bottom0;bottom0=bottom1;bottom1=t;
    }
    if(x0==x1){
        if(mode) return;
        lo=hi=x0; tlo=thi=top0; blo=bhi=bottom0;
    }else{
        lo=x0<0?0:x0;
        hi=x1>=DOOM_SCREEN_W?DOOM_SCREEN_W-1:x1;
        if(lo>hi) return;
        tlo=(lo==x0)?top0:doom_lerp_y(x0,top0,x1,top1,lo);
        thi=(hi==x1)?top1:doom_lerp_y(x0,top0,x1,top1,hi);
        blo=(lo==x0)?bottom0:doom_lerp_y(x0,bottom0,x1,bottom1,lo);
        bhi=(hi==x1)?bottom1:doom_lerp_y(x0,bottom0,x1,bottom1,hi);
    }
    if(lo<0 || lo>=DOOM_SCREEN_W || hi<0) return;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    doom_ystep_init(&ts,tlo,thi,(uint16_t)(hi-lo));
    doom_ystep_init(&bs,blo,bhi,(uint16_t)(hi-lo));
    for(int16_t x=lo;x<=hi;++x){
        const uint8_t ux=(uint8_t)x;
        if(clip_top[ux] <= clip_bottom[ux]){
#if DOOM_WALL_STIPPLE
            if(mode){
                if(x>x0 && x<x1)
                    doom_or_col_span(ux,(int16_t)(ts.y+2),(int16_t)(bs.y-2),
                                     pgm_read_byte(&doom_wall_stipple_lut[mode-1u][ux&3u]));
            }else
#endif
            {
#if DOOM_PORTAL_HLR
                int16_t nt=ts.y;
                int16_t nb=bs.y;
                if(nt<0) nt=0;
                if(nb>=DOOM_SCREEN_H) nb=DOOM_SCREEN_H-1;
                if(nt>=DOOM_SCREEN_H || nb<0 || nt>nb){
                    clip_top[ux]=DOOM_SCREEN_H;
                    clip_bottom[ux]=0u;
#if DOOM_APERTURE_BITSET
                    doom_open_clear_column(ux);
#endif
                }else{
                    if(nt>(int16_t)clip_top[ux]) clip_top[ux]=(uint8_t)nt;
                    if(nb<(int16_t)clip_bottom[ux]) clip_bottom[ux]=(uint8_t)nb;
                    if(clip_top[ux]>clip_bottom[ux]){
                        clip_top[ux]=DOOM_SCREEN_H;
                        clip_bottom[ux]=0u;
#if DOOM_APERTURE_BITSET
                        doom_open_clear_column(ux);
#endif
                    }
                }
#endif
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
    const int16_t dx = (int16_t)(x2 - x1);
    const int16_t dy = (int16_t)(y2 - y1);
    const int32_t cross = (int32_t)dy * (player_x_int - x1)
                        - (int32_t)dx * (player_y_int - y1);
    return cross > 0;
}

static void doom_render_seg(uint16_t si,uint16_t ssid)
{
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    uint16_t prof_t=doom_profile_stamp();
    doom_prof_seg_tested++;
#endif
    DoomSegRuntime s;
    int16_t wx1,wy1,wx2,wy2;
    ViewPoint a,b;
    uint16_t sc1,sc2;
    int16_t sx1,sx2;
    int16_t ft1,ft2,fb1,fb2;

#if DOOM_LAZY_SEG_DECODE && DOOM_EPISODE_NATIVE_HOT
    doom_load_seg_vertices(si,&s.v1,&s.v2);
#elif DOOM_LAZY_SEG_DECODE && DOOM_COMPACT_MAP
    /* Endpoint identity is enough for all early visibility rejection. */
    {
        const uint32_t p=(uint32_t)DOOM_SEG_BYTE(si,vb0) |
                         ((uint32_t)DOOM_SEG_BYTE(si,vb1)<<8) |
                         ((uint32_t)DOOM_SEG_BYTE(si,vb2)<<16);
        s.v1=(uint16_t)(p&0x03ffu);
        s.v2=(uint16_t)((p>>10)&0x03ffu);
    }
#else
    doom_load_seg(si,ssid,&s);
    doom_apply_dynamic_seg(&s);
#endif
    doom_load_vertex(s.v1,&wx1,&wy1);
    doom_load_vertex(s.v2,&wx2,&wy2);
    if(!doom_front_facing(wx1,wy1,wx2,wy2)){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_DECODE,&prof_t);
#endif
        return;
    }
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    doom_profile_split(DOOM_PROF_DECODE,&prof_t);
#endif

#if DOOM_VIEW_CACHE_PROJECT
    a=doom_cached_vertex_view(s.v1,wx1,wy1);
    b=doom_cached_vertex_view(s.v2,wx2,wy2);
    {
        const uint8_t cached_projection_ok=(uint8_t)(a.vy>=DOOM_NEAR && b.vy>=DOOM_NEAR);
        if(!doom_near_clip(&a,&b)){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
        if(a.vx < -a.vy && b.vx < -b.vy){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
        if(a.vx >  a.vy && b.vx >  b.vy){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
        if(cached_projection_ok){
            doom_cached_vertex_projection(s.v1,a.vx,a.vy,&sc1,&sx1);
            doom_cached_vertex_projection(s.v2,b.vx,b.vy,&sc2,&sx2);
        }else{
            sc1=doom_depth_scale(a.vy); sc2=doom_depth_scale(b.vy);
            sx1=doom_project_x(a.vx,sc1); sx2=doom_project_x(b.vx,sc2);
        }
    }
#elif DOOM_VIEW_CACHE_SIZE > 0
    a=doom_cached_vertex_view(s.v1,wx1,wy1);
    b=doom_cached_vertex_view(s.v2,wx2,wy2);
    if(!doom_near_clip(&a,&b)){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
    if(a.vx < -a.vy && b.vx < -b.vy){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
    if(a.vx >  a.vy && b.vx >  b.vy){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
    sc1=doom_depth_scale(a.vy); sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1); sx2=doom_project_x(b.vx,sc2);
#else
    a=doom_to_view(wx1,wy1); b=doom_to_view(wx2,wy2);
    if(!doom_near_clip(&a,&b)){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
    if(a.vx < -a.vy && b.vx < -b.vy){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
    if(a.vx >  a.vy && b.vx >  b.vy){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
    sc1=doom_depth_scale(a.vy); sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1); sx2=doom_project_x(b.vx,sc2);
#endif
    if((sx1 < 0 && sx2 < 0) ||
       (sx1 >= DOOM_SCREEN_W && sx2 >= DOOM_SCREEN_W)){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
        return;
    }
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    doom_profile_split(DOOM_PROF_XFORM,&prof_t);
#endif
    if(!doom_range_has_gap(sx1,sx2)){
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
        doom_profile_split(DOOM_PROF_HLR,&prof_t);
#endif
        return;
    }
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    doom_prof_seg_accepted++;
#endif

#if DOOM_LAZY_SEG_DECODE && (DOOM_COMPACT_MAP || DOOM_EPISODE_NATIVE_HOT)
    /* Only a seg that survived backface, near/FOV, screen and current-aperture
     * rejection needs wall heights, state/profile flags or dynamic movers. */
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    doom_profile_split(DOOM_PROF_HLR,&prof_t);
#endif
    doom_load_seg(si,ssid,&s);
    doom_apply_dynamic_seg(&s);
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    doom_profile_split(DOOM_PROF_DECODE,&prof_t);
#endif
#endif

    ft1=doom_project_y(s.fc,sc1); ft2=doom_project_y(s.fc,sc2);
    fb1=doom_project_y(s.ff,sc1); fb2=doom_project_y(s.ff,sc2);
#if DOOM_WALL_STIPPLE
    uint8_t wall_shade;
    {
        const uint16_t sc_avg=(uint16_t)((sc1+sc2)>>1);
        int16_t dxw=(int16_t)(wx2-wx1), dyw=(int16_t)(wy2-wy1);
        uint8_t sh=(sc_avg>=360u)?3u:(sc_avg>=180u)?2u:(sc_avg>=88u)?1u:0u;
        if(dxw<0) dxw=(int16_t)-dxw;
        if(dyw<0) dyw=(int16_t)-dyw;
        if(dyw>dxw){ if(sh<3u && sc_avg>=56u) ++sh; }
        else if(sh>1u){ --sh; }
        wall_shade=sh;
    }
#endif

    {
        if(doom_seg_blocking(&s)){
#if DOOM_SKY_SPECIAL


            if((s.flags&DOOM_SEG_TWOSIDED) || !(s.render_flags&DOOM_RF_MID_SKY)){
#if DOOM_WALL_STIPPLE
                if(wall_shade) doom_quad_op(sx1,sx2,ft1,ft2,fb1,fb2,wall_shade);
#endif
                if(!(s.render_flags&DOOM_RF_FRONT_CEIL_SKY))
                    doom_draw_visible_line(sx1,ft1,sx2,ft2);
                doom_draw_visible_line(sx1,fb1,sx2,fb2);
                if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,fb1);
                if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,fb2);
            }
#else

#if DOOM_WALL_STIPPLE
            if(wall_shade) doom_quad_op(sx1,sx2,ft1,ft2,fb1,fb2,wall_shade);
#endif
            doom_draw_visible_line(sx1,ft1,sx2,ft2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,fb1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,fb2);
#endif
            doom_mark_solid(sx1,sx2);
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
            doom_profile_split(DOOM_PROF_HLR,&prof_t);
#endif
            return;
        }
    }

    {
        const int16_t bt1=doom_project_y(s.bc,sc1);
        const int16_t bt2=doom_project_y(s.bc,sc2);
        const int16_t bb1=doom_project_y(s.bf,sc1);
        const int16_t bb2=doom_project_y(s.bf,sc2);

        /* Draw wall portions introduced by ceiling/floor height changes while
         * the old aperture is still active. */
#if DOOM_SKY_SPECIAL
        if(s.bc < s.fc){
            if(!(s.render_flags&DOOM_RF_UPPER_SKY)){
#if DOOM_WALL_STIPPLE
                if(wall_shade) doom_quad_op(sx1,sx2,ft1,ft2,bt1,bt2,wall_shade);
#endif
                if(!(s.render_flags&DOOM_RF_FRONT_CEIL_SKY))
                    doom_draw_visible_line(sx1,ft1,sx2,ft2);
                if(!(s.render_flags&DOOM_RF_BACK_CEIL_SKY))
                    doom_draw_visible_line(sx1,bt1,sx2,bt2);
                if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,bt1);
                if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,bt2);
            }
        }else if(s.bc > s.fc){
            if(!(s.render_flags&DOOM_RF_FRONT_CEIL_SKY))
                doom_draw_visible_line(sx1,ft1,sx2,ft2);
        }
        if(s.bf > s.ff){
            if(!(s.render_flags&DOOM_RF_LOWER_SKY)){
#if DOOM_WALL_STIPPLE
                if(wall_shade) doom_quad_op(sx1,sx2,bb1,bb2,fb1,fb2,wall_shade);
#endif
                doom_draw_visible_line(sx1,bb1,sx2,bb2);
                doom_draw_visible_line(sx1,fb1,sx2,fb2);
                if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,bb1,sx1,fb1);
                if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,bb2,sx2,fb2);
            }
        }else if(s.bf < s.ff){
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }
#else
        if(s.bc < s.fc){
#if DOOM_WALL_STIPPLE
            if(wall_shade) doom_quad_op(sx1,sx2,ft1,ft2,bt1,bt2,wall_shade);
#endif
            doom_draw_visible_line(sx1,ft1,sx2,ft2);
            doom_draw_visible_line(sx1,bt1,sx2,bt2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,bt1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,bt2);
        }else if(s.bc > s.fc){
            doom_draw_visible_line(sx1,ft1,sx2,ft2);
        }
        if(s.bf > s.ff){
#if DOOM_WALL_STIPPLE
            if(wall_shade) doom_quad_op(sx1,sx2,bb1,bb2,fb1,fb2,wall_shade);
#endif
            doom_draw_visible_line(sx1,bb1,sx2,bb2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,bb1,sx1,fb1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,bb2,sx2,fb2);
        }else if(s.bf < s.ff){
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }
#endif

        /* The opening beyond this seg is bounded by the lower ceiling and
         * higher floor.  In screen coordinates that is max(ceiling Y) and
         * min(floor Y), respectively. */
#if DOOM_PORTAL_HLR
        doom_quad_op(sx1,sx2,
                     ft1>bt1?ft1:bt1,
                     ft2>bt2?ft2:bt2,
                     fb1<bb1?fb1:bb1,
                     fb2<bb2?fb2:bb2,0u);
#endif
    }
#if DOOM_RENDER_PROFILE && DOOM_SEG_PROFILE_DETAIL
    doom_profile_split(DOOM_PROF_HLR,&prof_t);
#endif
}

static uint16_t doom_trace_world_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                     int16_t *hx,int16_t *hy);

/* Solid-filled Doom marine silhouettes packed as {x0, x1, y0, y1} where x is
 * in half-width halves (-4..4) and y is in height eighths (0..8). Filling the
 * entire body solid white makes opponents pop cleanly over stippled walls. */
typedef struct __attribute__((packed)) {
    int8_t x0,x1;
    uint8_t y0,y1;
} DoomPlayerRect;

static const DoomPlayerRect doom_player_rects[10] PROGMEM={
    /* Standing (0..4): helmet, broad shoulders, waist, left leg, right leg */
    {-1, 1, 0, 2}, {-3, 3, 2, 4}, {-2, 2, 4, 5}, {-2,-1, 5, 8}, { 1, 2, 5, 8},
    /* Kneeling death (5..7): slumped helmet, hunched torso, folded knees */
    {-1, 1, 2, 4}, {-3, 3, 4, 6}, {-2, 2, 6, 8},
    /* Collapsed corpse (8..9): fallen body + helmet */
    {-4, 4, 7, 8}, {-2, 0, 6, 7}
};

static __attribute__((noinline)) void doom_render_player_outline(const DoomPlayer *p,uint16_t ssid)
{
    ViewPoint v;
    uint16_t sc;
    int16_t sx,feet,head,chest,half;
    int8_t floor;
    if(!p->active) return;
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
    const int16_t span=(int16_t)(feet-head);
    const uint8_t first=p->respawn_ticks?(p->respawn_ticks<30u?5u:8u):0u;
    const uint8_t end=first==0u?5u:first==5u?8u:10u;
    chest=first==8u?feet:(int16_t)(head+(span>>1));
#if !(DOOM_RENDER_PROFILE && (!DOOM_PROFILE_RASTER || DOOM_SEG_PROFILE_DETAIL))
    for(uint8_t i=first;i<end;++i){
        const int8_t rx0=(int8_t)pgm_read_byte(&doom_player_rects[i].x0);
        const int8_t rx1=(int8_t)pgm_read_byte(&doom_player_rects[i].x1);
        const uint8_t ry0=pgm_read_byte(&doom_player_rects[i].y0);
        const uint8_t ry1=pgm_read_byte(&doom_player_rects[i].y1);
        int16_t x0=(int16_t)(sx+(((int16_t)rx0*half)>>1));
        int16_t x1=(int16_t)(sx+(((int16_t)rx1*half)>>1));
        const int16_t y0=(int16_t)(head+((span*ry0)>>3));
        const int16_t y1=(int16_t)(head+((span*ry1)>>3));
        if(x0<0) x0=0;
        if(x1>=DOOM_SCREEN_W) x1=DOOM_SCREEN_W-1;
        for(int16_t x=x0;x<=x1;++x)
            doom_or_col_span((uint8_t)x,y0,y1,0xFFu);
    }
    /* Keep one clipped chest pixel so a distant 1-pixel opponent never vanishes. */
    if((uint16_t)sx<DOOM_SCREEN_W) doom_or_col_span((uint8_t)sx,chest,chest,0xFFu);
#else
    (void)first;(void)end;(void)chest;
#endif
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
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
    int16_t x,y;
    const uint16_t ss=doom_pickup_ss(id);
    const uint8_t kind=doom_pickup_kind(id);
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy,r;
    doom_pickup_xy(id,&x,&y);
    v=doom_to_view((int16_t)((x-DOOM_MAP_CENTER_X)/DOOM_RUNTIME_PRESCALE),
                   (int16_t)((y-DOOM_MAP_CENTER_Y)/DOOM_RUNTIME_PRESCALE));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y((int8_t)(doom_subsector_floor(ss)+1),sc);
    r=doom_round_shift8((int32_t)2*sc);if(r<1) r=1;if(r>4) r=4;
    if(kind==DOOM_PICKUP_SOULSPHERE || kind==DOOM_PICKUP_MEGASPHERE){
        /* Sphere powerups: round diamond/cross glyph; Megasphere gets a second
         * inner bar so it remains distinct on the monochrome wireframe. */
        doom_draw_visible_line(sx,(int16_t)(sy-r),(int16_t)(sx+r),sy);
        doom_draw_visible_line((int16_t)(sx+r),sy,sx,(int16_t)(sy+r));
        doom_draw_visible_line(sx,(int16_t)(sy+r),(int16_t)(sx-r),sy);
        doom_draw_visible_line((int16_t)(sx-r),sy,sx,(int16_t)(sy-r));
        doom_draw_visible_line((int16_t)(sx-r+1),sy,(int16_t)(sx+r-1),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-r+1),sx,(int16_t)(sy+r-1));
        if(kind==DOOM_PICKUP_MEGASPHERE)
            doom_draw_visible_line((int16_t)(sx-r+1),(int16_t)(sy-1),(int16_t)(sx+r-1),(int16_t)(sy-1));
    }else if(kind==DOOM_PICKUP_ARMOR || kind==DOOM_PICKUP_MEGA_ARMOR){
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

#if DOOM_MULTI_LEVEL || DOOM_SWITCH_COUNT > 0
/* Switches are intentionally sparse map entities rather than another bit in
 * every render seg. The panel is screen-aligned for readability, but its
 * center is the exact midpoint of the source wall and its Z follows the
 * current subsector floor, so it remains visibly attached to moving geometry. */
static void doom_render_switch_marker(uint8_t id,uint16_t ssid)
{
    uint16_t v1,v2;
    int16_t x1,y1,x2,y2,mx,my,sx,sy,r;
    int8_t floor,ceil,z;
    ViewPoint v;
    uint16_t sc;
    if(DOOM_MAP_WORD(&doom_switches[id].ss)!=ssid) return;
    DOOM_LOAD_TRIGGER_VERTICES(doom_switches[id],&v1,&v2);
    doom_load_vertex(v1,&x1,&y1);doom_load_vertex(v2,&x2,&y2);
    mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
    v=doom_to_view(mx,my);
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);sx=doom_project_x(v.vx,sc);
    if(sx<-8 || sx>=DOOM_SCREEN_W+8) return;
    floor=doom_subsector_floor(ssid);ceil=doom_subsector_ceil(ssid);
    if(ceil<=floor+1) return;
    z=(int8_t)(floor+6);
    if(z>=ceil) z=(int8_t)(floor+((ceil-floor)>>1));
    sy=doom_project_y(z,sc);
    r=doom_round_shift8((int32_t)2*sc);if(r<2) r=2;if(r>6) r=6;
    /* Box + X reads as a control panel even at the wireframe's low resolution. */
    doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy-r));
    doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy+r));
    doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy+r));
    doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy-r));
    doom_draw_visible_line((int16_t)(sx-r+1),(int16_t)(sy-r+1),(int16_t)(sx+r-1),(int16_t)(sy+r-1));
    doom_draw_visible_line((int16_t)(sx-r+1),(int16_t)(sy+r-1),(int16_t)(sx+r-1),(int16_t)(sy-r+1));
}
#endif

#if DOOM_ENTITY_INDEX
/* Exact per-frame occupancy summary; entity draw order is unchanged. */
static uint8_t render_entity_ss[(DOOM_SSECTOR_COUNT+7u)/8u];
static __attribute__((noinline)) void doom_mark_entity_subsector(DoomSsId ss)
{
    if(ss<DOOM_SSECTOR_COUNT)
        render_entity_ss[ss>>3]|=(uint8_t)(1u<<(ss&7u));
}
#endif

#if DOOM_UZENET
static void doom_prepare_player_subsectors(void)
{
    for(uint8_t i=0;i<DOOM_MAX_PLAYERS;++i)
        player_ss[i]=players[i].active?
            (DoomSsId)doom_find_subsector_xy(doom_pos_full_x(players[i].x88),doom_pos_full_y(players[i].y88)):
            DOOM_SS_INVALID;
}
#endif

static void doom_prepare_entity_subsectors(void)
{
#if DOOM_ENTITY_INDEX
    for(uint8_t i=0u;i<sizeof(render_entity_ss);++i) render_entity_ss[i]=0u;
#endif
#if DOOM_UZENET
    doom_prepare_player_subsectors();
#endif
    for(uint8_t i=0;i<DOOM_MAX_PLAYERS;++i){
#if !DOOM_UZENET
        if(players[i].active)
            player_ss[i]=(DoomSsId)doom_find_subsector_xy(doom_pos_full_x(players[i].x88),doom_pos_full_y(players[i].y88));
        else player_ss[i]=DOOM_SS_INVALID;
#endif
#if DOOM_ENTITY_INDEX
        if(i!=local_slot) doom_mark_entity_subsector(player_ss[i]);
#endif
    }


    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i){
        DoomPuff pf;
        doom_puff_read(i,&pf);
        if(pf.active)
            puff_ss[i]=(DoomSsId)doom_find_subsector_xy(doom_pos_full_x(pf.x88),doom_pos_full_y(pf.y88));
        else puff_ss[i]=DOOM_SS_INVALID;
#if DOOM_ENTITY_INDEX
        doom_mark_entity_subsector(puff_ss[i]);
#endif
    }
    pickup_render_count=0u;
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
    {
        uint32_t best_d2[DOOM_PICKUP_RENDER_MAX];
        const int16_t px=doom_player_full_x(),py=doom_player_full_y();
        for(uint8_t k=0u;k<DOOM_PICKUP_RENDER_MAX;++k) best_d2[k]=0xffffffffUL;
        for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
            int16_t x,y,dx,dy; uint32_t d2; uint8_t pos;
            if(doom_pickup_cooldown_get(i)) continue;
            doom_pickup_xy(i,&x,&y);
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
#if DOOM_ENTITY_INDEX
    for(uint8_t i=0u;i<DOOM_MAX_PROJECTILES;++i)
        if(doom_projectile_is_active(i)) doom_mark_entity_subsector(doom_projectile_ss_get(i));
#if DOOM_PICKUP_COUNT > 0
    for(uint8_t i=0u;i<pickup_render_count;++i) doom_mark_entity_subsector(doom_pickup_ss(pickup_render_id[i]));
#endif
#if DOOM_SWITCH_COUNT > 0
    for(uint8_t i=0u;i<DOOM_SWITCH_COUNT;++i) doom_mark_entity_subsector(DOOM_MAP_WORD(&doom_switches[i].ss));
#endif
#endif
}

static void doom_render_entities_for_subsector(uint16_t ssid)
{
    for(uint8_t p=0u;p<DOOM_MAX_PLAYERS;++p)
        if(p!=local_slot && player_ss[p]==ssid)
            doom_render_player_outline(&players[p],ssid);
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i)
        if(doom_projectile_is_active(i) && doom_projectile_ss_get(i)==ssid){
            DoomProjectile pr;
            doom_projectile_read(i,&pr);
            if(pr.active) doom_render_projectile_outline(&pr);
        }
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) if(puff_ss[i]==ssid){
        DoomPuff pf;
        doom_puff_read(i,&pf);
        if(pf.active) doom_render_puff_outline(&pf);
    }
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
    for(uint8_t i=0u;i<pickup_render_count;++i){
        const uint8_t id=pickup_render_id[i];
        if(doom_pickup_ss(id)==ssid) doom_render_pickup_outline(id);
    }
#endif
#if DOOM_MULTI_LEVEL || DOOM_SWITCH_COUNT > 0
    for(uint8_t i=0u;i<DOOM_SWITCH_COUNT;++i) doom_render_switch_marker(i,ssid);
#endif
}

static void doom_render_subsector(uint16_t ssid)
{
    DoomSound_Pump(); /* Long renders still feed the VSYNC music consumer. */
    uint8_t count; uint16_t first;
#if DOOM_RENDER_PROFILE && !DOOM_SEG_PROFILE_DETAIL
    uint16_t t;
#elif DOOM_RENDER_PROFILE
    uint16_t t;
#endif
    doom_load_subsector(ssid,&count,&first);
#if DOOM_RENDER_PROFILE
    t=doom_profile_stamp();
#endif
#if DOOM_ENTITY_INDEX
    if(render_entity_ss[((DoomSsId)ssid)>>3]&(uint8_t)(1u<<(ssid&7u)))
#endif
        doom_render_entities_for_subsector(ssid);
#if DOOM_RENDER_PROFILE
    doom_prof_time[DOOM_PROF_ENTITY]=(uint16_t)(doom_prof_time[DOOM_PROF_ENTITY]+
        doom_profile_elapsed(t,doom_profile_stamp()));
    t=doom_profile_stamp();
#endif
    for(uint8_t i=0;i<count;++i) doom_render_seg((uint16_t)(first+i),ssid);
#if DOOM_RENDER_PROFILE && !DOOM_SEG_PROFILE_DETAIL
    doom_prof_time[DOOM_PROF_SEG]=(uint16_t)(doom_prof_time[DOOM_PROF_SEG]+
        doom_profile_elapsed(t,doom_profile_stamp()));
#endif
}

static uint8_t doom_columns_full(void)
{
#if DOOM_APERTURE_BITSET
    for(uint8_t i=0u;i<(uint8_t)sizeof(clip_open);++i)
        if(clip_open[i]) return 0u;
#else
    for(uint8_t i=0;i<DOOM_SCREEN_W;++i)
        if(clip_top[i] <= clip_bottom[i]) return 0u;
#endif
    return 1u;
}

#if DOOM_SUBSECTOR_ORDER_CACHE
static uint8_t doom_order_side_saved(uint8_t nid)
{
    return (uint8_t)((doom_order_side_bits[nid>>3]>>(nid&7u))&1u);
}

static void doom_order_side_store(uint8_t nid,uint8_t side)
{
    const uint8_t mask=(uint8_t)(1u<<(nid&7u));
    uint8_t *p=&doom_order_side_bits[nid>>3];
    if(side) *p|=mask;
    else *p&=(uint8_t)~mask;
}

static uint8_t doom_node_crosses_bbox(const DoomNodeRuntime *n,
                                      int16_t minx,int16_t miny,
                                      int16_t maxx,int16_t maxy)
{
    const uint8_t s=doom_point_side(minx,miny,n);
    if(doom_point_side(maxx,miny,n)!=s) return 1u;
    if(doom_point_side(minx,maxy,n)!=s) return 1u;
    if(doom_point_side(maxx,maxy,n)!=s) return 1u;
    return 0u;
}


static uint8_t doom_order_build(uint8_t source_ss,int16_t px,int16_t py)
{
    const int16_t minx=(int16_t)(px-DOOM_ORDER_GUARD_WAD);
    const int16_t maxx=(int16_t)(px+DOOM_ORDER_GUARD_WAD);
    const int16_t miny=(int16_t)(py-DOOM_ORDER_GUARD_WAD);
    const int16_t maxy=(int16_t)(py+DOOM_ORDER_GUARD_WAD);
    uint8_t overflow=0u;

    doom_order_watch_count=0u;
    for(uint8_t i=0u;i<(uint8_t)sizeof(doom_order_side_bits);++i)
        doom_order_side_bits[i]=0u;

    for(uint16_t ni=0u;ni<DOOM_NODE_COUNT;++ni){
        DoomNodeRuntime n;
        uint8_t side;
        doom_load_node(ni,&n);
        side=doom_point_side(px,py,&n);
        doom_order_side_store((uint8_t)ni,side);
        if(doom_node_crosses_bbox(&n,minx,miny,maxx,maxy)){
            if(doom_order_watch_count<DOOM_ORDER_WATCH_MAX)
                doom_order_watch_nodes[doom_order_watch_count++]=(uint8_t)ni;
            else
                overflow=1u;
        }
    }

    doom_order_source_ss=source_ss;
    doom_order_center_x=px;
    doom_order_center_y=py;
    doom_order_state=(uint8_t)(overflow?2u:1u);
    return (uint8_t)(doom_order_state==1u);
}

static uint8_t doom_order_outside_guard(int16_t px,int16_t py)
{
    return (uint8_t)(px<(int16_t)(doom_order_center_x-DOOM_ORDER_GUARD_WAD) ||
                     px>(int16_t)(doom_order_center_x+DOOM_ORDER_GUARD_WAD) ||
                     py<(int16_t)(doom_order_center_y-DOOM_ORDER_GUARD_WAD) ||
                     py>(int16_t)(doom_order_center_y+DOOM_ORDER_GUARD_WAD));
}

static uint8_t doom_order_watch_changed(int16_t px,int16_t py)
{
    for(uint8_t i=0u;i<doom_order_watch_count;++i){
        const uint8_t nid=doom_order_watch_nodes[i];
        DoomNodeRuntime n;
        doom_load_node(nid,&n);
        if(doom_point_side(px,py,&n)!=doom_order_side_saved(nid)) return 1u;
    }
    return 0u;
}

#endif

#if DOOM_RAM_RENDER_ORDER
/* Used only for the one E1M1 source leaf whose conservative PVS contains all
 * 204 leaves, or if a cache build hits a safety limit. Keep its 48-byte BSP
 * stack out of doom_render_world() so steady cached frames and rebuilds do not
 * pay for two traversal stacks at once. */
static void doom_render_bsp_fallback(int16_t px,int16_t py)
{
    uint16_t stack[DOOM_BSP_STACK];
    uint8_t sp=0u;
    uint16_t nid=DOOM_BSP_ROOT;
    for(;;){
        if(nid&DOOM_NF_SUBSECTOR){
            doom_render_subsector((uint16_t)(nid&0x7fffu));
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
            if(sp<DOOM_BSP_STACK) stack[sp++]=side?n.child0:n.child1;
            nid=side?n.child1:n.child0;
        }
    }
}
#endif

static __attribute__((noinline)) void doom_render_world(void)
{
#if !DOOM_RAM_RENDER_ORDER
    uint16_t stack[DOOM_BSP_FAST_STACK];
    uint8_t sp=0;
    uint16_t nid=DOOM_BSP_ROOT;
#if DOOM_BSP_BOUNDS_CULL && DOOM_CHAINLOAD
    uint8_t check_bounds=0u;
#endif
#endif
    const int16_t px=doom_player_full_x();
    const int16_t py=doom_player_full_y();
#if !DOOM_RAM_RENDER_ORDER
  #if DOOM_SUBSECTOR_PVS_CULL
    uint16_t pvs_source_ss;
  #elif DOOM_SECTOR_PVS_CULL
    uint8_t pvs_source_sector;
  #endif
#endif
#if DOOM_RENDER_PROFILE
    uint16_t world_start,prep_start,world_total,known;
    for(uint8_t i=0u;i<DOOM_PROF_COUNT;++i) doom_prof_time[i]=0u;
    doom_prof_cache_hit=0u; doom_prof_cache_miss=0u;
#if DOOM_SEG_PROFILE_DETAIL
    doom_prof_seg_tested=0u; doom_prof_seg_accepted=0u;
#endif
    world_start=doom_profile_stamp(); prep_start=world_start;
#endif

    doom_clip_reset();
    doom_prepare_view();
#if DOOM_VIEW_CACHE_SIZE > 0
    for(uint8_t i=0u;i<DOOM_VIEW_CACHE_SIZE;++i) doom_view_cache[i].vertex=0xffffu;
#endif
    doom_prepare_entity_subsectors();
#if DOOM_BSP_PVS_PRUNE && !DOOM_RAM_RENDER_ORDER
    doom_bsp_pvs_prepare(player_ss[local_slot]);
#endif
#if !DOOM_RAM_RENDER_ORDER
  #if DOOM_SUBSECTOR_PVS_CULL
    pvs_source_ss=player_ss[local_slot];
  #elif DOOM_SECTOR_PVS_CULL
    pvs_source_sector=doom_subsector_sector_id(player_ss[local_slot]);
  #endif
#endif
#if DOOM_RENDER_PROFILE
    doom_prof_time[DOOM_PROF_PREP]=doom_profile_elapsed(prep_start,doom_profile_stamp());
#endif

#if DOOM_RAM_RENDER_ORDER
    {
        const uint16_t source16=player_ss[local_slot];
        if(source16<DOOM_SSECTOR_COUNT){
            const uint8_t source=(uint8_t)source16;
            uint8_t rebuild=(uint8_t)(doom_ram_order_state==0u || doom_ram_order_source_ss!=source);
            if(!rebuild && doom_ram_order_state==1u && doom_ram_order_outside_guard(px,py)) rebuild=1u;
            if(!rebuild && doom_ram_order_state==1u && doom_ram_order_watch_changed(px,py)) rebuild=1u;
            if(rebuild) doom_ram_render_order_build(source,px,py);
            if(doom_ram_order_state==1u){
                for(uint8_t oi=0u;oi<doom_ram_render_count;++oi){
                    doom_render_subsector(doom_ram_render_order[oi]);
                    if(doom_columns_full()) break;
                }
                goto doom_render_world_done;
            }
        }
    }
    doom_render_bsp_fallback(px,py);
    goto doom_render_world_done;
#endif

#if !DOOM_RAM_RENDER_ORDER
#if DOOM_SUBSECTOR_ORDER_CACHE
    uint8_t use_cached_order=0u;
    {
        const uint16_t source16=player_ss[local_slot];
        if(source16<DOOM_SSECTOR_COUNT){
            const uint8_t source=(uint8_t)source16;
            uint8_t rebuild=(uint8_t)(doom_order_state==0u || doom_order_source_ss!=source);
            if(!rebuild && doom_order_outside_guard(px,py)) rebuild=1u;
            if(!rebuild && doom_order_state==1u && doom_order_watch_changed(px,py)) rebuild=1u;
            if(rebuild) doom_order_build(source,px,py);
            use_cached_order=(uint8_t)(doom_order_state==1u);
        }
    }
#endif

    for(;;){
#if DOOM_BSP_BOUNDS_CULL && DOOM_CHAINLOAD
        if(check_bounds){
            check_bounds=0u;
            if(!(nid&DOOM_NF_SUBSECTOR) && !doom_bsp_bounds_visible(nid)) goto doom_render_pop;
        }
#endif
        if(nid & DOOM_NF_SUBSECTOR){
            const uint16_t ssid=(uint16_t)(nid & 0x7fffu);
#if DOOM_SUBSECTOR_PVS_CULL
            if(doom_subsector_pvs_allows(pvs_source_ss,ssid))
                doom_render_subsector(ssid);
#elif DOOM_SECTOR_PVS_CULL
            if(doom_pvs_allows_subsector(pvs_source_sector,ssid))
                doom_render_subsector(ssid);
#else
            doom_render_subsector(ssid);
#endif
            if(doom_columns_full()) break;
            goto doom_render_pop;
        }
        {
            DoomNodeRuntime n;
            uint8_t side;
#if DOOM_BSP_PVS_PRUNE && !DOOM_RAM_RENDER_ORDER
            const uint8_t child_mask=doom_bsp_pvs_child_mask(nid);
            /* A zero mask is not expected for a reached node, but treating it
             * like a completed branch keeps invalid PVS data from
             * walking arbitrary children. */
            if(child_mask==0u){
                goto doom_render_pop;
            }
#endif
            doom_load_node(nid,&n);
#if DOOM_BSP_PVS_PRUNE && !DOOM_RAM_RENDER_ORDER
            /* The common win: if only one child can contain a PVS leaf, skip
             * both the 32-bit point-side test and the far-child stack push. */
            if(child_mask==1u){ nid=n.child0; continue; }
            if(child_mask==2u){ nid=n.child1; continue; }
#endif
#if DOOM_SUBSECTOR_ORDER_CACHE
            side=use_cached_order?doom_order_side_saved((uint8_t)nid):doom_point_side(px,py,&n);
#else
            side=doom_point_side(px,py,&n);
#endif
            if(sp < DOOM_BSP_STACK)
                {
                    const uint16_t far_child=side?n.child0:n.child1;
                    if(sp<DOOM_BSP_FAST_STACK) stack[sp]=far_child;
#if DOOM_MULTI_LEVEL || DOOM_CHAINLOAD
                    else SpiRamWriteU16(0u,(uint16_t)(DOOM_SPI_BSP_SPILL_BASE+(uint16_t)(sp-DOOM_BSP_FAST_STACK)*2u),far_child);
#endif
                    ++sp;
                } /* far */
            nid= side ? n.child1 : n.child0;             /* near */
        }
        continue;
doom_render_pop:
        if(sp==0u) break;
        --sp;
#if DOOM_MULTI_LEVEL || DOOM_CHAINLOAD
        nid=(sp<DOOM_BSP_FAST_STACK)?stack[sp]:SpiRamReadU16(0u,(uint16_t)(DOOM_SPI_BSP_SPILL_BASE+(uint16_t)(sp-DOOM_BSP_FAST_STACK)*2u));
#else
        nid=stack[sp];
#endif
#if DOOM_BSP_BOUNDS_CULL && DOOM_CHAINLOAD
        check_bounds=1u;
#endif
    }
#endif /* !DOOM_RAM_RENDER_ORDER */
#if DOOM_RAM_RENDER_ORDER
doom_render_world_done:

    (void)0;
#endif
#if DOOM_RENDER_PROFILE
    world_total=doom_profile_elapsed(world_start,doom_profile_stamp());
#if DOOM_SEG_PROFILE_DETAIL
    known=(uint16_t)(doom_prof_time[DOOM_PROF_PREP]+doom_prof_time[DOOM_PROF_DECODE]+
                     doom_prof_time[DOOM_PROF_XFORM]+doom_prof_time[DOOM_PROF_HLR]+
                     doom_prof_time[DOOM_PROF_ENTITY]);
#else
    known=(uint16_t)(doom_prof_time[DOOM_PROF_PREP]+doom_prof_time[DOOM_PROF_SEG]+
                     doom_prof_time[DOOM_PROF_ENTITY]);
#endif
    doom_prof_time[DOOM_PROF_BSP]=(world_total>known)?(uint16_t)(world_total-known):0u;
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
    doom_load_subsector(ssid,&count,&first);
    for(uint8_t k=0;k<count;++k){
        const uint16_t si=(uint16_t)(first+k);
        DoomSegRuntime s;
        int16_t x1,y1,x2,y2,minx,maxx,miny,maxy;
        doom_load_seg(si,ssid,&s);doom_apply_dynamic_seg(&s);
        if(!doom_seg_actor_blocked(si) && !doom_seg_blocks_player(&s,p,source_floor)) continue;
        doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
        minx=x1<x2?x1:x2;maxx=x1>x2?x1:x2;
        miny=y1<y2?y1:y2;maxy=y1>y2?y1:y2;
        if(px<minx-DOOM_PLAYER_RADIUS_WAD || px>maxx+DOOM_PLAYER_RADIUS_WAD ||
           py<miny-DOOM_PLAYER_RADIUS_WAD || py>maxy+DOOM_PLAYER_RADIUS_WAD) continue;
        if(doom_circle_hits_segment(px,py,x1,y1,x2,y2,DOOM_PLAYER_RADIUS_WAD)){
            const int16_t cx=doom_pos_full_x(p->x88),cy=doom_pos_full_y(p->y88);
            if(doom_circle_hits_segment(cx,cy,x1,y1,x2,y2,DOOM_PLAYER_RADIUS_WAD)){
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

static uint8_t doom_circle_hits_world_near(const DoomPlayer *p,int32_t nx88,int32_t ny88,
                                            uint16_t *seg_out)
{
    const int16_t px=doom_pos_full_x(nx88),py=doom_pos_full_y(ny88);
    const uint16_t oldss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const uint16_t newss=doom_find_subsector_xy(px,py);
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
        if((int32_t)players[slot].z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) <= players[other].z88 ||
           (int32_t)players[other].z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) <= players[slot].z88)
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
    const uint16_t oldss=doom_find_subsector_xy(oldx,oldy);
    const int8_t oldfloor=doom_subsector_floor(oldss);
    const uint8_t was_grounded=p->on_ground;
    doom_check_walk_lifts(oldx,oldy,newx,newy);
    doom_check_walk_doors(oldx,oldy,newx,newy);
    p->x88=nx;p->y88=ny;
    if(was_grounded){
        const uint16_t newss=doom_find_subsector_xy(doom_pos_full_x(nx),doom_pos_full_y(ny));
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
            uint16_t v1,v2;
            int16_t x1,y1,x2,y2,vx,vy;
            int32_t dot,len2;
            doom_load_seg_vertices(seg,&v1,&v2);
            doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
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
    uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);
    const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(ss)*256);

    if(p->on_ground){
        /* A grounded player rides a moving platform in either direction.
         * Walking off an ordinary drop clears on_ground in doom_accept_player_xy,
         * so this does not snap genuine falls to the lower sector. */
        p->z88=floor88;
        p->vz88=0;
    }else{
        /* One 30 Hz vertical update is the closed-form equivalent of two of
         * two 60 Hz Euler steps: z += v + (v-g), v -= 2g. */
        p->z88=(int16_t)(p->z88 + (int16_t)(p->vz88*2) - DOOM_GRAVITY88);
        p->vz88=(int16_t)(p->vz88-(DOOM_GRAVITY88*2));
    }

    /* Hit the ceiling with the head, then begin falling. */
    if((int32_t)p->z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8)>ceil88){
        p->z88=(int16_t)(ceil88-((int16_t)DOOM_PLAYER_HEIGHT_PS<<8));
        if(p->vz88>0) p->vz88=0;
        p->on_ground=0u;
    }

    if(p->z88<=floor88){
#if DOOM_ADPCM4
        /* Landing stays silent; UMF is reserved for failed USE. */
#endif
        p->z88=floor88;p->vz88=0;p->on_ground=1u;
    }else if(p->on_ground){
        p->on_ground=0u;
    }
}

static uint8_t doom_pickup_cooldown_get(uint8_t id)
{
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
    const uint8_t b=pickup_cooldown[id>>1];
    return (id&1u)?(uint8_t)(b>>4):(uint8_t)(b&0x0fu);
#else
    (void)id;return 0u;
#endif
}

static void doom_pickup_cooldown_set(uint8_t id,uint8_t v)
{
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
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
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
    if(++pickup_second_ticks<30u) return;
    pickup_second_ticks=0u;
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        uint8_t c=doom_pickup_cooldown_get(i);
        if(c) doom_pickup_cooldown_set(i,(uint8_t)(c-1u));
    }
#endif
}

static __attribute__((noinline)) uint16_t doom_ammo(const DoomPlayer *p,uint8_t w)
{
    return p->ammo[w] | (w>=2u ? (uint16_t)((p->owned>>(w*2u))&3u)<<8 : 0u);
}

static __attribute__((noinline)) void doom_set_ammo(DoomPlayer *p,uint8_t w,uint16_t n)
{
    p->ammo[w]=(uint8_t)n;
    if(w>=2u){
        const uint8_t shift=w*2u;
        p->owned=(p->owned&~(3u<<shift)) | ((uint8_t)(n>>8)<<shift);
    }
}

static const uint16_t doom_ammo_caps[4] PROGMEM={DOOM_MAX_SHELLS,DOOM_MAX_ROCKETS,DOOM_MAX_CELLS,DOOM_MAX_BULLETS};

static __attribute__((noinline)) uint8_t doom_add_ammo(DoomPlayer *p,uint8_t w,uint8_t add)
{
    uint16_t cap=pgm_read_word(doom_ammo_caps+w);
    uint16_t old=doom_ammo(p,w),n=old+add;
    if(old>=cap) return 0u;
    doom_set_ammo(p,w,n>cap?cap:n);
    return 1u;
}

static __attribute__((noinline)) uint8_t doom_next_owned_weapon(const DoomPlayer *p,uint8_t current,uint8_t need_ammo)
{
    for(uint8_t i=1u;i<=DOOM_WEAPON_COUNT;++i){
        const uint8_t w=(uint8_t)((current+i)%DOOM_WEAPON_COUNT);
        if((p->owned&DOOM_WEAPON_BIT(w)) && (!need_ammo || doom_ammo(p,w)>=(w==DOOM_WEAPON_SSG?2u:1u))) return w;
    }
    return current;
}

static uint8_t doom_take_pickup(uint8_t slot,uint8_t kind)
{
    DoomPlayer *p=&players[slot];
    uint8_t changed=0u,new_weapon=0xffu;
    if(kind<=DOOM_PICKUP_BULLET_BOX){
        static const uint8_t amounts[12] PROGMEM={8u,2u,40u,20u,4u,20u,1u,5u,20u,100u,10u,50u};
        const uint8_t w=kind<4u?kind:(kind-4u)/2u;
        if(kind<4u && !(p->owned&DOOM_WEAPON_BIT(w))){
            p->owned|=DOOM_WEAPON_BIT(w);changed=1u;new_weapon=w;
        }
        changed|=doom_add_ammo(p,w,pgm_read_byte(amounts+kind));
    }else switch(kind){
    case DOOM_PICKUP_STIM:
        if(p->health<100u){p->health=(uint8_t)((p->health>90u)?100u:p->health+10u);changed=1u;}
        break;
    case DOOM_PICKUP_MEDI:
        if(p->health<100u){p->health=(uint8_t)((p->health>75u)?100u:p->health+25u);changed=1u;}
        break;
    case DOOM_PICKUP_SOULSPHERE:
        if(p->health<200u){
            uint16_t h=(uint16_t)p->health+100u;
            p->health=(uint8_t)(h>200u?200u:h);changed=1u;
        }
        break;
    case DOOM_PICKUP_MEGASPHERE:
        if(p->health<200u || p->armor<200u || p->armor_type!=2u){
            p->health=200u;p->armor=200u;p->armor_type=2u;changed=1u;
        }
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
#if DOOM_MULTI_LEVEL || DOOM_PICKUP_COUNT > 0
    DoomPlayer *p=&players[slot];
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const uint16_t ss=doom_find_subsector_xy(px,py);
    const uint8_t psec=doom_subsector_sector_id(ss);
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        int16_t x,y,dx,dy,floor88;
        uint16_t pss;
        uint8_t kind;
        if(doom_pickup_cooldown_get(i)) continue;
        pss=doom_pickup_ss(i);
        /* BSP splits are an implementation detail, not pickup boundaries.
         * Match the containing Doom sector so nearby items remain collectible
         * across internal subsector edges without allowing grabs through walls
         * into a different sector. */
        if(doom_subsector_sector_id(pss)!=psec) continue;
        doom_pickup_xy(i,&x,&y);
        dx=(int16_t)(x-px);dy=(int16_t)(y-py);
        if((int32_t)dx*dx+(int32_t)dy*dy >
           (int32_t)DOOM_PICKUP_RADIUS_WAD*DOOM_PICKUP_RADIUS_WAD) continue;
        floor88=(int16_t)((int16_t)doom_subsector_floor(pss)<<8);
        if(p->z88>floor88+(2<<8) ||
           (int32_t)p->z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8)<floor88) continue;
        kind=doom_pickup_kind(i);
        if(doom_take_pickup(slot,kind)){
            doom_pickup_cooldown_set(i,DOOM_PICKUP_RESPAWN_SECONDS);
            if(slot==local_slot){
                pickup_notice_kind=kind;pickup_notice_ticks=15u;
                /* Weapon pickups have their own cocking sample. */
                DoomSound_Play(kind<=DOOM_PICKUP_CHAINGUN ?
                    DOOM_SFX_WEAPON_PICKUP : DOOM_SFX_PICKUP,255u);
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
    /* Death cameras must not track a new life in the same player slot. */
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i)
        if(players[i].killer==slot) players[i].killer=0xffu;
    const uint8_t base=(uint8_t)((link_seed + (uint16_t)slot*2u +
                           (uint16_t)spawn_serial[slot]*3u) % DOOM_DM_START_COUNT);
    uint8_t idx=base;
    uint8_t have_other=0u;
    uint16_t best_min_dist=0u;
    int16_t x=0,y=0;

    /* For reproducible benchmarking, the first local-human spawn uses a fixed
     * DM start. Later respawns keep the deterministic farthest-start logic. */
    if(game_mode==DOOM_MODE_BOT && slot==0u && spawn_serial[slot]==0u){
        idx=(uint8_t)(DOOM_FIRST_LOCAL_DM_START % DOOM_DM_START_COUNT);
    }else{
        /* Deathmatch respawns choose the start whose nearest live opponent is
         * farthest away.  The seed-derived base only breaks ties, keeping startup
         * and link play deterministic without leaning on spawn protection. */
        for(uint8_t other=0u;other<DOOM_MAX_PLAYERS;++other)
            if(other!=slot && players[other].active && !players[other].respawn_ticks)
                { have_other=1u; break; }
        if(have_other){
            for(uint8_t off=0u;off<DOOM_DM_START_COUNT;++off){
                const uint8_t cand=(uint8_t)((base+off)%DOOM_DM_START_COUNT);
                const int16_t cx=(int16_t)DOOM_MAP_WORD(&doom_dm_starts[cand].x);
                const int16_t cy=(int16_t)DOOM_MAP_WORD(&doom_dm_starts[cand].y);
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
    }
    x=(int16_t)DOOM_MAP_WORD(&doom_dm_starts[idx].x);
    y=(int16_t)DOOM_MAP_WORD(&doom_dm_starts[idx].y);
    {
        const uint16_t ss=doom_find_subsector_xy(x,y);
        p->x88=((int32_t)(x-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        p->y88=((int32_t)(y-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);p->vz88=0;p->on_ground=1u;
    }
    spawn_serial[slot]++;
    p->angle=(uint16_t)((uint16_t)DOOM_MAP_BYTE(&doom_dm_starts[idx].angle)<<2);
    p->health=100u;p->armor=0u;p->armor_type=0u;
    p->weapon=DOOM_WEAPON_SSG;p->owned=DOOM_WEAPON_BIT(DOOM_WEAPON_SSG);p->cooldown=0u;
    p->ammo[DOOM_WEAPON_SSG]=DOOM_START_SHELLS;
    p->ammo[DOOM_WEAPON_ROCKET]=DOOM_START_ROCKETS;
    p->ammo[DOOM_WEAPON_PLASMA]=DOOM_START_CELLS;
    p->ammo[DOOM_WEAPON_CHAINGUN]=DOOM_START_BULLETS;
    p->hurt_ticks=0u;
    p->muzzle_ticks=0u;p->respawn_ticks=0u;p->killer=0xffu;
    p->spawn_protect=DOOM_SPAWN_PROTECT_TICKS;p->active=1u;
    if(slot==local_slot){
        desired_weapon=DOOM_WEAPON_SSG;
        damage_tint_vsyncs=0u;
        doom_video_ddr_write(0xffu);
    }
}

static void doom_reset_match(void)
{
    int8_t frags[DOOM_MAX_PLAYERS];
    uint8_t total=(game_mode==DOOM_MODE_BOT)?(uint8_t)(1u+bot_count):(uint8_t)(2u+((game_mode==DOOM_MODE_CONNECT || game_mode==DOOM_MODE_LINK)?bot_count:0u));
#if DOOM_UZENET
    if(game_mode==DOOM_MODE_CONNECT || game_mode==DOOM_MODE_LINK)total=4;
#endif
    if(total>DOOM_MAX_PLAYERS) total=DOOM_MAX_PLAYERS;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        frags[i]=players[i].frags;
        spawn_serial[i]=0u;players[i].active=0u;
        prev_input[i]=0u;prev_aux[i]=0u;turn_hold[i]=0u;
    }
    doom_reset_doors();doom_reset_lifts();doom_reset_pickups();
#if DOOM_ENABLE_TELEPORTS && (DOOM_MULTI_LEVEL || DOOM_TELEPORT_COUNT > 0)
#if DOOM_MULTI_LEVEL
    for(uint8_t ti=0u;ti<(uint8_t)sizeof(teleport_used_bits);++ti) teleport_used_bits[ti]=0u;
#else
    teleport_used_mask=0u;
#endif
#endif
#if DOOM_UZENET
    if(game_mode==DOOM_MODE_CONNECT || game_mode==DOOM_MODE_LINK)doom_online_roster();
    else
#endif
    for(uint8_t i=0u;i<total;++i) doom_spawn_player(i);
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=frags[i];
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i) doom_projectile_clear(i);
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) doom_puff_clear(i);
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
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const int16_t ss=doom_sin10(p->angle);
    const int16_t cc=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    int32_t best=(int32_t)DOOM_DOOR_USE_RANGE*DOOM_DOOR_USE_RANGE+1;
    uint8_t best_kind=0u,best_value=0u;
    (void)best_value;
    DoomDoorMask best_mask=0u;
    uint32_t best_lift_mask=0u;
#if DOOM_MULTI_LEVEL || DOOM_DOOR_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_TRIGGER_COUNT;++i){
        uint16_t v1,v2;
        const uint8_t door=DOOM_MAP_BYTE(&doom_door_triggers[i].door);
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        DOOM_LOAD_TRIGGER_VERTICES(doom_door_triggers[i],&v1,&v2);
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
#if DOOM_MULTI_LEVEL || DOOM_DOOR_USE_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_USE_GROUP_COUNT;++i){
        uint16_t v1,v2;
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        DOOM_LOAD_TRIGGER_VERTICES(doom_door_use_groups[i],&v1,&v2);
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=3u;
        best_mask=DOOM_READ_DOOR_MASK(&doom_door_use_groups[i].mask);
    }
#endif
#if DOOM_MULTI_LEVEL || DOOM_LIFT_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        uint16_t v1,v2;
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
#if DOOM_EPISODE_NATIVE_HOT
        const uint8_t use=DOOM_MAP_BYTE(&doom_lift_triggers[i].use);
        const uint32_t lmask=DOOM_MAP_DWORD(&doom_lift_triggers[i].mask);
        if(!use) continue;
#else
        const uint8_t fl=DOOM_MAP_BYTE(&doom_lift_triggers[i].flags);
        const uint32_t lmask=(uint32_t)(fl&0x7fu);
        if(!(fl&DOOM_LIFT_TRIGGER_USE)) continue;
#endif
        DOOM_LOAD_TRIGGER_VERTICES(doom_lift_triggers[i],&v1,&v2);
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=2u;best_lift_mask=lmask;
    }
#endif
    if(best_kind==1u){
#if DOOM_MULTI_LEVEL || DOOM_DOOR_COUNT > 0
        doom_open_door(best_value);
#if DOOM_ADPCM4
        if(p==&players[local_slot])audible_door=best_value;
#endif
#endif
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_MOVER,210u);
    }else if(best_kind){
        if(best_kind==2u)doom_activate_lifts(best_lift_mask);
        else doom_open_doors_mask(best_mask);
        if(p==&players[local_slot]) DoomSound_Play(DOOM_SFX_SWITCH_ON,210u);
    }
#if DOOM_ADPCM4
    else if(p==&players[local_slot])DoomSound_Play(DOOM_SFX_UMF,180u);
#endif
}

#if DOOM_MULTI_LEVEL || DOOM_LIFT_TRIGGER_COUNT > 0 || DOOM_DOOR_WALK_GROUP_COUNT > 0 || DOOM_DOOR_SHOOT_GROUP_COUNT > 0 || (DOOM_ENABLE_TELEPORTS && DOOM_TELEPORT_COUNT > 0)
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
#endif

#if DOOM_MULTI_LEVEL || DOOM_LIFT_TRIGGER_COUNT > 0
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        uint16_t v1,v2;
#if DOOM_EPISODE_NATIVE_HOT
        const uint8_t use=DOOM_MAP_BYTE(&doom_lift_triggers[i].use);
        const uint32_t lmask=DOOM_MAP_DWORD(&doom_lift_triggers[i].mask);
        if(use) continue;
#else
        const uint8_t fl=DOOM_MAP_BYTE(&doom_lift_triggers[i].flags);
        const uint32_t lmask=(uint32_t)(fl&0x7fu);
        if(fl&DOOM_LIFT_TRIGGER_USE) continue;
#endif
        DOOM_LOAD_TRIGGER_VERTICES(doom_lift_triggers[i],&v1,&v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_activate_lifts(lmask);
    }
}
#else
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_MULTI_LEVEL || DOOM_DOOR_WALK_GROUP_COUNT > 0
static void doom_check_walk_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_DOOR_WALK_GROUP_COUNT;++i){
        uint16_t v1,v2;
        DOOM_LOAD_TRIGGER_VERTICES(doom_door_walk_groups[i],&v1,&v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_open_doors_mask(DOOM_READ_DOOR_MASK(&doom_door_walk_groups[i].mask));
    }
}
#else
static void doom_check_walk_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_MULTI_LEVEL || DOOM_DOOR_SHOOT_GROUP_COUNT > 0
static void doom_check_shoot_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_DOOR_SHOOT_GROUP_COUNT;++i){
        uint16_t v1,v2;
        DOOM_LOAD_TRIGGER_VERTICES(doom_door_shoot_groups[i],&v1,&v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_open_doors_mask(DOOM_READ_DOOR_MASK(&doom_door_shoot_groups[i].mask));
    }
}
#else
static void doom_check_shoot_doors(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_ENABLE_TELEPORTS && (DOOM_MULTI_LEVEL || DOOM_TELEPORT_COUNT > 0)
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
        const uint8_t flags=DOOM_MAP_BYTE(&doom_teleports[i].flags);
        uint16_t v1,v2;
        int32_t sa,sb; int16_t tx,ty; uint16_t ss;
#if DOOM_MULTI_LEVEL
        if(!(flags&1u) && (teleport_used_bits[i>>3]&(uint8_t)(1u<<(i&7u)))) continue;
#else
        const uint16_t bit=(uint16_t)(1u<<i);
        if(!(flags&1u) && (teleport_used_mask&bit)) continue;
#endif
        DOOM_LOAD_TRIGGER_VERTICES(doom_teleports[i],&v1,&v2);
        if(!doom_path_crosses_trigger(ax,ay,bx,by,v1,v2)) continue;
        sa=doom_teleport_line_side(ax,ay,v1,v2);sb=doom_teleport_line_side(bx,by,v1,v2);
        /* Standard Doom teleports are crossed from the line's front side. */
        if(sa<=0 || sb>0) continue;
#if DOOM_TELEPORT_POINT_PACKED
        doom_load_point20_full(&doom_teleports[i].b0,&tx,&ty);
#else
        tx=(int16_t)DOOM_MAP_WORD(&doom_teleports[i].x);
        ty=(int16_t)DOOM_MAP_WORD(&doom_teleports[i].y);
#endif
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
        p->angle=(uint16_t)((uint16_t)DOOM_MAP_BYTE(&doom_teleports[i].angle)<<2);
        doom_spawn_puff_full(tx,ty,p->z88,14u);
        if(!(flags&1u)){
#if DOOM_MULTI_LEVEL
            teleport_used_bits[i>>3]|=(uint8_t)(1u<<(i&7u));
#else
            teleport_used_mask|=bit;
#endif
        }
        if(slot==local_slot){
            view_shear_q4=0;
#if DOOM_ADPCM4
            DoomSound_Play(DOOM_SFX_TELEPORT,255u);
#endif
        }
        return;
    }
}
#else
static void doom_check_walk_teleports(uint8_t slot,int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)slot;(void)ax;(void)ay;(void)bx;(void)by; }
#endif

#if DOOM_EXTERNAL_SUPPORT
static uint8_t doom_support_trace_cell(uint8_t cx,uint8_t cy,
                                       int16_t ax,int16_t ay,int16_t rx,int16_t ry,
                                       int32_t minx,int32_t maxx,int32_t miny,int32_t maxy)
{
    const uint16_t cell=(uint16_t)((uint16_t)cy*DOOM_SUPPORT_BLOCK_WIDTH+(uint16_t)cx);
    const uint16_t rel=doom_support_read16((uint16_t)(DOOM_SUPPORT_BLOCK_INDEX_OFS+(uint16_t)(cell<<1)));
    uint16_t addr=(uint16_t)(DOOM_SUPPORT_BLOCK_DATA_OFS+rel);
    uint8_t count=SpiRamReadU8(0u,addr++),left=0u,pos=0u;
    uint16_t edges[4];
    while(count--){
        /* Immutable map records: fetch at most four edges, closing the SPI
         * transaction before testing geometry or allowing an early return.
         * Include this iteration in the remaining-record count. */
        if(!left){
            left=count<4u?(uint8_t)(count+1u):4u;
            SpiRamReadInto(0u,addr,edges,(uint16_t)(left*2u));
            addr=(uint16_t)(addr+left*2u);pos=0u;
        }
        const uint16_t ep=edges[pos++];--left;
        const uint8_t dc=(uint8_t)(ep>>11);
        const uint8_t door=dc?(uint8_t)(dc-1u):0xffu;
        uint16_t v1,v2;
        int16_t x1,y1,x2,y2,sx,sy;
        int32_t den,num,unum;
        if(door!=0xffu && doom_door_passable(door)) continue;
        doom_load_seg_vertices((uint16_t)(ep&0x07ffu),&v1,&v2);
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        if(maxx < (x1<x2?x1:x2) || minx > (x1>x2?x1:x2) ||
           maxy < (y1<y2?y1:y2) || miny > (y1>y2?y1:y2)) continue;
        sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
        den=(int32_t)rx*sy-(int32_t)ry*sx;
        if(!den) continue;
        num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
        unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
        if(den<0){den=-den;num=-num;unum=-unum;}
        if(num<0 || num>den || unum<0 || unum>den) continue;
        /* Existing callers only ask whether a blocker occurs before
         * t=1020/1024. This is exactly floor(num*1024/den)<1020, but
         * avoids the 32-bit divide on AVR. */
        if((uint32_t)num < (uint32_t)den-((uint32_t)den>>8)){
            return 1u;
        }
    }
    return 0u;
}
#endif

static uint16_t doom_trace_world_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                     int16_t *hx,int16_t *hy)
{
#if DOOM_EXTERNAL_SUPPORT
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    const int32_t minx=(ax<bx?ax:bx),maxx=(ax>bx?ax:bx);
    const int32_t miny=(ay<by?ay:by),maxy=(ay>by?ay:by);
    int16_t x0=(int16_t)((minx-DOOM_SUPPORT_BLOCK_ORIGIN_X)>>DOOM_SUPPORT_BLOCK_SHIFT);
    int16_t x1=(int16_t)((maxx-DOOM_SUPPORT_BLOCK_ORIGIN_X)>>DOOM_SUPPORT_BLOCK_SHIFT);
    int16_t y0=(int16_t)((miny-DOOM_SUPPORT_BLOCK_ORIGIN_Y)>>DOOM_SUPPORT_BLOCK_SHIFT);
    int16_t y1=(int16_t)((maxy-DOOM_SUPPORT_BLOCK_ORIGIN_Y)>>DOOM_SUPPORT_BLOCK_SHIFT);
    (void)hx;(void)hy;
    if(!doom_support_ready) return 0u;
    if(x1<0 || y1<0 || x0>=(int16_t)DOOM_SUPPORT_BLOCK_WIDTH || y0>=(int16_t)DOOM_SUPPORT_BLOCK_HEIGHT) return 1025u;
    if(x0<0) x0=0;
    if(y0<0) y0=0;
    if(x1>=(int16_t)DOOM_SUPPORT_BLOCK_WIDTH) x1=(int16_t)(DOOM_SUPPORT_BLOCK_WIDTH-1u);
    if(y1>=(int16_t)DOOM_SUPPORT_BLOCK_HEIGHT) y1=(int16_t)(DOOM_SUPPORT_BLOCK_HEIGHT-1u);
    for(int16_t yy=y0;yy<=y1;++yy) for(int16_t xx=x0;xx<=x1;++xx)
        if(doom_support_trace_cell((uint8_t)xx,(uint8_t)yy,ax,ay,rx,ry,minx,maxx,miny,maxy)) return 0u;
    return 1025u;
#else

    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint16_t best=1025u;
#if DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && (DOOM_COLLISION_DELTA_PACKED || DOOM_COLLISION_NIBBLE_PACKED || DOOM_COLLISION_PAIR_PACKED || DOOM_COLLISION_QUAD_PACKED)
    uint8_t collision_door_cursor=0u;
#endif
#if DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && (DOOM_COLLISION_DELTA_PACKED || DOOM_COLLISION_PAIR_PACKED || DOOM_COLLISION_QUAD_PACKED)
    uint16_t collision_segref=0u;
#endif
#if DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && DOOM_COLLISION_PAIR_PACKED
    uint8_t collision_delta_cursor=0u;
#endif
#if DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && DOOM_COLLISION_QUAD_PACKED
    uint8_t collision_delta_cursor=0u;
  #if DOOM_COLLISION_DOOR_EDGE_COUNT > 0
    uint16_t collision_next_door=DOOM_MAP_BYTE(&doom_collision_door_pos_deltas[0]);
  #endif
#endif
    for(uint16_t i=0;i<DOOM_COLLISION_EDGE_COUNT;++i){
#if DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && DOOM_COLLISION_QUAD_PACKED
        const uint8_t ce=DOOM_MAP_BYTE(&doom_collision_edges[i>>2]);
        const uint8_t code=(uint8_t)((ce>>((i&3u)<<1))&3u);
        const uint8_t delta=(code<3u)?(uint8_t)(code+1u):DOOM_MAP_BYTE(&doom_collision_delta_exceptions[collision_delta_cursor++]);
        collision_segref=(uint16_t)(collision_segref+delta);
        uint8_t door=0xffu;
  #if DOOM_COLLISION_DOOR_EDGE_COUNT > 0
        if(i==collision_next_door){
            door=DOOM_MAP_BYTE(&doom_collision_doors[collision_door_cursor]);
            if(++collision_door_cursor<DOOM_COLLISION_DOOR_EDGE_COUNT)
                collision_next_door=(uint16_t)(collision_next_door+DOOM_MAP_BYTE(&doom_collision_door_pos_deltas[collision_door_cursor]));
        }
  #endif
        uint16_t v1,v2;
        doom_load_seg_vertices(collision_segref,&v1,&v2);
#elif DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && DOOM_COLLISION_PAIR_PACKED
        const uint8_t ce=DOOM_MAP_BYTE(&doom_collision_edges[i>>1]);
        uint8_t delta=(i&1u)?(uint8_t)((ce>>3)&0x07u):(uint8_t)(ce&0x07u);
        if(delta==7u) delta=DOOM_MAP_BYTE(&doom_collision_delta_exceptions[collision_delta_cursor++]);
        collision_segref=(uint16_t)(collision_segref+delta);
        const uint8_t door=(ce&(i&1u?0x80u:0x40u))?DOOM_MAP_BYTE(&doom_collision_doors[collision_door_cursor++]):0xffu;
        uint16_t v1,v2;
        doom_load_seg_vertices(collision_segref,&v1,&v2);
#elif DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && DOOM_COLLISION_DELTA_PACKED
        const uint8_t ce=DOOM_MAP_BYTE(&doom_collision_edges[i]);
        collision_segref=(uint16_t)(collision_segref+(ce&0x7fu));
        const uint8_t door=(ce&0x80u)?DOOM_MAP_BYTE(&doom_collision_doors[collision_door_cursor++]):0xffu;
        uint16_t v1,v2;
        doom_load_seg_vertices(collision_segref,&v1,&v2);
#elif DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED && DOOM_COLLISION_NIBBLE_PACKED
        uint8_t ch=DOOM_MAP_BYTE(&doom_collision_hi[i>>1]);
        if(i&1u) ch>>=4;
        const uint16_t segref=(uint16_t)DOOM_MAP_BYTE(&doom_collision_edges[i]) |
                              ((uint16_t)(ch&0x07u)<<8);
        const uint8_t door=(ch&0x08u)?DOOM_MAP_BYTE(&doom_collision_doors[collision_door_cursor++]):0xffu;
        uint16_t v1,v2;
        doom_load_seg_vertices(segref,&v1,&v2);
#elif DOOM_COMPACT_MAP && DOOM_COLLISION_SEGREF_PACKED
        const uint16_t ep=DOOM_MAP_WORD(&doom_collision_edges[i]);
        const uint8_t dc=(uint8_t)(ep>>11);
        const uint8_t door=dc?(uint8_t)(dc-1u):0xffu;
        uint16_t v1,v2;
        doom_load_seg_vertices((uint16_t)(ep&0x07ffu),&v1,&v2);
#elif DOOM_COMPACT_MAP
        const uint32_t ep=(uint32_t)DOOM_MAP_BYTE(&doom_collision_edges[i].b0) |
                          ((uint32_t)DOOM_MAP_BYTE(&doom_collision_edges[i].b1)<<8) |
                          ((uint32_t)DOOM_MAP_BYTE(&doom_collision_edges[i].b2)<<16)
#if DOOM_WIDE_DOORS
                          | ((uint32_t)DOOM_MAP_BYTE(&doom_collision_edges[i].b3)<<24)
#endif
                          ;
#if DOOM_WIDE_DOORS
        const uint8_t dc=(uint8_t)((ep>>20)&0x1fu);
#else
        const uint8_t dc=(uint8_t)((ep>>20)&0x0fu);
#endif
        const uint8_t door=dc?(uint8_t)(dc-1u):0xffu;
        const uint16_t v1=(uint16_t)(ep&0x03ffu);
        const uint16_t v2=(uint16_t)((ep>>10)&0x03ffu);
#else
        const uint8_t door=DOOM_MAP_BYTE(&doom_collision_edges[i].door);
        const uint16_t v1=DOOM_MAP_WORD(&doom_collision_edges[i].v1);
        const uint16_t v2=DOOM_MAP_WORD(&doom_collision_edges[i].v2);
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
    if(best<=1024u){
        if(hx) *hx=(int16_t)(ax+((int32_t)rx*best>>10));
        if(hy) *hy=(int16_t)(ay+((int32_t)ry*best>>10));
    }
    return best;
#endif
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
    for(uint8_t k=0;k<count;++k){
        DoomSegRuntime s;
        int16_t x1,y1,x2,y2,sx,sy,iz;
        int32_t den,num,unum;
        uint16_t t;
        doom_load_seg((uint16_t)(first+k),ssid,&s);doom_apply_dynamic_seg(&s);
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

/* Long hitscan rays can hit a flat floor/ceiling without crossing a linedef.
 * Walk the ray in 1/64-range samples (32 WAD at the 2048-WAD SSG range),
 * tracing each newly entered subsector's segs exactly. This cost occurs only
 * on SSG fire, not during normal rendering. */
static uint16_t doom_trace_shot_3d_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                        int16_t z0,int16_t z1,
                                        int16_t *hx,int16_t *hy,int16_t *hz)
{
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
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i){
        DoomPuff pf;
        doom_puff_read(i,&pf);
        if(!pf.active){
            pf.x88=((int32_t)(x-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
            pf.y88=((int32_t)(y-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
            pf.z88=z88;pf.ttl=ttl;pf.active=kind;
            doom_puff_write(i,&pf);
            return;
        }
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

static __attribute__((noinline)) void doom_sfx_player(uint8_t id,uint8_t slot)
{
    DoomPlayer *p=&players[slot];
    if(slot==local_slot) DoomSound_Play(id,255u);
    else doom_sfx_at(id,doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
}

static inline void doom_video_ddr_write(uint8_t mask)
{
#ifdef __AVR__
    DDRC=mask;
#else
    (void)mask;
#endif
}

static void doom_video_tint_hit(uint8_t damage)
{
    /* 8 VSyncs guarantee a full-red sample plus the seven-step fade. Extra
     * duration is proportional to actual post-armor health damage, capped so a
     * nonlethal hit cannot leave the display red for an excessive interval. */
    uint8_t duration=(uint8_t)(8u+(damage>>1));
    if(duration>32u) duration=32u;
    if(duration>damage_tint_vsyncs) damage_tint_vsyncs=duration;
    doom_video_ddr_write(0x07u); /* BBGGGRRR: 00 000 111 = full red. */
}

static const uint8_t doom_pain_tint_lut[8] PROGMEM={
    0xffu,0xbfu,0x7fu,0x3fu,0x27u,0x17u,0x0fu,0x07u
};

static void doom_video_tint_update(uint8_t elapsed_vsyncs)
{
    uint8_t mask=0xffu;

    /* Title/connect screens are always untinted. A dead local player overrides
     * every fade state and stays full red until the respawn actually occurs. */
    if(game_mode==DOOM_MODE_TITLE || game_mode==DOOM_MODE_CONNECT ||
       !players[local_slot].active){
        damage_tint_vsyncs=0u;
        doom_video_ddr_write(0xffu);
        return;
    }
    if(players[local_slot].respawn_ticks){
        doom_video_ddr_write(0x07u);
        return;
    }

    if(damage_tint_vsyncs){
        damage_tint_vsyncs=(damage_tint_vsyncs>elapsed_vsyncs)?
                           (uint8_t)(damage_tint_vsyncs-elapsed_vsyncs):0u;
        /* DDRC is BBGGGRRR. Keep R=7 throughout, restore G first, then B. */
        mask=pgm_read_byte(&doom_pain_tint_lut[damage_tint_vsyncs<7u?damage_tint_vsyncs:7u]);
    }else if(players[local_slot].muzzle_ticks){
        /* Muzzle flash tint: electric cyan for plasma, warm gold/amber for others. */
        if(players[local_slot].weapon==DOOM_WEAPON_PLASMA) mask=0xf8u;
        else mask=(players[local_slot].muzzle_ticks>=2u)?0x3fu:0x7fu;
    }else if(pickup_notice_ticks>=12u){
        /* Brief classic Doom pickup flash (bright emerald-gold). */
        mask=0x3cu;
    }
    doom_video_ddr_write(mask);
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
    if(victim==local_slot && damage) doom_video_tint_hit(damage);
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
#if DOOM_ADPCM4
        doom_sfx_player((p->frags&1)?DOOM_SFX_DEATH2:DOOM_SFX_DEATH,victim);
#else
        doom_sfx_player(DOOM_SFX_DEATH,victim);
#endif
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

/* Vertical-only classic-style auto-aim. The player yaw is never changed: a
 * target is eligible only when the existing horizontal ray already intersects
 * its collision cylinder. Among those targets, choose the nearest one and pitch
 * toward its vertical center. This runs only when a weapon actually fires. */
#if DOOM_VERTICAL_AUTOAIM
static int8_t doom_vertical_autoaim_pitch(uint8_t slot,int8_t fallback)
{
    const DoomPlayer *p=&players[slot];
    const int16_t ax=doom_pos_full_x(p->x88),ay=doom_pos_full_y(p->y88);
    const int16_t sn=doom_sin10(p->angle);
    const int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    uint16_t best=2049u;
    uint8_t target=0xffu;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        const DoomPlayer *t=&players[i];
        int16_t dx,dy;
        int32_t dot,cross;
        uint16_t dist;
        if(i==slot || !t->active || t->respawn_ticks) continue;
        dx=(int16_t)(doom_pos_full_x(t->x88)-ax);
        dy=(int16_t)(doom_pos_full_y(t->y88)-ay);
        dot=(int32_t)cs*dx+(int32_t)sn*dy;
        if(dot<=0) continue;
        cross=(int32_t)cs*dy-(int32_t)sn*dx;
        if(cross<0) cross=-cross;
        /* cs/sn are 8.8 unit vectors, so this is physical target width, not
         * a magnetic left/right aim cone. */
        if(cross>(int32_t)DOOM_PLAYER_RADIUS_WAD*256L) continue;
        dist=(uint16_t)(dot>>8);
        if(dist && dist<best && dist<=2048u){best=dist;target=i;}
    }
    if(target<DOOM_MAX_PLAYERS){
        const DoomPlayer *t=&players[target];
        const int16_t tx=doom_pos_full_x(t->x88),ty=doom_pos_full_y(t->y88);
        if(!doom_support_rejects_subsectors(player_ss[slot],player_ss[target]) &&
           doom_trace_world_t10(ax,ay,tx,ty,NULL,NULL)>=1020u){
            const int16_t source_z=(int16_t)doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS-
                ((p->weapon==DOOM_WEAPON_ROCKET || p->weapon==DOOM_WEAPON_PLASMA)?1:0);
            return doom_clamp_pitch_q4(
                ((int32_t)((int16_t)doom_player_z_ps(t)+(DOOM_PLAYER_HEIGHT_PS/2)-source_z)*8192L)/
                ((int32_t)best*5L));
        }
    }
    return fallback;
}
#endif

static void doom_fire_ssg(uint8_t slot,int8_t shot_pitch_q4)
{
    /* Ten representative pellets rather than Doom's full twenty. Horizontal
     * spread remains broad, but each pellet also has a meaningful vertical
     * offset so the blast is a true 2-D cone instead of a flat fan.
     *
     * Ten 20-point representative pellets give exactly 200 damage when the
     * complete point-blank blast connects. The original weapon used more
     * pellets with per-pellet variation; this preserves its practical average
     * while halving the trace count. */
    DoomPlayer *p=&players[slot];
    const uint8_t spread_phase=(uint8_t)((sim_frame>>1)+(uint16_t)slot*5u);
    const int16_t ax=doom_pos_full_x(p->x88),ay=doom_pos_full_y(p->y88);
    const int16_t z0=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS)<<8);
    uint8_t damage[DOOM_MAX_PLAYERS]={0u,0u,0u,0u};
    for(uint8_t i=0;i<10u;++i){
        /* Horizontal offsets form a symmetric ~22.5-degree fan. Vertical offsets
         * use a cheap deterministic permutation that changes from shot to shot
         * but is shared identically by link peers. */
        const int8_t hs=(int8_t)((int16_t)i*7-32+(i>=5u));
        const int8_t vs=(int8_t)((int8_t)((uint8_t)(i*13u+spread_phase)&15u)-8);
        const uint16_t a=doom_angle_add(p->angle,hs);
        const int8_t pitch=doom_clamp_pitch_q4((int16_t)shot_pitch_q4+vs);
        const int16_t sn=doom_sin10(a);
        const int16_t cs=doom_sin10(doom_angle_add(a,DOOM_ANGLE_QUARTER));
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
        if(tp<tw && target<DOOM_MAX_PLAYERS)
            damage[target]=(uint8_t)(damage[target]+20u);
        else if(tw<=1024u) doom_spawn_puff_full(hx,hy,hz,12u);
    }
    for(uint8_t target=0u;target<DOOM_MAX_PLAYERS;++target) if(damage[target]){
        DoomPlayer *t=&players[target];
        doom_spawn_effect_full(doom_pos_full_x(t->x88),doom_pos_full_y(t->y88),
            (int16_t)((doom_player_z_ps(t)+(DOOM_PLAYER_HEIGHT_PS/2))<<8),8u,DOOM_FX_PLAYER_HIT);
        if(slot==local_slot && !players[target].spawn_protect) hitmarker_ticks=3u;
        doom_damage_player(target,damage[target],slot);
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
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i) if(!doom_projectile_is_active(i)){
        DoomProjectile pr;
        pr.x88=p->x88+((int32_t)cs*24/8);
        pr.y88=p->y88+((int32_t)sn*24/8);
        pr.angle=p->angle;
        pr.z88=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS-1)<<8);
        pr.pitch_q4=doom_clamp_pitch_q4(shot_pitch_q4);
        pr.type=type;pr.owner=slot;
        pr.ttl=(type==DOOM_PROJECTILE_ROCKET)?120u:90u;
        pr.ss=(DoomSsId)doom_find_subsector_xy(doom_pos_full_x(pr.x88),doom_pos_full_y(pr.y88));
        pr.active=1u;
        doom_projectile_write(i,&pr);
        break;
    }
    doom_sfx_player((type==DOOM_PROJECTILE_ROCKET)?DOOM_SFX_ROCKET:DOOM_SFX_PLASMA,slot);
    p->cooldown=(type==DOOM_PROJECTILE_ROCKET)?DOOM_ROCKET_COOLDOWN:DOOM_PLASMA_COOLDOWN;
    p->muzzle_ticks=(type==DOOM_PROJECTILE_ROCKET)?5u:3u;
}

static void doom_fire_weapon(uint8_t slot,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    const uint8_t cost=(p->weapon==DOOM_WEAPON_SSG)?2u:1u;
    if(p->cooldown) return; /* Dead players return before input reaches firing. */
    const uint16_t ammo=doom_ammo(p,p->weapon);
    if(!(p->owned&DOOM_WEAPON_BIT(p->weapon)) || ammo<cost){
        p->weapon=doom_next_owned_weapon(p,p->weapon,1u);
        if(slot==local_slot) desired_weapon=p->weapon;
        return;
    }
    /* Bot aim already models skill-dependent vertical error. Do not erase that
     * error with the human assist; direct-link players both receive auto-aim. */
#if DOOM_VERTICAL_AUTOAIM
    if(game_mode!=DOOM_MODE_BOT || slot==0u)
        shot_pitch_q4=doom_vertical_autoaim_pitch(slot,shot_pitch_q4);
#endif
    doom_set_ammo(p,p->weapon,ammo-cost);
    if(p->weapon==DOOM_WEAPON_SSG) doom_fire_ssg(slot,shot_pitch_q4);
    else if(p->weapon==DOOM_WEAPON_ROCKET) doom_spawn_projectile(slot,DOOM_PROJECTILE_ROCKET,shot_pitch_q4);
    else if(p->weapon==DOOM_WEAPON_PLASMA) doom_spawn_projectile(slot,DOOM_PROJECTILE_PLASMA,shot_pitch_q4);
    else doom_fire_chaingun(slot,shot_pitch_q4);
}

static void doom_projectile_impact(DoomProjectile *pr,int16_t hx,int16_t hy,int16_t hz88)
{
    doom_spawn_effect_full(hx,hy,hz88,
                           (pr->type==DOOM_PROJECTILE_ROCKET)?20u:8u,
                           (pr->type==DOOM_PROJECTILE_ROCKET)?DOOM_FX_ROCKET:DOOM_FX_PLASMA);
    if(pr->type==DOOM_PROJECTILE_ROCKET)doom_sfx_at(DOOM_SFX_EXPLODE,hx,hy);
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
        DoomProjectile prbuf;
        DoomProjectile *pr=&prbuf;
        uint8_t target;
        int16_t sn,cs,ax,ay,bx,by,hx=0,hy=0,hz=0,z0,z1;
        uint8_t speed;
        if(!doom_projectile_is_active(i)) continue;
        doom_projectile_read(i,pr);
        if(!pr->active){doom_projectile_clear(i);continue;}
        if(pr->ttl==0u){pr->active=0u;doom_projectile_write(i,pr);continue;}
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
                doom_projectile_write(i,pr);
                continue;
            }
            {
                const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(newss)<<8);
                const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(newss)<<8);
                if(z1<=floor88 || z1>=ceil88){
                    doom_projectile_impact(pr,bx,by,(z1<=floor88)?floor88:ceil88);
                    doom_projectile_write(i,pr);
                    continue;
                }
            }
            pr->ss=(DoomSsId)newss;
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
                    if(pr->type==DOOM_PROJECTILE_ROCKET)doom_sfx_at(DOOM_SFX_EXPLODE,ix,iy);
                }
                pr->active=0u;
            }
        }
        doom_projectile_write(i,pr);
    }
}

static void doom_update_puffs(void)
{
    if(hitmarker_ticks) --hitmarker_ticks;
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i){
        DoomPuff pf;
        doom_puff_read(i,&pf);
        if(!pf.active) continue;
        if(pf.ttl) pf.ttl=(pf.ttl>2u)?(uint8_t)(pf.ttl-2u):0u;
        if(!pf.ttl) pf.active=0u;
        doom_puff_write(i,&pf);
    }
}

static __attribute__((noinline)) void doom_apply_player_input(uint8_t slot,uint8_t input,uint8_t aux,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    const uint8_t weapon=(uint8_t)(aux&DA_WEAPON_MASK);
    const uint8_t jump=(uint8_t)(aux&DA_JUMP);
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
    if((aux&DA_WEAPON_MASK)!=(prev_aux[slot]&DA_WEAPON_MASK) && (p->owned&DOOM_WEAPON_BIT(weapon))) p->weapon=weapon;
    if(p->spawn_protect) p->spawn_protect--;
    if(p->cooldown){
        p->cooldown=(p->cooldown>2u)?(uint8_t)(p->cooldown-2u):0u;
        /* SSG mechanics are tied to the deterministic cooldown, so both link
         * peers see the same fire -> open -> load -> close sequence without
         * adding animation state to DoomPlayer. */
        if(p->weapon==DOOM_WEAPON_SSG){
            if(p->cooldown==DOOM_SSG_OPEN_AT) doom_sfx_player(DOOM_SFX_SSG_OPEN,slot);
            else if(p->cooldown==DOOM_SSG_LOAD_AT) doom_sfx_player(DOOM_SFX_SSG_LOAD,slot);
            else if(p->cooldown==DOOM_SSG_CLOSE_AT) doom_sfx_player(DOOM_SFX_SSG_CLOSE,slot);
        }
    }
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
            if(game_mode==DOOM_MODE_BOT && slot>0u){
                if(bot_skill==DOOM_BOT_SKILL_EASY) step=(int16_t)(step/2);
                else if(bot_skill==DOOM_BOT_SKILL_NORMAL) step=(int16_t)(((int32_t)step*3)/4);
                if(step==0) step=(input&DI_TURN_R)?-1:1;
            }
            p->angle=doom_angle_add(p->angle,step);
        }else turn_hold[slot]=0u;
        /* High nibble is a signed four-bit fine yaw delta. Mouse movement is
         * sampled once per VSYNC and therefore remains deterministic in link play. */
        {
            int8_t fine=(int8_t)(aux>>DA_TURN_SHIFT);
            if(fine&0x08) fine=(int8_t)(fine-16);
            if(fine) p->angle=doom_angle_add(p->angle,(int16_t)((int16_t)fine<<DOOM_MOUSE_TURN_SHIFT));
        }
    }
    if(pressed&DI_USE) doom_use_world_player(p);
    if(jump_pressed && p->on_ground){
#if DOOM_ADPCM4
        if(slot==local_slot)doom_sfx_player(DOOM_SFX_JUMP,slot);
#endif
        p->vz88=DOOM_JUMP_VEL88;
        p->on_ground=0u;
    }
    {
        const int16_t sn=doom_sin10(p->angle);
        const int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
        /* One swept move covers two 60 Hz collision intervals while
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
        if(game_mode==DOOM_MODE_BOT && slot>0u){
            if(bot_skill==DOOM_BOT_SKILL_EASY){dx=(int16_t)(((int32_t)dx*3)/4);dy=(int16_t)(((int32_t)dy*3)/4);}
            else if(bot_skill==DOOM_BOT_SKILL_NORMAL){dx=(int16_t)(((int32_t)dx*7)/8);dy=(int16_t)(((int32_t)dy*7)/8);}
        }
        if(dx||dy) doom_try_move_player(slot,dx,dy);
    }
    doom_update_player_z(p);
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
    if(game_mode==DOOM_MODE_LINK)doom_apply_player_input(1u,in1,aux1,pitch1);
    for(uint8_t bi=0u;bi<bot_count;++bi){
        if(game_mode==DOOM_MODE_LINK){
            const uint8_t *b=SerialLink_ReadBotInput(link_frame,bi!=local_slot);
            doom_apply_player_input((uint8_t)(bi+2u),b[0],b[1],(int8_t)b[2]);
        }else doom_apply_player_input((uint8_t)(bi+1u),bot_input[bi],bot_aux[bi],bot_pitch_q4[bi]);
    }
    doom_update_doors(2u);
    doom_update_projectiles();
    doom_update_puffs();
    doom_update_pickups();
#if WITH_LINK_CHAT
    if(chat_remote_ttl) chat_remote_ttl=(chat_remote_ttl>2u)?(uint8_t)(chat_remote_ttl-2u):0u;
#endif
}

#if DOOM_UZENET
static void doom_online_roster(void){
    const uint8_t mask=DoomNetMask();
    for(uint8_t slot=0;slot<4;slot++){
        if(!(mask&(1u<<slot)))players[slot].active=0;
        else if(!players[slot].active)doom_spawn_player(slot);
    }
}
static void doom_sim_tick_online(const uint8_t *pads){
    uint8_t humans=DoomNetMask();
    doom_online_roster();
    if(match_over){
        for(uint8_t slot=0;slot<4;slot++)if((humans&(1u<<slot)) && (pads[slot*3]&DI_USE)){
            doom_zero_scores_and_reset();break;
        }
        return;
    }
    doom_update_lifts();
    for(uint8_t slot=0;slot<4;slot++){
        if(humans&(1u<<slot))doom_apply_player_input(slot,pads[slot*3],pads[slot*3+1],(int8_t)pads[slot*3+2]);
    }
    doom_update_doors(2u);doom_update_projectiles();doom_update_puffs();doom_update_pickups();
}
#endif

static void doom_sim_tick_bots(uint8_t human_in,uint8_t human_aux,int8_t human_pitch)
{
    doom_sim_tick(human_in,human_aux,human_pitch,0u,0u,0);
}

static int8_t doom_clamp_turn_code(int16_t v)
{
    if(v>7) return 7;
    if(v<-8) return -8;
    return (int8_t)v;
}

/* The signed aux nibble carries mouse yaw in units of 4 angle steps
 * (4 x 0.35 deg), so one 30 Hz tick can turn up to ~11 deg (~340 deg/s).
 * The sub-unit remainder stays pending, so no motion is lost. */
static int8_t doom_take_mouse_turn(int16_t *pending)
{
    int16_t v=*pending;
    if(v<0) v=(int16_t)(v+((1<<DOOM_MOUSE_TURN_SHIFT)-1)); /* round toward zero */
    const int8_t mt=doom_clamp_turn_code((int16_t)(v>>DOOM_MOUSE_TURN_SHIFT));
    *pending=(int16_t)(*pending-(int16_t)((int16_t)mt<<DOOM_MOUSE_TURN_SHIFT));
    return mt;
}

static uint8_t doom_encode_input(uint16_t pad,uint16_t kb)
{
    uint8_t v=0u;
    if(pad&BTN_UP) v|=DI_FWD;
    if(pad&BTN_DOWN) v|=DI_BACK;
    if(doom_super_mouse_mode()){
        if(pad&BTN_LEFT) v|=DI_STRAFE_L;
        if(pad&BTN_RIGHT) v|=DI_STRAFE_R;
    }else{
        if(pad&BTN_LEFT) v|=DI_TURN_L;
        if(pad&BTN_RIGHT) v|=DI_TURN_R;
    }
    if((pad&BTN_SL) && !doom_super_mouse_mode()) v|=DI_STRAFE_L;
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
                                              BTN_SL|BTN_SR|BTN_A|BTN_B|BTN_X|BTN_Y|BTN_SELECT);
    uint8_t jump=(uint8_t)((pad&BTN_X)!=0u || ((pad&BTN_SL) && doom_super_mouse_mode()));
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

/* Human-like combat movement.  A bot chooses a short strafe/rest phase only
 * when the previous phase expires.  Crucially this looks only at skill + the
 * bot RNG: it never reads the opponent's facing, pitch, crosshair, or fire
 * state, so it cannot react to being aimed at.  Thresholds are 20/40/70%. */
static uint8_t doom_bot_combat_strafe(uint8_t bi)
{
    uint8_t state=bot_strafe_state[bi];
    uint8_t left=(uint8_t)(state&0x0fu);
    if(left){
        state=(uint8_t)((state&0xf0u)|(uint8_t)(left-1u));
        bot_strafe_state[bi]=state;
    }else{
        const uint8_t roll=doom_bot_rand8(bi);
        const uint8_t shape=doom_bot_rand8(bi);
        const uint8_t threshold=bot_skill==DOOM_BOT_SKILL_EASY?51u:
                                bot_skill==DOOM_BOT_SKILL_NORMAL?102u:179u;
        /* Current decision plus 1..4 future decisions = 2..5 decisions per
         * phase.  Direction is chosen independently of the duty roll. */
        state=(uint8_t)(1u+((shape>>1)&3u));
        if(roll<threshold) state|=0x10u;
        if(shape&1u) state|=0x20u;
        bot_strafe_state[bi]=state;
    }
    if(!(state&0x10u)) return 0u;
    return (state&0x20u)?DI_STRAFE_R:DI_STRAFE_L;
}

static uint8_t doom_bot_slot(uint8_t bi){
#if DOOM_UZENET
    return bi+1u;
#else
    return (uint8_t)(bi+(game_mode==DOOM_MODE_BOT?1u:2u));
#endif
}

static void doom_bot_reset(void)
{
    bot_pending_input_actions=bot_pending_aux_actions=0u;bot_mouse_turn_pending=0;bot_decision_cursor=0u;bot_ai_budget=0u;
    for(uint8_t bi=0u;bi<DOOM_MAX_BOTS;++bi){
        const uint8_t slot=doom_bot_slot(bi);
        bot_input[bi]=0u;bot_aux[bi]=DOOM_WEAPON_SSG;bot_pitch_q4[bi]=0;
        bot_waypoint[bi]=(DOOM_DM_START_COUNT>1u)?(uint8_t)((bi+1u)%DOOM_DM_START_COUNT):0u;
        bot_stuck[bi]=0u;bot_decision_ticks[bi]=bi;
        bot_has_los[bi]=0u;bot_los_ticks[bi]=0u;bot_strafe_state[bi]=0u;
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

static uint8_t doom_nav_sector_for_xy(int16_t x,int16_t y)
{
    const uint16_t ss=doom_find_subsector_xy(x,y);
    return doom_subsector_sector_id(ss);
}

static __attribute__((noinline)) uint8_t doom_bot_remember_goal(uint8_t bi,int16_t x,int16_t y)
{
    bot_goal_x[bi]=x;bot_goal_y[bi]=y;
    const uint8_t sector=doom_nav_sector_for_xy(x,y);
    bot_goal_sector[bi]=sector;bot_goal_ttl[bi]=90u;
    return sector;
}

static void doom_bot_line_midpoint(uint16_t v1,uint16_t v2,int16_t *x,int16_t *y)
{
    int16_t x1,y1,x2,y2;
    doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
    *x=(int16_t)(((int32_t)x1+x2)/2);*y=(int16_t)(((int32_t)y1+y2)/2);
}

static uint8_t doom_nav_neighbour(uint16_t id)
{
#if DOOM_EXTERNAL_SUPPORT
    const uint16_t stride=(doom_support_flags&DOOM_SUPPORT_FLAG_NATIVE_NAV)?5u:3u;
    return SpiRamReadU8(0u,(uint16_t)(DOOM_SUPPORT_NAV_EDGE_OFS+(uint16_t)(id*stride)));
#else
    return DOOM_MAP_BYTE(&doom_nav_edges[id].neighbour);
#endif
}

static void doom_nav_load_edge(uint16_t id,uint8_t *neighbour,int16_t *x,int16_t *y)
{
#if DOOM_EXTERNAL_SUPPORT
    const uint8_t native=(uint8_t)(doom_support_flags&DOOM_SUPPORT_FLAG_NATIVE_NAV);
    const uint8_t stride=native?5u:3u;
    uint8_t record[5];
    SpiRamReadInto(0u,(uint16_t)(DOOM_SUPPORT_NAV_EDGE_OFS+id*stride),record,stride);
    *neighbour=record[0];
    if(native){
        const uint16_t ux=(uint16_t)record[1]|((uint16_t)record[2]<<8);
        const uint16_t uy=(uint16_t)record[3]|((uint16_t)record[4]<<8);
        *x=(int16_t)ux;*y=(int16_t)uy;
    }else{
        const uint16_t ref=(uint16_t)record[1]|((uint16_t)record[2]<<8);
        if(ref&0x0800u){
            const uint16_t ei=(uint16_t)(ref&0x07ffu);
            const uint16_t pa=(uint16_t)(DOOM_SUPPORT_NAV_EXCEPTION_OFS+(uint16_t)(ei*3u));
            SpiRamReadInto(0u,pa,record,3u);
            const uint32_t q=(uint32_t)record[0]|((uint32_t)record[1]<<8)|((uint32_t)record[2]<<16);
            *x=(int16_t)(DOOM_MAP_CENTER_X+doom_sign10((uint16_t)q)*DOOM_RUNTIME_PRESCALE);
            *y=(int16_t)(DOOM_MAP_CENTER_Y+doom_sign10((uint16_t)(q>>10))*DOOM_RUNTIME_PRESCALE);
        }else{
            uint16_t v1,v2;
            doom_load_seg_vertices(ref,&v1,&v2);
            doom_bot_line_midpoint(v1,v2,x,y);
        }
    }
#else
    *neighbour=DOOM_MAP_BYTE(&doom_nav_edges[id].neighbour);
#if DOOM_NAV_SEGREF_PACKED
    {
      #if DOOM_NAV_REF_NIBBLE_PACKED
        uint8_t h=DOOM_MAP_BYTE(&doom_nav_ref_hi[id>>1]);
        if(id&1u) h>>=4;
        const uint16_t ref=(uint16_t)DOOM_MAP_BYTE(&doom_nav_edges[id].reflo) |
                           ((uint16_t)(h&0x0fu)<<8);
      #else
        const uint16_t ref=(uint16_t)DOOM_MAP_BYTE(&doom_nav_edges[id].b0) |
                           ((uint16_t)DOOM_MAP_BYTE(&doom_nav_edges[id].b1)<<8);
      #endif
        if(ref&0x0800u){
            const uint16_t ei=(uint16_t)(ref&0x07ffu);
            doom_load_point20_full(&doom_nav_exceptions[ei].b0,x,y);
        }else{
            uint16_t v1,v2;
            doom_load_seg_vertices(ref,&v1,&v2);
            doom_bot_line_midpoint(v1,v2,x,y);
        }
    }
#else
    {
        const uint32_t q=(uint32_t)DOOM_MAP_BYTE(&doom_nav_edges[id].b0) |
                         ((uint32_t)DOOM_MAP_BYTE(&doom_nav_edges[id].b1)<<8) |
                         ((uint32_t)DOOM_MAP_BYTE(&doom_nav_edges[id].b2)<<16);
        *x=(int16_t)(DOOM_MAP_CENTER_X + doom_sign10((uint16_t)q)*DOOM_RUNTIME_PRESCALE);
        *y=(int16_t)(DOOM_MAP_CENTER_Y + doom_sign10((uint16_t)(q>>10))*DOOM_RUNTIME_PRESCALE);
    }
#endif
#endif
}

static uint8_t __attribute__((unused)) doom_bot_door_for_sector(uint8_t sector)
{
#if DOOM_MULTI_LEVEL || DOOM_DOOR_COUNT > 0
  #if DOOM_EPISODE_NATIVE_HOT
    if(sector<DOOM_SECTOR_COUNT) return DOOM_MAP_BYTE(&doom_sector_door[sector]);
  #elif DOOM_FAST_SEG_HOTPATH
    if(sector<DOOM_SECTOR_COUNT){
      #if DOOM_WIDE_DOORS
        const uint8_t d=DOOM_MAP_BYTE(&doom_hot_sectors[sector].door);
      #else
        const uint8_t d=(uint8_t)(DOOM_MAP_BYTE(&doom_hot_sectors[sector].mover)&0x0fu);
      #endif
        if(d) return (uint8_t)(d-1u);
    }
  #elif DOOM_MOVER_SECTOR_DERIVED && DOOM_SS_SECTOR_PROFILED
    if(sector<DOOM_SECTOR_COUNT){
        const uint8_t pi=DOOM_MAP_BYTE(&doom_sector_profile_id[sector]);
      #if DOOM_WIDE_DOORS
        const uint8_t d=doom_ss_profile_door_for(pi);
      #else
        const uint8_t d=(uint8_t)(doom_ss_profile_mover_for(pi)&0x0fu);
      #endif
        if(d) return (uint8_t)(d-1u);
    }
  #else
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i)
        if(DOOM_MAP_BYTE(&doom_doors[i].sector)==sector) return i;
  #endif
#else
    (void)sector;
#endif
    return 0xffu;
}

#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
static uint8_t doom_bot_lift_for_sector(uint8_t sector)
{
#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
  #if DOOM_EPISODE_NATIVE_HOT
    if(sector<DOOM_SECTOR_COUNT) return DOOM_MAP_BYTE(&doom_sector_lift[sector]);
  #elif DOOM_FAST_SEG_HOTPATH
    if(sector<DOOM_SECTOR_COUNT){
        const uint8_t l=(uint8_t)((DOOM_MAP_BYTE(&doom_hot_sectors[sector].mover)>>4)&0x07u);
        if(l) return (uint8_t)(l-1u);
    }
  #elif DOOM_MOVER_SECTOR_DERIVED && DOOM_SS_SECTOR_PROFILED
    if(sector<DOOM_SECTOR_COUNT){
        const uint8_t pi=DOOM_MAP_BYTE(&doom_sector_profile_id[sector]);
        const uint8_t l=(uint8_t)((doom_ss_profile_mover_for(pi)>>4)&0x07u);
        if(l) return (uint8_t)(l-1u);
    }
  #else
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i)
        if(DOOM_MAP_BYTE(&doom_lifts[i].sector)==sector) return i;
  #endif
#else
    (void)sector;
#endif
    return 0xffu;
}
#endif

#if DOOM_TRIGGER_SEGREF_PACKED
static void __attribute__((unused)) doom_bot_consider_trigger(uint16_t ref,uint8_t action,
                                      int16_t bx,int16_t by,uint16_t *best,
                                      uint8_t *best_action,int16_t *tx,int16_t *ty,uint8_t *tsec)
{
    uint16_t v1,v2;int16_t x,y;uint16_t d;
    doom_load_trigger_vertices(ref,&v1,&v2);
#else
static void __attribute__((unused)) doom_bot_consider_trigger(uint16_t v1,uint16_t v2,uint8_t action,
                                      int16_t bx,int16_t by,uint16_t *best,
                                      uint8_t *best_action,int16_t *tx,int16_t *ty,uint8_t *tsec)
{
    int16_t x,y;uint16_t d;
#endif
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

#if DOOM_TRIGGER_SEGREF_PACKED
#define DOOM_BOT_CONSIDER_TRIGGER(row,action,bx,by,best,besta,tx,ty,tsec) \
    doom_bot_consider_trigger(DOOM_MAP_WORD(&(row).ref),(action),(bx),(by),(best),(besta),(tx),(ty),(tsec))
#else
#define DOOM_BOT_CONSIDER_TRIGGER(row,action,bx,by,best,besta,tx,ty,tsec) \
    doom_bot_consider_trigger(DOOM_MAP_WORD(&(row).v1),DOOM_MAP_WORD(&(row).v2),(action),(bx),(by),(best),(besta),(tx),(ty),(tsec))
#endif

static uint8_t __attribute__((unused)) doom_bot_find_door_trigger(uint8_t door,int16_t bx,int16_t by,
                                          int16_t *tx,int16_t *ty,uint8_t *tsec)
{
    uint16_t best=0xffffu;uint8_t action=DOOM_BOT_MECH_NONE;
    (void)door;(void)bx;(void)by;(void)tx;(void)ty;(void)tsec;(void)best;
#if DOOM_MULTI_LEVEL || DOOM_DOOR_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_TRIGGER_COUNT;++i) if(DOOM_MAP_BYTE(&doom_door_triggers[i].door)==door)
        DOOM_BOT_CONSIDER_TRIGGER(doom_door_triggers[i],DOOM_BOT_MECH_USE,bx,by,&best,&action,tx,ty,tsec);
#endif
#if DOOM_MULTI_LEVEL || DOOM_DOOR_USE_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_USE_GROUP_COUNT;++i) if(DOOM_READ_DOOR_MASK(&doom_door_use_groups[i].mask)&DOOM_DOOR_BIT(door))
        DOOM_BOT_CONSIDER_TRIGGER(doom_door_use_groups[i],DOOM_BOT_MECH_USE,bx,by,&best,&action,tx,ty,tsec);
#endif
#if DOOM_MULTI_LEVEL || DOOM_DOOR_WALK_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_WALK_GROUP_COUNT;++i) if(DOOM_READ_DOOR_MASK(&doom_door_walk_groups[i].mask)&DOOM_DOOR_BIT(door))
        DOOM_BOT_CONSIDER_TRIGGER(doom_door_walk_groups[i],DOOM_BOT_MECH_WALK,bx,by,&best,&action,tx,ty,tsec);
#endif
#if DOOM_MULTI_LEVEL || DOOM_DOOR_SHOOT_GROUP_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_SHOOT_GROUP_COUNT;++i) if(DOOM_READ_DOOR_MASK(&doom_door_shoot_groups[i].mask)&DOOM_DOOR_BIT(door))
        DOOM_BOT_CONSIDER_TRIGGER(doom_door_shoot_groups[i],DOOM_BOT_MECH_SHOOT,bx,by,&best,&action,tx,ty,tsec);
#endif
    return action;
}

#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
static uint8_t doom_bot_find_lift_trigger(uint8_t lift,int16_t bx,int16_t by,
                                          int16_t *tx,int16_t *ty,uint8_t *tsec)
{
#if DOOM_MULTI_LEVEL || DOOM_LIFT_TRIGGER_COUNT > 0
    uint16_t best=0xffffu;uint8_t action=DOOM_BOT_MECH_NONE;
    const uint32_t bit=(1UL<<lift);
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
#if DOOM_EPISODE_NATIVE_HOT
        const uint32_t mask=DOOM_MAP_DWORD(&doom_lift_triggers[i].mask);
        const uint8_t use=DOOM_MAP_BYTE(&doom_lift_triggers[i].use);
        if(!(mask&bit)) continue;
        DOOM_BOT_CONSIDER_TRIGGER(doom_lift_triggers[i],use?DOOM_BOT_MECH_USE:DOOM_BOT_MECH_WALK,
                                  bx,by,&best,&action,tx,ty,tsec);
#else
        const uint8_t fl=DOOM_MAP_BYTE(&doom_lift_triggers[i].flags);
        if(!((uint32_t)(fl&0x7fu)&bit)) continue;
        DOOM_BOT_CONSIDER_TRIGGER(doom_lift_triggers[i],
                                  (fl&DOOM_LIFT_TRIGGER_USE)?DOOM_BOT_MECH_USE:DOOM_BOT_MECH_WALK,
                                  bx,by,&best,&action,tx,ty,tsec);
#endif
    }
    return action;
#else
    (void)lift;(void)bx;(void)by;(void)tx;(void)ty;(void)tsec;
    return DOOM_BOT_MECH_NONE;
#endif
}
#endif

static uint16_t doom_nav_offset(uint8_t sector)
{
#if DOOM_EXTERNAL_SUPPORT
    return doom_support_read16((uint16_t)(DOOM_SUPPORT_NAV_OFFSET_OFS+(uint16_t)(sector<<1)));
#elif DOOM_NAV_OFFSET_PACKED && DOOM_NAV_DEGREE_PACKED
    const uint8_t mask=(uint8_t)((1u<<DOOM_NAV_CHECKPOINT_SHIFT)-1u);
    const uint8_t base=(uint8_t)(sector&~mask);
    uint16_t v=DOOM_MAP_WORD(&doom_nav_checkpoint[sector>>DOOM_NAV_CHECKPOINT_SHIFT]);
    for(uint8_t s=base;s<sector;++s){
        uint8_t d=DOOM_MAP_BYTE(&doom_nav_degree[s>>1]);
        if(s&1u) d>>=4;
        v=(uint16_t)(v+(d&0x0fu));
    }
    return v;
#elif DOOM_NAV_OFFSET_PACKED
    uint16_t v=DOOM_MAP_BYTE(&doom_nav_offset_lo[sector]);
  #if DOOM_NAV_OFFSET_HI
    v|=(uint16_t)(((DOOM_MAP_BYTE(&doom_nav_offset_hi[sector>>3])>>(sector&7u))&1u)<<8);
  #endif
    return v;
#else
    return DOOM_MAP_WORD(&doom_nav_offsets[sector]);
#endif
}

/* Breadth-first search from the goal sector back toward the bot. Parent and
 * queue arrays borrow sBuffer before ArduboyClear(), avoiding permanent SRAM. */
static uint8_t doom_bot_nav_next_sector(uint8_t from,uint8_t goal)
{
    doom_acquire_draw_buffer();
    uint8_t *const parent=sBuffer;
    uint8_t *const queue=sBuffer+DOOM_SECTOR_COUNT;
    uint8_t head=0u,tail=0u;
    if(from>=DOOM_SECTOR_COUNT || goal>=DOOM_SECTOR_COUNT) return 0xffu;
    if(from==goal) return goal;
    for(uint16_t i=0u;i<DOOM_SECTOR_COUNT;++i) parent[i]=0xffu;
    parent[goal]=goal;queue[tail++]=goal;
    while(head<tail){
        const uint8_t sec=queue[head++];
        const uint16_t first=doom_nav_offset(sec);
        const uint16_t last=doom_nav_offset((uint8_t)(sec+1u));
        for(uint16_t e=first;e<last;++e){
            const uint8_t nb=doom_nav_neighbour(e);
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
    const uint16_t first=doom_nav_offset(from);
    const uint16_t last=doom_nav_offset((uint8_t)(from+1u));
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
#if DOOM_MULTI_LEVEL || DOOM_DOOR_COUNT > 0
        {
            const uint8_t door=doom_bot_door_for_sector(next);
            if(door<DOOM_DOOR_COUNT && !doom_door_passable(door))
                action=doom_bot_find_door_trigger(door,bx,by,&tx,&ty,&tsec);
        }
#endif
#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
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

static __attribute__((noinline)) uint8_t doom_bot_pickup_priority(const DoomPlayer *b,uint8_t kind)
{
    if(kind<=DOOM_PICKUP_BULLET_BOX){
        uint8_t w=kind<4u?kind:(kind-4u)/2u;
        if(kind>0u && kind<4u && !(b->owned&DOOM_WEAPON_BIT(w)))return 1u;
        if(kind>=DOOM_PICKUP_ROCKET && !(b->owned&DOOM_WEAPON_BIT(w)))return 0xffu;
        return doom_ammo(b,w)<pgm_read_word(doom_ammo_caps+w)?(kind==DOOM_PICKUP_SSG?4u:5u):0xffu;
    }
    switch(kind){
    case DOOM_PICKUP_MEGASPHERE: return (b->health<180u || b->armor<180u)?0u:0xffu;
    case DOOM_PICKUP_SOULSPHERE: return b->health<150u?0u:(b->health<200u?2u:0xffu);
    case DOOM_PICKUP_MEDI: return b->health<45u?0u:(b->health<100u?3u:0xffu);
    case DOOM_PICKUP_STIM: return b->health<35u?1u:(b->health<100u?4u:0xffu);
    case DOOM_PICKUP_MEGA_ARMOR: return b->armor<150u?2u:0xffu;
    case DOOM_PICKUP_ARMOR: return b->armor<80u?3u:0xffu;
    default: return 0xffu;
    }
}

static uint8_t doom_bot_choose_pickup_goal(const DoomPlayer *b,int16_t bx,int16_t by,
                                           int16_t *gx,int16_t *gy,uint8_t *gsec)
{
    uint8_t best_pri=0xffu,found=0u;uint16_t best_dist=0xffffu;
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        const uint8_t kind=doom_pickup_kind(i);
        uint8_t pri=doom_bot_pickup_priority(b,kind);
        uint16_t ss,dist;int16_t x,y;
        if(pri==0xffu || doom_pickup_cooldown_get(i)) continue;
        ss=doom_pickup_ss(i);
        if(doom_subsector_hurt(ss)){
            if(b->health<70u) continue;
            if(pri<7u) pri=(uint8_t)(pri+2u);
        }
        doom_pickup_xy(i,&x,&y);
        dist=doom_dist_approx((int16_t)(x-bx),(int16_t)(y-by));
        if(pri<best_pri || (pri==best_pri && dist<best_dist)){
            best_pri=pri;best_dist=dist;*gx=x;*gy=y;*gsec=doom_subsector_sector_id(ss);found=1u;
        }
    }
    return found;
}

static __attribute__((noinline)) uint8_t doom_bot_choose_weapon(const DoomPlayer *b,uint16_t dist)
{
    if(dist<260u && (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN)) && doom_ammo(b,DOOM_WEAPON_CHAINGUN))
        return DOOM_WEAPON_CHAINGUN;
    if(dist<340u && doom_ammo(b,DOOM_WEAPON_SSG)>=2u) return DOOM_WEAPON_SSG;
    if(dist<760u && (b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA)) && doom_ammo(b,DOOM_WEAPON_PLASMA))
        return DOOM_WEAPON_PLASMA;
    if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET)) && doom_ammo(b,DOOM_WEAPON_ROCKET))
        return DOOM_WEAPON_ROCKET;
    if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN)) && doom_ammo(b,DOOM_WEAPON_CHAINGUN))
        return DOOM_WEAPON_CHAINGUN;
    if(doom_ammo(b,DOOM_WEAPON_SSG)>=2u) return DOOM_WEAPON_SSG;
    if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA)) && doom_ammo(b,DOOM_WEAPON_PLASMA))
        return DOOM_WEAPON_PLASMA;
    return b->weapon;
}

/* Each bot independently chooses the nearest visible opponent. Expensive LOS
 * and steering decisions stay below 15 Hz according to skill; the selected
 * controls are consumed by the same 30 Hz game tick as the human. */
static void doom_bot_decide(uint8_t bi)
{
    const uint8_t slot=doom_bot_slot(bi);
    DoomPlayer *b=&players[slot];
    DoomPlayer *t=NULL;
    uint8_t target_slot=0xffu;
    int16_t bx,by,dx=0,dy=0,aim_dx=0,aim_dy=0,sn,cs;
    int32_t cross,dot;
    uint16_t dist=0xffffu;
    uint8_t los=0u,weapon=DOOM_WEAPON_SSG,in=0u,aux=0u,mech_action=DOOM_BOT_MECH_NONE;
    int16_t goal_x=0,goal_y=0;uint8_t goal_sector=0xffu;
    if(slot>=DOOM_MAX_PLAYERS || !b->active){bot_input[bi]=0u;bot_aux[bi]=b->weapon;bot_pitch_q4[bi]=0;bot_strafe_state[bi]=0u;return;}
    if(b->respawn_ticks){
        bot_input[bi]=0u;
        bot_aux[bi]=(uint8_t)(b->weapon | ((b->respawn_ticks>=DOOM_BOT_RESPAWN_TICKS)?DA_RESPAWN:0u));
        bot_pitch_q4[bi]=0;bot_strafe_state[bi]=0u;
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
        if(!doom_support_rejects_subsectors(player_ss[slot],player_ss[pslot]) &&
           doom_trace_world_t10(bx,by,tx,ty,NULL,NULL)>=1020u){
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
        doom_bot_remember_goal(bi,doom_pos_full_x(t->x88),doom_pos_full_y(t->y88));
    }else{
        uint8_t have_goal=0u;
        /* Finish a short pursuit/roaming goal before reconsidering pickups.
         * Stuck or reached goals are replaced immediately below. */
        if(bot_goal_ttl[bi] && bot_goal_sector[bi]<DOOM_SECTOR_COUNT){
            goal_x=bot_goal_x[bi];goal_y=bot_goal_y[bi];goal_sector=bot_goal_sector[bi];have_goal=1u;
        }
        if(bot_stuck[bi]>3u){
            have_goal=0u;
            bot_waypoint[bi]=(uint8_t)((bot_waypoint[bi]+1u)%DOOM_DM_START_COUNT);
        }else if(!have_goal) have_goal=doom_bot_choose_pickup_goal(b,bx,by,&goal_x,&goal_y,&goal_sector);
        if(!have_goal){
            for(uint8_t pick=0u;pick<2u;++pick){
                goal_x=(int16_t)DOOM_MAP_WORD(&doom_dm_starts[bot_waypoint[bi]].x);
                goal_y=(int16_t)DOOM_MAP_WORD(&doom_dm_starts[bot_waypoint[bi]].y);
                if(doom_dist_approx((int16_t)(goal_x-bx),(int16_t)(goal_y-by))>=72u)break;
                bot_waypoint[bi]=(uint8_t)((bot_waypoint[bi]+1u)%DOOM_DM_START_COUNT);
            }
            goal_sector=doom_bot_remember_goal(bi,goal_x,goal_y);
        }
        {
            const uint16_t cur_ss=doom_find_subsector_xy(bx,by);
            const uint8_t cur_sector=doom_subsector_sector_id(cur_ss);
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
        in|=doom_bot_combat_strafe(bi);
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
        /* Do not carry an evasive phase across loss/reacquisition of LOS. */
        bot_strafe_state[bi]=0u;
        if(dot>0) in|=DI_FWD;
        if(mech_action==DOOM_BOT_MECH_USE){
            if(dist<=DOOM_DOOR_USE_RANGE && dot>0 &&
               (cross<0?-cross:cross)<(int32_t)dist*36){
                in|=DI_USE;
                if(dist<48u) in&=(uint8_t)~DI_FWD;
            }
        }else if(mech_action==DOOM_BOT_MECH_SHOOT){
            if((b->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_CHAINGUN)) && doom_ammo(b,DOOM_WEAPON_CHAINGUN))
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
                in|=DI_STRAFE_L;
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
#if defined(__AVR__) && DOOM_UZENET && DOOM_CHAINLOAD
    return;
#else
    uint8_t ready=0xffu;
#if DOOM_UZENET
    if(game_mode==DOOM_MODE_CONNECT || game_mode==DOOM_MODE_LINK)return;
    const uint8_t first=0,count=bot_count;
#else
    const uint8_t first=game_mode==DOOM_MODE_LINK?local_slot:0u;
    const uint8_t count=game_mode==DOOM_MODE_LINK?(local_slot<bot_count?1u:0u):bot_count;
#endif
    if(match_over) return;
    /* Count down everybody, but allow at most one expensive LOS/steering
     * refresh per 30 Hz tick. One/two bots retain their requested skill rate;
     * three hard bots naturally cap at 10 Hz each instead of causing a 3-trace
     * CPU spike on the same frame. */
    for(uint8_t bi=first;bi<first+count && bi<DOOM_MAX_BOTS;++bi){
        if(bot_decision_ticks[bi]) bot_decision_ticks[bi]--;
        if(bot_goal_ttl[bi]) bot_goal_ttl[bi]--;
        if(bot_has_los[bi]){if(bot_los_ticks[bi]<255u) bot_los_ticks[bi]++;}
        else bot_los_ticks[bi]=0u;
    }
    for(uint8_t n=0u;n<count && n<DOOM_MAX_BOTS;++n){
        const uint8_t bi=(uint8_t)(first+(bot_decision_cursor+n)%count);
#if DOOM_UZENET
        if(game_mode==DOOM_MODE_LINK && (DoomNetMask()&(1u<<(bi+1u))))continue;
#endif
        if(bot_decision_ticks[bi]==0u){ready=bi;break;}
    }
    if(ready<DOOM_MAX_BOTS){
        /* Keep physics/last controls running. Only the expensive refresh is
         * deferred, never twice consecutively, even during catch-up ticks. */
        if((bot_ai_budget&3u)==1u
#if DOOM_UZENET
           && game_mode!=DOOM_MODE_LINK
#endif
          ){bot_ai_budget|=2u;return;}
        bot_ai_budget&=(uint8_t)~2u;
        doom_bot_decide(ready);
        bot_decision_ticks[ready]=(uint8_t)(doom_bot_decision_reload()+1u);
        bot_decision_cursor=(uint8_t)((ready-first+1u)%count);
    }
#endif
}


#if !DOOM_UZENET
static uint8_t doom_make_link_token(uint16_t entropy)
{
    uint8_t t=(uint8_t)(entropy^(entropy>>8)^GetVsyncCounter())|1u;
    if(t==SERIAL_LINK_MAGIC) t^=2u;
    return t;
}
#endif

static void doom_begin_link(void)
{
    doom_chat_reset();
    link_mouse_turn_pending=0;link_mouse_turn_target=0xffffu;link_mouse_turn_code=0;
    link_pending_input_actions=link_pending_aux_actions=0u;
    link_sample_target=0xffffu;link_sample_raw=link_sample_aux=0u;link_sample_pitch=0;
    link_frame=0u;
    link_seed=doom_seed_now();
#if DOOM_UZENET
    bot_count=3u;bot_skill=DOOM_BOT_SKILL_NORMAL;DoomNetBegin(frag_limit_index);game_mode=DOOM_MODE_CONNECT;
#else
    link_local_token=doom_make_link_token((uint16_t)(link_seed^old_pad));
    link_remote_token=0u;link_clash_counter=0u;link_wait_ticks=0u;link_phase=0u;
    if(bot_count==3u)--bot_count;
    SerialLink_Init();game_mode=DOOM_MODE_CONNECT;
#endif
}

#if DOOM_UZENET && DOOM_CHAINLOAD
static void doom_show_net_error(void);
#endif
static void doom_cancel_link(void)
{
#if DOOM_UZENET && DOOM_CHAINLOAD
    const uint8_t failed=DoomNetFailed();
#endif
    doom_chat_reset();
    link_mouse_turn_pending=0;link_mouse_turn_target=0xffffu;link_mouse_turn_code=0;
    link_pending_input_actions=link_pending_aux_actions=0u;
    link_sample_target=0xffffu;link_sample_raw=link_sample_aux=0u;link_sample_pitch=0;
    link_frame=0u;
    SerialLink_Stop();
#if DOOM_UZENET && DOOM_CHAINLOAD
    if(failed) doom_show_net_error();
#endif
    game_mode=DOOM_MODE_TITLE;local_slot=0u;link_seed=DOOM_PRACTICE_SEED;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=0u;
    doom_reset_match();desired_weapon=DOOM_WEAPON_SSG;
}

static void doom_connect_tick(void)
{
#if DOOM_UZENET
    uint8_t status=DoomNetConnect(&local_slot,&link_seed);
    if(status==2u){doom_cancel_link();return;}
    if(!status)return;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){players[i].frags=0u;prev_input[i]=0u;prev_aux[i]=0u;}
    doom_reset_match();doom_bot_reset();desired_weapon=DOOM_WEAPON_SSG;
    game_mode=DOOM_MODE_LINK;link_wait_ticks=0u;
#else
    if(link_phase==0u){
        SerialAutoConnectResult r=SerialLink_AutoConnect(link_local_token,&link_remote_token);
        if(r==SERIAL_AUTO_TOKEN_CLASH){
            link_clash_counter++;link_local_token=doom_make_link_token((uint16_t)(link_seed+link_clash_counter*257u));
            return;
        }
        if(r!=SERIAL_AUTO_CONNECTED) return;
        local_slot=(link_local_token<link_remote_token)?0u:1u;
        if(local_slot==0u){
            link_seed=(uint16_t)(doom_seed_now()^GetVsyncCounter()^0xd00du);
            /* Seed carries limit (bits 0..1), bot count (2..3), skill (4..5),
             * then catalog index (6..13) and entropy (14..15). */
#if DOOM_MULTI_LEVEL
            link_seed=(uint16_t)((link_seed&0xc000u)|((uint16_t)doom_selected_level<<6)|((uint16_t)bot_skill<<4)|((uint16_t)bot_count<<2)|(frag_limit_index&3u));
#else
            link_seed=(uint16_t)((link_seed&0xffc0u)|((uint16_t)bot_skill<<4)|((uint16_t)bot_count<<2)|(frag_limit_index&3u));
#endif
        }else link_seed=0u;
        SerialLink_ResetSync();link_phase=1u;link_wait_ticks=0u;
    }else if(link_phase==1u){
        SerialLink_Advertise(link_local_token);
        if(SerialLink_ExchangeSeed(local_slot==0u,&link_seed)){
            frag_limit_index=(uint8_t)(link_seed&3u);
            bot_count=(uint8_t)((link_seed>>2)&3u);if(bot_count==3u)--bot_count;
            bot_skill=(uint8_t)((link_seed>>4)&3u);if(bot_skill==3u)--bot_skill;
#if DOOM_MULTI_LEVEL
            {
                const uint8_t host_level=(uint8_t)((link_seed>>6)&0xffu);
                doom_selected_level=host_level;
                if(doom_loaded_level!=host_level){
                    const uint8_t load_error=doom_load_level(host_level);
                    if(load_error!=DOOM_SUPPORT_OK) doom_support_fail(load_error);
                }
            }
#endif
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
            doom_reset_match();doom_bot_reset();desired_weapon=DOOM_WEAPON_SSG;
            /* Include the runtime map id in the READY token. Both peers also
             * received the host map through link_seed, so a bad load cannot
             * silently enter deterministic play with different geometry. */
#if DOOM_MULTI_LEVEL
            SerialLink_BeginGameplay((uint16_t)(link_seed^0xd00du^((uint16_t)(doom_selected_level+1u)<<8)));
#else
            SerialLink_BeginGameplay((uint16_t)(link_seed^0xd00du^((uint16_t)DOOM_MAP<<8)));
#endif
            game_mode=DOOM_MODE_LINK;link_wait_ticks=0u;
        }
    }
#endif
}

/* 0=no menu handling, 1=menu consumed this frame, 2=QUIT. Keeping the state
 * machine out of main avoids perturbing -Os decisions in the render path. */
static __attribute__((noinline)) uint8_t doom_game_menu_input(uint16_t pressed)
{
    if(match_over || game_mode==DOOM_MODE_CONNECT) return 0u;
    if(pressed&BTN_START){
        game_menu=game_menu?0u:1u;
        bot_pending_input_actions=bot_pending_aux_actions=0u;bot_mouse_turn_pending=0;
        link_pending_input_actions=link_pending_aux_actions=0u;link_mouse_turn_pending=0;
        return 1u;
    }
    if(!game_menu) return 0u;
    if(pressed&(BTN_UP|BTN_DOWN)) game_menu^=3u;
    if(pressed&BTN_B){game_menu=0u;return 1u;}
    else if(pressed&BTN_A){
        if(game_menu==1u){game_menu=0u;return 1u;}
        game_menu=0u;return 2u;
    }
    return 1u;
}

typedef struct __attribute__((packed)) {
    uint8_t x1,y1,x2,y2;
} DoomWeaponLine;

static const DoomWeaponLine doom_weapon_ssg[] PROGMEM={
    {57,63,60,52},{71,63,68,52},{60,52,62,47},{68,52,66,47},{62,47,66,47}
};
static const DoomWeaponLine doom_weapon_rocket[] PROGMEM={
    {49,63,53,63},{75,63,79,63},{49,63,49,47},{79,63,79,47},
    {49,47,53,47},{75,47,79,47},{53,47,58,41},{75,47,70,41},
    {58,41,61,39},{70,41,67,39},{61,39,67,39},{58,39,58,34},
    {70,39,70,34},{58,34,70,34},{61,34,61,39},{67,34,67,39},
    {54,56,74,56},{57,53,71,53}
};
static const DoomWeaponLine doom_weapon_plasma[] PROGMEM={
    {51,63,77,63},{53,55,75,55},{56,51,72,51},{58,47,70,47},
    {60,43,68,43},{58,40,70,40},{51,63,56,51},{77,63,72,51},
    {56,51,58,47},{72,51,70,47},{58,47,60,43},{70,47,68,43},
    {60,43,58,40},{68,43,70,40}
};
static const DoomWeaponLine doom_weapon_chain[] PROGMEM={
    {54,63,58,50},{74,63,70,50},{58,50,70,50},
    {61,50,61,40},{67,50,67,40},{61,40,67,40}
};
static const DoomWeaponLine doom_muzzle_rocket[] PROGMEM={
    {64,38,58,36},{64,38,70,36},{64,38,61,31},
    {64,38,67,31},{60,34,64,29},{64,29,68,34}
};
static const DoomWeaponLine doom_muzzle_plasma[] PROGMEM={
    {59,38,69,38},{64,33,64,40}
};

static uint8_t doom_bob_prev,doom_bob_phase,doom_bob_amp;

static void __attribute__((noinline)) doom_draw_weapon_lines(const DoomWeaponLine *line,uint8_t count,int8_t dx,int16_t dy)
{
    do{
        const int16_t x1=(int16_t)pgm_read_byte(&line->x1)+dx;
        const int16_t y1=(int16_t)pgm_read_byte(&line->y1)+dy;
        const int16_t x2=(int16_t)pgm_read_byte(&line->x2)+dx;
        const int16_t y2=(int16_t)pgm_read_byte(&line->y2)+dy;
        ArduboyDrawLine(x1,y1,x2,y2,1);
        ++line;
    }while(--count);
}

static void doom_draw_weapon_overlay(void)
{
    DoomPlayer *p=&players[local_slot];
    int16_t d=0;
    int8_t bx=0;
    if(p->respawn_ticks) return;

    {
        const uint8_t mv=(uint8_t)((uint8_t)(p->x88>>6)^(uint8_t)(p->y88>>6));
        if(mv!=doom_bob_prev){
            doom_bob_prev=mv;
            doom_bob_phase=(uint8_t)(doom_bob_phase+2u);
            if(doom_bob_amp<4u) ++doom_bob_amp;
        }else if(doom_bob_amp){
            --doom_bob_amp;
        }
        if(doom_bob_amp){
            const uint8_t ph=(uint8_t)(doom_bob_phase&31u);
            int8_t tri=(int8_t)(ph<16u?((int8_t)ph-8):(24-(int8_t)ph));
            bx=(doom_bob_amp>=3u)?(int8_t)(tri>>1):(int8_t)(tri>>2);
            d=(int16_t)((bx<0?-bx:bx)>>1);
        }
    }

    if(p->weapon==DOOM_WEAPON_SSG){
        const uint8_t cd=p->cooldown;
        if(cd){
            if(cd>DOOM_SSG_OPEN_AT)
                d+=(int16_t)(((uint16_t)(DOOM_SSG_COOLDOWN-cd)*10u)/(DOOM_SSG_COOLDOWN-DOOM_SSG_OPEN_AT));
            else if(cd>DOOM_SSG_CLOSE_AT) d+=10;
            else d+=(int16_t)(((uint16_t)cd*10u)/DOOM_SSG_CLOSE_AT);
        }
        doom_draw_weapon_lines(doom_weapon_ssg,(uint8_t)(sizeof(doom_weapon_ssg)/sizeof(doom_weapon_ssg[0])),bx,d);
        return;
    }

    d+=(p->muzzle_ticks?3:(p->cooldown?1:0));
    if(p->weapon==DOOM_WEAPON_ROCKET){
        d+=5;
        doom_draw_weapon_lines(doom_weapon_rocket,(uint8_t)(sizeof(doom_weapon_rocket)/sizeof(doom_weapon_rocket[0])),bx,d);
    }else if(p->weapon==DOOM_WEAPON_PLASMA){
        d+=5;
        doom_draw_weapon_lines(doom_weapon_plasma,(uint8_t)(sizeof(doom_weapon_plasma)/sizeof(doom_weapon_plasma[0])),bx,d);
    }else{
        doom_draw_weapon_lines(doom_weapon_chain,(uint8_t)(sizeof(doom_weapon_chain)/sizeof(doom_weapon_chain[0])),bx,d);
    }

    if(p->muzzle_ticks){
        if(p->weapon==DOOM_WEAPON_CHAINGUN){
            const int16_t my=(int16_t)(38+d);
            const int16_t mx=(int16_t)(((sim_frame&1u)?61:67)+bx);
            ArduboyDrawLine(mx,my,(int16_t)(mx-2),(int16_t)(my-4),1);
            ArduboyDrawLine(mx,my,(int16_t)(mx+2),(int16_t)(my-4),1);
            ArduboyDrawPixel(mx,(int16_t)(my-6),1);
        }else if(p->weapon==DOOM_WEAPON_ROCKET){
            doom_draw_weapon_lines(doom_muzzle_rocket,(uint8_t)(sizeof(doom_muzzle_rocket)/sizeof(doom_muzzle_rocket[0])),bx,d);
        }else if(p->weapon==DOOM_WEAPON_PLASMA){
            doom_draw_weapon_lines(doom_muzzle_plasma,(uint8_t)(sizeof(doom_muzzle_plasma)/sizeof(doom_muzzle_plasma[0])),bx,d);
        }
    }
}


static const uint16_t doom_glyph_bits[36] PROGMEM = {
    0x7b6fu,0x74b2u,0x79cfu,0x73cfu,0x13edu,0x73e7u,0x7be7u,0x124fu,0x7befu,0x73efu,
    0x5beau,0x6baeu,0x3923u,0x6b6eu,0x79a7u,0x49a7u,0x3b63u,0x5bedu,0x7497u,
    0x2a49u,0x5badu,0x7924u,0x5bfdu,0x5ffdu,0x2b6au,0x49aeu,0x3f6au,0x5baeu,
    0x62a3u,0x2497u,0x7b6du,0x2b6du,0x5fedu,0x5aadu,0x24adu,0x788fu
};

static void doom_draw_glyph(int16_t x,int16_t y,uint8_t glyph)
{
    uint16_t bits=pgm_read_word(&doom_glyph_bits[glyph]);
    for(uint8_t r=0u;r<5u;++r){
        const uint8_t row=(uint8_t)(bits&7u);bits>>=3;
        for(uint8_t c=0u;c<3u;++c)
            if(row&(uint8_t)(4u>>c)) ArduboyDrawPixel((int16_t)(x+c),(int16_t)(y+r),1u);
    }
}

static void doom_draw_digit(int16_t x,int16_t y,uint8_t d)
{
    doom_draw_glyph(x,y,d);
}

static void doom_draw_char(int16_t x,int16_t y,char ch)
{
#if WITH_KEYBOARD || WITH_LINK_CHAT
    if(ch>='a' && ch<='z') ch=(char)(ch-'a'+'A');
#endif
    if(ch>='A' && ch<='Z') doom_draw_glyph(x,y,(uint8_t)(10u+ch-'A'));
    else if(ch>='0' && ch<='9') doom_draw_digit(x,y,(uint8_t)(ch-'0'));
    else if(ch=='-') ArduboyDrawLine(x,(int16_t)(y+2),(int16_t)(x+2),(int16_t)(y+2),1u);
    else if(ch==':'){ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);}
    else if(ch=='>'){ArduboyDrawPixel(x,y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel(x,(int16_t)(y+4),1u);}
#if DOOM_UZENET || WITH_KEYBOARD || WITH_LINK_CHAT
    else if(ch=='.') ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);
#endif
#if WITH_KEYBOARD || WITH_LINK_CHAT
    else if(ch==','){ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel(x,(int16_t)(y+4),1u);}
    else if(ch=='!'){ArduboyDrawLine((int16_t)(x+1),y,(int16_t)(x+1),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);}
    else if(ch=='?'){ArduboyDrawLine(x,y,(int16_t)(x+2),y,1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);}
    else if(ch=='<'){ArduboyDrawPixel((int16_t)(x+2),y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel(x,(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+4),1u);}
    else if(ch=='/') ArduboyDrawLine(x,(int16_t)(y+4),(int16_t)(x+2),y,1u);
#endif
}

static void doom_draw_text_P(int16_t x,int16_t y,const char *s)
{
    char ch;
    while((ch=(char)pgm_read_byte(s++))!=0){
        if(ch!=' ') doom_draw_char(x,y,ch);
        x=(int16_t)(x+4);
    }
}

static const char doom_title_logo[] PROGMEM="MEGADOOM";
static const char __attribute__((unused)) doom_bot_label[] PROGMEM="BOT DEATHMATCH";
static const char __attribute__((unused)) doom_link_label[] PROGMEM="LINK DEATHMATCH";
static const char doom_map_label[] PROGMEM="MAP";
#if !DOOM_MULTI_LEVEL
static const char doom_map_name[] PROGMEM=DOOM_MAP_NAME;
#endif
static const char __attribute__((unused)) doom_skill_label[] PROGMEM="SKILL";
static const char __attribute__((unused)) doom_bots_label[] PROGMEM="BOTS";
static const char __attribute__((unused)) doom_limit_label[] PROGMEM="LIMIT";
static const char __attribute__((unused)) doom_controls_label[] PROGMEM="CONTROLS";
static const char __attribute__((unused)) doom_controls_joypad[] PROGMEM="JOYPAD";
static const char __attribute__((unused)) doom_controls_mouse[] PROGMEM="SUPER MOUSE";
static const char doom_none_label[] PROGMEM="NONE";
static const char doom_winner_label[] PROGMEM="WINNER";
static const char doom_rematch_label[] PROGMEM="A REMATCH";
static const char doom_title_return_label[] PROGMEM="SELECT TITLE";
static const char doom_menu_label[] PROGMEM="MENU";
static const char doom_continue_label[] PROGMEM="CONTINUE";
#if DOOM_CHAINLOAD
static const char doom_quit_label[] PROGMEM="LEVELS";
#else
static const char doom_quit_label[] PROGMEM="QUIT";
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
static const char doom_notice_soul[] PROGMEM="SOULSPHERE";
static const char doom_notice_megasphere[] PROGMEM="MEGASPHERE";
static const char doom_skill_easy[] PROGMEM="EASY";
static const char doom_skill_normal[] PROGMEM="NORMAL";
static const char doom_skill_hard[] PROGMEM="HARD";

static __attribute__((unused)) const char *doom_bot_skill_name(void)
{
    if(bot_skill==DOOM_BOT_SKILL_EASY) return doom_skill_easy;
    if(bot_skill==DOOM_BOT_SKILL_HARD) return doom_skill_hard;
    return doom_skill_normal;
}

static void doom_draw_uint(int16_t x,int16_t y,uint16_t v);

static void __attribute__((unused)) doom_draw_frag_limit_value(int16_t x,int16_t y)
{
    const uint8_t limit=doom_frag_limit();
    if(limit) doom_draw_uint(x,y,limit);
    else doom_draw_text_P(x,y,doom_none_label);
}

#if DOOM_MULTI_LEVEL
static uint8_t doom_level_family_for(uint8_t index)
{
    uint8_t f=0u;
    while((uint8_t)(f+1u)<DOOM_LEVEL_FAMILY_COUNT &&
          index>=pgm_read_byte(&doom_level_family_start[f+1u])) ++f;
    return f;
}

static void doom_draw_catalog_code(uint8_t index)
{
    const uint8_t family=doom_level_family_for(index);
    const uint8_t code=pgm_read_byte(&doom_level_code[index]);
    if(family==DOOM_LEVEL_FAMILY_DOOM1){
        doom_draw_char(20,7,'E');doom_draw_digit(24,7,(uint8_t)((code>>4)&7u));doom_draw_char(28,7,'M');
        doom_draw_digit(32,7,(uint8_t)(code&15u));return;
    }
    if(family==DOOM_LEVEL_FAMILY_DOOM2){
        doom_draw_char(20,7,'M');doom_draw_char(24,7,'A');doom_draw_char(28,7,'P');
        doom_draw_digit(32,7,(uint8_t)(code/10u));doom_draw_digit(36,7,(uint8_t)(code%10u));return;
    }
    {
        char a='F',b='D';
        if(family==DOOM_LEVEL_FAMILY_GOTHICDM){a='G';b='D';}
        else if(family==DOOM_LEVEL_FAMILY_DWANGO5){a='D';b='5';}
        else if(family==DOOM_LEVEL_FAMILY_DWANGO6){a='D';b='6';}
        else if(family==DOOM_LEVEL_FAMILY_PGRAW){a='P';b='G';}
        else if(family==DOOM_LEVEL_FAMILY_TNTBLOOD){a='T';b='B';}
        else if(family==DOOM_LEVEL_FAMILY_REQUIEM){a='R';b='Q';}
        doom_draw_char(20,7,a);doom_draw_char(24,7,b);
        doom_draw_digit(28,7,(uint8_t)(code/10u));doom_draw_digit(32,7,(uint8_t)(code%10u));
    }
}
#endif

#if DOOM_MULTI_LEVEL
static void doom_draw_level_preview(void)
{
    uint16_t src;uint8_t page;
    if(!doom_preview_valid || doom_preview_level!=doom_selected_level) return;
    src=(uint16_t)(DOOM_PREVIEW_SPI_OFS+
        (uint16_t)(((render_phase>>2)&(DOOM_PREVIEW_FRAMES-1u))*DOOM_PREVIEW_FRAME_BYTES));
    for(page=0u;page<(DOOM_PREVIEW_H/8u);++page){
        SpiRamReadInto(DOOM_PREVIEW_SPI_BANK,(uint16_t)(src+(uint16_t)page*DOOM_PREVIEW_W),
                       &sBuffer[(uint16_t)page*DOOM_SCREEN_W+80u],DOOM_PREVIEW_W);
    }
}
#endif

static void doom_draw_title(void)
{
#if DOOM_CHAINLOAD
    /* Chainloaded children draw this only behind the link handshake; the
     * launcher owns the real settings screen. Saves ~300 bytes of flash. */
    doom_draw_text_P(4,0,doom_title_logo);
    doom_draw_text_P(4,7,doom_map_label);
    doom_draw_text_P(20,7,doom_map_name);
#else
    const uint8_t row=doom_title_row();
    const uint8_t cy=(uint8_t)(9u+row*9u);
    doom_draw_text_P(4,0,doom_title_logo);
    ArduboyDrawLine(0,cy,2,cy,1u);
    doom_draw_text_P(4,7,doom_map_label);
#if DOOM_MULTI_LEVEL
    doom_draw_catalog_code(doom_selected_level);
    doom_draw_level_preview();
#else
    doom_draw_text_P(20,7,doom_map_name);
#endif
    doom_draw_text_P(4,16,doom_bot_label);
    doom_draw_text_P(4,25,doom_link_label);
    doom_draw_text_P(4,34,doom_controls_label);
    doom_draw_text_P(36,34,doom_super_mouse_mode()?doom_controls_mouse:doom_controls_joypad);
    if(row!=2u){
        doom_draw_text_P(4,51,doom_bots_label);
        doom_draw_digit(24,51,bot_count);
        doom_draw_text_P(40,51,doom_skill_label);
        doom_draw_text_P(64,51,doom_bot_skill_name());
    }
    doom_draw_text_P(4,58,doom_limit_label);
    doom_draw_frag_limit_value(28,58);
#if DOOM_UZENET
    if(DoomNetError()){
        doom_draw_text_P(84,58,PSTR("ERR"));
        doom_draw_uint(100,58,DoomNetError());
    }
#endif
#endif
}

#if DOOM_UZENET && DOOM_CHAINLOAD
static __attribute__((noinline)) void doom_show_net_error(void)
{
    doom_acquire_draw_buffer();
    ArduboyClear();
    doom_draw_title();
    const uint8_t *icon=DoomNetStatusIcon();
    if(icon){
        for(uint8_t r=0u;r<8u;++r){
            uint8_t bits=icon[r];
            for(uint8_t c=0u;c<8u;++c)
                if(bits&(uint8_t)(0x80u>>c)) ArduboyDrawPixel((int16_t)(60+c),(int16_t)(14+r),1u);
        }
    }
    const char *txt=DoomNetStatusText();
    if(txt){
        int16_t x=12,y=26;
        while(*txt && y<=44){
            char ch=*txt++;
            if(ch=='\n'){x=12;y=(int16_t)(y+7);continue;}
            if(x<=120){if(ch!=' ')doom_draw_char(x,y,ch);x=(int16_t)(x+4);}
        }
    }else{
        doom_draw_text_P(36,28,PSTR("NET ERR"));
        doom_draw_uint(68,28,DoomNetError());
        if(DoomNetErrorSub()){
            doom_draw_char(84,28,'-');
            doom_draw_uint(88,28,DoomNetErrorSub());
        }
    }
    doom_draw_text_P(40,56,PSTR("PRESS START"));
#if DOOM_ADPCM4
    DoomWaitHsyncWindow(120u);
#endif
    ArduboyDisplay();
    while(doom_poll_controller()){DoomSound_Pump();WaitVsync(1u);}
    while(!(doom_poll_controller()&(BTN_START|BTN_SELECT|BTN_A|BTN_B))){DoomSound_Pump();WaitVsync(1u);}
}
#endif

static void doom_draw_uint(int16_t x,int16_t y,uint16_t v)
{
    uint8_t hundreds=0u;
    while(v>=100u){v-=100u;++hundreds;}
    uint8_t remainder=(uint8_t)v;
    if(hundreds){doom_draw_digit(x,y,hundreds);x+=4;}
    if(hundreds || remainder>=10u){doom_draw_digit(x,y,remainder/10u);x+=4;}
    doom_draw_digit(x,y,remainder%10u);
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
#if DOOM_UZENET
    memset(sBuffer,0,3u*DOOM_SCREEN_W);
#else
    /* 24x24 aligned HUD reserve in the upper-right, cleared directly in the
     * active 1bpp draw buffer so world lines cannot hide the scores. */
    for(uint8_t page=0u;page<3u;++page){
        uint8_t *d=&sBuffer[(uint16_t)page*DOOM_SCREEN_W+104u];
        for(uint8_t x=0u;x<24u;++x) d[x]=0u;
    }
#endif
}

#if DOOM_UZENET
static void doom_draw_player_name(int16_t x,int16_t y,uint8_t seat)
{
    if(!(DoomNetMask()&(1u<<seat))){doom_draw_text_P(x,y,PSTR("BOT"));return;}
    const char *name=DoomNetName(seat);
    if(!name[0]){doom_draw_char(x,y,'P');doom_draw_digit(x+4,y,seat+1u);return;}
    for(uint8_t i=0;i<12 && name[i];i++)doom_draw_char(x+4*i,y,name[i]);
}
#endif

static void doom_draw_scoreboard(void)
{
    doom_clear_scoreboard_box();
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        if(!players[i].active) continue;
#if DOOM_UZENET
        doom_draw_digit(2,(int16_t)(1+i*6u),(uint8_t)(i+1u));
        doom_draw_player_name(12,(int16_t)(1+i*6u),i);
        doom_draw_signed(112,(int16_t)(1+i*6u),players[i].frags);
#else
        doom_draw_digit(105,(int16_t)(1+i*6u),(uint8_t)(i+1u));
        doom_draw_char(109,(int16_t)(1+i*6u),':');
        doom_draw_signed(113,(int16_t)(1+i*6u),players[i].frags);
#endif
    }
}

static void doom_draw_status_overlay(void)
{
    if(game_mode==DOOM_MODE_CONNECT){
#if DOOM_UZENET
        doom_draw_text_P(44,28,PSTR("CONNECTING"));
        doom_draw_text_P(38,54,PSTR("SELECT CANCEL"));
#else
        ArduboyDrawLine(58,4,62,8,1);ArduboyDrawLine(62,8,58,12,1);
        ArduboyDrawLine(70,4,66,8,1);ArduboyDrawLine(66,8,70,12,1);
        if(link_phase) ArduboyDrawLine(62,8,66,8,1);
#endif
        return;
    }
    DoomPlayer *p=&players[local_slot];
    doom_draw_plus(2,2);doom_draw_uint(6,2,p->health);
    doom_draw_x(2,9);doom_draw_uint(6,9,doom_ammo(p,p->weapon));
    doom_draw_char(2,16,'A');doom_draw_uint(6,16,p->armor);
    if(p->respawn_ticks || game_menu) doom_draw_scoreboard();
}


#if DOOM_FPS_COUNTER
static uint8_t doom_fps_value;

static void doom_draw_fps(void)
{
    /* Bottom-right diagnostic; share the existing HUD number renderer. */
    uint8_t *d=&sBuffer[(uint16_t)7u*DOOM_SCREEN_W+120u];
    for(uint8_t x=0u;x<8u;++x) d[x]=0u;
    doom_draw_uint(120,58,doom_fps_value);
}
#endif

#if DOOM_RENDER_PROFILE
static uint8_t doom_profile_percent(uint16_t part,uint16_t total)
{
    uint16_t step,q;
    if(!total) return 0u;
    step=(uint16_t)(total/100u); if((total%100u)!=0u) step++; if(!step) step=1u;
    q=(uint16_t)(part/step);
    return (q>99u)?99u:(uint8_t)q;
}
static void doom_draw_profile_pair(int16_t y,char label,uint8_t value)
{
    doom_draw_char(116,y,label);
    doom_draw_digit(120,y,(uint8_t)(value/10u));
    doom_draw_digit(124,y,(uint8_t)(value%10u));
}
static void doom_draw_render_profile(void)
{
    uint16_t total=0u,cache_total;
    for(uint8_t i=0u;i<DOOM_PROF_COUNT;++i) total=(uint16_t)(total+doom_prof_time[i]);
    doom_draw_profile_pair(1,'P',doom_profile_percent(doom_prof_time[DOOM_PROF_PREP],total));
    doom_draw_profile_pair(7,'B',doom_profile_percent(doom_prof_time[DOOM_PROF_BSP],total));
#if DOOM_SEG_PROFILE_DETAIL
    doom_draw_profile_pair(13,'D',doom_profile_percent(doom_prof_time[DOOM_PROF_DECODE],total));
    doom_draw_profile_pair(19,'T',doom_profile_percent(doom_prof_time[DOOM_PROF_XFORM],total));
    doom_draw_profile_pair(25,'H',doom_profile_percent(doom_prof_time[DOOM_PROF_HLR],total));
    doom_draw_profile_pair(31,'E',doom_profile_percent(doom_prof_time[DOOM_PROF_ENTITY],total));
    doom_draw_profile_pair(37,'O',doom_profile_percent(doom_prof_time[DOOM_PROF_OVERLAY],total));
    cache_total=(uint16_t)(doom_prof_cache_hit+doom_prof_cache_miss);
    doom_draw_profile_pair(43,'C',doom_profile_percent(doom_prof_cache_hit,cache_total));
    doom_draw_profile_pair(49,'A',doom_profile_percent(doom_prof_seg_accepted,doom_prof_seg_tested));
#else
    doom_draw_profile_pair(13,'S',doom_profile_percent(doom_prof_time[DOOM_PROF_SEG],total));
    doom_draw_profile_pair(19,'E',doom_profile_percent(doom_prof_time[DOOM_PROF_ENTITY],total));
    doom_draw_profile_pair(25,'O',doom_profile_percent(doom_prof_time[DOOM_PROF_OVERLAY],total));
    cache_total=(uint16_t)(doom_prof_cache_hit+doom_prof_cache_miss);
    doom_draw_profile_pair(31,'C',doom_profile_percent(doom_prof_cache_hit,cache_total));
#endif
}
#endif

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
    case DOOM_PICKUP_SOULSPHERE:return doom_notice_soul;
    case DOOM_PICKUP_MEGASPHERE:return doom_notice_megasphere;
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
     * legible over wireframe geometry at negligible cost. */
    for(uint8_t x=36u;x<100u;++x) sBuffer[(uint16_t)2u*DOOM_SCREEN_W+x]=0u;
    doom_draw_text_P((int16_t)(68-(int16_t)len*2),17,txt);
}

static void doom_draw_match_end(void)
{
    doom_draw_text_P(52,5,doom_winner_label);
    if(match_winner<DOOM_MAX_PLAYERS){
#if DOOM_UZENET
        doom_draw_player_name(40,19,match_winner);
#else
        doom_draw_char(56,19,'P');
        doom_draw_digit(64,19,(uint8_t)(match_winner+1u));
#endif
    }
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){
        if(!players[i].active) continue;
        const int16_t y=(int16_t)(28+i*6u);
#if DOOM_UZENET
        doom_draw_digit(8,y,i+1u);doom_draw_player_name(20,y,i);
        doom_draw_signed(112,y,players[i].frags);
#else
        doom_draw_char(44,y,'P');doom_draw_digit(48,y,(uint8_t)(i+1u));
        doom_draw_char(52,y,':');doom_draw_signed(56,y,players[i].frags);
#endif
    }
    doom_draw_text_P(44,54,doom_rematch_label);
    doom_draw_text_P(40,59,doom_title_return_label);
}


static __attribute__((noinline)) void doom_draw_game_menu(void)
{
#if DOOM_UZENET
    for(uint8_t page=3u;page<7u;++page)memset(&sBuffer[(uint16_t)page*DOOM_SCREEN_W+36u],0,56u);
    doom_draw_text_P(56,29,doom_menu_label);
    doom_draw_char(40,(int16_t)(30+game_menu*9u),'>');
    doom_draw_text_P(44,39,doom_continue_label);
    doom_draw_text_P(44,48,doom_quit_label);
#else
    /* Page-aligned 56x32 reserve over the center of the live view. This is
     * intentionally independent of the scoreboard's upper-right reserve. */
    for(uint8_t page=2u;page<6u;++page){
        uint8_t *d=&sBuffer[(uint16_t)page*DOOM_SCREEN_W+36u];
        for(uint8_t x=0u;x<56u;++x) d[x]=0u;
    }
    doom_draw_text_P(56,19,doom_menu_label);
    doom_draw_char(40,(int16_t)(20+game_menu*9u),'>');
    doom_draw_text_P(44,29,doom_continue_label);
    doom_draw_text_P(44,38,doom_quit_label);
#endif
}

/* Yaw- and pitch-locked sky starfield drawn only in open sky columns above
 * rooflines (automatically occluded wherever a wall or stipple sits above). */
static __attribute__((noinline)) void doom_draw_sky_stars(void)
{
    const uint16_t yaw=player_angle;
    const int8_t horizon=(int8_t)(DOOM_HALF_H-3+view_shear_px);
    for(uint8_t i=0u;i<32u;++i){
        const uint16_t rel=(uint16_t)((yaw-(uint16_t)i*37u)&1023u);
        if(rel>=256u) continue;
        const int8_t sy=(int8_t)(((uint8_t)(i*13u)&23u)+view_shear_px);
        if(sy<1 || sy>=horizon) continue;
        const uint8_t pg=(uint8_t)((uint8_t)sy>>3);
        const uint8_t bit=(uint8_t)((uint8_t)sy&7u);
        uint8_t *col=sBuffer+(uint8_t)(rel>>1);
        uint8_t hit=0u;
        for(uint8_t p=0u;p<pg;++p,col+=DOOM_SCREEN_W) hit|=*col;
        hit|=(uint8_t)(*col&pgm_read_byte(&doom_page_bot_mask[bit]));
        if(!hit) *col|=(uint8_t)(1u<<bit);
    }
}

static void doom_draw_crosshair_overlay(void)
{
    uint8_t *const p3=sBuffer+3u*DOOM_SCREEN_W;
    uint8_t *const p4=sBuffer+4u*DOOM_SCREEN_W;
    if(players[local_slot].respawn_ticks) return;
    if(hitmarker_ticks){
        /* Clear a dark halo behind the 7x7 hitmarker so it pops over stippled walls. */
        for(uint8_t x=(uint8_t)(DOOM_HALF_W-4u);x<=(uint8_t)(DOOM_HALF_W+4u);++x){
            p3[x]&=0x0Fu; p4[x]&=0xE0u;
        }
        for(uint8_t k=1u;k<=3u;++k){
            const uint8_t hi=(uint8_t)(0x80u>>(k-1u));
            const uint8_t lo=(uint8_t)(1u<<k);
            p3[DOOM_HALF_W-k]|=hi; p3[DOOM_HALF_W+k]|=hi;
            p4[DOOM_HALF_W-k]|=lo; p4[DOOM_HALF_W+k]|=lo;
        }
        return;
    }
#if DOOM_BLINK_CROSSHAIR && !DOOM_WALL_STIPPLE
    if(render_phase & 1u) return;
#endif
    /* Steady black-haloed tactical crosshair centered at (64, 32): 1-px dark
     * margin around four 2-px arms + center dot for crisp readability over both
     * black voids and 50% stippled walls. */
    for(uint8_t x=(uint8_t)(DOOM_HALF_W-4u);x<=(uint8_t)(DOOM_HALF_W+4u);++x){
        p3[x]&=0x7Fu; p4[x]&=0xFCu;
    }
    for(uint8_t x=(uint8_t)(DOOM_HALF_W-1u);x<=(uint8_t)(DOOM_HALF_W+1u);++x){
        p3[x]&=0x0Fu; p4[x]&=0xE0u;
    }
    p4[DOOM_HALF_W-3u]|=0x01u;
    p4[DOOM_HALF_W-2u]|=0x01u;
    p4[DOOM_HALF_W+2u]|=0x01u;
    p4[DOOM_HALF_W+3u]|=0x01u;
    p3[DOOM_HALF_W]   |=0x60u;
    p4[DOOM_HALF_W]   |=0x0Du; /* center dot (bit 0) + lower arm (bits 2..3) */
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

#if DOOM_CHAINLOAD
static void doom_chain_fail(uint8_t code) __attribute__((noreturn));
static void doom_chain_fail(uint8_t code)
{
    ArduboyClear();
    doom_draw_text_P(12,12,PSTR("CHAINLOAD ERROR"));
    doom_draw_digit(60,26,code);
    doom_draw_text_P(12,42,PSTR("BOOT MEGADOOM UZE"));
    ArduboyDisplay();
    for(;;) WaitVsync(1);
}

static void doom_chain_return(uint8_t link)
{
    DoomChainState state;
    state.level=(DOOM_CHAIN_RECORD-1u)%DOOM_CHAIN_LEVELS;
    state.link=link;
    state.bots=bot_count;state.skill=bot_skill;state.limit=frag_limit_index;
    state.controls=doom_super_mouse_mode();
    state.music=DoomChainMusicChoice();
    state.ram_banks=DoomChainRamBanks();
    doom_chain_fail(DoomChainBoot(&state,0u));
}
#endif

int main(void)
{
#if DOOM_CHAINLOAD
    DoomChainState chain_state;
    if(!DoomChainAttach(&chain_state,DOOM_CHAIN_RECORD)) doom_chain_fail(7u);
#endif
    uint16_t last_tick;
    uint8_t pending_ticks=0u;
    uint8_t render_ticks=0u;
#if DOOM_FPS_COUNTER
    uint8_t fps_renders=0u;
    uint8_t fps_last_vsync;
#endif
    local_slot=0u;game_mode=DOOM_MODE_TITLE;desired_weapon=DOOM_WEAPON_SSG;
#if DOOM_MULTI_LEVEL
    doom_selected_level=0u;
#endif
    title_choice=0u;game_menu=0u;frag_limit_index=1u;match_over=0u;match_winner=0xffu;bot_skill=DOOM_BOT_SKILL_NORMAL;bot_count=1u;link_seed=DOOM_PRACTICE_SEED;view_shear_q4=0;render_phase=0u;
    for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i){players[i].frags=0u;prev_input[i]=0u;prev_aux[i]=0u;}
    SetPalette(DOOM_COLOR_WHITE,DOOM_COLOR_BLACK);
    /* Initialize the player before the first map load.  doom_load_level() then
     * starts that map's score once metadata/music are resident in SPI RAM. */
    DoomSound_Init();
#if DOOM_EXTERNAL_SUPPORT
    {
        const uint8_t support_error=doom_support_init();
        if(support_error!=DOOM_SUPPORT_OK) doom_support_fail(support_error);
    }
#endif
    doom_chat_reset();doom_reset_match();doom_bot_reset();
#if DOOM_CHAINLOAD
    bot_count=chain_state.bots;
    if(!chain_state.link && !bot_count)bot_count=1u;
    bot_skill=chain_state.skill;frag_limit_index=chain_state.limit;
    title_choice=(chain_state.controls&1u)?DOOM_CONTROLS_SUPERMOUSE:0u;
    {const uint8_t sens=(uint8_t)((chain_state.controls>>1)&15u);mouse_sens=(sens>=1u && sens<=9u)?sens:DOOM_MOUSE_SENS_DEFAULT;}

    old_pad=doom_poll_controller(); /* Consume buttons held through chainloading. */
    DoomSound_LevelLoaded();
#if defined(__AVR__) && DOOM_UZENET && DOOM_CHAINLOAD
    doom_begin_link();
#else
    if(chain_state.link) doom_begin_link();
    else{
        game_mode=DOOM_MODE_BOT;
        link_seed=(uint16_t)(doom_seed_now()^0xb07u);
        doom_reset_match();doom_bot_reset();
    }
#endif
    render_ticks=DOOM_FRAME_TICKS;
#endif
    last_tick=GetVsyncCounter();
#if DOOM_FPS_COUNTER
    fps_last_vsync=(uint8_t)last_tick;
    doom_fps_value=0u;
#endif
    for(;;){
        uint16_t now,elapsed,pad,pressed;
        uint16_t kbstate=0u;
        uint8_t key_event=0u;
#if WITH_KEYBOARD
        uint8_t keyboard_key=0u,key_consumed=0u;
#endif
        int16_t fine_turn=0;
        DoomSound_Pump(); /* Refill audio and service Uzenet without SD access. */
#if DOOM_UZENET && !DOOM_ADPCM4
        DoomNetPoll();
#endif
        now=GetVsyncCounter();
        elapsed=(uint16_t)(now-last_tick);last_tick=now;
        if(elapsed>DOOM_MAX_SIM_TICKS) elapsed=DOOM_MAX_SIM_TICKS;
        pending_ticks=(uint8_t)(pending_ticks+(uint8_t)elapsed);
        if(pending_ticks>DOOM_MAX_SIM_TICKS) pending_ticks=DOOM_MAX_SIM_TICKS;
        render_ticks=(uint8_t)(render_ticks+(uint8_t)elapsed);
        doom_video_tint_update((uint8_t)elapsed);

        /* JOYPAD: stock P1 poll only. SUPER MOUSE: one shared two-port base
         * transaction plus an extension only for the detected mouse. */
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

        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT){
            /* Vertical aim is intentionally mouse-only while alive. During the
             * death camera, ignore mouse pitch and gently recenter the shear so
             * the sinking view stays level while yaw follows the killer. */
            if(players[local_slot].respawn_ticks){
                if(view_shear_q4>0) view_shear_q4=(view_shear_q4>2)?(int16_t)(view_shear_q4-2):0;
                else if(view_shear_q4<0) view_shear_q4=(view_shear_q4<-2)?(int16_t)(view_shear_q4+2):0;
                fine_turn=0;
            }else{
                if(doom_super_mouse_mode() && mouse_present && mouse_dy)
                    doom_adjust_view_shear((int16_t)-mouse_dy*DOOM_LOOK_MOUSE_QUARTERS);
                fine_turn=(doom_super_mouse_mode() && mouse_present)?doom_mouse_turn_code():0;
            }
        }

        if(game_mode==DOOM_MODE_TITLE){
#if DOOM_CHAINLOAD
            doom_chain_return(chain_state.link);
#else
            pending_ticks=0u;
#if DOOM_MULTI_LEVEL
            if(pressed&BTN_UP){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r?r-1u:3u));}
            if(pressed&BTN_DOWN){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r>=3u?0u:r+1u));}
#else
            if(pressed&BTN_UP){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r?r-1u:3u));}
            if(pressed&BTN_DOWN){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r>=3u?0u:r+1u));}
#endif
            if(pressed&BTN_SELECT) frag_limit_index=(uint8_t)((frag_limit_index+1u)&3u);
#if DOOM_MULTI_LEVEL
            if(doom_title_row()==0u){
                if(pressed&BTN_LEFT) doom_selected_level=(uint8_t)(doom_selected_level?doom_selected_level-1u:DOOM_LEVEL_COUNT-1u);
                if(pressed&BTN_RIGHT) doom_selected_level=(uint8_t)((doom_selected_level+1u)%DOOM_LEVEL_COUNT);
            }else if(doom_title_row()==1u){
                if(pressed&BTN_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_X) bot_count=(uint8_t)(bot_count>=DOOM_MAX_BOTS?1u:bot_count+1u);
                if(pressed&BTN_Y) bot_count=(uint8_t)(bot_count<=1u?DOOM_MAX_BOTS:bot_count-1u);
            }else if(doom_title_row()==2u){
                if(pressed&BTN_LEFT) frag_limit_index=(uint8_t)((frag_limit_index+3u)&3u);
                if(pressed&BTN_RIGHT) frag_limit_index=(uint8_t)((frag_limit_index+1u)&3u);
            }else{
                if(pressed&(BTN_LEFT|BTN_RIGHT|BTN_A|BTN_B)) doom_controls_toggle();
            }
#else
            if(doom_title_row()==0u){
                if(pressed&BTN_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_X) bot_count=(uint8_t)(bot_count>=DOOM_MAX_BOTS?1u:bot_count+1u);
                if(pressed&BTN_Y) bot_count=(uint8_t)(bot_count<=1u?DOOM_MAX_BOTS:bot_count-1u);
            }else if(doom_title_row()==2u){
                if(pressed&BTN_LEFT) frag_limit_index=(uint8_t)((frag_limit_index+3u)&3u);
                if(pressed&BTN_RIGHT) frag_limit_index=(uint8_t)((frag_limit_index+1u)&3u);
            }else{
                if(pressed&(BTN_LEFT|BTN_RIGHT|BTN_A|BTN_B)) doom_controls_toggle();
            }
#endif
#if WITH_KEYBOARD
#if DOOM_MULTI_LEVEL
            if(keyboard_key==KB_UP){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r?r-1u:3u));}
            if(keyboard_key==KB_DOWN){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r>=3u?0u:r+1u));}
            if(doom_title_row()==0u){
                if(keyboard_key==KB_LEFT) doom_selected_level=(uint8_t)(doom_selected_level?doom_selected_level-1u:DOOM_LEVEL_COUNT-1u);
                if(keyboard_key==KB_RIGHT) doom_selected_level=(uint8_t)((doom_selected_level+1u)%DOOM_LEVEL_COUNT);
            }else if(doom_title_row()==1u){
                if(keyboard_key==KB_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(keyboard_key==KB_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
            }
#else
            if(keyboard_key==KB_UP){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r?r-1u:3u));}
            if(keyboard_key==KB_DOWN){const uint8_t r=doom_title_row();doom_title_set_row((uint8_t)(r>=3u?0u:r+1u));}
            if(doom_title_row()==0u){
                if(keyboard_key==KB_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(keyboard_key==KB_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
            }
#endif
            if(doom_title_row()==3u && (keyboard_key==KB_LEFT || keyboard_key==KB_RIGHT)) doom_controls_toggle();
#endif
            if(((pressed&BTN_START)!=0u) ||
               ((doom_title_row()!=3u) && ((pressed&(BTN_A|BTN_B))!=0u))
#if WITH_KEYBOARD
               || keyboard_key==KB_ENTER
#endif
              ){
#if DOOM_MULTI_LEVEL
                const uint8_t start_link=(uint8_t)(doom_title_row()==2u);
                if(doom_loaded_level!=doom_selected_level){
                    const uint8_t load_error=doom_load_level(doom_selected_level);
                    if(load_error!=DOOM_SUPPORT_OK) doom_support_fail(load_error);
                }
#endif
                for(uint8_t i=0u;i<DOOM_MAX_PLAYERS;++i) players[i].frags=0u;
                desired_weapon=DOOM_WEAPON_SSG;view_shear_q4=0;
                local_slot=0u;
#if DOOM_MULTI_LEVEL
                if(!start_link){
#else
                if(doom_title_row()==0u){
#endif
                    game_mode=DOOM_MODE_BOT;
                    link_seed=(uint16_t)(doom_seed_now()^0xb07u);
                    doom_reset_match();doom_bot_reset();
                }else doom_begin_link();
                game_menu=0u;
                pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;
            }
#endif
        }else{
            uint8_t menu_action=doom_game_menu_input(pressed);
            uint8_t leave_game=(uint8_t)(menu_action==2u);
            uint8_t menu_block=(uint8_t)(game_menu || menu_action);
            if(!menu_block && (pressed&BTN_Y)) desired_weapon=doom_next_owned_weapon(&players[local_slot],desired_weapon,0u);
#if WITH_KEYBOARD
#if WITH_LINK_CHAT
            if(!menu_block && !chat_active && !key_consumed){
#else
            if(!menu_block){
#endif
                if(keyboard_key=='1') desired_weapon=DOOM_WEAPON_SSG;
                else if(keyboard_key=='2') desired_weapon=DOOM_WEAPON_ROCKET;
                else if(keyboard_key=='3') desired_weapon=DOOM_WEAPON_PLASMA;
                else if(keyboard_key=='4') desired_weapon=DOOM_WEAPON_CHAINGUN;
#if WITH_LINK_CHAT
            }
#else
            }
#endif
#endif
            if(match_over && (pressed&BTN_SELECT)) leave_game=1u;
            if(leave_game){
                if(game_mode==DOOM_MODE_LINK) doom_cancel_link();
                else if(game_mode==DOOM_MODE_BOT) game_mode=DOOM_MODE_TITLE;
                game_menu=0u;pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;
            }
            if(game_mode==DOOM_MODE_CONNECT && (pressed&BTN_SELECT
#if WITH_KEYBOARD
               || keyboard_key==KB_ESC
#endif
              )) doom_cancel_link();
            /* The outer loop samples controls at 60 Hz, but gameplay itself is
             * one deterministic 30 Hz tick per two VSYNCs. This is the cadence
             * the renderer and Catacombs-derived direct link can realistically
             * sustain. Short actions and mouse motion are accumulated between
             * game ticks so input responsiveness is not quantized to polling. */
            if(game_mode==DOOM_MODE_CONNECT){
                while(pending_ticks){doom_connect_tick();pending_ticks--;}
            }else if(game_mode==DOOM_MODE_BOT){
                uint8_t raw=doom_encode_input(menu_block?0u:pad,menu_block?0u:kbstate);
                uint8_t state_aux=doom_encode_aux(menu_block?0u:pad,menu_block?0u:pressed,
                                                  menu_block?0u:kbstate,menu_block?0u:key_event,0);
                int16_t mp=(int16_t)(bot_mouse_turn_pending+(menu_block?0:fine_turn));
                if(mp>DOOM_MOUSE_PENDING_MAX) mp=DOOM_MOUSE_PENDING_MAX; else if(mp<-DOOM_MOUSE_PENDING_MAX) mp=-DOOM_MOUSE_PENDING_MAX;
                bot_mouse_turn_pending=mp;
                bot_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));
                bot_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));
                /* Bot/single-player is the only gameplay mode that pauses. */
                if(game_menu) pending_ticks=0u;
                while(!game_menu && pending_ticks>=DOOM_GAME_VSYNC_TICKS){
                    DoomSound_Pump();
                    int8_t mt=doom_take_mouse_turn(&bot_mouse_turn_pending);
                    uint8_t in=(uint8_t)(raw|bot_pending_input_actions);
                    uint8_t aux=(uint8_t)((state_aux&DA_STATE_MASK)|bot_pending_aux_actions|
                                (((uint8_t)mt&0x0fu)<<DA_TURN_SHIFT));
                    bot_pending_input_actions=bot_pending_aux_actions=0u;
                    doom_bot_tick();
                    doom_sim_tick_bots(in,aux,doom_clamp_pitch_q4(view_shear_q4));
                    pending_ticks=(uint8_t)(pending_ticks-DOOM_GAME_VSYNC_TICKS);sim_frame++;
                }
            }else if(game_mode==DOOM_MODE_LINK){
                uint8_t raw=doom_encode_input(menu_block?0u:pad,menu_block?0u:kbstate);
                uint8_t state_aux=doom_encode_aux(menu_block?0u:pad,menu_block?0u:pressed,
                                                  menu_block?0u:kbstate,menu_block?0u:key_event,0);
                int16_t mp=(int16_t)(link_mouse_turn_pending+(menu_block?0:fine_turn));
                if(mp>DOOM_MOUSE_PENDING_MAX) mp=DOOM_MOUSE_PENDING_MAX; else if(mp<-DOOM_MOUSE_PENDING_MAX) mp=-DOOM_MOUSE_PENDING_MAX;
                link_mouse_turn_pending=mp;
                link_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));
                link_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));

                while(pending_ticks>=DOOM_GAME_VSYNC_TICKS){
                    DoomSound_Pump();
#if !DOOM_UZENET
                    uint8_t li,ri;int8_t lw,rw,lp,rp;
#endif
                    const uint16_t target=(uint16_t)(link_frame+1u);
                    if(target!=link_sample_target){
#if !DOOM_UZENET
                        doom_bot_tick();
                        SerialLink_SetBotInput(bot_input[local_slot],bot_aux[local_slot],bot_pitch_q4[local_slot]);
#endif
                        if(target!=link_mouse_turn_target){
                            link_mouse_turn_code=doom_take_mouse_turn(&link_mouse_turn_pending);
                            link_mouse_turn_target=target;
                        }
                        link_sample_raw=(uint8_t)(raw|link_pending_input_actions);
                        link_sample_aux=(uint8_t)((state_aux&DA_STATE_MASK)|link_pending_aux_actions|
                             (((uint8_t)link_mouse_turn_code&0x0fu)<<DA_TURN_SHIFT));
                        link_sample_pitch=doom_clamp_pitch_q4(view_shear_q4);
                        link_pending_input_actions=0u;link_pending_aux_actions=0u;
                        link_sample_target=target;
                    }
#if DOOM_UZENET
                    const uint8_t *pads=DoomNetExchange(link_sample_raw,link_sample_aux,link_sample_pitch);
                    if(!pads){
                        if(DoomNetFailed()){doom_cancel_link();break;}
                        if(DoomNetJoining()){
                            uint16_t wait=GetVsyncCounter();
                            do{
                                (void)DoomNetExchange(0u,0u,0);
                                if(!DoomNetJoining() || DoomNetFailed())break;
                                DoomSound_Pump();
                            }while(GetVsyncCounter()==wait);
                            pending_ticks=DoomNetJoining()?(uint8_t)(DOOM_GAME_VSYNC_TICKS-1u):0u;
                            break;
                        }
                        /* Use idle time for UART work; a ready grant takes
                         * priority over another render of the same state. */
                        uint16_t wait=GetVsyncCounter();
                        uint8_t ready;
                        do{
                            ready=DoomNetPoll();
                            if(ready)break;
                            DoomSound_Pump();
                        }while(GetVsyncCounter()==wait);
                        if(ready)continue;
                        break;
                    }
                    /* Bot LOS and autoaim must not depend on the last render. */
                    doom_prepare_player_subsectors();
                    doom_bot_tick();
                    doom_sim_tick_online(pads);
#else
                    if(!SerialLink_ExchangeInputs(link_frame,link_sample_raw,(int8_t)link_sample_aux,
                                                  link_sample_pitch,
                                                  &li,&lw,&lp,&ri,&rw,&rp)){
                        link_wait_ticks=(uint8_t)(link_wait_ticks+(uint8_t)elapsed);
                        if(link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
                        WaitVsync(1u);break;
                    }
                    link_wait_ticks=0u;
                    if(local_slot==0u)
                        doom_sim_tick(li,(uint8_t)lw,lp,ri,(uint8_t)rw,rp);
                    else
                        doom_sim_tick(ri,(uint8_t)rw,rp,li,(uint8_t)lw,lp);
#endif
                    link_frame++;sim_frame++;
#if DOOM_UZENET
                    __asm__ __volatile__(".global doom_net_step_done\ndoom_net_step_done:\nnop" ::: "memory");
#endif
                    pending_ticks=(uint8_t)(pending_ticks-DOOM_GAME_VSYNC_TICKS);
                }
#if DOOM_UZENET
                /* Pipeline the next tick's UM_EXCHANGE before rendering so UART TX,
                 * Internet RTT, and remote render overlap with doom_render_world(). */
                if(game_mode==DOOM_MODE_LINK && render_ticks>=DOOM_FRAME_TICKS &&
                   !DoomNetJoining() && !DoomNetFailed()){
                    const uint16_t target=(uint16_t)(link_frame+1u);
                    if(target!=link_sample_target){
                        if(target!=link_mouse_turn_target){
                            link_mouse_turn_code=doom_take_mouse_turn(&link_mouse_turn_pending);
                            link_mouse_turn_target=target;
                        }
                        link_sample_raw=(uint8_t)(raw|link_pending_input_actions);
                        link_sample_aux=(uint8_t)((state_aux&DA_STATE_MASK)|link_pending_aux_actions|
                             (((uint8_t)link_mouse_turn_code&0x0fu)<<DA_TURN_SHIFT));
                        link_sample_pitch=doom_clamp_pitch_q4(view_shear_q4);
                        link_pending_input_actions=0u;link_pending_aux_actions=0u;
                        link_sample_target=target;
                    }
                    DoomNetPreSend(link_sample_raw,link_sample_aux,link_sample_pitch);
                }
#endif
            }
        }

        /* Network waits must still present the latest confirmed state. */
#if DOOM_UZENET
        if(game_mode==DOOM_MODE_BOT && pending_ticks>=DOOM_GAME_VSYNC_TICKS) continue;
#else
        /* If an expensive render left a complete 30 Hz game tick in backlog,
         * skip presentation until simulation catches up. This trades visual FPS
         * for constant world speed instead of turning complex views into slow motion. */
        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT &&
           pending_ticks>=DOOM_GAME_VSYNC_TICKS) continue;
#endif
        if(render_ticks<DOOM_FRAME_TICKS) continue;
        bot_ai_budget=(uint8_t)((bot_ai_budget&2u)|(render_ticks>5u));
        render_ticks=0u;
#if DOOM_MULTI_LEVEL
        if(game_mode==DOOM_MODE_TITLE && doom_preview_level!=doom_selected_level)
            (void)doom_load_preview(doom_selected_level);
#endif
        doom_acquire_draw_buffer();
        ArduboyClear();
        if(game_mode==DOOM_MODE_TITLE){
            doom_draw_title();
        }else if(game_mode==DOOM_MODE_CONNECT){
            doom_draw_title();
            doom_draw_status_overlay();
#if DOOM_UZENET
        }else if(DoomNetJoining()){
            doom_draw_title();
            doom_draw_text_P(36,28,PSTR("PLAYER JOINING"));
#endif
        }else if(match_over){
            doom_draw_match_end();
        }else{
#if DOOM_RENDER_PROFILE
            uint16_t overlay_start;
#endif
            doom_render_world();
#if DOOM_RENDER_PROFILE
            overlay_start=doom_profile_stamp();
#endif
            doom_draw_sky_stars();
            doom_draw_status_overlay();
            doom_draw_pickup_notice();
            doom_draw_weapon_overlay();
            doom_draw_crosshair_overlay();
            doom_draw_chat_overlay();
            if(game_menu) doom_draw_game_menu();
#if DOOM_RENDER_PROFILE
            doom_prof_time[DOOM_PROF_OVERLAY]=doom_profile_elapsed(overlay_start,doom_profile_stamp());
            doom_draw_render_profile();
#endif
        }
#if DOOM_FPS_COUNTER
        doom_draw_fps();
#endif
#if DOOM_ADPCM4
        DoomWaitHsyncWindow(120u);
#endif
        ArduboyDisplay();
        doom_draw_release_tick=GetVsyncCounter();
        doom_draw_pending=1u;
#if DOOM_FPS_COUNTER
        /* Presentation-clock sampling keeps FPS diagnostics out of catch-up
         * logic and shares the timestamp already taken by Display(). */
        if((uint8_t)((uint8_t)doom_draw_release_tick-fps_last_vsync)>=60u){
            doom_fps_value=fps_renders;fps_renders=0u;
            fps_last_vsync=(uint8_t)doom_draw_release_tick;
        }
        fps_renders++;
#endif
        render_phase++;
    }
}
