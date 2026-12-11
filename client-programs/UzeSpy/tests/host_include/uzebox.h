#ifndef UZEBOX_H
#define UZEBOX_H
#include <stdbool.h>
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;
typedef void (*VsyncCallBackFunc)(void);

struct EepromBlockStruct { u16 id; u8 data[30]; };
char EepromReadBlock(u16 id, struct EepromBlockStruct *block);
char EepromWriteBlock(struct EepromBlockStruct *block);
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
u8 IsUartTxBufferFull(void);
s8 UartSendChar(u8 data);
u8 UartUnreadCount(void);
s16 UartReadChar(void);
u8 GetVsyncFlag(void);
u16 GetVsyncCounter(void);
void ClearVsyncFlag(void);
#define MIX_BANK_SIZE 262
#define BTN_UP 0x0001u
#define BTN_DOWN 0x0002u
#define BTN_LEFT 0x0004u
#define BTN_RIGHT 0x0008u
#define BTN_START 0x0010u
#define BTN_SELECT 0x0020u
#define BTN_A 0x0040u
#define BTN_B 0x0080u
#define BTN_X 0x0100u
#define BTN_Y 0x0200u
#define BTN_SL 0x0400u
#define BTN_SR 0x0800u
#define BTN_MOUSE_LEFT 0x1000u
#define BTN_MOUSE_RIGHT 0x2000u
unsigned int ReadJoypad(unsigned char pad);
void ClearVram(void);
void WaitVsync(int frames);
void SetUserPostVsyncCallback(VsyncCallBackFunc cb);
#endif
