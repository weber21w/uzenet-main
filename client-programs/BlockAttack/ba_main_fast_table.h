#ifndef BA_MAIN_FAST_TABLE_H
#define BA_MAIN_FAST_TABLE_H
#include <avr/pgmspace.h>
static const u8 ba_input_repeat_lut[256] PROGMEM = {
	0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,
	1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,
	0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,
	0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,
	0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,
	0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,
	1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,
	0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,0u,1u,0u,0u,0u,
};
#endif
