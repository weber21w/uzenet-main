#ifndef FIXED_MATH_H_
#define FIXED_MATH_H_

#include "Defines.h"

#define FIXED_SHIFT 7
#define FIXED_ONE (1 << FIXED_SHIFT)
#define FIXED_HALF (1 << (FIXED_SHIFT - 1))
#define FIXED_TO_INT(x) ((x) >> FIXED_SHIFT)
#define FIXED_TO_INT_ROUNDED(x) (((x) + FIXED_HALF) >> FIXED_SHIFT)
#define INT_TO_FIXED(x) ((x) << FIXED_SHIFT)
#define DEGREES_90 64
#define DEGREES_180 128
#define DEGREES_270 192
#define DEGREES_360 256

typedef int16_t fixed_t;
typedef uint8_t angle_t;

/* Low 16 bits of the signed product shifted right by FIXED_SHIFT. Only
 * product bits 7..22 are needed, so AVR can omit its fourth product byte
 * and the general-purpose 32-bit shift. Keep the C path for host checks. */
static inline int16_t FixedMath_mulShift7(int16_t a, int16_t b)
{
#if defined(__AVR__) && !defined(HOST_BUILD) && !defined(WOLF3D_REFERENCE_FIXED_MATH)
    int16_t result;
    uint8_t low;
    __asm__(
        "mul %A[a], %A[b]\n\t"
        "mov %[low], r0\n\t"
        "mov %A[result], r1\n\t"
        "clr %B[result]\n\t"
        "mulsu %B[a], %A[b]\n\t"
        "add %A[result], r0\n\t"
        "adc %B[result], r1\n\t"
        "mulsu %B[b], %A[a]\n\t"
        "add %A[result], r0\n\t"
        "adc %B[result], r1\n\t"
        "mul %B[a], %B[b]\n\t"
        "add %B[result], r0\n\t"
        "lsl %[low]\n\t"
        "rol %A[result]\n\t"
        "rol %B[result]\n\t"
        "clr __zero_reg__\n\t"
        : [result] "=&r" (result), [low] "=&r" (low)
        : [a] "a" (a), [b] "a" (b)
        : "r0", "r1", "cc"
    );
    return result;
#else
    return (int16_t)(((int32_t)a * b) >> FIXED_SHIFT);
#endif
}

fixed_t FixedMath_Sin(angle_t x);
/* Positive depth is guaranteed by the renderer's near-plane clipping. */
int32_t FixedMath_project111(int16_t coordinate, int16_t depth);
static inline int32_t FixedMath_project(int16_t coordinate, int16_t depth)
{
#if defined(__AVR__) && !defined(HOST_BUILD) && !defined(WOLF3D_REFERENCE_PROJECTION) && (NEAR_PLANE * CAMERA_SCALE == 111)
    return FixedMath_project111(coordinate, depth);
#else
    return ((int32_t)coordinate * NEAR_PLANE * CAMERA_SCALE) / depth;
#endif
}
/* Call only after near-plane clipping has established a positive depth. */
int16_t FixedMath_height3552(int16_t depth);
static inline int16_t FixedMath_height(int16_t depth)
{
#if defined(__AVR__) && !defined(HOST_BUILD) && !defined(WOLF3D_REFERENCE_HEIGHT) && (CELL_SIZE * NEAR_PLANE * CAMERA_SCALE == 3552)
    return FixedMath_height3552(depth);
#else
    return (CELL_SIZE * NEAR_PLANE * CAMERA_SCALE) / depth;
#endif
}
static inline fixed_t FixedMath_Cos(angle_t x)
{
	return FixedMath_Sin((angle_t)(DEGREES_90 + (int16_t)x));
}

int8_t clamp(int8_t x, int8_t lower, int8_t upper);
void FixedMath_seedRandom(uint16_t seed);
uint8_t getRandomNumber(void);
uint16_t getRandomNumber16(void);

#endif
