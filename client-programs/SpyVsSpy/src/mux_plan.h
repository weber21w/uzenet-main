#pragma once
#include "mux_foreground.h"
/* Cold native presentation planning. Source, output and dictionary are
 * disjoint, all within 128 KiB SPI RAM. No executable overlays or SD files.
 */
#define SPY_MUX_PLAN_BASE 0x18000
#define SPY_MUX_CACHE_BYTES 1536
#define SPY_MUX_CACHE_BASE 0x400
#define SPY_MUX_CACHE_GUARD 35
#define SPY_MUX_INITIAL 124
#define SPY_MUX_RECORDS (SPY_MUX_INITIAL+SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
#define SPY_MUX_PLAN_BYTES (SPY_MUX_RECORDS+240*92)
#define SPY_MUX_DICT_BASE 0x1dd00
#define SPY_MUX_DICT_HEADER 16
#define SPY_MUX_DICT_ROWS (SPY_MUX_DICT_BASE+SPY_MUX_DICT_HEADER)
#define SPY_MUX_DICT_ENTRIES (SPY_MUX_DICT_ROWS+240*2)
#define SPY_MUX_DICT_END (SPY_MUX_DICT_ENTRIES+240*5)
#if SPY_MUX_PLAN_BASE+SPY_MUX_PLAN_BYTES > SPY_MUX_DICT_BASE
#error MUXR output overlaps dictionary
#endif
#if SPY_MUX_DICT_END > SPY_SPI_LIMIT
#error Dictionary exceeds 128 KiB SPI RAM
#endif
.macro MUX_PLAN_PTR address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    ldi r24,hh8(\address)
.endm
