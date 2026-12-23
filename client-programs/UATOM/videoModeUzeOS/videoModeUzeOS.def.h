#pragma once

/* Packed SPI-RAM video with buffered audio: selectable 1bpp/4-clock or
 * 2bpp/6-clock pixels. Both profiles keep 160 active lines. */
#define VMODE_ASM_SOURCE "../videoModeUzeOS/videoModeUzeOS.s"
#define VMODE_C_SOURCE "../videoModeUzeOS/videoModeUzeOS.c"
#define VMODE_C_PROTOTYPES "../videoModeUzeOS/videoModeUzeOS.h"
#define VMODE_FUNC sub_video_mode_uzos

#include "uos_display.h"

/* Generic kernel compatibility. UNOS does not use tile VRAM. */
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SCREEN_TILES_H 1
#define SCREEN_TILES_V 20
#define VRAM_TILES_H 1
#define VRAM_TILES_V 1
#define VRAM_SIZE 1
#define VRAM_ADDR_SIZE 1
#define FRAME_LINES UZEOS_SCREEN_H
#if UZEOS_COLOR5 && (UZEOS_SCREEN_H > 180)
#define FIRST_RENDER_LINE 24
#else
#define FIRST_RENDER_LINE 51
#endif
#define SPRITES_ENABLED 0
#define SPRITE_FLIP_X 0
#define SPRITE_STRUCT_SIZE 4
#ifndef TRANSLUCENT_COLOR
#define TRANSLUCENT_COLOR 0xfe
#endif
