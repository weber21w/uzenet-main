#ifndef POOL_BALL_PALETTE_H
#define POOL_BALL_PALETTE_H

#include <uzebox.h>
#include "uze_billiards.h"

/* Ball-image palette. Mode 13 extended-palette sprites reserve nibble 15
 * for transparency, while the renderer-neutral scaffold historically used 0.
 */
#if defined(POOL_COMPACT_MODE13) && POOL_COMPACT_MODE13
#define POOL_COL_TRANSPARENT        15
#define POOL_COL_BALL_BLACK          0
#define POOL_COL_BALL_WHITE          8
#else
#define POOL_COL_TRANSPARENT         0
#define POOL_COL_BALL_BLACK          8
#define POOL_COL_BALL_WHITE         15
#endif
#define POOL_COL_BALL_YELLOW         9
#define POOL_COL_BALL_BLUE          10
#define POOL_COL_BALL_RED           11
#define POOL_COL_BALL_PURPLE        12
#define POOL_COL_BALL_ORANGE        13
#define POOL_COL_BALL_GREEN         14

/* A shared dark/grey slot for shaded white caps and the 8-ball.  Re-map this
 * in your real palette if you prefer a dedicated grey instead of dark felt.
 */
#define POOL_COL_BALL_SHADE         POOL_COL_BALL_BLACK
#define POOL_COL_BALL_DARK_RED      POOL_COL_BALL_RED

/* Symbolic nibbles emitted by tools/gen_ball_frame_atlas.py.  A final atlas
 * loader can remap these nibbles per ball number while copying ROM tiles into
 * RAM tiles.
 */
#define POOL_ATLAS_TRANSPARENT      0
#define POOL_ATLAS_WHITE_BASE       4
#define POOL_ATLAS_STRIPE_BASE      5
#define POOL_ATLAS_WHITE_SHADE      6
#define POOL_ATLAS_STRIPE_SHADE     7

u8 Pool_BallBaseColor(u8 ball_number, BallKind kind);
u8 Pool_BallShadeColor(u8 ball_number, BallKind kind);
u8 Pool_BallWhiteShadeColor(void);
u8 Pool_AtlasRemapColor(u8 ball_number, BallKind kind, u8 atlas_col);

#endif
