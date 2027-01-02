#ifndef TEST_UZEBOX_H
#define TEST_UZEBOX_H
#include <stdint.h>
#include <stdbool.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;
#define BTN_B 1
#define BTN_Y 2
#define BTN_SELECT 4
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define MAX_SPRITES 4
#define RAM_TILES_COUNT 24
#define SetRamTile(x,y,i) SetTile(x,y,(u8)((i)-RAM_TILES_COUNT))
#define SPRITE_OFF 4
#define SPRITE_FLIP_Y 2
#define SPRITE_FLIP_X 1
#define UART_RX_BUFFER_SIZE 64
extern volatile uint8_t uart_rx_faults;
struct SpriteStruct {u8 x,y,tileIndex,flags;};
extern struct SpriteStruct sprites[4];
extern u8 vram[768],ram_tiles[1536];
void SetTile(u8,u8,u8);void ClearVram(void);void WaitVsync(u8);
void SetUserRamTilesCount(u8);
void SetTileTable(const char*);void SetSpritesTileTable(const char*);
void SetFontTilesIndex(u8);void SetUserPreVsyncCallback(void(*)(void));void SetUserPostVsyncCallback(void(*)(void));
void FadeIn(u8,bool);void SetSpriteVisibility(bool);void Print(u8,u8,PGM_P);void PrintByte(u8,u8,u8,bool);void PrintChar(u8,u8,char);
u16 ReadJoypad(u8);u16 GetVsyncCounter(void);
s8 UartSendChar(u8);s16 UartReadChar(void);u8 UartUnreadCount(void);
void InitUartRxBuffer(void);void InitUartTxBuffer(void);
#endif
