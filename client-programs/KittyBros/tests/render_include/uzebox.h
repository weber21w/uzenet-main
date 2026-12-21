#ifndef KITTY_HOST_UZEBOX_H
#define KITTY_HOST_UZEBOX_H
#include <stdint.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
#define SCREEN_TILES_H 30
#define SCREEN_TILES_V 26
#define VRAM_TILES_H 30
#define VRAM_TILES_V 26
#define RAM_TILES_COUNT 56
extern uint8_t vram[];
#define BTN_LEFT 1
#define BTN_RIGHT 2
#define BTN_A 4
#define BTN_B 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_SELECT 64
#define BTN_START 128
#define MAX_SPRITES 12
#define SPRITE_FLIP_X 1
#define SPRITE_FLIP_Y 2
typedef struct { uint8_t x,y,tileIndex,flags; } SpriteStruct;
extern SpriteStruct sprites[MAX_SPRITES];
void SetTile(uint8_t,uint8_t,uint8_t);
void ClearVram(void);
uint8_t GetTile(uint8_t,uint8_t);
void RestoreBackground(void);
void SetTileTable(const char *);
void SetSpritesTileTable(const char *);
void SetMixerWave(uint8_t,uint8_t);
void SetMixerNote(uint8_t,uint8_t);
void SetMixerVolume(uint8_t,uint8_t);
void WaitVsync(uint8_t);
uint16_t ReadJoypad(uint8_t);
void ProcessSprites(void);
void BlitSprite(uint8_t,uint8_t,int16_t,int16_t);
void SetPalette(const uint8_t *,uint8_t);
void SetRenderingParameters(uint8_t,uint8_t);
uint16_t GetVsyncCounter(void);
int8_t UartSendChar(uint8_t);
int16_t UartReadChar(void);
uint8_t UartUnreadCount(void);
uint8_t IsUartRxBufferEmpty(void);
uint8_t IsUartTxBufferEmpty(void);
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
#endif
