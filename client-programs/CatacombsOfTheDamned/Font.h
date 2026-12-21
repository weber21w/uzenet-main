#ifndef FONT_H
#define FONT_H

#include "Defines.h"

#define FONT_WIDTH 4
#define FONT_HEIGHT 6
#define FONT_GLYPH_WIDTH 4
#define FONT_GLYPH_HEIGHT 8
#define FONT_FIRST_GLYPH_INDEX 32

void Font_PrintChar(char c, uint8_t line, uint8_t x, uint8_t colour);
void Font_PrintString(const char *str, uint8_t line, uint8_t x, uint8_t colour);
void Font_PrintInt(uint16_t value, uint8_t line, uint8_t x, uint8_t colour);
void Font_PrintHex8(uint8_t value, uint8_t line, uint8_t x, uint8_t colour);
void Font_PrintHex16(uint16_t value, uint8_t line, uint8_t x, uint8_t colour);

#endif
