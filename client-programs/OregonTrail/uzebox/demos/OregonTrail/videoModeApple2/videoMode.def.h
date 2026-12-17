#pragma once

/* Oregon Trail HGR custom mode: 280x192, 4 cycles/pixel. */

/* Oregon Trail supplies its own minimal inline audio/timing core.  We use the
 * kernel INLINE configuration only to select the 144-cycle HSYNC ABI; the
 * stock Uzebox sound engine objects are not linked. */
#if SOUND_MIXER != MIXER_TYPE_INLINE
#error "Apple2 HGR mode requires the Oregon custom INLINE audio ABI"
#endif
#if SOUND_CHANNEL_5_ENABLE != 0
#error "Apple2 HGR mode requires SOUND_CHANNEL_5_ENABLE=0"
#endif
#if AUDIO_OUT_HSYNC_CYCLES != 144
#error "Apple2 HGR mode expects a 144-cycle update_sound HSYNC ABI"
#endif

#define VMODE_ASM_SOURCE     QUOTE(VIDEO_MODE_PATH/videoModeCore.s)
#define VMODE_C_SOURCE       QUOTE(VIDEO_MODE_PATH/videoMode.c)
#define VMODE_C_PROTOTYPES   QUOTE(VIDEO_MODE_PATH/videoMode.h)
#define VMODE_FUNC           sub_video_mode_a2hgr

/* Dummy tile geometry only satisfies generic uzeboxVideoEngine.c declarations.
 * The renderer has no VRAM/tilemap; game graphics live in SPI RAM. */
#define TILE_WIDTH       7
#define TILE_HEIGHT      8
#define SCREEN_TILES_H  40
#define SCREEN_TILES_V  24
#define VRAM_TILES_H    SCREEN_TILES_H
#define VRAM_TILES_V    SCREEN_TILES_V
#define VRAM_SIZE        (VRAM_TILES_H*VRAM_TILES_V)
#define VRAM_ADDR_SIZE   1
#define VRAM_PTR_TYPE    char
#define MAP_COMPRESSION  0

#ifndef FIRST_RENDER_LINE
#define FIRST_RENDER_LINE 36
#endif

/* Deliberately zero at boot: SD must be initialized before SPI RAM is touched.
 * The application enables all 192 lines after loading a framebuffer. */
#ifndef FRAME_LINES
#define FRAME_LINES 0
#endif

#define CYCLES_PER_PIXEL 4
#define HSYNC_USABLE_CYCLES 249
