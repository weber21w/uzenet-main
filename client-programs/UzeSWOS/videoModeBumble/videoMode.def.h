#pragma once

#include QUOTE(VIDEO_MODE_PATH/videoModeConfig.h)

/* Custom user video mode selected with VIDEO_MODE=0 and VIDEO_MODE_PATH. */
#define VMODE_ASM_SOURCE       QUOTE(VIDEO_MODE_PATH/videoModeBumblecore.s)
#define VMODE_C_SOURCE         QUOTE(VIDEO_MODE_PATH/videoModeBumble.c)
#define VMODE_C_PROTOTYPES     QUOTE(VIDEO_MODE_PATH/videoModeBumble.h)
#define VMODE_FUNC             sub_video_mode_bumble

/* Hybrid active region: 16 scanlines of 224-pixel 8x8 ROM tiles, followed by
 * the 96x64 logical framebuffer. Each bitmap row is emitted twice.
 * Starting eight lines earlier keeps the new 144-line region vertically near
 * the old 128-line region instead of pushing gameplay downward. */
#ifndef FIRST_RENDER_LINE
#define FIRST_RENDER_LINE 60
#endif
#ifndef FRAME_LINES
#define FRAME_LINES (DISPLAY_SCANLINES + HUD_SCANLINES)
#endif

/* No kernel VRAM belongs to this mode. */
#define VRAM_SIZE      0
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE  unsigned char

/* Inline mixer fits comfortably in the horizontal blanking budget. */
#define HSYNC_USABLE_CYCLES 230

#if FRAME_LINES != (DISPLAY_SCANLINES + HUD_SCANLINES)
#error FRAME_LINES must equal the 16-line tile HUD plus 128 framebuffer scanlines.
#endif
