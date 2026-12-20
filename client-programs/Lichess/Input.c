#include <uzebox.h>
#include "Input.h"

InputState input;

static int8_t mouse_delta(uint8_t value) {
	return value & 0x80 ? -(value & 0x7f) : value;
}

static uint8_t clamp(int16_t value, uint8_t maximum) {
	return value < 0 ? 0 : value > maximum ? maximum : (uint8_t)value;
}

void Input_Init(void) {
	input = (InputState){0};
	input.x = SCREEN_TILES_H * TILE_WIDTH / 2;
	input.y = SCREEN_TILES_V * TILE_HEIGHT / 2;
}

void Input_Update(void) {
	InputRaw raw;
	uint16_t buttons = 0;
	int16_t x = input.x, y = input.y;
	Input_ReadRaw(&raw);
	input.mouse_present = 0;
	for (uint8_t port = 0; port < 2; ++port) {
		uint16_t standard = raw.standard[port];
		if (standard == 0xffff) continue;
		if (standard & MOUSE_SIGNATURE) {
			input.mouse_present |= (uint8_t)(1 << port);
			if (standard & 0x0200) buttons |= INPUT_MOUSE_LEFT;
			if (standard & 0x0100) buttons |= INPUT_MOUSE_RIGHT;
			x += mouse_delta((uint8_t)raw.motion[port]);
			y += mouse_delta((uint8_t)(raw.motion[port] >> 8));
		} else {
			buttons |= standard & 0x0fff;
		}
	}
	input.pressed = buttons & (uint16_t)~input.buttons;
	input.buttons = buttons;
	x = clamp(x, SCREEN_TILES_H * TILE_WIDTH - 1);
	y = clamp(y, SCREEN_TILES_V * TILE_HEIGHT - 1);
	input.mouse_moved = x != input.x || y != input.y;
	input.x = (uint8_t)x;
	input.y = (uint8_t)y;
}
