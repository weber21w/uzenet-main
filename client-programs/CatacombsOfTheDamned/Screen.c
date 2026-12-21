#include "Screen.h"
#include "SuperMouse.h"
const uint8_t Screen_bitMaskLut[8] PROGMEM = {
	0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80
};

#if !defined(__AVR__)
// Portable vertical-span reference; AVR derives these masks from the bit LUT.
static const uint8_t Screen_topMasks[8] PROGMEM = {
	0xff, 0xfe, 0xfc, 0xf8, 0xf0, 0xe0, 0xc0, 0x80
};

static const uint8_t Screen_bottomMasks[8] PROGMEM = {
	0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff
};

static const uint8_t Screen_spanMasks[64] PROGMEM = {
	0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff,
	0x00, 0x02, 0x06, 0x0e, 0x1e, 0x3e, 0x7e, 0xfe,
	0x00, 0x00, 0x04, 0x0c, 0x1c, 0x3c, 0x7c, 0xfc,
	0x00, 0x00, 0x00, 0x08, 0x18, 0x38, 0x78, 0xf8,
	0x00, 0x00, 0x00, 0x00, 0x10, 0x30, 0x70, 0xf0,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x60, 0xe0,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0xc0,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80
};

#endif

#define INPUT_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")

// Reuse the kernel's controller-report storage, but never its polling routine.
// CONTROLLERS_VSYNC_READ=0 leaves these untouched by VSync; Input_Poll() is the
// sole owner and follows the hardware-verified UzeVBP/Hyperkin cadence.
extern volatile u16 joypad1_status_lo;
extern volatile u16 joypad1_status_hi;
extern volatile u16 joypad2_status_lo;
extern volatile u16 joypad2_status_hi;

static uint8_t Input_controlMode = INPUT_CONTROL_JOYPAD;
static uint8_t Input_mouseSensitivity = INPUT_MOUSE_SENS_DEFAULT;

void Input_SetControlMode(uint8_t mode){
#if WITH_SUPER_MOUSE
	Input_controlMode = mode == INPUT_CONTROL_SUPER_MOUSE ?
		INPUT_CONTROL_SUPER_MOUSE : INPUT_CONTROL_JOYPAD;
#else
	(void)mode;
	Input_controlMode = INPUT_CONTROL_JOYPAD;
#endif
}

uint8_t Input_GetControlMode(void){
	return Input_controlMode;
}

void Input_SetMouseSensitivity(uint8_t sensitivity){
	if(sensitivity < INPUT_MOUSE_SENS_MIN)
		sensitivity = INPUT_MOUSE_SENS_MIN;
	else if(sensitivity > INPUT_MOUSE_SENS_MAX)
		sensitivity = INPUT_MOUSE_SENS_MAX;
	Input_mouseSensitivity = sensitivity;
}

uint8_t Input_GetMouseSensitivity(void){
	return Input_mouseSensitivity;
}

void Input_Poll(void){
	u8 i;

	joypad1_status_lo = 0;
	joypad1_status_hi = 0;
	joypad2_status_lo = 0;
	joypad2_status_hi = 0;

	// Leave clock idle-high, then use the exact UzeVBP latch cadence.
	JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	for(i = 0; i < 9; i++)
		INPUT_WAIT_200NS();
	JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_LATCH_PIN);

	// The first 16 clocks read ordinary SNES pads and the mouse signature from
	// both ports in parallel. JOYPAD mode stops here, avoiding the entire second
	// mouse word and its deliberately long Hyperkin-compatible clock cadence.
	for(i = 0; i < 16; i++){
		u8 j;

		joypad1_status_lo >>= 1;
		joypad2_status_lo >>= 1;
		JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_CLOCK_PIN);
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0)
			joypad1_status_lo |= 0x8000U;
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0)
			joypad2_status_lo |= 0x8000U;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(j = 0; j < 34; j++)
			INPUT_WAIT_200NS();
	}

	// Preserve the normal Uzebox controller soft-reset chord on either joypad.
	if(joypad1_status_lo == (BTN_START | BTN_SELECT | BTN_Y | BTN_B) ||
	   joypad2_status_lo == (BTN_START | BTN_SELECT | BTN_Y | BTN_B))
		SoftReset();

#if WITH_SUPER_MOUSE
	if(Input_controlMode != INPUT_CONTROL_SUPER_MOUSE)
		return;
	if(((joypad1_status_lo | joypad2_status_lo) & SUPER_MOUSE_SIGNATURE) == 0)
		return;

	for(i = 0; i < 9; i++)
		INPUT_WAIT_200NS();

	for(i = 0; i < 16; i++){
		u8 j;

		joypad1_status_hi <<= 1;
		joypad2_status_hi <<= 1;
		JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_CLOCK_PIN);
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0)
			joypad1_status_hi |= 1U;
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0)
			joypad2_status_hi |= 1U;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(j = 0; j < 34; j++)
			INPUT_WAIT_200NS();
	}
#endif
}

