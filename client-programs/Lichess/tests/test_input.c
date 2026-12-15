#include <assert.h>
#include <stdio.h>
#include <uzebox.h>
#include "Input.h"

static InputRaw sample;
void Input_ReadRaw(InputRaw *raw) { *raw = sample; }

int main(void) {
	Input_Init();
	sample = (InputRaw){{MOUSE_SIGNATURE | 0x0200, BTN_A}, {0x8507, 0}};
	Input_Update();
	assert(input.mouse_present == 1 && input.x == 127 && input.y == 107);
	assert(input.buttons == (INPUT_MOUSE_LEFT | BTN_A));
	assert(!(input.buttons & BTN_X));  /* Raw mouse left must not become pad X. */
	assert(input.pressed == input.buttons);
	sample.motion[0] = 0;
	Input_Update();
	assert(input.pressed == 0 && !input.mouse_moved);
	sample = (InputRaw){{BTN_LEFT, MOUSE_SIGNATURE | 0x0100}, {0, 0x067f}};
	Input_Update();
	assert(input.mouse_present == 2 && input.x == 239 && input.y == 113);
	assert(input.buttons == (BTN_LEFT | INPUT_MOUSE_RIGHT));
	assert(!(input.buttons & BTN_A));  /* Raw mouse right must not become pad A. */
	sample.motion[1] = 0xffff;
	Input_Update();
	assert(input.x == 112 && input.y == 0);
	Input_Update();
	assert(input.x == 0 && input.y == 0);
	sample = (InputRaw){{0xffff, 0xffff}, {0xffff, 0xffff}};
	Input_Update();
	assert(!input.buttons && !input.mouse_present && !input.mouse_moved);
	puts("PASS: Hyperkin/SNES signed motion, either port, button isolation, edges and bounds");
	return 0;
}
