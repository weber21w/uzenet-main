#pragma once
/* Alternative native state backend for a future raster with disjoint SRAM.
 * It cannot coexist with the current renderer's RAM tiles. The source ZP
 * pointer is the base of the full 2 KiB image, not the old 416-byte cache.
 */
#ifndef SPY_RESIDENT_STATE_BASE
#define SPY_RESIDENT_STATE_BASE 0x100
#endif
#define SPY_RESIDENT_STATE_BYTES 2048
