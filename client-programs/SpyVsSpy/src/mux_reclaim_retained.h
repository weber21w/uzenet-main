#pragma once
#include "mux_append_retained.h"
#include "mux_unique_stream.h"
/* Four-byte cache units. Rebuilt from live references before each candidate.
 * Separate from retained data, candidate bytes/rows and unique lifetimes. */
#define SPY_MUX_RECLAIM_MAP 0x2e200
#define SPY_MUX_RECLAIM_END (SPY_MUX_RECLAIM_MAP+SPY_MUX_CACHE_BYTES/32)
#if SPY_MUX_RECLAIM_MAP < SPY_MUX_UNIQUE_END || SPY_MUX_RECLAIM_END > 0x40000
#error Reclamation bitmap overlaps metadata or exceeds tested SPI RAM
#endif
