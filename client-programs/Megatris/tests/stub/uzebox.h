#ifndef UZEBOX_H
#define UZEBOX_H
#include <stdint.h>
#define BTN_A 256
#define BTN_B 1
#define BTN_SELECT 4
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_SR 2048
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
u16 GetVsyncCounter(void);
s16 UartReadChar(void);
s8 UartSendChar(u8 byte);
u8 UartUnreadCount(void);
u8 IsUartRxBufferEmpty(void);
void PrintChar(int x,int y,char c);
#endif
