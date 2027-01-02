#ifndef TEST_UZEBOX_H
#define TEST_UZEBOX_H
#include <stdint.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_START 8
#define BTN_SELECT 4
#define BTN_A 256
#define BTN_B 1
u16 ReadJoypad(u8 player);
void WaitVsync(u8 fields);
#endif
