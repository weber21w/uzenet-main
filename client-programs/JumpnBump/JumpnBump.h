#ifndef JUMPNBUMP_H
#define JUMPNBUMP_H

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <uzebox.h>

#ifndef JNB_MODE18
#define JNB_MODE18 0
#endif
#ifndef JNB_LINK_CABLE
#define JNB_LINK_CABLE 0
#endif
#ifndef JNB_LINK_ROLE
#define JNB_LINK_ROLE 0
#endif
#ifndef JNB_UZENET
#define JNB_UZENET 0
#endif
#ifndef JNB_AUDIO
#define JNB_AUDIO 0
#endif
#ifndef JNB_ASM_GAME
#define JNB_ASM_GAME 0
#endif
#ifndef JNB_MODE18_STATIC_TEST
#define JNB_MODE18_STATIC_TEST 0
#endif
#if JNB_LINK_CABLE && JNB_UZENET
#error JNB_LINK_CABLE and JNB_UZENET are mutually exclusive transports
#endif

#ifndef JNB_GAME_TYPES_ONLY
#include "data/gameplay_bg.inc"
#if JNB_MODE18
#include "data/mode18_sprites.inc"
#include "data/mode18_exact_bg.inc"
#include "rcproam_spivram_mode.h"
#else
#include "data/sprites.inc"
#endif
#endif

#define JNB_MASTER_VOLUME 255u
#define MAX_PLAYERS 4u
#define JNB_PLAYER_COLOR_COUNT_TOTAL 4u

#define JNB_WORLD_W 352
#define JNB_WORLD_H 272
#define JNB_PLAYER_W 16
#define JNB_PLAYER_H 16
#if JNB_MODE18
#define JNB_SCREEN_W 240u
#define JNB_SCREEN_H 160u
#define JNB_HUD_H 8u
#define JNB_RASTER_H 168u
#if M18_VISIBLE_LINES != JNB_RASTER_H
#error JumpnBump Mode18 geometry must match M18_VISIBLE_LINES
#endif
#define JNB_ARENA_VIEW_BIT M18_VIEW_BIT(0)
#define JNB_HUD_VIEW_BIT   M18_VIEW_BIT(1)
#else
#define JNB_SCREEN_W (32u * 8u)
#define JNB_SCREEN_H (28u * 8u)
#endif

/* Signed Q10.6 fixed point: 1/64 pixel resolution, range -512..511.984.
 * This exactly covers the whole 352x272 level while keeping all hot physics
 * arithmetic 16-bit on AVR. */
#define JNB_FP_SHIFT 6u
#define JNB_FP_ONE   (1 << JNB_FP_SHIFT)
#define JNB_MAX_X_Q ((JNB_WORLD_W-JNB_PLAYER_W+1)*JNB_FP_ONE-1)

#define BAN_VOID   0u
#define BAN_SOLID  1u
#define BAN_WATER  2u
#define BAN_ICE    3u
#define BAN_SPRING 4u

#define STATE_DIR        0x01u
#define STATE_IN_WATER   0x02u
#define STATE_DEAD       0x04u
#define STATE_GROUNDED   0x08u /* derived each step: solid/ice/spring below feet */
#define STATE_ON_ICE     0x10u
#define STATE_JUMP_READY 0x20u /* original jump_ready: Up released since last jump */
#define STATE_JUMP_ABORT 0x40u /* original jump_abort: releasing Up cuts the rise */
#define STATE_INVINCIBLE 0x80u /* host-owned respawn protection, sent in snapshots */

#define SFX_JUMP   0u
#define SFX_LAND   1u
#define SFX_DEATH  2u
#define SFX_SPRING 3u
#define SFX_SPLASH 4u

/* Pass 22: constants are the original 16.16 Jump'n Bump values divided by
 * 1024 (16.16 -> Q10.6).  The original also ran its simulation at 60 Hz, so
 * no time rescaling is needed.  Fractional values (ice 0.75, water 1.5) are
 * dithered over frames so their mean is exact. */
