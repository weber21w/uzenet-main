#ifndef BILLIARDS_CONFIG_H
#define BILLIARDS_CONFIG_H

#include <uzebox.h>

#if POOL_SPI_BITMAP
/* Logical background map consumed by the SPI bitmap compositor. */
extern u8 vram[];
#endif

#define TILE				8

#define MODE84_VRAM_W			24
#ifndef SCREEN_TILES_V
#define SCREEN_TILES_V                  17
#endif
#define MODE84_VRAM_H                   SCREEN_TILES_V
#define SCR_W_PX			(MODE84_VRAM_W*TILE)
#define SCR_H_PX                       (MODE84_VRAM_H*TILE)

/* Corrected Mode 13 non-scrolling VRAM is tightly packed and linear.
 * Keep the scrolling formula for source compatibility with either profile.
 */
static inline u16 PoolVramIndex(u8 x, u8 y){
#if SCROLLING == 1
	return (u16)(((u16)(y>>3)<<8)+((u16)x<<3)+(u16)(y&7));
#else
	return (u16)y*(u16)MODE84_VRAM_W+(u16)x;
#endif
}

#define HUD_ROWS			4
#define TABLE_ORIGIN_X			0
#define TABLE_ORIGIN_Y			HUD_ROWS

#define TABLE_OUT_W_TILES		24
#define TABLE_OUT_H_TILES		12

#define RAIL_TILES			1
#define RAIL_PX				8

#define TABLE_W				((TABLE_OUT_W_TILES - 2*RAIL_TILES)*TILE)
#define TABLE_H				((TABLE_OUT_H_TILES - 2*RAIL_TILES)*TILE)

#define TABLE_OFF_X			((TABLE_ORIGIN_X + RAIL_TILES)*TILE)
#define TABLE_OFF_Y			((TABLE_ORIGIN_Y + RAIL_TILES)*TILE)

#define HEAD_STRING_X			(TABLE_W/4)

/* The visible wells lie in the eight-pixel rail, outside felt coordinates. */
#define POCKET_WELL_OFFSET 4
#define POCKET_MOUTH_HALF (BALL_RADIUS+4)

/* The high-fidelity scaffold keeps 12px balls in 16x16 frames.  The
 * hardware-smoke profile uses one 8x8 Mode-13 sprite per ball, which cuts
 * RAM-tile pressure dramatically while retaining spherical stripe rotation.
 */
#if defined(POOL_COMPACT_MODE13) && POOL_COMPACT_MODE13
#define BALL_DIAM                     8
#define BALL_RENDER_FRAME_PX          8
#else
#define BALL_DIAM                    12
#define BALL_RENDER_FRAME_PX         16
#endif
#define BALL_RADIUS                   (BALL_DIAM/2)
#define BALL_RENDER_FRAME_BYTES       ((BALL_RENDER_FRAME_PX*BALL_RENDER_FRAME_PX)>>1)
#define BALL_RENDER_FRAME_MARGIN      ((BALL_RENDER_FRAME_PX-BALL_DIAM)/2)

#ifndef POOL_ROM_ONLY_BALL_RENDERER
#define POOL_ROM_ONLY_BALL_RENDERER   0
#endif

#ifndef POOL_SHOW_RENDER_STATS
#define POOL_SHOW_RENDER_STATS        0
#endif

/* Keep this enabled for production-looking striped balls without runtime
 * sphere-band rendering.  The compact deduplicated mask atlas costs about
 * 2 KiB of ROM.  Disable it to use the generated-pixel fallback instead.
 */
#ifndef POOL_USE_INTERNAL_STRIPE_ATLAS
#define POOL_USE_INTERNAL_STRIPE_ATLAS	1
#endif

/* Rodrigues-based orientation integration keeps stripe/number planes close to
 * true rigid-body rotation.  Periodic normalization removes fixed-point drift.
 */
#ifndef BALL_ORIENTATION_RENORM_STEPS
#define BALL_ORIENTATION_RENORM_STEPS	8
#endif
#ifndef POOL_FAST_VISUALS
#define POOL_FAST_VISUALS 0
#endif

#ifndef POOL_SPI_BITMAP
#define POOL_SPI_BITMAP 0
#endif

#define POOL_NET_PHYSICS_BLOCK 12

#define MAX_BALLS			16
#define UZE_MAX_BALLS			16
#ifndef POOL_PHYSICS_HZ
#define POOL_PHYSICS_HZ 22
#endif
#if POOL_PHYSICS_HZ == 22
#define POOL_FIELDS_NUM 30
#define POOL_FIELDS_DEN 11
#elif POOL_PHYSICS_HZ == 24
#define POOL_FIELDS_NUM 5
#define POOL_FIELDS_DEN 2
#else
#define POOL_FIELDS_NUM 60
#define POOL_FIELDS_DEN POOL_PHYSICS_HZ
#endif

#endif
