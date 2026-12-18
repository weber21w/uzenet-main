#ifndef BA_FAST_TABLES_H
#define BA_FAST_TABLES_H

#include <avr/pgmspace.h>

/* Horizontal six-cell component expansion split by seed half.
 * Closure(seed_lo | seed_hi, allowed) is the union of the closures of
 * each seed subset, so two 512-byte tables replace the old 4096-byte
 * full seed/allowed table without changing the result. */
static const u8 ba_expand_horizontal_lo_lut[512] PROGMEM = {
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,4u,4u,4u,4u,0u,1u,0u,1u,4u,5u,4u,5u,0u,0u,6u,6u,6u,6u,6u,6u,0u,7u,7u,7u,7u,7u,7u,7u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,12u,12u,12u,12u,0u,1u,0u,1u,12u,13u,12u,13u,0u,0u,14u,14u,14u,14u,14u,14u,0u,15u,15u,15u,15u,15u,15u,15u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,4u,4u,4u,4u,0u,1u,0u,1u,4u,5u,4u,5u,0u,0u,6u,6u,6u,6u,6u,6u,0u,7u,7u,7u,7u,7u,7u,7u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,28u,28u,28u,28u,0u,1u,0u,1u,28u,29u,28u,29u,0u,0u,30u,30u,30u,30u,30u,30u,0u,31u,31u,31u,31u,31u,31u,31u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,4u,4u,4u,4u,0u,1u,0u,1u,4u,5u,4u,5u,0u,0u,6u,6u,6u,6u,6u,6u,0u,7u,7u,7u,7u,7u,7u,7u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,12u,12u,12u,12u,0u,1u,0u,1u,12u,13u,12u,13u,0u,0u,14u,14u,14u,14u,14u,14u,0u,15u,15u,15u,15u,15u,15u,15u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,4u,4u,4u,4u,0u,1u,0u,1u,4u,5u,4u,5u,0u,0u,6u,6u,6u,6u,6u,6u,0u,7u,7u,7u,7u,7u,7u,7u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,1u,0u,1u,0u,1u,0u,1u,0u,0u,2u,2u,0u,0u,2u,2u,0u,3u,3u,3u,0u,3u,3u,3u,
	0u,0u,0u,0u,60u,60u,60u,60u,0u,1u,0u,1u,60u,61u,60u,61u,0u,0u,62u,62u,62u,62u,62u,62u,0u,63u,63u,63u,63u,63u,63u,63u,
};

static const u8 ba_expand_horizontal_hi_lut[512] PROGMEM = {
	0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,
	0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,
	0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,0u,8u,
	0u,12u,0u,12u,0u,12u,0u,12u,0u,12u,0u,12u,0u,12u,0u,12u,0u,14u,0u,14u,0u,14u,0u,14u,0u,15u,0u,15u,0u,15u,0u,15u,
	0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,
	0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,0u,0u,16u,16u,
	0u,24u,24u,24u,0u,24u,24u,24u,0u,24u,24u,24u,0u,24u,24u,24u,0u,24u,24u,24u,0u,24u,24u,24u,0u,24u,24u,24u,0u,24u,24u,24u,
	0u,28u,28u,28u,0u,28u,28u,28u,0u,28u,28u,28u,0u,28u,28u,28u,0u,30u,30u,30u,0u,30u,30u,30u,0u,31u,31u,31u,0u,31u,31u,31u,
	0u,0u,0u,0u,32u,32u,32u,32u,0u,0u,0u,0u,32u,32u,32u,32u,0u,0u,0u,0u,32u,32u,32u,32u,0u,0u,0u,0u,32u,32u,32u,32u,
	0u,0u,0u,0u,32u,32u,32u,32u,0u,0u,0u,0u,32u,32u,32u,32u,0u,0u,0u,0u,32u,32u,32u,32u,0u,0u,0u,0u,32u,32u,32u,32u,
	0u,8u,0u,8u,32u,40u,32u,40u,0u,8u,0u,8u,32u,40u,32u,40u,0u,8u,0u,8u,32u,40u,32u,40u,0u,8u,0u,8u,32u,40u,32u,40u,
	0u,12u,0u,12u,32u,44u,32u,44u,0u,12u,0u,12u,32u,44u,32u,44u,0u,14u,0u,14u,32u,46u,32u,46u,0u,15u,0u,15u,32u,47u,32u,47u,
	0u,0u,48u,48u,48u,48u,48u,48u,0u,0u,48u,48u,48u,48u,48u,48u,0u,0u,48u,48u,48u,48u,48u,48u,0u,0u,48u,48u,48u,48u,48u,48u,
	0u,0u,48u,48u,48u,48u,48u,48u,0u,0u,48u,48u,48u,48u,48u,48u,0u,0u,48u,48u,48u,48u,48u,48u,0u,0u,48u,48u,48u,48u,48u,48u,
	0u,56u,56u,56u,56u,56u,56u,56u,0u,56u,56u,56u,56u,56u,56u,56u,0u,56u,56u,56u,56u,56u,56u,56u,0u,56u,56u,56u,56u,56u,56u,56u,
	0u,60u,60u,60u,60u,60u,60u,60u,0u,60u,60u,60u,60u,60u,60u,60u,0u,62u,62u,62u,62u,62u,62u,62u,0u,63u,63u,63u,63u,63u,63u,63u,
};

static const u8 ba_mod6_byte_lut[256] PROGMEM = {
	0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,
	2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,
	4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,
	0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,
	2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,
	4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,
	0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,
	2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,4u,5u,0u,1u,2u,3u,
};


static const u8 ba_first_set6_lut[64] PROGMEM = {
	255u,0u,1u,0u,2u,0u,1u,0u,3u,0u,1u,0u,2u,0u,1u,0u,
	4u,0u,1u,0u,2u,0u,1u,0u,3u,0u,1u,0u,2u,0u,1u,0u,
	5u,0u,1u,0u,2u,0u,1u,0u,3u,0u,1u,0u,2u,0u,1u,0u,
	4u,0u,1u,0u,2u,0u,1u,0u,3u,0u,1u,0u,2u,0u,1u,0u
};

#endif
