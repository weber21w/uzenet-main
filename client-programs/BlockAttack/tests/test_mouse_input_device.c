#include <assert.h>
#include <stdio.h>
#include "../ba_input_device.h"

static void poll_raw(u16 p1_lo, u16 p1_hi, u16 p2_lo, u16 p2_hi)
{
	BA_InputDeviceTestSetRaw(p1_lo, p1_hi, p2_lo, p2_hi);
	BA_InputDevicePoll();
}

int main(void)
{
	u16 b;
	BA_InputDeviceInit();

	/* Ordinary controllers pass straight through and never identify as mouse. */
	poll_raw((u16)(BTN_LEFT | BTN_A), 0xffffu, BTN_B, 0xffffu);
	assert(!BA_InputDeviceIsMouse(0u));
	assert(!BA_InputDeviceIsMouse(1u));
	assert(BA_InputDeviceButtons(0u) == (u16)(BTN_LEFT | BTN_A));
	assert(BA_InputDeviceButtons(1u) == BTN_B);

	/* Mouse buttons become the existing gameplay actions. */
	poll_raw((u16)(BA_MOUSE_SIGNATURE | BA_MOUSE_LEFT_RAW), 0u, 0u, 0u);
	assert(BA_InputDeviceIsMouse(0u));
	assert(BA_InputDeviceButtons(0u) == BTN_A);
	poll_raw((u16)(BA_MOUSE_SIGNATURE | BA_MOUSE_RIGHT_RAW), 0u, 0u, 0u);
	assert(BA_InputDeviceButtons(0u) == BTN_B);
	poll_raw((u16)(BA_MOUSE_SIGNATURE | BA_MOUSE_LEFT_RAW | BA_MOUSE_RIGHT_RAW), 0u, 0u, 0u);
	b = BA_InputDeviceButtons(0u);
	assert((b & BTN_START) != 0u);
	assert((b & (BTN_A | BTN_B)) == 0u);

	/* Sub-threshold motion accumulates; 8 counts produces one logical pulse. */
	BA_InputDeviceResetMotion();
	poll_raw(BA_MOUSE_SIGNATURE, 0x0007u, 0u, 0u);
	assert((BA_InputDeviceButtons(0u) & (BTN_LEFT | BTN_RIGHT)) == 0u);
	poll_raw(BA_MOUSE_SIGNATURE, 0x0001u, 0u, 0u);
	assert((BA_InputDeviceButtons(0u) & BTN_RIGHT) != 0u);

	/* Every mouse movement pulse is followed by one direction-release frame,
	 * even if the physical mouse is still moving. */
	poll_raw(BA_MOUSE_SIGNATURE, 0x007fu, 0u, 0u);
	assert((BA_InputDeviceButtons(0u) & (BTN_LEFT | BTN_RIGHT)) == 0u);
	poll_raw(BA_MOUSE_SIGNATURE, 0x0088u, 0u, 0u); /* X = -8 */
	assert((BA_InputDeviceButtons(0u) & BTN_LEFT) != 0u);

	BA_InputDeviceResetMotion();
	poll_raw(BA_MOUSE_SIGNATURE, 0x0800u, 0u, 0u); /* Y = +8 */
	assert((BA_InputDeviceButtons(0u) & BTN_DOWN) != 0u);
	poll_raw(BA_MOUSE_SIGNATURE, 0u, 0u, 0u); /* release frame */
	assert((BA_InputDeviceButtons(0u) & (BTN_UP | BTN_DOWN)) == 0u);
	poll_raw(BA_MOUSE_SIGNATURE, 0x8800u, 0u, 0u); /* Y = -8 */
	assert((BA_InputDeviceButtons(0u) & BTN_UP) != 0u);

	/* Port state is independent. */
	BA_InputDeviceResetMotion();
	poll_raw(0u, 0u, (u16)(BA_MOUSE_SIGNATURE | BA_MOUSE_LEFT_RAW), 0x0008u);
	assert(!BA_InputDeviceIsMouse(0u));
	assert(BA_InputDeviceIsMouse(1u));
	assert((BA_InputDeviceButtons(1u) & (BTN_A | BTN_RIGHT)) ==
		(u16)(BTN_A | BTN_RIGHT));

	puts("mouse input device: ok");
	return 0;
}
