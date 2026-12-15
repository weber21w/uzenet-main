#ifndef UZEBOX_H
#define UZEBOX_H
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
#define SCREEN_TILES_H 32u
#define SCREEN_TILES_V 28u
#define MAX_SPRITES 23u
#ifdef JNB_REAL_BUTTONS
#define BTN_LEFT  64u
#define BTN_RIGHT 128u
#define BTN_UP    16u
#define BTN_DOWN  32u
#define BTN_A     256u
#define BTN_B     1u
#define BTN_START 8u
#else
#define BTN_LEFT  0x0001u
#define BTN_RIGHT 0x0002u
#define BTN_UP    0x0004u
#define BTN_DOWN  0x0008u
#define BTN_A     0x0010u
#define BTN_B     0x0020u
#define BTN_START 0x0040u
#endif
#define SPRITE_FLIP_X 1u
#define SPRITE_FLIP_Y 2u
typedef struct { u8 x,y,tileIndex,flags; } SpriteStruct;
extern SpriteStruct sprites[MAX_SPRITES];
void SetTile(u8 x,u8 y,unsigned int tile);
void ClearVram(void);
void SetTileTable(const char *table);
void SetSpritesTileBank(u8 bank,const char *table);
void InitMusicPlayer(const void *patches);
void SetMasterVolume(u8 volume);
void TriggerFx(u8 patch,u8 volume,bool retrig);
u16 ReadJoypad(u8 port);
void WaitVsync(u8 frames);
void ReadControllers(void);
u8 GetVsyncFlag(void);
void ClearVsyncFlag(void);
#endif
