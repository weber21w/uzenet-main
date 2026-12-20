#include "ba_input_device.h"

#if BA_ENABLE_MOUSE && defined(__AVR__)
#include <avr/io.h>
/* Keep this delay primitive identical to the hardware-verified UzeVBP reader.
 * Two LPM instructions are about 200 ns at the Uzebox clock. */
#define BA_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#endif

static u16 ba_device_buttons[2];
static s16 ba_mouse_accum_x[2];
static s16 ba_mouse_accum_y[2];
static u8 ba_mouse_mask;
/* One forced release frame per axis keeps relative-motion directions as true
 * joypad pulses.  This preserves existing repeat semantics and means UzeNet
 * can transmit mouse-derived movement as ordinary BTN_* bits. */
static u8 ba_mouse_axis_release_mask;

#ifndef __AVR__
static u16 ba_test_lo[2];
static u16 ba_test_hi[2];
#endif

#if BA_ENABLE_MOUSE
static s16 BA_InputDecodeMouseX(u16 motion)
{
	s16 value = (s16)(motion & 0x007fu);
	if ((motion & 0x0080u) != 0u) value = (s16)-value;
	return value;
}

static s16 BA_InputDecodeMouseY(u16 motion)
{
	s16 value = (s16)((motion >> 8u) & 0x007fu);
	if ((motion & 0x8000u) != 0u) value = (s16)-value;
	return value;
}

static u16 BA_InputMouseAxisPulse(s16 delta, s16 *accum,
		u8 release_bit, u16 negative_button, u16 positive_button)
{
	/* A deliberate one-frame release after every logical cell movement makes
	 * successive movements edge-like to the existing D-pad repeat code.  Do
	 * not queue motion through that release frame: a fast swipe should stop
	 * when the physical mouse stops rather than producing cursor inertia. */
	if ((ba_mouse_axis_release_mask & release_bit) != 0u) {
		ba_mouse_axis_release_mask &= (u8)~release_bit;
		*accum = 0;
		return 0u;
	}

	*accum = (s16)(*accum + delta);
	if (*accum >= (s16)BA_MOUSE_COUNTS_PER_CELL) {
		*accum = 0;
		ba_mouse_axis_release_mask |= release_bit;
		return positive_button;
	}
	if (*accum <= -(s16)BA_MOUSE_COUNTS_PER_CELL) {
		*accum = 0;
		ba_mouse_axis_release_mask |= release_bit;
		return negative_button;
	}
	return 0u;
}

static u16 BA_InputTranslateMouse(u8 port, u16 status, u16 motion)
{
	u16 buttons = 0u;
	u16 mouse_buttons = (u16)(status & (BA_MOUSE_LEFT_RAW | BA_MOUSE_RIGHT_RAW));
	u8 x_release = (u8)(1u << (port * 2u));
	u8 y_release = (u8)(2u << (port * 2u));

	/* A classic SNES mouse has only two buttons.  Preserve both primary game
	 * actions while still making START/pause reachable: chord L+R = START. */
	if (mouse_buttons == BA_MOUSE_LEFT_RAW) {
		buttons |= BTN_A;
	}
	else if (mouse_buttons == BA_MOUSE_RIGHT_RAW) {
		buttons |= BTN_B;
	}
	else if (mouse_buttons == (BA_MOUSE_LEFT_RAW | BA_MOUSE_RIGHT_RAW)) {
		buttons |= BTN_START;
	}

	buttons |= BA_InputMouseAxisPulse(BA_InputDecodeMouseX(motion),
		&ba_mouse_accum_x[port], x_release, BTN_LEFT, BTN_RIGHT);
	buttons |= BA_InputMouseAxisPulse(BA_InputDecodeMouseY(motion),
		&ba_mouse_accum_y[port], y_release, BTN_UP, BTN_DOWN);
	return buttons;
}
#endif

#if BA_ENABLE_MOUSE && defined(__AVR__)
/* These exist in the Uzebox kernel even when SNES_MOUSE is not enabled.
 * UzeVBP deliberately writes them itself with CONTROLLERS_VSYNC_READ=0. */
extern u16 joypad1_status_lo, joypad1_status_hi;
extern u16 joypad2_status_lo, joypad2_status_hi;

