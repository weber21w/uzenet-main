#pragma once
/* Experimental presentation cache in the approved external SPI RAM.
 * Canonical CPU state and rollback reservation remain separate below $15000.
 * One padding byte per line absorbs the black guard tile's SPI prefetch.
 * These are pixels, never executable code or an on-device instruction stream.
 */
#define SPY_STREAM_BASE 0x16000
#define SPY_STREAM_STRIDE 65
#define SPY_STREAM_HEIGHT 240
#define SPY_STREAM_BYTES (SPY_STREAM_STRIDE*SPY_STREAM_HEIGHT)
#define SPY_STREAM_CELL_BYTES 720
/* Original BG opacity per live foreground cell, presentation-only scratch. */
#define SPY_STREAM_BG_MASKS 0x1a000
