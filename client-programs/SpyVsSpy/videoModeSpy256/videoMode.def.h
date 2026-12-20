/* Experimental native 256x240 mixed ROM/RAM packed-color raster. */
#pragma once
#define VMODE_ASM_SOURCE "videoModeSpy256/scanout.S"
#define VMODE_C_PROTOTYPES "videoModeSpy256/videoMode.h"
#define VMODE_FUNC spy_video_256
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define VRAM_TILES_H 32
#define VRAM_TILES_V 30
#define SCREEN_TILES_H 32
#define SCREEN_TILES_V 30
#define VRAM_SIZE (33*30)
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE unsigned char
#define FRAME_LINES 240
#define FIRST_RENDER_LINE 10
#define SPRITES_ENABLED 0
#define HSYNC_USABLE_CYCLES 225
#define CYCLES_PER_PIXELS 6
