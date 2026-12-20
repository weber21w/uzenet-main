/* Canonical source RAM resides at SPI $10000..$107FF. Load/commit only the
 * verified helpers' 416-byte working set, sharing internal renderer scratch.
 * No source interpreter, dynamic paging or hidden frame timing is involved.
 * The caller owns the shared SPI bus. SD must be deselected, RAM initialized,
 * and OAM composition idle. Both functions preserve r2-r17/Y, r1 remains zero.
 * Canonical bytes outside these ranges are untouched.
 */
#include "storage_config.h"
#include "state_access.h"
.macro TRANSFER function,source,destination,length
    ldi r24,hh8(SPY_SPI_STATE+\source)
    ldi r22,lo8(SPY_SPI_STATE+\source)
    ldi r23,hi8(SPY_SPI_STATE+\source)
    ldi r20,lo8(\destination)
    ldi r21,hi8(\destination)
    ldi r18,lo8(\length)
    ldi r19,hi8(\length)
    call \function
.endm
.section .text.spy_state_load,"ax",@progbits
.global spy_state_load
spy_state_load:
    TRANSFER SpiRamReadInto,0,SPY_STATE_ZP,256
    TRANSFER SpiRamReadInto,0x400,SPY_STATE_PAGE4,64
    TRANSFER SpiRamReadInto,0x7a0,SPY_STATE_PAGE7,16
    ldi r18,1
    sts spy_m13_state_valid,r18
    ret
.section .text.spy_state_commit,"ax",@progbits
.global spy_state_commit
spy_state_commit:
    TRANSFER SpiRamWriteFrom,0,SPY_STATE_ZP,256
    TRANSFER SpiRamWriteFrom,0x400,SPY_STATE_PAGE4,64
    TRANSFER SpiRamWriteFrom,0x7a0,SPY_STATE_PAGE7,16
    ret