#define JUMP_GROUND       (-273)  /* -280000  */
#define JUMP_WATER        (-192)  /* -196608  */
#define JUMP_SPRING       (-391)  /* -400000  */
#define STOMP_BOUNCE      (-256)  /* -262144: minimum stomp rebound */
#define JUMP_ABORT_GRAV      32   /*  32768: extra gravity while Up released */
#define X_ACCEL_RUN          12   /*  12288 */
#define X_ACCEL_TURN         16   /*  16384: accelerating against motion */
#define X_FRICTION           16   /*  16384: ground friction, no input */
#define X_SPEED_MAX          96   /*  98304 */
#define GRAVITY_NORMAL       12   /*  12288 */
#define Y_SPEED_MAX          320  /* 327680 */
#define FALL_ANIM_SPEED      36   /*  36864 */
#define WATER_SPEED_MAX      64   /*  65536 */
#define SPLASH_SPEED         32   /*  32768 */
#define COLLIDE_DIST       (12 << JNB_FP_SHIFT) /* 12 px box, both axes */
#define STOMP_DY_PX           5   /* |dy| > 5 px means one rabbit is on top */
#define RESPAWN_FRAMES        60u
#define CORPSE_FRAMES          5u /* original death anim: image 8 for 5 ticks */
#define INVINCIBLE_FRAMES    120u /* two seconds at the nominal 60-Hz simulation */

/* Original player animation ids. */
#define ANIM_IDLE  0u
#define ANIM_RUN   1u
#define ANIM_JUMP  2u
#define ANIM_FALL  3u
#define ANIM_SINK  4u
#define ANIM_SWIM  5u
#define ANIM_DEAD  6u

#define MAP_W 22u
#define MAP_H 17u

#define GET_TEAM(p) ((u8)((teams >> ((p) * 2u)) & 0x03u))
#define SET_TEAM(p,t) do { \
    const u8 _shift = (u8)((p) * 2u); \
    teams = (u8)((teams & (u8)~(0x03u << _shift)) | (((t) & 0x03u) << _shift)); \
} while(0)

typedef struct {
    s16 x;
    s16 y;
    s16 x_add;
    s16 y_add;
    u8 pad;
#if !JNB_AUDIO
    u8 last_pad;
#endif
    u8 state;
    u8 respawn_timer;
    u8 bumps;
#if !JNB_AUDIO
    u8 bumped[MAX_PLAYERS];
#endif
    u8 anim;       /* bits 0..2 anim id, bits 4..6 frame index */
    u8 anim_tick;
} player_t;
#include "gameplay/jnb_core_abi.h"
#if JNB_AUDIO
/* Historical per-opponent totals and previous-pad copies have no consumer
 * in the Mode 18 game. Keep the visible score and all simulation state. */
#define JNB_REMEMBER_PAD(p) ((void)0)
#else
#define JNB_REMEMBER_PAD(p) ((p)->last_pad=(p)->pad)
#endif

/* Spring board (original OBJ_SPRING): frame 5 is the resting frame. */
#define SPRING_FRAMES     6u
#define SPRING_REST_FRAME 5u
#define SPRING_TICKS      3u
extern u8 jnb_spring_frame;

/* Cosmetic gibs: drawn only with the sprite/RAM-tile budget a dead rabbit
 * frees, so they can never push Mode 18 over its compositor limit. */
#define JNB_MAX_GIBS 5u

extern player_t player[MAX_PLAYERS];
extern u8 player_enabled;
extern u8 bot_enabled;
extern u8 teams;
extern u8 jnb_frame_counter;

extern const u8 ban_map[MAP_H][(MAP_W + 1u) / 2u] PROGMEM;

u8 JnbBanAtCell(u8 row, u8 col);
u8 JnbBanAtPixel(s16 px, s16 py);
u8 JnbPlayerImage(const player_t *p);
void JnbInitGame(void);
u8 JnbStepGame(void);
void JnbRenderGame(void);

#endif
