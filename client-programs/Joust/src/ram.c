#include "joust7800_ram.h"

u8 ram[JOUST7800_RAM_SIZE];

#if JOUST_COMPACT_RAM
#include "joust7800_flash.h"
#include <stdlib.h>
#ifndef __AVR__
#include <stdio.h>
#endif

typedef struct RamRegion {
	u16 address;
	u16 length;
	u16 offset;
} RamRegion;

#define RAM_REGION(address, length, offset) {address, length, offset},
static const RamRegion regions[] JOUST_FLASH = {
	JOUST_COMPACT_RAM_REGIONS(RAM_REGION)
};
#undef RAM_REGION

u16 JoustRam_Translate(u16 addr)
{
	/* Fast paths cover all per-frame object, scheduler, HUD and sound arrays.
	 * Offsets are derived from the same layout, rather than duplicated values. */
#define FAST_REGION(base, length, offset) \
	if(((base) == 0x0040u || (base) == 0x014Au || (base) == 0x1FF2u || \
		((base) >= 0x2010u && (base) <= 0x2659u)) && \
		(u16)(addr - (base)) < (length)){ return (u16)((offset) + addr - (base)); }
	JOUST_COMPACT_RAM_REGIONS(FAST_REGION)
#undef FAST_REGION
	for(u8 i = 0u; i < sizeof(regions) / sizeof(regions[0]); i++){
		u16 base;
		u16 length;
		u16 offset;
#ifdef __AVR__
		base = pgm_read_word(&regions[i].address);
		length = pgm_read_word(&regions[i].length);
		offset = pgm_read_word(&regions[i].offset);
#else
		base = regions[i].address;
		length = regions[i].length;
		offset = regions[i].offset;
#endif
		if((u16)(addr - base) < length){
			return (u16)(offset + addr - base);
		}
	}
#ifndef __AVR__
	fprintf(stderr, "Unmapped compact Joust RAM address: %04X \n", addr);
#endif
	abort();
}
#endif
