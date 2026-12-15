#ifndef BONE_TEST_UZEBOX_H
#define BONE_TEST_UZEBOX_H
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
#define BTN_LEFT 1
#define BTN_RIGHT 2
#define BTN_UP 4
#define BTN_DOWN 8
#define BTN_A 16
#define BTN_B 32
#define BTN_START 64
#define BTN_SELECT 128
u16 ReadJoypad(u8 port);
void WaitVsync(int count);
u16 GetVsyncCounter(void);
#endif
