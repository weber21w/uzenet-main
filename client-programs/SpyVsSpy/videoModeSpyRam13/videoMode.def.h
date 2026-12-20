#pragma once
#define VMODE_ASM_SOURCE "videoModeSpyRam13/scanout.S"
#define VMODE_C_PROTOTYPES "videoModeSpy13/videoMode.h"
#define VMODE_FUNC spy_video_13
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define VRAM_TILES_H 28
#define VRAM_TILES_V 25
#define SCREEN_TILES_H 28
#define SCREEN_TILES_V 24
#define VRAM_SIZE (29*25)
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE unsigned char
#define FRAME_LINES 192
#define FIRST_RENDER_LINE 32
#define SPRITES_ENABLED 0
#define HSYNC_USABLE_CYCLES 225
#define CYCLES_PER_PIXELS 6
