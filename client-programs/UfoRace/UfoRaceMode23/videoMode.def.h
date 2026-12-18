/* UFO Race local Video Mode 23: 128x64 Arduboy vertical-page framebuffer. */
#pragma once

#define VMODE_ASM_SOURCE "UfoRaceMode23/videoMode.s"
#define VMODE_C_PROTOTYPES "UfoRaceMode23/videoMode.h"
#define VMODE_FUNC sub_video_mode_23

#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE char
#define FIRST_RENDER_LINE 68
#define FRAME_LINES 128
