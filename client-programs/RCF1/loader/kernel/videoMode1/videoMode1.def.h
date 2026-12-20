#pragma once
#define VMODE_ASM_SOURCE "videoMode1/videoMode1.s"
#define VMODE_C_SOURCE "videoMode1/videoMode1.c"
#define VMODE_C_PROTOTYPES "videoMode1/videoMode1.h"
#define VMODE_FUNC sub_video_mode1
#ifndef TILE_WIDTH
#define TILE_WIDTH 8
#endif
#if TILE_WIDTH != 8
#error MegaBomber intro Mode 1 requires 8x8 tiles
#endif
#define VRAM_TILES_H 30
#define SCREEN_TILES_H 30
#ifndef TILE_HEIGHT
#define TILE_HEIGHT 8
#endif
#ifndef VRAM_TILES_V
#define VRAM_TILES_V 22
#endif
#ifndef SCREEN_TILES_V
#define SCREEN_TILES_V 22
#endif
#ifndef FIRST_RENDER_LINE
#define FIRST_RENDER_LINE 55
#endif
#define VRAM_SIZE (VRAM_TILES_H*VRAM_TILES_V*2)
#define VRAM_ADDR_SIZE 2
#define VRAM_PTR_TYPE int
#define SPRITES_ENABLED 0
#ifndef FRAME_LINES
#define FRAME_LINES (SCREEN_TILES_V*TILE_HEIGHT)
#endif
#ifndef MODE1_FAST_VSYNC
#define MODE1_FAST_VSYNC 1
#endif
#define HSYNC_USABLE_CYCLES 264