uint8_t Input_FromJoypad(u16 joy){
	uint8_t out;

	out = 0;

	if(joy & BTN_LEFT)
		out |= INPUT_LEFT;
	if(joy & BTN_RIGHT)
		out |= INPUT_RIGHT;
	if(joy & BTN_UP)
		out |= INPUT_UP;
	if(joy & BTN_DOWN)
		out |= INPUT_DOWN;
	if(joy & BTN_A)
		out |= INPUT_A;
#ifdef BTN_Y
	if(joy & (BTN_B | BTN_Y))
#else
	if(joy & BTN_B)
#endif
		out |= INPUT_B;
#ifdef BTN_SL
	if(joy & BTN_SL)
		out |= INPUT_STRAFE_LEFT;
#endif
#ifdef BTN_SR
	if(joy & BTN_SR)
		out |= INPUT_STRAFE_RIGHT;
#endif

	return out;
}

static u16 Input_SelectJoypadReport(void){
	u16 p1 = joypad1_status_lo;
	u16 p2 = joypad2_status_lo;
	bool p1Mouse = (p1 & SUPER_MOUSE_SIGNATURE) != 0;
	bool p2Mouse = (p2 & SUPER_MOUSE_SIGNATURE) != 0;

	// Prefer a joypad that currently has input, then P1 when both are idle.
	// This makes a single-player joypad work in either physical controller port.
	if(!p1Mouse && p1 != 0)
		return p1;
	if(!p2Mouse && p2 != 0)
		return p2;
	if(!p1Mouse)
		return p1;
	if(!p2Mouse)
		return p2;
	return 0;
}

uint8_t Input_ReadLocalMenu(u16 *joyOut){
	u16 joy = Input_SelectJoypadReport();

	if(joyOut != NULL)
		*joyOut = joy;
	return Input_FromJoypad(joy);
}

uint8_t Input_ReadLocalGameplay(u16 *joyOut, int8_t *mouseTurn){
	u16 padJoy = Input_SelectJoypadReport();
	uint8_t input = Input_FromJoypad(padJoy);

	if(joyOut != NULL)
		*joyOut = padJoy;
	if(mouseTurn != NULL)
		*mouseTurn = 0;

#if WITH_SUPER_MOUSE
	if(Input_controlMode == INPUT_CONTROL_SUPER_MOUSE){
		u16 mouseJoy = 0;
		u16 mouseExtended = 0;

		// In mouse mode the joypad's horizontal directions become dedicated
		// strafing; turning is exclusively the signed mouse X delta.
		if(input & INPUT_LEFT){
			input &= (uint8_t)~INPUT_LEFT;
			input |= INPUT_STRAFE_LEFT;
		}
		if(input & INPUT_RIGHT){
			input &= (uint8_t)~INPUT_RIGHT;
			input |= INPUT_STRAFE_RIGHT;
		}

		if(joypad1_status_lo & SUPER_MOUSE_SIGNATURE){
			mouseJoy = joypad1_status_lo;
			mouseExtended = joypad1_status_hi;
			joypad1_status_hi = 0;
		}else if(joypad2_status_lo & SUPER_MOUSE_SIGNATURE){
			mouseJoy = joypad2_status_lo;
			mouseExtended = joypad2_status_hi;
			joypad2_status_hi = 0;
		}

		input = SuperMouse_ApplyMotion(mouseJoy, mouseExtended, input,
			Input_mouseSensitivity, mouseTurn);
	}
#endif

	return input;
}

uint8_t Input_Get(void){
	return Input_ReadLocalMenu(NULL);
}

void Screen_Fill(uint8_t col){
	memset(sBuffer, col ? 0xff : 0x00, DISPLAY_WIDTH * DISPLAY_HEIGHT / 8);
}

void Screen_FillBackgroundStipple(void){
	__asm__ __volatile__
	(
		"ldi r30, lo8(sBuffer)\n\t"
		"ldi r31, hi8(sBuffer)\n\t"

		"ldi r24, 0x55\n\t"
		"ldi r25, 0x00\n\t"
		"ldi r26, 0xaa\n\t"
		"ldi r27, 128\n\t"
		"1:\n\t"
		".rept 1\n\t"
		"st Z+, r24\n\t"
		"st Z+, r25\n\t"
		"st Z+, r26\n\t"
		"st Z+, r25\n\t"
		".endr\n\t"
		"dec r27\n\t"
		"brne 1b\n\t"

		"ldi r25, 0xff\n\t"
		"ldi r27, 128\n\t"
		"2:\n\t"
		".rept 1\n\t"
		"st Z+, r24\n\t"
		"st Z+, r25\n\t"
		"st Z+, r26\n\t"
		"st Z+, r25\n\t"
		".endr\n\t"
		"dec r27\n\t"
		"brne 2b\n\t"
		:
		:
		: "r24", "r25", "r26", "r27", "r30", "r31", "memory"
	);
}

