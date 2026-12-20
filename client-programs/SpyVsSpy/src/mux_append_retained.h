#pragma once
#include "sparse_retained.h"
#include "mux_plan.h"
/* Private candidate data; never executable. The first allocator appends and
 * falls back to a cold build when space runs out. It does not reclaim/dedup
 * new rows yet. Old published data remains intact during candidate admission.
 */
#define SPY_MUX_APPEND_CACHE 0x28200
#define SPY_MUX_APPEND_ROWS (SPY_MUX_APPEND_CACHE+SPY_MUX_CACHE_BYTES)
#define SPY_MUX_APPEND_META (SPY_MUX_APPEND_ROWS+240*92)
#define SPY_MUX_APPEND_END (SPY_MUX_APPEND_META+60)
#if SPY_MUX_APPEND_CACHE < SPY_RETAIN_END || SPY_MUX_APPEND_END > 0x40000
#error Candidate workspace overlaps retained data or exceeds tested SPI RAM
#endif
