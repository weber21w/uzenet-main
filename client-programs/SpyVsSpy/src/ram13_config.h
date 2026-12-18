#pragma once
/* 224x196: source x16..239, y16..111 / 120..215, then four black lines. */
#define SPY_R13_COLS 28
#define SPY_R13_ROWS 25
#define SPY_R13_LEFT 16
#define SPY_R13_RESTORE 0xcd8
#define SPY_R13_COLORS spy_r13_colors
#define SPY_R13_WORK 0xd9c
#define SPY_R13_MASKS (SPY_R13_WORK+256)
/* Encoded pixels use LUT 0..225 and the black guard at 254..255. */
#define SPY_R13_SCRATCH 0x9e2
#define SPY_R13_CONTROL 0xd98
#define SPY_R13_SAVED_PAGE4 0xd99
/* SPI-only job storage: 384 working bytes, 16 saved low registers. */
#define SPY_R13_JOB_WORK 0x19000
#define SPY_R13_JOB_REGS 0x19180
#define SPY_R13_BG_ROWS_PER_SERVICE 2
#define SPY_R13_CLOCK_FIRST 237

#define SPY_R13_PALETTE_USED 0x18630

/* Opt-in renderer ABI. Keep the shared sparse reference implementation and
 * its historical input archives independent from this production code size. */
#ifdef SPY_R13_SHARED_SPARSE
#include "sparse_config.h"
.purgem SPARSE_ENTER
.macro SPARSE_ENTER
    call spy_r13_sparse_enter
.endm
.purgem SPARSE_LEAVE
.macro SPARSE_LEAVE
    jmp spy_r13_sparse_leave
.endm
#endif
