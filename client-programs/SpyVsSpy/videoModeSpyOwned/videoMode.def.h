/*160x224 source crop; full resident source RAM and immutable SPI pairs. */
#pragma once
#define VMODE_ASM_SOURCE "videoModeSpyOwned/scanout.S"
#define VMODE_C_PROTOTYPES "videoModeSpyOwned/videoMode.h"
#define VMODE_FUNC spy_video_owned
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define VRAM_TILES_H 32
#define VRAM_TILES_V 30
#define SCREEN_TILES_H 20
#define SCREEN_TILES_V 28
#define VRAM_SIZE 1
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE unsigned char
#define FRAME_LINES 224
#define FIRST_RENDER_LINE 18
#define SPRITES_ENABLED 0
#define HSYNC_USABLE_CYCLES 225
#define CYCLES_PER_PIXELS 6
