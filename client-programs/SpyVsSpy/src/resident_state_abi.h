#pragma once
/* Select with -include for the fixed, full-resident source allocation.
 * The normal renderer and all existing banked builds retain their macros.
 * Source helpers must receive SPY_RESIDENT_STATE_BASE as their ZP pointer.
 */
#include "state_access.h"
#include "source_abi.h"
#include "resident_state.h"
#if SPY_BANKED_STATE
#error "Fixed resident source ABI cannot use the banked working set"
#endif
.purgem SPY_STATE_PTR
.macro SPY_STATE_PTR low,high,offset
    .if (\offset < 0) || (\offset >= SPY_RESIDENT_STATE_BYTES)
        .error "Resident source address is outside 2 KiB RAM"
    .endif
    ldi \low,lo8(SPY_RESIDENT_STATE_BASE+(\offset))
    ldi \high,hi8(SPY_RESIDENT_STATE_BASE+(\offset))
.endm
.purgem ZGET
.macro ZGET reg,offset
    SPY_STATE_PTR r26,r27,\offset
    ld \reg,X
.endm
.purgem ZSET
.macro ZSET offset,reg
    SPY_STATE_PTR r26,r27,\offset
    st X,\reg
.endm
/* Retain source-address outputs as well as byte/status results. A caller may
 * increment r23:r22 after these macros. Dynamic data pointers still use the
 * full read/write ABI. Inline constants below source $0700; keep the top
 * source page compact because shared option/control helpers contain narrow
 * branches. Both paths retain identical address, byte and status results.
 */
.purgem DREAD
.macro DREAD address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    .if (\address >= 0) && (\address < 0x2000) && (((\address)&0x7ff) < 0x700)
        lds r24,SPY_RESIDENT_STATE_BASE+((\address)&0x7ff)
        clr r25
    .else
        call spy_data_read
    .endif
.endm
.purgem DWRITE
.macro DWRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    .if (\address >= 0) && (\address < 0x2000) && (((\address)&0x7ff) < 0x700)
        sts SPY_RESIDENT_STATE_BASE+((\address)&0x7ff),r20
        clr r25
    .elseif (\address >= 0x8000) && (\address <= 0xffff)
        clr r25
    .else
        call spy_data_write
    .endif
.endm
