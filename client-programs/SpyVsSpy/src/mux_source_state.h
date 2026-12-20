#pragma once
/* Integration allocation for banked source work with the fixed MUX raster.
 * ZP has a caller-owned 256-byte BSS slot below the cache. Page4/page7 occupy
 * 160 bytes immediately after the 1025-byte LUT at $0B00..$0F00. The linker
 * currently aligns the end of that arena to $1000. Keep the complete layout
 * checked at link/test time; this header alone is not an SRAM/stack proof.
 *
 * Source/SD work requires blanked video and exclusive SPI ownership. Executable
 * code stays resident. Upper padding may hold live source bytes during scanout;
 * the raster gap-access probe covers the archived native MUX plans only.
 */
#ifndef SPY_BANKED_STATE
#define SPY_BANKED_STATE 1
#endif
#if !SPY_BANKED_STATE
#error MUX source allocation requires banked state
#endif
#define SPY_STATE_ZP spy_oam
#define SPY_STATE_PAGE4 0x0f01
#define SPY_STATE_PAGE7 0x0f81
#include "state_access.h"
