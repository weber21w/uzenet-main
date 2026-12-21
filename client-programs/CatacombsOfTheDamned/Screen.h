#ifndef SCREEN_H
#define SCREEN_H

#include "Defines.h"

extern u8 sBuffer[DISPLAY_WIDTH * DISPLAY_HEIGHT / 8];

extern const uint8_t Screen_bitMaskLut[8] PROGMEM;

static inline uint8_t *Screen_GetBuffer(void){
	return (uint8_t *)sBuffer;
}

static inline uint16_t Screen_ByteIndex(uint8_t x, uint8_t y){
	return ((uint16_t)(y & 0xf8) << 4) + x;
}

static inline uint8_t Screen_BitMask(uint8_t y){
	return pgm_read_byte(&Screen_bitMaskLut[y & 7]);
}


static inline uint8_t *Screen_PixelPtrUnsafe(uint8_t x, uint8_t y){
	return &sBuffer[((uint16_t)(y & 0xf8) << 4) + x];
}

static inline void Screen_SetPixelUnsafe(uint8_t x, uint8_t y){
	*Screen_PixelPtrUnsafe(x, y) |= Screen_BitMask(y);
}


static inline void Screen_PutPixel(uint8_t x, uint8_t y, uint8_t colour){
	uint8_t bit;
	uint8_t *p;

	if(x >= DISPLAY_WIDTH || y >= DISPLAY_HEIGHT)
		return;

	p = &sBuffer[Screen_ByteIndex(x, y)];
	bit = Screen_BitMask(y);

	if(colour)
		*p |= bit;
	else
		*p &= (uint8_t)~bit;
}

static inline void Screen_PutPixelYClipped(uint8_t x, int16_t y, uint8_t colour){
	uint8_t bit;
	uint8_t *p;

	if((uint16_t)y >= DISPLAY_HEIGHT)
		return;

	p = &sBuffer[Screen_ByteIndex(x, (uint8_t)y)];
	bit = Screen_BitMask((uint8_t)y);

	if(colour)
		*p |= bit;
	else
		*p &= (uint8_t)~bit;
}

#define INPUT_CONTROL_JOYPAD 0U
#define INPUT_CONTROL_SUPER_MOUSE 1U
#define INPUT_MOUSE_SENS_MIN 1U
#define INPUT_MOUSE_SENS_MAX 8U
#define INPUT_MOUSE_SENS_DEFAULT 4U

void Input_SetControlMode(uint8_t mode);
uint8_t Input_GetControlMode(void);
void Input_SetMouseSensitivity(uint8_t sensitivity);
uint8_t Input_GetMouseSensitivity(void);
void Input_Poll(void);
uint8_t Input_FromJoypad(u16 joy);
uint8_t Input_ReadLocalMenu(u16 *joyOut);
uint8_t Input_ReadLocalGameplay(u16 *joyOut, int8_t *mouseTurn);
uint8_t Input_Get(void);
void Sound_Play(uint8_t soundId);
void Sound_PlayAt(uint8_t soundId, int16_t x, int16_t y);
void Sound_PlayEnemyAt(uint8_t soundId, int16_t x, int16_t y);
bool Sound_IsEnabled(void);
void Sound_SetEnabled(bool isEnabled);
bool Sound_IsSfxEnabled(void);
bool Sound_IsMusicEnabled(void);
void Sound_SetSfxEnabled(bool isEnabled);
void Sound_SetMusicEnabled(bool isEnabled);
void Screen_Fill(uint8_t col);
void Screen_FillBackgroundStipple(void);
void Screen_DrawSprite(int16_t x, int16_t y, const uint8_t *bitmap, uint8_t frame);
void Screen_DrawVLine(uint8_t x, int8_t y1, int8_t y2, uint8_t pattern);

#endif
