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
#define BTN_UP 0x0001
#define BTN_DOWN 0x0002
#define BTN_LEFT 0x0004
#define BTN_RIGHT 0x0008
#define BTN_START 0x0010
#define BTN_SELECT 0x0020
#define BTN_A 0x0040
#define BTN_B 0x0080
#define BTN_X 0x0100
#define BTN_Y 0x0200
#define BTN_SL 0x0400
#define BTN_SR 0x0800
struct EepromBlockStruct { u16 id; u8 data[30]; };
char EepromReadBlock(u16 id, struct EepromBlockStruct *block);
char EepromWriteBlock(struct EepromBlockStruct *block);
void WaitVsync(int count);
u16 GetVsyncCounter(void);
void SetFontTilesIndex(u8 index);
void ClearVram(void);
void SetRenderingParameters(u8 first,u8 lines);
void Print(u8 x,u8 y,const char* s);
u16 ReadJoypad(u8 pad);
void InitUartRxBuffer(void);
extern volatile u8 uart_rx_faults;
void InitUartTxBuffer(void);
bool IsUartRxBufferEmpty(void);
bool IsUartTxBufferFull(void);
bool IsUartTxBufferEmpty(void);
s8 UartSendChar(u8 data);
s16 UartReadChar(void);
#endif
#define EMU_HINT_SPEED 0x82U
#define EmulatorHint(option, value) ((void)0)
