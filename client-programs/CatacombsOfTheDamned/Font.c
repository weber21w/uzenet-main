#include "Defines.h"
#include "Font.h"
#include "Screen.h"
#include "Generated/SpriteTypes.h"

static void Font_DrawChar(uint8_t *screenPtr, char c, uint8_t xorMask){
	const uint8_t index = ((uint8_t)c) - FONT_FIRST_GLYPH_INDEX;
	const uint8_t *fontPtr = fontPageData + FONT_GLYPH_WIDTH * index;

	screenPtr[0] = xorMask ^ pgm_read_byte(&fontPtr[0]);
	screenPtr[1] = xorMask ^ pgm_read_byte(&fontPtr[1]);
	screenPtr[2] = xorMask ^ pgm_read_byte(&fontPtr[2]);
	screenPtr[3] = xorMask ^ pgm_read_byte(&fontPtr[3]);
}


void Font_PrintChar(char c, uint8_t line, uint8_t x, uint8_t colour){
	uint8_t *screenPtr = Screen_GetBuffer();
	uint8_t xorMask = colour == COLOUR_BLACK ? 0 : 0xff;
	screenPtr += DISPLAY_WIDTH * line + x;
	Font_DrawChar(screenPtr, c, xorMask);
}

void Font_PrintString(const char *str, uint8_t line, uint8_t x, uint8_t colour){
	uint8_t *screenPtr = Screen_GetBuffer();
	uint8_t xorMask = colour == COLOUR_BLACK ? 0 : 0xff;
	screenPtr += DISPLAY_WIDTH * line + x;

	while(1){
		char c = pgm_read_byte(str++);
		if(!c)
			break;
		Font_DrawChar(screenPtr, c, xorMask);
		screenPtr += FONT_GLYPH_WIDTH;
	}
}

void Font_PrintInt(uint16_t val, uint8_t line, uint8_t x, uint8_t colour){
	uint8_t *screenPtr = Screen_GetBuffer();
	uint8_t xorMask = colour == COLOUR_BLACK ? 0 : 0xff;
	screenPtr += DISPLAY_WIDTH * line + x;

	if(val == 0)
	{
		Font_DrawChar(screenPtr, '0', xorMask);
		return;
	}else{
		char buffer[5];
		int bufCount = 0;
		int n;

		for(n = 0; n < 5 && val != 0; n++){
			uint8_t c = val % 10;
			buffer[bufCount++] = '0' + c;
			val = val / 10;
		}

		for(n = bufCount - 1; n >= 0; n--){
			Font_DrawChar(screenPtr, buffer[n], xorMask);
			screenPtr += FONT_GLYPH_WIDTH;
		}
	}
}
static char Font_HexNibble(uint8_t value){
	value &= 0x0f;
	if(value < 10)
		return '0' + value;
	return 'A' + value - 10;
}

void Font_PrintHex8(uint8_t value, uint8_t line, uint8_t x, uint8_t colour){
	uint8_t *screenPtr = Screen_GetBuffer();
	uint8_t xorMask = colour == COLOUR_BLACK ? 0 : 0xff;
	screenPtr += DISPLAY_WIDTH * line + x;

	Font_DrawChar(screenPtr, Font_HexNibble(value >> 4), xorMask);
	screenPtr += FONT_GLYPH_WIDTH;
	Font_DrawChar(screenPtr, Font_HexNibble(value), xorMask);
}

void Font_PrintHex16(uint16_t value, uint8_t line, uint8_t x, uint8_t colour){
	Font_PrintHex8((uint8_t)(value >> 8), line, x, colour);
	Font_PrintHex8((uint8_t)value, line, x + 8, colour);
}