static void BA_InputReadHardware(void)
{
	u8 i;
	/* Keep the body deliberately parallel to UzeVBP InputDeviceHandler().
	 * The surrounding operations are part of the already hardware-tested
	 * clock cadence, not just the explicit Wait200ns() loops. */
	joypad1_status_lo = joypad2_status_lo = joypad1_status_hi = joypad2_status_hi = 0;

	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	for(i=0;i<8+1;i++) BA_WAIT_200NS();
	JOYPAD_OUT_PORT &= ~(_BV(JOYPAD_LATCH_PIN));

	for(i=0;i<16;i++){
		joypad1_status_lo >>= 1;
		joypad2_status_lo >>= 1;
		JOYPAD_OUT_PORT &= ~(_BV(JOYPAD_CLOCK_PIN));
		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA1_PIN))==0) joypad1_status_lo |= (1<<15);
		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA2_PIN))==0) joypad2_status_lo |= (1<<15);
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(u8 j=0;j<33+1;j++) BA_WAIT_200NS();
	}

	/* Preserve UzeVBP's work between the first and optional second words as
	 * well as its useful controller soft-reset chord. */
	if(joypad1_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B) ||
	   joypad2_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B)) SoftReset();

	/* Hyperkin-critical fast path: ordinary joypads stop after 16 clocks. */
	if(!((joypad1_status_lo | joypad2_status_lo) & BA_MOUSE_SIGNATURE)) return;

	for(i=0;i<8+1;i++) BA_WAIT_200NS();

	for(i=0;i<16;i++){
		joypad1_status_hi <<= 1;
		joypad2_status_hi <<= 1;
		JOYPAD_OUT_PORT &= ~(_BV(JOYPAD_CLOCK_PIN));
		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA1_PIN))==0) joypad1_status_hi |= 1;
		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA2_PIN))==0) joypad2_status_hi |= 1;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(u8 j=0;j<33+1;j++) BA_WAIT_200NS();
	}
}
#endif

void BA_InputDeviceInit(void)
{
	ba_device_buttons[0] = 0u;
	ba_device_buttons[1] = 0u;
	ba_mouse_mask = 0u;
	BA_InputDeviceResetMotion();
#ifndef __AVR__
	ba_test_lo[0] = ba_test_lo[1] = 0u;
	ba_test_hi[0] = ba_test_hi[1] = 0u;
#endif
}

void BA_InputDeviceResetMotion(void)
{
	u8 port;
	ba_mouse_accum_x[0] = ba_mouse_accum_x[1] = 0;
	ba_mouse_accum_y[0] = ba_mouse_accum_y[1] = 0;
	ba_mouse_axis_release_mask = 0u;
	/* Do not carry a mouse-motion pulse across title/match/pause boundaries. */
	for (port = 0u; port < 2u; port++) {
		if ((ba_mouse_mask & (u8)(1u << port)) != 0u) {
			ba_device_buttons[port] &= (u16)~(BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN);
		}
	}
}

void BA_InputDevicePoll(void)
{
#if BA_ENABLE_MOUSE
	u16 lo[2];
	u16 hi[2];
	u8 new_mouse_mask = 0u;
	u8 port;
#if defined(__AVR__)
	BA_InputReadHardware();
	lo[0] = joypad1_status_lo;
	lo[1] = joypad2_status_lo;
	hi[0] = joypad1_status_hi;
	hi[1] = joypad2_status_hi;
#else
	lo[0] = ba_test_lo[0];
	lo[1] = ba_test_lo[1];
	hi[0] = ba_test_hi[0];
	hi[1] = ba_test_hi[1];
#endif
	for (port = 0u; port < 2u; port++) {
		u8 bit = (u8)(1u << port);
		if ((lo[port] & BA_MOUSE_SIGNATURE) != 0u) {
			new_mouse_mask |= bit;
			if ((ba_mouse_mask & bit) == 0u) {
				ba_mouse_accum_x[port] = 0;
				ba_mouse_accum_y[port] = 0;
				ba_mouse_axis_release_mask &= (u8)~(3u << (port * 2u));
			}
			ba_device_buttons[port] = BA_InputTranslateMouse(port, lo[port], hi[port]);
		}
		else {
			ba_device_buttons[port] = lo[port];
			ba_mouse_accum_x[port] = 0;
			ba_mouse_accum_y[port] = 0;
			ba_mouse_axis_release_mask &= (u8)~(3u << (port * 2u));
		}
	}
	ba_mouse_mask = new_mouse_mask;
#else
	ba_device_buttons[0] = ReadJoypad(0u);
	ba_device_buttons[1] = ReadJoypad(1u);
	ba_mouse_mask = 0u;
#endif
}

u16 BA_InputDeviceButtons(u8 port)
{
	return port < 2u ? ba_device_buttons[port] : 0u;
}

u8 BA_InputDeviceIsMouse(u8 port)
{
	return (port < 2u && (ba_mouse_mask & (u8)(1u << port)) != 0u) ? 1u : 0u;
}

#ifndef __AVR__
void BA_InputDeviceTestSetRaw(u16 p1_lo, u16 p1_hi, u16 p2_lo, u16 p2_hi)
{
	ba_test_lo[0] = p1_lo;
	ba_test_hi[0] = p1_hi;
	ba_test_lo[1] = p2_lo;
	ba_test_hi[1] = p2_hi;
}
#endif
