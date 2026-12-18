/* Bounded foreground/blank-phase service for the native packet queue.
 * New transport glue; this is not a translated 6502 game routine.
 * r25:r24=queue13, r22=budget1..128. Return r24=status, r22=bytes copied.
 * Preserve r1-r17/Y; clobber r18-r27/Z/flags. r1 must be zero.
 * Caller owns queue, selected sequential SPI READ and pending receive latch.
 * Updates only the armed slot and pointer/remaining. Never publishes a partial
 * or complete packet: publish remains an explicit ownership operation.
 * Invalid budgets, FAULT/IDLE and complete-but-unpublished packets do not touch
 * SPI or slot bytes. This blocking API is not an active pixel receive slot.
 */
#include "row_queue_fill.h"
.section .text.spy_row_queue_fill,"ax",@progbits
.global spy_row_queue_fill
spy_row_queue_fill:
    push r28
    push r29
    movw r28,r24
    ldd r18,Y+SPY_ROW_QUEUE_BUSY
    ldi r24,SPY_ROW_QUEUE_FAULT
    cpi r18,SPY_ROW_QUEUE_FAULT
    breq .Lrow_fill_error
    ldi r24,SPY_ROW_QUEUE_IDLE
    tst r18
    breq .Lrow_fill_error
    ldi r24,SPY_ROW_QUEUE_BAD_BUDGET
    tst r22
    breq .Lrow_fill_error
    cpi r22,129
    brsh .Lrow_fill_error
    ldd r19,Y+SPY_ROW_QUEUE_REMAINING
    ldi r24,SPY_ROW_QUEUE_PENDING
    tst r19
    breq .Lrow_fill_error
    cp r22,r19
    brlo .Lrow_fill_count
    mov r22,r19
.Lrow_fill_count:
    ldd r24,Y+SPY_ROW_QUEUE_POINTER
    ldd r25,Y+SPY_ROW_QUEUE_POINTER+1
    call spy_spi_pipeline_read
    std Y+SPY_ROW_QUEUE_POINTER,r26
    std Y+SPY_ROW_QUEUE_POINTER+1,r27
    ldd r19,Y+SPY_ROW_QUEUE_REMAINING
    sub r19,r22
    std Y+SPY_ROW_QUEUE_REMAINING,r19
    rjmp .Lrow_fill_return
.Lrow_fill_error:
    clr r22
.Lrow_fill_return:
    pop r29
    pop r28
    ret
