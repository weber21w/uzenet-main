#ifndef UZESWOS_GOALKEEPER_SPRITES_H
#define UZESWOS_GOALKEEPER_SPRITES_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif
#define SWOS_GOALKEEPER_FRAME_COUNT 58u
#ifdef UZESWOS_HOST
extern const u8 swosGoalkeeperSpriteData[];
extern const u8 swosGoalkeeperFrameWidth[SWOS_GOALKEEPER_FRAME_COUNT];
extern const u8 swosGoalkeeperFrameHeight[SWOS_GOALKEEPER_FRAME_COUNT];
extern const u8 swosGoalkeeperFrameBpr[SWOS_GOALKEEPER_FRAME_COUNT];
extern const s8 swosGoalkeeperFrameCenterX[SWOS_GOALKEEPER_FRAME_COUNT];
extern const s8 swosGoalkeeperFrameCenterY[SWOS_GOALKEEPER_FRAME_COUNT];
#endif
#ifdef UZESWOS_HOST
extern const u16 swosGoalkeeperFrameOffset[SWOS_GOALKEEPER_FRAME_COUNT];
#endif
#endif
