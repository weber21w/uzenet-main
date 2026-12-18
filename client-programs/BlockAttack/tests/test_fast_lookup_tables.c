#include <assert.h>
#include "../ba_game.c"

static u8 RefExpand(u8 seeds, u8 allowed)
{
	u8 old;
	seeds &= allowed;
	do {
		old = seeds;
		seeds |= (u8)(((u8)(seeds << 1u) | (seeds >> 1u)) & allowed);
	} while (seeds != old);
	return seeds;
}

int main(void)
{
	u16 value;
	assert(sizeof(ba_expand_horizontal_lo_lut) == 512u);
	assert(sizeof(ba_expand_horizontal_hi_lut) == 512u);
	assert(sizeof(ba_expand_horizontal_lo_lut) +
		sizeof(ba_expand_horizontal_hi_lut) == 1024u);
	u8 allowed;
	u8 seeds;
	for (allowed = 0u; allowed < 64u; allowed++) {
		for (seeds = 0u; seeds < 64u; seeds++) {
			assert(BA_ExpandHorizontalMask(seeds, allowed) == RefExpand(seeds, allowed));
		}
	}
	for (value = 0u; value < 32768u; value++) {
		assert(BA_Mod6(value) == (u8)(value % 6u));
		assert(BA_Mod3(value) == (u8)(value % 3u));
	}
	for (seeds = 1u; seeds < 64u; seeds++) {
		u8 bit = pgm_read_byte(&ba_first_set6_lut[seeds]);
		assert(bit < 6u);
		assert((seeds & (u8)(1u << bit)) != 0u);
		assert((seeds & (u8)((1u << bit) - 1u)) == 0u);
	}
	return 0;
}
