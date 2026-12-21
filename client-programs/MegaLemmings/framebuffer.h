#ifndef MEGALEMMINGS_FRAMEBUFFER_H
#define MEGALEMMINGS_FRAMEBUFFER_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8;
typedef int16_t s16;
typedef uint16_t u16;
#else
#include <uzebox.h>
#endif
#include "videoModeBumble/videoModeConfig.h"

#define FB_WIDTH  DISPLAY_WIDTH
#define FB_HEIGHT DISPLAY_HEIGHT
#define FB_STRIDE DISPLAY_STRIDE
#define FB_BYTES  DISPLAY_BYTES

extern u8 displayBuffer[FB_BYTES];

void FB_Clear(u8 color);
void FB_Pixel(s16 x,s16 y,u8 color);
u8 FB_GetPixel(s16 x,s16 y);
void FB_HLine(s16 x,s16 y,s16 w,u8 color);
void FB_VLine(s16 x,s16 y,s16 h,u8 color);
void FB_Line(s16 x0,s16 y0,s16 x1,s16 y1,u8 color);
void FB_FillRect(s16 x,s16 y,s16 w,s16 h,u8 color);
void FB_FillCircle(s16 cx,s16 cy,u8 diameter,u8 color);

#endif
