#pragma once
#include <stdint.h>
/*
 * Pass232: race-start banner (READY / SET / GO with a start-light tree on a
 * checkered strip), shown in the top screen band (rcproam_vm_band_*).
 *
 * The banner map lives in free SPI RAM at RCP_BANNER_SPI, 64 tiles per row:
 *   columns  0..27  banner tiles for the current state
 *   columns 28..57  a copy of the track tiles under the band at the locked
 *                   start camera
 * Sliding the band's source column from 0 to 28 moves the banner off to the
 * left while the real track scrolls in from the right; at 28 the band shows
 * exactly the track and is switched off without a visible change.
 */
#define RCP_BANNER_SPI     0x4000u
#define RCP_BANNER_STRIDE  64u

/* Write the banner (state) and the track copy for camera tile (tx,ty). */
void RcpBannerCompose(uint8_t tx,uint8_t ty,uint8_t state);
/* Rewrite only the banner columns for a new state (lights/text). */
void RcpBannerSetState(uint8_t state);
