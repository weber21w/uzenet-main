#ifndef WALL_PATTERNS_H_
#define WALL_PATTERNS_H_

#include <stdint.h>

/* Packed-wall runs repeat the same alternating bits on every display page.
 * Store the finished byte instead of loading each parity's physical bit and
 * expanding it on every run. Index: side*8 + texel*2 + xParity. */
#if WOLF3D_SBUFFER_Y_OFFSET & 1
#define WOLF_PATTERN_EVEN 0xaa
#define WOLF_PATTERN_ODD 0x55
#else
#define WOLF_PATTERN_EVEN 0x55
#define WOLF_PATTERN_ODD 0xaa
#endif
#if WOLF3D_MODE23_INVERT_OUTPUT
#define WOLF_PATTERN(e,o) ((((e) ? WOLF_PATTERN_EVEN : 0) | ((o) ? WOLF_PATTERN_ODD : 0)) ^ 0xff)
#else
#define WOLF_PATTERN(e,o) (((e) ? WOLF_PATTERN_EVEN : 0) | ((o) ? WOLF_PATTERN_ODD : 0))
#endif
static const uint8_t Renderer_wallPatternLut[16] = {
#if WOLF3D_WALL_GRAY_STIPPLE
    WOLF_PATTERN(0,0), WOLF_PATTERN(0,1),
    WOLF_PATTERN(0,0), WOLF_PATTERN(0,0),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,1),
    WOLF_PATTERN(1,0), WOLF_PATTERN(0,1),
    WOLF_PATTERN(1,0), WOLF_PATTERN(0,1),
    WOLF_PATTERN(1,0), WOLF_PATTERN(0,0),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,1),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,0)
#else
    WOLF_PATTERN(0,0), WOLF_PATTERN(0,0),
    WOLF_PATTERN(0,0), WOLF_PATTERN(0,0),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,1),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,1),
    WOLF_PATTERN(0,0), WOLF_PATTERN(0,0),
    WOLF_PATTERN(0,0), WOLF_PATTERN(0,0),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,1),
    WOLF_PATTERN(1,1), WOLF_PATTERN(1,1)
#endif
};
#undef WOLF_PATTERN
#undef WOLF_PATTERN_EVEN
#undef WOLF_PATTERN_ODD

#endif
