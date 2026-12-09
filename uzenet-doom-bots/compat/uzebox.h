#ifndef DOOM_HOST_UZEBOX_H
#define DOOM_HOST_UZEBOX_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
typedef uint32_t u32;typedef int32_t s32;
#define BTN_B 1u
#define BTN_Y 2u
#define BTN_SELECT 4u
#define BTN_START 8u
#define BTN_UP 16u
#define BTN_DOWN 32u
#define BTN_LEFT 64u
#define BTN_RIGHT 128u
#define BTN_A 256u
#define BTN_X 512u
#define BTN_SL 1024u
#define BTN_SR 2048u
#define FIRST_RENDER_LINE 20u
#define FRAME_LINES 128u
#define VM23_POINTER_FLIP 1
#define VM23_BUFFER_SIZE 1024u
#define EMU_HINT_SPEED 0
extern uint8_t *sBuffer;
uint16_t GetVsyncCounter(void);
void WaitVsync(uint8_t frames);
uint16_t ReadJoypad(uint8_t port);
void SetPalette(uint8_t fg,uint8_t bg);
void SetRenderingParameters(uint8_t first,uint8_t lines);
void ArduboyClear(void);
void ArduboyDisplay(void);
void ArduboyDrawPixel(int16_t x,int16_t y,uint8_t color);
void ArduboyDrawLine(int16_t x,int16_t y,int16_t x2,int16_t y2,uint8_t color);
void EmulatorHint(uint8_t option,uint8_t value);
#endif
