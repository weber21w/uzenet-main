#ifndef LICHESS_INPUT_H
#define LICHESS_INPUT_H

#include <stdint.h>

#define INPUT_MOUSE_LEFT 0x1000u
#define INPUT_MOUSE_RIGHT 0x2000u

typedef struct {
	uint16_t standard[2];
	uint16_t motion[2];
} InputRaw;

typedef struct {
	uint16_t buttons;
	uint16_t pressed;
	uint8_t x;
	uint8_t y;
	uint8_t mouse_present;
	uint8_t mouse_moved;
} InputState;

extern InputState input;

void Input_Init(void);
void Input_Update(void);
void Input_ReadRaw(InputRaw *raw);

#endif
