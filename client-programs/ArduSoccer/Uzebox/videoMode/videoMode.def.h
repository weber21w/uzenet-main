/* Local 136x80 four-colour planar mode. Shared kernel remains unchanged. */
#pragma once
#define VMODE_ASM_SOURCE "Uzebox/videoMode/videoMode.S"
#define VMODE_C_PROTOTYPES "Uzebox/videoMode/videoMode.h"
#define VMODE_FUNC sub_video_mode_23
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE char
#define FIRST_RENDER_LINE 29
#define FRAME_LINES 167
#define VRAM_TILES_H 136
#define VRAM_TILES_V 80
#define SCREEN_WIDTH 136
#define SCREEN_HEIGHT 80
#define VM23_WIDTH 136
#define VM23_HEIGHT 80
#define VM23_ROWS 80
#define VM23_STRIDE 17
#define VM23_BUFFER_SIZE 2720
#define COLOUR_PLANE_SIZE 1360
#define VM23_LINE_REPEAT 2
