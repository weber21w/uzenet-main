#ifndef AMOEBAX_SD_H
#define AMOEBAX_SD_H

#include <uzebox.h>

#define AX_SD_BG_USER_TILES 15u
#define AX_SD_BG_THEME_COUNT 7u
#define AX_SD_BG_MAP_W 30u
#define AX_SD_BG_MAP_H 26u
#define AX_SD_BG_MAP_BYTES (AX_SD_BG_MAP_W * AX_SD_BG_MAP_H)
#define AX_SD_SPRITE_RAM_TILES 9u
#define AX_SD_TOTAL_RAM_TILES (AX_SD_BG_USER_TILES + AX_SD_SPRITE_RAM_TILES)

#if defined(RAM_TILES_COUNT) && RAM_TILES_COUNT != AX_SD_TOTAL_RAM_TILES
#error "RAM_TILES_COUNT must equal protected background tiles + sprite workspace"
#endif

/* packrom pads the AVR program region to 60 KiB after the 512-byte UZE header
 * before appending dependency data. */
#define AX_SD_DEPENDENCY_OFFSET 61952UL

#ifndef AX_SD_ROM_FILENAME
#define AX_SD_ROM_FILENAME "AMOEBAX.UZE"
#endif

void AX_SDInit(void);
u8 AX_SDReady(void);
u8 AX_SDLoadBackground(u8 theme);

#endif
