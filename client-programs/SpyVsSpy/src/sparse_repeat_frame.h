#pragma once
/* Phase-exclusive replacement for the legacy SPRS fields, not an additional
 * allocation. v2 retains the header/offset/palette positions, adds one length
 * byte to each row, and may compress the row packet. Code stays resident. */
#define SPY_REPEAT_FRAME_HEADER 64
#define SPY_REPEAT_FRAME_OFFSETS 64
#define SPY_REPEAT_FRAME_PALETTES (64+241*2)
#define SPY_REPEAT_FRAME_PIXELS (SPY_REPEAT_FRAME_PALETTES+60)
/* Lossless encoder never grows a legacy packet; at most 240 new prefix bytes. */
#define SPY_REPEAT_MAX_PIXEL_BYTES (20416+240)
#define SPY_REPEAT_FRAME_BYTES (SPY_REPEAT_FRAME_PIXELS+SPY_REPEAT_MAX_PIXEL_BYTES)
#define SPY_REPEAT_FRAME0 0x15924
#define SPY_REPEAT_FRAME1 (SPY_REPEAT_FRAME0+SPY_REPEAT_FRAME_BYTES)
#define SPY_REPEAT_FRAME_END (SPY_REPEAT_FRAME1+SPY_REPEAT_FRAME_BYTES)
#if SPY_REPEAT_FRAME_END > 0x20000
#error Repeat field allocation exceeds current 128 KiB SPI RAM
#endif
