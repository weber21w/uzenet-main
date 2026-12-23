#pragma once

#define VMODE_ASM_SOURCE "../videoModeWB/videoModeWB.s"
#define VMODE_C_SOURCE "../videoModeWB/videoModeWB.c"
#define VMODE_C_PROTOTYPES "../videoModeWB/videoModeWB.h"
#define VMODE_FUNC sub_video_mode_coleco

#include "wb_display.h"

#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SCREEN_TILES_H 1
#define SCREEN_TILES_V 20
#define VRAM_TILES_H 1
#define VRAM_TILES_V 1
#define VRAM_SIZE 1
#define VRAM_ADDR_SIZE 1
#define FRAME_LINES WB_FB_H
#define FIRST_RENDER_LINE 28
#define SPRITES_ENABLED 0
#define SPRITE_FLIP_X 0
#define SPRITE_STRUCT_SIZE 4
#ifndef TRANSLUCENT_COLOR
#define TRANSLUCENT_COLOR 0xfe
#endif
