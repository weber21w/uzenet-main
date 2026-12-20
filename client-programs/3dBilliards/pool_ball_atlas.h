#ifndef POOL_BALL_ATLAS_H
#define POOL_BALL_ATLAS_H

#include <uzebox.h>
#include "uze_billiards.h"

/* Build a renderer-ready 16x16 / 4bpp frame from the compact stripe-mask
 * atlas.  Only the rotating belt membership is stored per frame; silhouette
 * and lighting are shared.  Returns non-zero when the atlas could supply the frame.
 *
 * The destination layout is row-major packed 4bpp for a 16x16 image.  It is
 * suitable for Pool_LoadBallRamTiles4bpp(..., BALL_RENDER_FRAME_PX) or for a
 * renderer that splits the frame into four 8x8 RAM tiles.
 */
u8 Pool_BuildStripeAtlasFrame4bpp(u8 ball_number, BallKind kind, u8 frame_key, u8* dst_frame_4bpp);

#endif
