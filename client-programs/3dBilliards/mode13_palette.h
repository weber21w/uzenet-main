#ifndef MODE13_PALETTE_H
#define MODE13_PALETTE_H

#include <uzebox.h>
#include <avr/pgmspace.h>

/* Exact BBGGGRRR palette installed by the stock Mode 13 extended-palette
 * renderer. Nibble 15 remains sprite transparency and is not installed.
 */
extern const u8 PoolMode13Palette[15] PROGMEM;

/* SPI table finish. Ball hues, white caps and HUD/outline colour stay fixed. */
#define POOL_SPI_PALETTE_VALUES \
 0x00,0x49,0x58,0x60,0xf3,0x0a,0x13,0x5c,0xff,0x37,0xd1,0x0f,0x8d,0x1f,0x2a

#endif
