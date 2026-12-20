/* Experimental native 256x224 mixed ROM/RAM packed-color raster. */
#pragma once
#ifndef SPY_FRAME_HEIGHT
#define SPY_FRAME_HEIGHT 224
#endif
#if SPY_FRAME_HEIGHT != 224 && SPY_FRAME_HEIGHT != 192
#error "Supported frame heights are224 or192"
#endif
#define VMODE_ASM_SOURCE "videoModeSpy13/scanout.S"
#define VMODE_C_PROTOTYPES "videoModeSpy13/videoMode.h"
#define VMODE_FUNC spy_video_13
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define VRAM_TILES_H 32
#define VRAM_TILES_V 28
#define SCREEN_TILES_H 32
#define SCREEN_TILES_V (SPY_FRAME_HEIGHT/8)
#define VRAM_SIZE (33*28)
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE unsigned char
#define FRAME_LINES SPY_FRAME_HEIGHT
#define FIRST_RENDER_LINE (18+(224-SPY_FRAME_HEIGHT)/2)
#define SPRITES_ENABLED 0
#define HSYNC_USABLE_CYCLES 225
#define CYCLES_PER_PIXELS 6
