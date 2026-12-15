#ifndef HOST_UZEBOX_H
#define HOST_UZEBOX_H
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
#define BTN_B 1
#define BTN_Y 2
#define BTN_SELECT 4
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_A 256
u16 ReadJoypad(u8 p);u16 GetVsyncCounter(void);void WaitVsync(u8 frames);
s8 UartSendChar(u8 b);s16 UartReadChar(void);u8 UartUnreadCount(void);bool IsUartRxBufferEmpty(void);
void InitUartRxBuffer(void);void InitUartTxBuffer(void);
#endif
