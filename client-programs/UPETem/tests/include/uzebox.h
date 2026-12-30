#ifndef UZEBOX_HOST_TEST_H
#define UZEBOX_HOST_TEST_H
#include <stdint.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;

#define BTN_B      0x0001U
#define BTN_A      0x0002U
#define BTN_START  0x0008U
#define BTN_UP     0x0010U
#define BTN_DOWN   0x0020U
#define BTN_LEFT   0x0040U
#define BTN_RIGHT  0x0080U

extern u8 vram[];
void WaitVsync(u8 frames);
void ReadControllers(void);
u16 ReadJoypad(u8 joypad_no);
#endif
