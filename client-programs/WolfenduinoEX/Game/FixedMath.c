#include "Engine.h"
#include "Defines.h"
#include "FixedMath.h"
#include "TrigLUT.h"

fixed_t FixedMath_Sin(angle_t x)
{
	if(x <= DEGREES_90)
	{
		return (fixed_t)(pgm_read_byte(&TrigLUT[x]));
	}
	else if(x <= DEGREES_180)
	{
		return (fixed_t)(pgm_read_byte(&TrigLUT[DEGREES_180 - x]));
	}
	else if(x <= DEGREES_270)
	{
		return -1 * (fixed_t)(pgm_read_byte(&TrigLUT[x - DEGREES_180]));
	}
	else
	{
		return -1 * (fixed_t)(pgm_read_byte(&TrigLUT[DEGREES_360 - x]));
	}
}

int8_t clamp(int8_t x, int8_t lower, int8_t upper)
{
	if(x < lower) return lower;
	if(x > upper) return upper;
	return x;
}

static uint16_t FixedMath_randVal = 0x0abcu;

void FixedMath_seedRandom(uint16_t seed)
{
	FixedMath_randVal = seed ? seed : 0x0abcu;
}

uint8_t getRandomNumber()
{
	return getRandomNumber16() & 0xff;
}

uint16_t getRandomNumber16()
{
    uint16_t lsb = FixedMath_randVal & 1u;
    FixedMath_randVal >>= 1;
    if(lsb != 0)
    {
        FixedMath_randVal ^= 0xb400u;
    }

	return (uint16_t)(FixedMath_randVal - 1u);
}
