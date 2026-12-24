#ifndef VIDEO_MODE_2600_H
#define VIDEO_MODE_2600_H

#include <stdint.h>
#include "videoMode2600.def.h"

#define UGB_PAL_DMG   0u  /* Classic DMG-01 Olive Green */
#define UGB_PAL_PKT   1u  /* Game Boy Pocket Grayscale */
#define UGB_PAL_SGB   2u  /* Super Game Boy Warm Amber */
#define UGB_PAL_ICE   3u  /* SGB Ocean / Ice Blue */
#define UGB_PAL_RED   4u  /* Virtual Boy Crimson */
#define UGB_PAL_MNT   5u  /* Midnight Mint */
#define UGB_PAL_COUNT 6u
#define UGB_PAL_MENU  6u  /* Browser Menu UI Palette */

void InitializeVideoMode(void);
void ugb_video_set_palette(uint8_t idx);

#endif
