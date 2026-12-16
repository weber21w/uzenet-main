#ifndef POOL_MATH_TABLES_H
#define POOL_MATH_TABLES_H

#include <uzebox.h>
#include <avr/pgmspace.h>

extern const s16 pool_cos360_q15[360] PROGMEM;
s16 Pool_CosQuarter(u16 degrees, u8 quarters);

#endif
