#ifndef JOUST7800_CONFIG_H
#define JOUST7800_CONFIG_H

#ifndef JOUST_USE_7800_HSC
#define JOUST_USE_7800_HSC 0
#endif

/* The AVR presenter consumes semantic tiles/sprites, not MARIA lists. */
#ifndef JOUST_NATIVE_VIDEO
#define JOUST_NATIVE_VIDEO 0
#endif
#ifndef JOUST_COMPACT_RAM
#define JOUST_COMPACT_RAM JOUST_NATIVE_VIDEO
#endif
#if JOUST_COMPACT_RAM && JOUST_USE_7800_HSC
#error Compact gameplay RAM does not include the Atari high-score cartridge.
#endif

#define JOUST_VIEW_WIDTH_PIXELS 160u
#define JOUST_VIEW_HEIGHT_PIXELS 192u
#define JOUST_VIEW_TILE_SIZE 8u
#define JOUST_VIEW_TILE_COLUMNS 20u
#define JOUST_VIEW_TILE_ROWS 24u
#define JOUST_VIEW_MAX_SPRITES 64u

#endif
