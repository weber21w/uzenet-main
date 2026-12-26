#pragma once

/* Sega Master System / Game Gear / SG-1000 160x208 16-color 4bpp packed SPI-RAM FB:
 *   - 160x192 active display:
 *       * SMS Mode 4: 256x192 scaled 8:5 -> 160x192 with dynamic 16-color CRAM palette
 *       * Game Gear:  160x144 native 1:1 centered at Y=24..167 (zero horizontal scaling!)
 *       * SG-1000:    256x192 TMS9918A Mode 0..3 via native COPROC_FB_OP_TMS9918
 *   - 160x16  status HUD strip (rows 192..207)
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
