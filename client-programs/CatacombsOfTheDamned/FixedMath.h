#ifndef FIXEDMATH_H
#define FIXEDMATH_H

#include "Defines.h"

#define FIXED_SHIFT 8
#define FIXED_ONE (1 << FIXED_SHIFT)
#define INT_TO_FIXED(x) ((x) * FIXED_ONE)
#define FIXED_TO_INT(x) ((x) >> 8)
#define FLOAT_TO_FIXED(x) ((int16_t)((x) * FIXED_ONE))

#define ABS(x) (((x) < 0) ? -(x) : (x))

#define FIXED_ANGLE_WRAP(x) ((x) & 255)
#define FIXED_ANGLE_45 (FIXED_ANGLE_90 / 2)
#define FIXED_ANGLE_90 (FIXED_ANGLE_MAX / 4)
#define FIXED_ANGLE_180 (FIXED_ANGLE_90 * 2)
#define FIXED_ANGLE_270 (FIXED_ANGLE_90 * 3)

extern const int16_t sinTable[FIXED_ANGLE_MAX] PROGMEM;
extern const int8_t moveSinTable[FIXED_ANGLE_MAX] PROGMEM;

static inline int16_t FixedSin(uint8_t angle){
	return (int16_t)pgm_read_word(&sinTable[angle]);
}

static inline int16_t FixedCos(uint8_t angle){
	return (int16_t)pgm_read_word(&sinTable[FIXED_ANGLE_WRAP(FIXED_ANGLE_90 - angle)]);
}

static inline int8_t FixedMoveSin(uint8_t angle){
	return (int8_t)pgm_read_byte(&moveSinTable[angle]);
}

static inline int8_t FixedMoveCos(uint8_t angle){
	return (int8_t)pgm_read_byte(&moveSinTable[FIXED_ANGLE_WRAP(FIXED_ANGLE_90 - angle)]);
}


#endif
