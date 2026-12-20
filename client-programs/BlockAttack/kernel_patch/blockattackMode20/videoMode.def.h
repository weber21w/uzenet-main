/*
 * Uzebox Video Mode 20 definitions
 * Block Attack dual independently-scrolled 12-tile fields.
 */
#pragma once

/* Build-contract sentinel: verifies the project overlay, not a stock mode, won. */
#define BA_BLOCKATTACK_VIDEO_MODE 1

#define VMODE_ASM_SOURCE "blockattackMode20/videoMode20.s"
#define VMODE_C_SOURCE "blockattackMode20/videoMode20.c"
#define VMODE_C_PROTOTYPES "blockattackMode20/videoMode20.h"
#define VMODE_FUNC sub_video_mode20

#define TILE_WIDTH 8
#define TILE_HEIGHT 8

#ifndef VRAM_TILES_H
#define VRAM_TILES_H 30
#endif
#ifndef VRAM_TILES_V
#define VRAM_TILES_V 26
#endif
#ifndef SCREEN_TILES_H
#define SCREEN_TILES_H 30
#endif
#ifndef SCREEN_TILES_V
#define SCREEN_TILES_V 26
#endif
#ifndef FIRST_RENDER_LINE
#define FIRST_RENDER_LINE 20
#endif

#define VRAM_SIZE (VRAM_TILES_H * VRAM_TILES_V)
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE char
#define SPRITES_ENABLED 0
#ifndef FRAME_LINES
#define FRAME_LINES (SCREEN_TILES_V * TILE_HEIGHT)
#endif
