/*
 * RoadDemo span video mode: global defines (VIDEO_MODE=0, VIDEO_MODE_PATH=videoMode)
 *
 * Each screen row is a list of runs of one colour. A run costs nothing per
 * pixel: the colour is written to the DAC once and held. Rows are shown on
 * two scanlines each. See videoMode.S
 */
#pragma once

#define VMODE_ASM_SOURCE "videoMode/videoMode.S"
#define VMODE_C_PROTOTYPES "videoMode/videoMode.h"
#define VMODE_FUNC sub_video_mode_span

#define SCREEN_W 240			//pixels across, 6 clocks each like mode 1
#define SCREEN_ROWS 88			//rows of runs, numbered as if all were shown(176 lines, letterboxed)
#define SPAN_ROW0 7			//the first row shown: rows above it give their 14 lines to the strip
#define STRIP_LINES 7			//the text strip above the rows: one line of 40 6x7 characters
#define STRIP_COLS 40
#define SPAN_LINES ((SCREEN_ROWS-SPAN_ROW0)*2)
#define SPAN_BUF_SIZE 2168		//bytes for all rows' runs, rebuilt every frame

/* the strip starts 2*SPAN_ROW0-STRIP_LINES lines below where row 0 would, so
	 the rows stay where they were; those lines are not drawn(free cycles) */
#ifndef FIRST_RENDER_LINE
	#define FIRST_RENDER_LINE (44 + 2*SPAN_ROW0 - STRIP_LINES)
#endif
#define FRAME_LINES (STRIP_LINES + SPAN_LINES)

//unused by this mode, needed to compile the kernel
#define VRAM_TILES_H 1
#define VRAM_TILES_V 1
#define SCREEN_TILES_H 1
#define SCREEN_TILES_V 1
#define VRAM_SIZE 1
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE char
#define SPRITES_ENABLED 0

#define HSYNC_USABLE_CYCLES 264
