#ifndef JUMPNBUMP_H
#define JUMPNBUMP_H

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <uzebox.h>

#ifndef JNB_LINK_CABLE
#define JNB_LINK_CABLE 0
#endif
#ifndef JNB_LINK_ROLE
#define JNB_LINK_ROLE 0
#endif

#include "data/gameplay_bg.inc"
#include "data/sprites.inc"

#define JNB_MASTER_VOLUME 255u
#define MAX_PLAYERS 4u

#define JNB_WORLD_W 352
#define JNB_WORLD_H 272
#define JNB_PLAYER_W 16
#define JNB_PLAYER_H 16
#define JNB_SCREEN_W (32u * 8u)
#define JNB_SCREEN_H (28u * 8u)

#define BAN_VOID   0u
#define BAN_SOLID  1u
#define BAN_WATER  2u
#define BAN_ICE    3u
#define BAN_SPRING 4u

#define STATE_DIR      0x01u
#define STATE_IN_WATER 0x02u
#define STATE_DEAD     0x04u

#define SFX_JUMP   0u
#define SFX_LAND   1u
#define SFX_DEATH  2u
#define SFX_SPRING 3u
#define SFX_SPLASH 4u

#define JUMP_GROUND    (-280000L)
#define JUMP_WATER     (-196608L)
#define STOMP_BOUNCE   (-180000L)
#define X_ACCEL_RUN      12288L
#define X_ACCEL_BRAKE    16384L
#define X_ACCEL_ICE       1024L
#define X_SPEED_MAX       98304L
#define GRAVITY_NORMAL    12288L
#define GRAVITY_WATER      1536L
#define Y_SPEED_MAX       327680L
#define RESPAWN_FRAMES        60u

#define MAP_W 22u
#define MAP_H 17u

#define GET_TEAM(p) ((u8)((teams >> ((p) * 2u)) & 0x03u))
#define SET_TEAM(p,t) do { \
    const u8 _shift = (u8)((p) * 2u); \
    teams = (u8)((teams & (u8)~(0x03u << _shift)) | (((t) & 0x03u) << _shift)); \
} while(0)

typedef struct {
    s32 x;
    s32 y;
    s32 x_add;
    s32 y_add;
    u16 pad;
    u16 last_pad;
    u8 state;
    u8 respawn_timer;
    u8 bumps;
    u8 bumped[MAX_PLAYERS];
} player_t;

extern player_t player[MAX_PLAYERS];
extern u8 player_enabled;
extern u8 bot_enabled;
extern u8 teams;
extern u16 jnb_frame_counter;

extern const u8 ban_map[MAP_H][MAP_W] PROGMEM;

u8 JnbBanAtCell(u8 row, u8 col);
u8 JnbBanAtPixel(s16 px, s16 py);
void JnbInitGame(void);
void JnbStepGame(void);
void JnbRenderGame(void);

#endif
