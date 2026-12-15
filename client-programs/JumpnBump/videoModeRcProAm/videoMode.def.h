/* Video Mode 18: configurable-height 240px SPI-VRAM tile-map mode definition. */
#pragma once

/* Options used by assembly must have defaults here as well as in the C API
 * header. Projects may override them through KERNEL_OPTIONS. */
#ifndef M18_DISPLAY_LIST
#define M18_DISPLAY_LIST 0
#endif
#ifndef M18_SPRITE_VIEW_MASKS
#define M18_SPRITE_VIEW_MASKS 0
#endif
#ifndef M18_LOADING_RASTER
#define M18_LOADING_RASTER 0
#endif
#ifndef M18_LOADING_LINES
#define M18_LOADING_LINES 8
#endif
#ifndef M18_MAX_SPLITS
#define M18_MAX_SPLITS 4
#endif

#define VMODE_ASM_SOURCE "videoModeRcProAm/videoModeCore.s"
#define VMODE_C_PROTOTYPES "videoModeRcProAm/videoMode.h"
#define VMODE_FUNC sub_video_mode_rcproam

#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SCREEN_TILES_H 30
#ifndef M18_VISIBLE_LINES
#define M18_VISIBLE_LINES 192
#endif
#define SCREEN_TILES_V ((M18_VISIBLE_LINES + 7) / 8)
#define FRAME_LINES M18_VISIBLE_LINES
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
#ifndef M18_ADPCM4
#define M18_ADPCM4 0
#endif
#ifndef RCPROAM_ADPCM4
#define RCPROAM_ADPCM4 M18_ADPCM4 /* compatibility with older pass sources */
#endif
#if M18_ADPCM4
/* Pass177: the kernel-visible mixer must retain the stock VSYNC sync cadence.
 * Audio playback will be reintroduced behind this timing contract rather than
 * replacing hsync_pulse with the MegaBomber 224-cycle ABI. */
#ifndef AUDIO_OUT_HSYNC_CYCLES
#define AUDIO_OUT_HSYNC_CYCLES 135
#endif
#ifndef AUDIO_OUT_VSYNC_CYCLES
#define AUDIO_OUT_VSYNC_CYCLES 68
#endif
#define HSYNC_USABLE_CYCLES 230
#else
#define HSYNC_USABLE_CYCLES 230
#endif
