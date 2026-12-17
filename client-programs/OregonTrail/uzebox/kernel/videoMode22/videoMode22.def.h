/*
 *  Uzebox(tm) Video Mode 22
 *  Copyright (C) 2009 Alec Bourque
 *  Lee Weber (D3thAdd3r) 2026
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/

/**
 * ==============================================================================
 *
 * This file contains global defines for video mode 22 (for asm & C)
 *
 * ==============================================================================
 */
#pragma once

#define VMODE_ASM_SOURCE	"videoMode22/videoMode22.s"
#define VMODE_C_PROTOTYPES	"videoMode22/videoMode22.h"
#define VMODE_FUNC			sub_video_mode_22

/*
 * This mode manages its own draw/display buffers, but the kernel still expects
 * these compatibility definitions.
 */
#define VRAM_ADDR_SIZE		1
#define VRAM_PTR_TYPE		char

/*
 * For 2x vertical repeat:
 *	64 logical rows * 2 = 128 rendered scanlines
 *
 * This mode intentionally returns after 128 lines to give more CPU time back
 * to user code.
 */
#ifndef FIRST_RENDER_LINE
	#define FIRST_RENDER_LINE 52
#endif

#define FRAME_LINES			128

/* Native mode geometry */
#define VM22_WIDTH			128
#define VM22_HEIGHT			64
#define VM22_STRIDE			16
#define VM22_BUFFER_SIZE	1024

/* Current scanout policy */
#define VM22_LINE_REPEAT	2