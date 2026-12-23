#pragma once

/* UzeNetWhiteBoard 160x208 16-color 4bpp packed SPI-RAM framebuffer:
 *   - Top toolbar:    160x16  (rows   0..15)
 *   - Shared canvas:  160x176 (rows  16..191) -> matches coprocessor 4bpp FB
 *   - Bottom HUD/pal: 160x16  (rows 192..207)
 *   - 2 pixels/byte (high nibble = left px, low nibble = right px), 80 B/row
 *   - Total Bank 0 SPI RAM footprint: 80 * 208 = 16,640 bytes */
#define WB_FB_W          160
#define WB_FB_H          208
#define WB_TOP_H         16
#define WB_CANVAS_Y      16
#define WB_CANVAS_H      176
#define WB_BOT_Y         192
#define WB_BOT_H         16
#define WB_FB_STRIDE     80
#define WB_FB_BYTES      (WB_FB_STRIDE * WB_FB_H)
#define WB_CANVAS_BYTES  (WB_FB_STRIDE * WB_CANVAS_H)

/* Compatibility aliases for videoModeWB.s / uos_spi */
#define COLECO_FB_W      WB_FB_W
#define COLECO_FB_H      WB_FB_H
#define COLECO_FB_STRIDE WB_FB_STRIDE
#define UZEOS_SCREEN_W   WB_FB_W
#define UZEOS_SCREEN_H   WB_FB_H
#define UZEOS_FB_STRIDE  WB_FB_STRIDE
#define UZEOS_FB_BYTES   WB_FB_BYTES
