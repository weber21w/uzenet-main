#pragma once

/* Commodore 64 160x208 16-color 4bpp packed SPI-RAM framebuffer:
 *   - 160x200 active VIC-II display (40x25 Text / 160x200 Multicolor / 320->160 Hi-Res + 8 Sprites)
 *   - 160x8   live $D020 VIC-II border & status strip (rows 200..207)
 *   - 2 pixels/byte (high nibble = left px, low nibble = right px), 80 B/row
 *   - Total Bank 0 SPI RAM footprint: 80 * 208 = 16,640 bytes */
#define COLECO_FB_W          160
#define COLECO_FB_H          208
#define COLECO_GAME_H        200
#define COLECO_HUD_Y         200
#define COLECO_HUD_H         8
#define COLECO_FB_STRIDE     80
#define COLECO_FB_BYTES      (COLECO_FB_STRIDE * COLECO_FB_H)

/* Compatibility aliases for uos_spi / videoModeColeco */
#define UZEOS_SCREEN_W       COLECO_FB_W
#define UZEOS_SCREEN_H       COLECO_FB_H
#define UZEOS_FB_STRIDE      COLECO_FB_STRIDE
#define UZEOS_FB_BYTES       COLECO_FB_BYTES
