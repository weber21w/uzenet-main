#pragma once
/* One unpublished, lossless direct field. BG starts at the raster's address.
 * All FG cells remain in external RAM; this is not a resident tile limit.
 * Stable 64-entry OAM admits at most 64*16*2 composite cell-rows per field.
 */
#define SPY_DIRECT_FRAME_BASE 0x18000
#define SPY_DIRECT_BG_BYTES (240*64)
#define SPY_DIRECT_HEADER SPY_DIRECT_BG_BYTES
#define SPY_DIRECT_OFFSETS (SPY_DIRECT_HEADER+64)
#define SPY_DIRECT_PALETTES (SPY_DIRECT_OFFSETS+241*2)
#define SPY_DIRECT_MASKS (SPY_DIRECT_PALETTES+60)
#define SPY_DIRECT_FOREGROUND (SPY_DIRECT_MASKS+240*4)
#define SPY_DIRECT_MAX_FG_BYTES (64*16*2*4)
#define SPY_DIRECT_FRAME_BYTES (SPY_DIRECT_FOREGROUND+SPY_DIRECT_MAX_FG_BYTES)
#if SPY_DIRECT_FRAME_BASE+SPY_DIRECT_FRAME_BYTES > 0x20000
#error Direct field exceeds current 128 KiB external RAM
#endif
