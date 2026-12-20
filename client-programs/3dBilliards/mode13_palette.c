#include "mode13_palette.h"

/* BBGGGRRR palette. Slots 8..14 are reserved for pool-ball identity colors;
 * slots 1..7 provide the table and interface colors. Keeping these roles fixed
 * allows every ROM ball frame to share the same four sprite banks.
 */
const u8 PoolMode13Palette[15] PROGMEM={
#if POOL_SPI_BITMAP
	POOL_SPI_PALETTE_VALUES
#else
	0x00, /*  0 black: pockets, 8-ball, deepest shade */
	0x49, /*  1 dark blue-grey: HUD/background */
	0x58, /*  2 dark green-teal: felt */
	0x60, /*  3 lighter green-teal: felt texture */
	0xf3, /*  4 pale cyan: guides and meter accent */
	0x0a, /*  5 dark brown: rail shadow */
	0x1c, /*  6 medium brown: rail body */
	0x6e, /*  7 light tan: rail highlight */
	0xff, /*  8 white: text, cue ball, ball caps */
	0x37, /*  9 yellow */
	0xd1, /* 10 blue */
	0x0f, /* 11 red / dark red pair */
	0x8d, /* 12 purple */
	0x1f, /* 13 orange */
	0x2a  /* 14 green */
#endif
};
