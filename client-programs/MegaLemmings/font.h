#ifndef MEGALEMMINGS_FONT_H
#define MEGALEMMINGS_FONT_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef int16_t s16; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif

/* Tiny 3x5 UI font. Lowercase input is folded to uppercase. */
u8 Font_Width(const char *s);
u8 Font_WidthP(const char *s);
u8 Font_Width2xP(const char *s);
void Font_Text(s16 x,s16 y,const char *s,u8 color);
void Font_TextP(s16 x,s16 y,const char *s,u8 color);
void Font_Text2xP(s16 x,s16 y,const char *s,u8 color);
void Font_Number(s16 x,s16 y,u16 value,u8 minDigits,u8 color);

#endif
