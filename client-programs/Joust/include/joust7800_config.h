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
#ifndef JOUST_PACKED_BIRD_FLAGS
#define JOUST_PACKED_BIRD_FLAGS 0
#endif
/* Portable reference frontend still owns legacy title-border RAM. */
#ifndef JOUST_TRIM_TITLE_RAM
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
#define JOUST_TRIM_TITLE_RAM 1
#else
#define JOUST_TRIM_TITLE_RAM 0
#endif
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
