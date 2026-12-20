/* Canonical source RAM resides at SPI $10000..$107FF. Load/commit only the
 * verified helpers' 416-byte working set, sharing internal renderer scratch.
 * No source interpreter, dynamic paging or hidden frame timing is involved.
 * The caller owns the shared SPI bus. SD must be deselected, RAM initialized,
 * and OAM composition idle. Both functions preserve r2-r17/Y, r1 remains zero.
 * Canonical bytes outside these ranges are untouched.
 */
#include "storage_config.h"
#include "state_access.h"
#ifdef SPY_RAM13
#include "ram13_config.h"
.macro PAGE4 function
    ldi r24,hh8(SPY_SPI_STATE+0x400)
    ldi r22,lo8(SPY_SPI_STATE+0x400)
    ldi r23,hi8(SPY_SPI_STATE+0x400)
    ldi r20,lo8(SPY_STATE_PAGE4)
    ldi r21,hi8(SPY_STATE_PAGE4)
    lds r18,SPY_R13_SAVED_PAGE4
    clr r19
    call \function
.endm
#endif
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
#ifdef SPY_RAM13
    sts spy_room_index_valid,r1
    TRANSFER SpiRamReadInto,0x7a0,SPY_STATE_PAGE7,32
    ldi r18,128
    sts SPY_R13_SAVED_PAGE4,r18
.global spy_r13_state_resume
spy_r13_state_resume:
    TRANSFER SpiRamReadInto,0,SPY_STATE_ZP,256
    PAGE4 SpiRamReadInto
#else
    TRANSFER SpiRamReadInto,0,SPY_STATE_ZP,256
    TRANSFER SpiRamReadInto,0x400,SPY_STATE_PAGE4,128
    TRANSFER SpiRamReadInto,0x7a0,SPY_STATE_PAGE7,32
#endif
    ldi r18,1
    sts spy_m13_state_valid,r18
    ret
.section .text.spy_state_commit,"ax",@progbits
.global spy_state_commit
spy_state_commit:
#ifdef SPY_RAM13
    /* Full checkpoint API still synchronizes all 416 authoritative bytes. */
    TRANSFER SpiRamWriteFrom,0x7a0,SPY_STATE_PAGE7,32
    ldi r18,128
    sts SPY_R13_SAVED_PAGE4,r18
    rjmp .Lsave_body
.global spy_r13_state_save
spy_r13_state_save:
    /* Warm short-sprite drawing borrows only ZP and 64 page-4 bytes. Cold
     * background construction/tall masks borrow all 128 page-4 bytes. */
    ldi r18,128
    lds r19,spy_r13_preflight_ready
    tst r19
    breq .Lsave_length
    lds r19,SPY_STATE_ZP
    sbrs r19,5
    ldi r18,64
.Lsave_length:
    sts SPY_R13_SAVED_PAGE4,r18
.Lsave_body:
    TRANSFER SpiRamWriteFrom,0,SPY_STATE_ZP,256
    PAGE4 SpiRamWriteFrom
#else
    TRANSFER SpiRamWriteFrom,0,SPY_STATE_ZP,256
    TRANSFER SpiRamWriteFrom,0x400,SPY_STATE_PAGE4,128
    TRANSFER SpiRamWriteFrom,0x7a0,SPY_STATE_PAGE7,32
#endif
    ret