#if !defined(__AVR__)
void Screen_DrawVLine(uint8_t x, int8_t y1, int8_t y2, uint8_t pattern){
	uint8_t y0;
	uint8_t y3;
	uint8_t page0;
	uint8_t page1;
	uint8_t middlePages;
	uint8_t mask;
	uint8_t *p;

	if(x >= DISPLAY_WIDTH)
		return;
	if(y2 < y1)
		return;
	if(y2 < 0)
		return;
	if(y1 >= DISPLAY_HEIGHT)
		return;

	y0 = (y1 < 0) ? 0 : (uint8_t)y1;
	y3 = (y2 >= DISPLAY_HEIGHT) ? (DISPLAY_HEIGHT - 1) : (uint8_t)y2;
	page0 = y0 >> 3;
	page1 = y3 >> 3;
	p = &sBuffer[((uint16_t)page0 << 7) + x];

	if(page0 == page1){
		mask = pgm_read_byte(&Screen_spanMasks[((y0 & 7) << 3) + (y3 & 7)]);
		*p = (*p & (uint8_t)~mask) | (pattern & mask);
		return;
	}

	mask = pgm_read_byte(&Screen_topMasks[y0 & 7]);
	*p = (*p & (uint8_t)~mask) | (pattern & mask);
	p += DISPLAY_WIDTH;

	middlePages = (uint8_t)(page1 - page0 - 1);
	switch(middlePages){
	case 6:
		*p = pattern;
		p += DISPLAY_WIDTH;
		// fall through
	case 5:
		*p = pattern;
		p += DISPLAY_WIDTH;
		// fall through
	case 4:
		*p = pattern;
		p += DISPLAY_WIDTH;
		// fall through
	case 3:
		*p = pattern;
		p += DISPLAY_WIDTH;
		// fall through
	case 2:
		*p = pattern;
		p += DISPLAY_WIDTH;
		// fall through
	case 1:
		*p = pattern;
		p += DISPLAY_WIDTH;
		// fall through
	default:
		break;
	}

	mask = pgm_read_byte(&Screen_bottomMasks[y3 & 7]);
	*p = (*p & (uint8_t)~mask) | (pattern & mask);
}

#endif

static inline void Screen_ApplyMaskedByte(uint8_t *dst, uint8_t colour, uint8_t mask){
	*dst = (*dst & (uint8_t)~mask) | (colour & mask);
}

void Screen_DrawSprite(int16_t x, int16_t y, const uint8_t *bitmap, uint8_t frame){
	uint8_t w;
	uint8_t h;
	uint8_t pages;
	uint16_t frameSize;
	uint8_t ix;
	uint8_t page;
	uint8_t firstX = 0;
	uint8_t endX;

	w = pgm_read_byte(&bitmap[0]);
	h = pgm_read_byte(&bitmap[1]);
	pages = (uint8_t)((h + 7) >> 3);

	// Arduboy Sprites::drawPlusMask() format:
	// 	width, height,
	// 	colour_byte, mask_byte, colour_byte, mask_byte, ...
	//
	// Apply both colour and mask bytes so black sprite pixels can clear the
	// framebuffer. Processing by byte/page avoids per-pixel sprite work.
	frameSize = (uint16_t)w * pages * 2u;
	bitmap += 2 + ((uint16_t)frame * frameSize);

	// Clip columns once, and advance both streams across each visible row.
	if(x >= DISPLAY_WIDTH || x <= -(int16_t)w)
		return;
	if(x < 0)
		firstX = (uint8_t)-x;
	endX = w;
	if(x + w > DISPLAY_WIDTH)
		endX = (uint8_t)(DISPLAY_WIDTH - x);
	for(page = 0; page < pages; page++){
		int16_t dy = y + ((uint16_t)page << 3);
		const uint8_t *src = bitmap + (((uint16_t)page * w + firstX) << 1);
		uint8_t shift;
		uint8_t pageIndex;
		uint8_t *dst;
		if(dy <= -8 || dy >= DISPLAY_HEIGHT)
			continue;
		pageIndex = dy < 0 ? 0 : (uint8_t)dy >> 3;
		shift = dy < 0 ? (uint8_t)-dy : (uint8_t)dy & 7;
		dst = &sBuffer[((uint16_t)pageIndex << 7) + (uint8_t)(x + firstX)];
		for(ix = firstX; ix < endX; ix++, dst++){
			uint8_t colour;
			uint8_t mask;
			colour = pgm_read_byte(src++);
			mask = pgm_read_byte(src++);
			if(mask == 0)
				continue;

			if(dy < 0){
				colour >>= shift;
				mask >>= shift;
				if(mask == 0)
					continue;

				Screen_ApplyMaskedByte(dst, colour, mask);
				continue;
			}

			if(shift == 0){
				Screen_ApplyMaskedByte(dst, colour, mask);
			}else{
				uint8_t mask0;
				uint8_t colour0;
				uint8_t mask1;
				uint8_t colour1;

				mask0 = (uint8_t)(mask << shift);
				colour0 = (uint8_t)(colour << shift);
				if(mask0 != 0)
					Screen_ApplyMaskedByte(dst, colour0, mask0);

				if(pageIndex < ((DISPLAY_HEIGHT / 8) - 1)){
					mask1 = (uint8_t)(mask >> (8 - shift));
					colour1 = (uint8_t)(colour >> (8 - shift));
					if(mask1 != 0)
						Screen_ApplyMaskedByte(dst + DISPLAY_WIDTH, colour1, mask1);
				}
			}
		}
	}
}
