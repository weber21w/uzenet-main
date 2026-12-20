#ifndef MODE13_BALL_ASSETS_H
#define MODE13_BALL_ASSETS_H
#include <uzebox.h>
#include <avr/pgmspace.h>
#ifndef POOL_DRAW_CUE_STICK
#define POOL_DRAW_CUE_STICK 1
#endif
#ifndef POOL_LOW_FLICKER_BALLS
#define POOL_LOW_FLICKER_BALLS 1
#endif
#ifndef POOL_SMALL_BALL_ASSETS
#define POOL_SMALL_BALL_ASSETS 0
#endif
extern const u8 PoolBallBank0[] PROGMEM;
#if POOL_SPI_BITMAP
#define PoolBallBank1 PoolBallBank0
#endif
extern const u8 PoolBallBank1[] PROGMEM;
extern const u8 PoolBallBank2[] PROGMEM;
extern const u8 PoolBallBank3[] PROGMEM;

#if POOL_LOW_FLICKER_BALLS
/* Full-size balls use a 7x7 image placed at one of four offsets in an aligned
 * 8x8 sprite tile.  Every ball therefore consumes exactly one Mode 13 RAM tile.
 */
#define POOL_M13_BALL_VISUAL_PX 7
#define POOL_M13_STRIPE_FRAMES 8
#define POOL_M13_SPOT_FRAMES 4
#if POOL_SMALL_BALL_ASSETS
#define POOL_M13_POSITION_FRAMES 1
#define POOL_M13_BANK0_TILES 32
#define POOL_M13_BANK1_TILES 24
#define POOL_M13_BANK2_TILES 33
#else
#define POOL_M13_POSITION_FRAMES 4
#define POOL_M13_BANK0_TILES 128
#define POOL_M13_BANK1_TILES 96
#define POOL_M13_BANK2_TILES 132
#endif
#else
#define POOL_M13_BALL_VISUAL_PX 8
#define POOL_M13_POSITION_FRAMES 1
#define POOL_M13_STRIPE_FRAMES 32
#define POOL_M13_SPOT_FRAMES 16
#define POOL_M13_BANK0_TILES 128
#define POOL_M13_BANK1_TILES 96
#define POOL_M13_BANK2_TILES 129
#endif

#define POOL_M13_SHRINK_BASE 0
#define POOL_M13_AIM_DOT_BASE 48
#if POOL_SPI_BITMAP
#define POOL_M13_AIM_DOT_FRAMES 1
#define POOL_M13_GHOST_TILE 49
#define POOL_M13_CUE_TIP_BASE 50
#define POOL_M13_CUE_SHAFT_BASE 66
#else
#define POOL_M13_AIM_DOT_FRAMES 64
#define POOL_M13_GHOST_TILE 112
#define POOL_M13_CUE_TIP_BASE 113
#define POOL_M13_CUE_SHAFT_BASE 129
#endif
#define POOL_M13_CUE_TIP_FRAMES 16
#define POOL_M13_CUE_SHAFT_FRAMES 8
#if POOL_DRAW_CUE_STICK
#define POOL_M13_BANK3_TILES (POOL_M13_CUE_TIP_BASE+24)
#else
#define POOL_M13_BANK3_TILES (POOL_M13_GHOST_TILE+1)
#endif
#endif
