#ifndef UZESWOS_PLAYER_SPRITES_H
#define UZESWOS_PLAYER_SPRITES_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif
#define SWOS_PLAYER_FRAME_COUNT 92u
#define SWOS_PLAYER_SPRITE_TRANSPARENT 0u
#define SWOS_PLAYER_SPRITE_BLACK 1u
#define SWOS_PLAYER_SPRITE_SKIN 2u
#define SWOS_PLAYER_SPRITE_HAIR 3u
#define SWOS_PLAYER_SPRITE_SHIRT 4u
#define SWOS_PLAYER_SPRITE_SHORTS 5u
#define SWOS_PLAYER_SPRITE_SOCKS 6u
#ifdef UZESWOS_HOST
extern const u8 swosPlayerSpriteData[];
extern const u8 swosPlayerFrameWidth[SWOS_PLAYER_FRAME_COUNT];
extern const u8 swosPlayerFrameHeight[SWOS_PLAYER_FRAME_COUNT];
extern const u8 swosPlayerFrameBpr[SWOS_PLAYER_FRAME_COUNT];
extern const s8 swosPlayerFrameCenterX[SWOS_PLAYER_FRAME_COUNT];
extern const s8 swosPlayerFrameCenterY[SWOS_PLAYER_FRAME_COUNT];
#endif
#ifdef UZESWOS_HOST
extern const u16 swosPlayerFrameOffset[SWOS_PLAYER_FRAME_COUNT];
#endif
extern const u8 swosPlayerRunningFrame[8][4];
extern const u8 swosPlayerStandingFrame[8];
extern const u8 swosPlayerTackleFrame[8];
extern const u8 swosPlayerThrowWindupFrame[8];
extern const u8 swosPlayerThrowReadyFrame[8];
extern const u8 swosPlayerThrowReleaseFrame[8];
extern const u8 swosPlayerTackledFrame[8];
extern const u8 swosPlayerInjuredFrame[4];
extern const u8 swosPlayerHeaderFrame[8][3];
#endif
