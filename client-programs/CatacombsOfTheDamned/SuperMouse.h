#ifndef SUPER_MOUSE_H
#define SUPER_MOUSE_H

#include "Defines.h"

#define SUPER_MOUSE_SIGNATURE 0x8000U
#define SUPER_MOUSE_LEFT_BUTTON 0x0100U
#define SUPER_MOUSE_RIGHT_BUTTON 0x0200U

// Add LMB/fire and signed horizontal mouse aiming to an already-decoded local
// input byte. Super Mouse mode gets movement/strafe buttons from a joypad in
// either controller port; mouse Y is intentionally ignored.
uint8_t SuperMouse_ApplyMotion(u16 joy, u16 extended, uint8_t input,
		uint8_t sensitivity, int8_t *mouseTurn);

#endif
