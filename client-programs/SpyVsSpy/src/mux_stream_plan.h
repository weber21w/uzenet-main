#pragma once
#include "mux_plan.h"
/* Streaming and immutable dictionary planning are mutually exclusive cold
 * phases. Both reuse the tail above the complete MUXR output, below 128 KiB.
 * The working cache is SPI simulation memory, not extra internal SRAM.
 */
#define SPY_MUX_STREAM_STATE SPY_MUX_DICT_BASE
#define SPY_MUX_STREAM_STATE_BYTES 32
#define SPY_MUX_STREAM_LENGTHS (SPY_MUX_STREAM_STATE+32)
#define SPY_MUX_STREAM_POINTERS (SPY_MUX_STREAM_LENGTHS+240)
#define SPY_MUX_STREAM_CACHE 0x1e000
#define SPY_MUX_STREAM_END (SPY_MUX_STREAM_CACHE+SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
#define MUX_STREAM_SCRATCH_STATE 84
#define MUX_STREAM_Y 5
#define MUX_STREAM_NEXT 6
#define MUX_STREAM_PENDING 7
#define MUX_STREAM_FILLED 8
#define MUX_STREAM_CURSOR 9
#define MUX_STREAM_NEW 11
#define MUX_STREAM_INITIAL 13
#define MUX_STREAM_TOTAL 15
#define MUX_STREAM_MISSING 17
#if SPY_MUX_STREAM_POINTERS+480 > SPY_MUX_STREAM_CACHE
#error Streaming pointers overlap working cache
#endif
#if SPY_MUX_STREAM_END > SPY_SPI_LIMIT
#error Streaming workspace exceeds SPI capacity
#endif
