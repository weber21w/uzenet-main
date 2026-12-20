#pragma once
/* Working set for the translated helpers, not a full-game state inventory.
 * The canonical 2 KiB image lives in SPI RAM. During logic work its hot bytes
 * alias presentation scratch; commit before rebuilding OAM/composing sprites.
 * Scanout itself does not read these scratch regions.
 */
#ifndef SPY_BANKED_STATE
#define SPY_BANKED_STATE 0
#endif
#ifndef SPY_STATE_ZP
#define SPY_STATE_ZP spy_oam
#endif
#ifndef SPY_STATE_PAGE4
#define SPY_STATE_PAGE4 spy_line_admission
#endif
#ifndef SPY_STATE_PAGE7
#define SPY_STATE_PAGE7 (spy_line_admission+128)
#endif
#define SPY_STATE_HOT_BYTES (256+128+32)

/* Fixed source address -> native pointer. r15:r14 is the caller's zero-page
 * base. Flat oracle builds keep all original source-relative offsets. */
.macro SPY_STATE_PTR low,high,offset
#if SPY_BANKED_STATE
    .if (\offset >= 0x400) && (\offset < 0x480)
        ldi \low,lo8(SPY_STATE_PAGE4+(\offset-0x400))
        ldi \high,hi8(SPY_STATE_PAGE4+(\offset-0x400))
    .elseif (\offset >= 0x7a0) && (\offset < 0x7c0)
        ldi \low,lo8(SPY_STATE_PAGE7+(\offset-0x7a0))
        ldi \high,hi8(SPY_STATE_PAGE7+(\offset-0x7a0))
    .elseif (\offset >= 0) && (\offset < 256)
        movw \low,r14
        subi \low,lo8(-(\offset))
        sbci \high,hi8(-(\offset))
    .else
        .error "Source state address is outside the current hot working set"
    .endif
#else
    movw \low,r14
    subi \low,lo8(-(\offset))
    sbci \high,hi8(-(\offset))
#endif
.endm
