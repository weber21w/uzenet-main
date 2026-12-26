/*
 * alch_config.h - Hardware configuration, 128x96 16-color 4bpp SPI-RAM layout,
 *                 ESP8266 coprocessor arena slots, palette indices, and UzeNet
 *                 UMX1 netplay defaults for Alchemist's Folly.
 */
#ifndef ALCH_CONFIG_H
#define ALCH_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

#ifndef ALCH_BUILD_NUM
#define ALCH_BUILD_NUM 1UL
#endif

/* ==================== Framebuffer Geometry (128x96 -> 128x192 NTSC) ==================== */
#define FB_W            128u
#define FB_H            96u
#define FB_ROW_BYTES    64u     /* 128 / 2 (packed 4bpp) */
#define VIEW_H          76u     /* Isometric world viewport (y = 0..75) */
#define HUD_Y0          76u     /* Classic Diablo 2 bottom action bar (y = 76..95) */
#define HUD_H           20u

/* ==================== ESP8266 Arena Slots (<= 6,400 B total!) ==================== */
#define ALCH_ARENA_REQ  6400u   /* Fits comfortably inside physical ESP8266 29,696 B heap + DIRTY_RLE + APU + UMX1 */
#define SLOT_TILES      0u      /* 1,024 B: 32 x 32B packed-4bpp 8x8 tiles */
#define SLOT_MAP        1u      /* 1,024 B: 32x32 uint8_t zone tilemap */
#define SLOT_SPRITES    2u      /* 3,800 B: 42 packed-4bpp sprites */
#define SLOT_FONT       3u      /*   384 B: 64 x 6B 4x6 1bpp font */
#define SLOT_HUD_TEXT   4u      /*    64 B: optional dynamic text */

/* ==================== Audio PCM Ring Buffer (15,734.26 Hz) ==================== */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK 1023u

/* ==================== UzeNet UMX1 Hub Defaults ==================== */
#ifndef EMUNET_IP_0
#define EMUNET_IP_0     54u
#define EMUNET_IP_1     91u
#define EMUNET_IP_2     103u
#define EMUNET_IP_3     195u
#endif
#ifndef EMUNET_PORT
#define EMUNET_PORT     8448u
#endif
#define EMUNET_SID      0x55454D55UL /* "UEMU" */
#define UMX_SVC_EMUNET  0x09u

/* ==================== 16-Color Gothic / Alchemy Palette ==================== */
#define COL_BLACK       0u
#define COL_SLATE       1u
#define COL_IRON        2u
#define COL_STONE       3u
#define COL_STEEL       4u
#define COL_IVORY       5u
#define COL_LEATHER     6u
#define COL_BRONZE      7u
#define COL_FLESH       8u
#define COL_CRIMSON     9u
#define COL_SCARLET     10u
#define COL_EMBER       11u
#define COL_GOLD        12u
#define COL_MOSS        13u
#define COL_VITRIOL     14u
#define COL_VOLTAIC     15u

#endif /* ALCH_CONFIG_H */
