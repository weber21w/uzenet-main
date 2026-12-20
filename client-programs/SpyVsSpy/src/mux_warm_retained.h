#pragma once
#include "mux_indexed_retained.h"
/* Measured alignment padding in the current MUX mode, after every cache and
 * guard byte and before the page-aligned LUT. Both links must verify symbols.
 * Data scratch only; code remains resident. Not a complete-game allocation.
 */
#define SPY_MUX_WARM_BYTES 216
#define SPY_MUX_WARM_BASE (SPY_MUX_CACHE_BASE+SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
#define SPY_MUX_WARM_END (SPY_MUX_WARM_BASE+SPY_MUX_WARM_BYTES)
#define SPY_MUX_WARM_LUT 0xb00
#if SPY_MUX_WARM_END > SPY_MUX_WARM_LUT
#error Warm scratch overlaps the MUX palette LUT
#endif
