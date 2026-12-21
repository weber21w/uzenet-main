#pragma once
#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
extern u8 SREG,OCR2A,GPIOR0,GPIOR1,GPIOR2;
#define BTN_SELECT 4
u16 ReadJoypad(u8 pad);
