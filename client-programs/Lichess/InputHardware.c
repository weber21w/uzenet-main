/* SPDX-License-Identifier: GPL-3.0-or-later
 * SNES/Hyperkin read timing and word order adapted from UzeVBP's
 * player_common/player_input.c. Own the entire standard/extended transaction.
 */
#include <uzebox.h>
#include "Input.h"

#define Wait200ns() asm volatile("lpm\n\tlpm\n\t" ::: "r0")

static void read_word(uint16_t *first, uint16_t *second) {
	uint16_t a = 0, b = 0;
	for (uint8_t i = 0; i < 16; ++i) {
		a <<= 1;
		b <<= 1;
		JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
		if (!(JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN))) a |= 1;
		if (!(JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN))) b |= 1;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for (uint8_t delay = 0; delay < 34; ++delay) Wait200ns();
	}
	*first = a;
	*second = b;
}

static uint16_t reverse(uint16_t word) {
	uint16_t result = 0;
	for (uint8_t i = 0; i < 16; ++i) {
		result = (uint16_t)((result << 1) | (word & 1));
		word >>= 1;
	}
	return result;
}

void Input_ReadRaw(InputRaw *raw) {
	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	for (uint8_t i = 0; i < 9; ++i) Wait200ns();
	JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
	read_word(&raw->standard[0], &raw->standard[1]);
	for (uint8_t port = 0; port < 2; ++port) {
		raw->standard[port] = reverse(raw->standard[port]);
		if (raw->standard[port] == 0xffff) raw->standard[port] = 0;
		if (raw->standard[port] == (BTN_START | BTN_SELECT | BTN_Y | BTN_B)) SoftReset();
	}
	raw->motion[0] = raw->motion[1] = 0;
	if ((raw->standard[0] | raw->standard[1]) & MOUSE_SIGNATURE) {
		for (uint8_t i = 0; i < 9; ++i) Wait200ns();
		read_word(&raw->motion[0], &raw->motion[1]);
	}
}
