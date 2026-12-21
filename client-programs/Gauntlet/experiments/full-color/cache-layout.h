/* Proposed replacement for the existing 3328-byte raster workspace.
 * This is not enabled by the normal linker script or renderer yet.
 * Extra descriptor row uses the existing s240_last_map[31] in ordinary BSS.
 * HUD gets a separate 240x8 one-bit bitmap instead of fourteen color tiles.
 */
#define FC_MAP_BASE       0x0100
#define FC_MAP_BYTES      (24 * 31)
#define FC_PAIR_BASE      0x0400
#define FC_PAIR_BYTES     257
#define FC_HUD_BASE       0x0501
#define FC_HUD_BYTES      (30 * 8)
#define FC_PALETTE_SCRATCH 0x05f0
#define FC_CAMERA_BYTES   (FC_MAP_BYTES + 31)
#include "spi-layout.h"
#define FC_WORLD_PALETTE_BASE (FC_WORLD_GRID_BASE + FC_WORLD_GRID_BYTES)
#define FC_CACHE_BASE     0x0600
#define FC_CACHE_SLOTS    64
#define FC_CACHE_BYTES    2048
#define FC_VIDEO_END      0x0e00

#if FC_MAP_BASE + FC_MAP_BYTES > FC_PAIR_BASE
#error Full-color descriptors overlap pair palette
#endif
#if FC_PAIR_BASE + FC_PAIR_BYTES > FC_HUD_BASE
#error Full-color pair palette overlaps HUD
#endif
#if FC_HUD_BASE + FC_HUD_BYTES > FC_CACHE_BASE
#error Full-color HUD overlaps tiles
#endif
#if FC_CACHE_BASE + FC_CACHE_BYTES != FC_VIDEO_END
#error Full-color cache must end at the existing ordinary-SRAM boundary
#endif
#if FC_PALETTE_SCRATCH + 16 != FC_CACHE_BASE
#error Palette scratch must fit directly below the tile cache
#endif
#if FC_WORLD_GRID_BASE < 196608 || FC_WORLD_GRID_BASE + FC_WORLD_SCENE_BYTES > 262144
#error World scene must fit within SPI bank three
#endif
