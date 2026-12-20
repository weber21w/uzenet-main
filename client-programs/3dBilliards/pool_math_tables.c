#include "pool_math_tables.h"

const s16 pool_cos360_q15[360] PROGMEM={
#include "cos360_q15.inc"
};

s16 Pool_CosQuarter(u16 degrees,u8 quarters){
	u16 next=degrees+1;
	if(next>=360)next=0;
	s16 a=(s16)pgm_read_word(pool_cos360_q15+degrees);
	s16 delta=(s16)pgm_read_word(pool_cos360_q15+next)-a;
	return a+(delta*(quarters&3))/4;
}
