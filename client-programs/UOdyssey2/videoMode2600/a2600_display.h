#pragma once

/* ColecoVision 160x208 16-color 4bpp packed SPI-RAM framebuffer:
 *   - 160x192 active TMS9918A display (scaled from 256x192 by coprocessor GPU)
 *   - 160x16  bottom status / HUD bar (rows 192..207)
 *   - 2 pixels/byte (high nibble = left px, low nibble = right px), 80 B/row
 *   - Total Bank 0 SPI RAM footprint: 80 * 208 = 16,640 bytes */
#define COLECO_FB_W          160
#define COLECO_FB_H          208
#define COLECO_GAME_H        192
#define COLECO_HUD_Y         192
#define COLECO_HUD_H         16
#define COLECO_FB_STRIDE     80
#define COLECO_FB_BYTES      (COLECO_FB_STRIDE * COLECO_FB_H)

/* Compatibility aliases for uos_spi / videoModeColeco */
#define UZEOS_SCREEN_W       COLECO_FB_W
#define UZEOS_SCREEN_H       COLECO_FB_H
#define UZEOS_FB_STRIDE      COLECO_FB_STRIDE
#define UZEOS_FB_BYTES       COLECO_FB_BYTES
