/* R.C. Pro-Am SPI-RAM video mode definition. */
#pragma once

#define VMODE_ASM_SOURCE "videoModeRcProAm/videoModeCore.s"
#define VMODE_C_PROTOTYPES "videoModeRcProAm/videoMode.h"
#define VMODE_FUNC sub_video_mode_rcproam

#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SCREEN_TILES_H 28
#define SCREEN_TILES_V 24
#define FRAME_LINES 192
#ifndef FIRST_RENDER_LINE
#define FIRST_RENDER_LINE 36
#endif

#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE char
#define MAP_COMPRESSION 0
#define SPRITES_ENABLED 0
#define CYCLES_PER_PIXELS 6

/* Pass134 defaults to the normal Uzebox VSYNC mixer for the white-raster
 * diagnostic.  Only the explicit ADPCM4 build overrides the kernel audio timing
 * constants with the MegaBomber pass240 contract. */
#ifndef RCPROAM_ADPCM4
#define RCPROAM_ADPCM4 0
#endif
#if RCPROAM_ADPCM4
#undef AUDIO_OUT_HSYNC_CYCLES
#undef AUDIO_OUT_VSYNC_CYCLES
#define AUDIO_OUT_HSYNC_CYCLES 224
#define AUDIO_OUT_VSYNC_CYCLES 62
#define HSYNC_USABLE_CYCLES 224
#else
#define HSYNC_USABLE_CYCLES 230
#endif
