#include "SuperMouse.h"

#ifndef WITH_SUPER_MOUSE
#define WITH_SUPER_MOUSE 1
#endif

#ifndef SUPER_MOUSE_MAX_TURN
#define SUPER_MOUSE_MAX_TURN 32
#endif

#if SUPER_MOUSE_MAX_TURN < 1 || SUPER_MOUSE_MAX_TURN > 63
#error SUPER_MOUSE_MAX_TURN must be from 1 through 63
#endif

uint8_t SuperMouse_ApplyMotion(u16 joy, u16 extended, uint8_t input,
		uint8_t sensitivity, int8_t *mouseTurn){
#if WITH_SUPER_MOUSE
	uint8_t x;
	uint8_t magnitude;
	uint8_t maxTurn;
	uint16_t scaled;

	if(mouseTurn)
		*mouseTurn = 0;
	if((joy & SUPER_MOUSE_SIGNATURE) == 0)
		return input;

	// UzeVBP's report maps LMB to bit 8. The mouse status/button word is never
	// passed through the normal joypad decoder, so this cannot create phantom
	// SNES button presses.
	if(joy & SUPER_MOUSE_LEFT_BUTTON)
		input |= INPUT_B;

	// Super Mouse mode uses the mouse strictly for horizontal aiming. Movement
	// and strafing come from the joypad in the other controller port.
	x = (uint8_t)extended;
	magnitude = x & 0x7fU;
	if(mouseTurn && magnitude != 0U){
		// Sensitivity 4 is 1:1. Lower settings scale fine-angle motion down;
		// higher settings scale it up.
		// Every non-zero mouse report still produces at least one fine-angle
		// step, so there is deliberately no positive-motion deadzone.
		scaled = ((uint16_t)magnitude * sensitivity + 2U) >> 2;
		if(scaled == 0U)
			scaled = 1U;
		maxTurn = (uint8_t)(((uint16_t)SUPER_MOUSE_MAX_TURN * sensitivity + 2U) >> 2);
		if(maxTurn == 0U)
			maxTurn = 1U;
		if(scaled > maxTurn)
			scaled = maxTurn;
		if(scaled > 127U)
			scaled = 127U;
		*mouseTurn = (x & 0x80U) ? -(int8_t)scaled : (int8_t)scaled;
	}
#else
	(void)joy;
	(void)extended;
	(void)sensitivity;
	if(mouseTurn)
		*mouseTurn = 0;
#endif

	return input;
}
