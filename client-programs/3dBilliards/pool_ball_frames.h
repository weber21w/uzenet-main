#ifndef POOL_BALL_FRAMES_H
#define POOL_BALL_FRAMES_H

#include <uzebox.h>
#include "uze_billiards.h"

/* Frame-addressable ball rotation bins.
 *
 * A visual frame is addressed as:
 *
 *     frame = tilt_bin * POOL_BALL_AZ_FRAMES + azimuth_bin
 *
 * The final Mode 84 implementation can use this directly as an atlas index:
 *
 *     stripe_frame_base = frame * 4;       // four 8x8 tiles per 16x16 frame
 *     tile = stripe_frame_base + quadrant; // quadrant 0..3
 *
 * Striped balls use plane-normal symmetry: n and -n render the same stripe, so
 * the key canonicalizes that duplicate state before quantizing. Spot/cue-ball
 * frames do not use that symmetry because the spot has a front and back side.
 */
#ifndef POOL_BALL_AZ_FRAMES
#define POOL_BALL_AZ_FRAMES      16
#endif
#ifndef POOL_BALL_TILT_FRAMES
#define POOL_BALL_TILT_FRAMES     8
#endif
#define POOL_BALL_FRAME_COUNT    (POOL_BALL_AZ_FRAMES * POOL_BALL_TILT_FRAMES)
#define POOL_BALL_FRAME_INVALID  0xff

u8 Pool_StripeFrameKey(const Ball* b);
u8 Pool_SpotFrameKey(const Ball* b);

void Pool_StripeFrameNormal(u8 key, fix* nx, fix* ny, fix* nz);
void Pool_SpotFrameNormal(u8 key, fix* nx, fix* ny, fix* nz);

#endif
