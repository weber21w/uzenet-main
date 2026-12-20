#ifndef ZINPUT_H
#define ZINPUT_H
#include <stdint.h>

/* Wire input: unchanged 12-bit SNES pad, or bit 15 + 6-bit aim in bits
 * 8..13 + movement/start/select in bits 2..7 + fire/weapon in bits 0..1. */
#define Z_INPUT_MOUSE 0x8000u
#define Z_AIM_MOUSE 0x80u
#define Z_CURSOR_TILE 68
extern volatile uint8_t z_mouse_x, z_mouse_y, z_mouse_active;
void InputDeviceHandler(void);
void ZInputBegin(uint8_t combine_ports);
uint16_t ZMenuButtons(void);
uint16_t ZSampleInput(uint8_t player, uint8_t port);
void ZDecodeInput(uint8_t player, uint16_t input);
uint8_t ZAimAngle(int16_t x, int16_t y);
void ZInputUpdateMouse(uint16_t buttons, uint16_t axes);
#endif
