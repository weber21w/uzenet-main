#pragma once
#include "mux_reclaim_retained.h"
/* Private native metadata, rebuilt before every admitted candidate.
 * Per row: pointer2,length1,state1,signature2. States:0 old,1 unavailable,2 staged.
 * Per cache unit memo: length1,signature2. Only a filter; equality is byte-exact.
 */
#define SPY_MUX_INDEX_ROWS 0x2e240
#define SPY_MUX_INDEX_MEMO (SPY_MUX_INDEX_ROWS+240*6)
#define SPY_MUX_INDEX_FLAGS (SPY_MUX_INDEX_MEMO+384*3)
#define SPY_MUX_INDEX_END (SPY_MUX_INDEX_FLAGS+3)
#if SPY_MUX_INDEX_ROWS < SPY_MUX_RECLAIM_END || SPY_MUX_INDEX_END > 0x40000
#error Index overlaps occupancy or exceeds tested SPI RAM
#endif
