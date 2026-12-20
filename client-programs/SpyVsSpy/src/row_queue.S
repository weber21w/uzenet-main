/* Native scanout ownership for three lossless packet slots. This is a new
 * transport component, not a translated 6502 game routine. No heap or globals.
 *
 * All entries: r25:r24=state13, preserve r1-r17/Y, r1=0. Clobber r18-r27/Z,
 * flags. One owner (raster ISR or CLI caller); no interrupt-atomic API implied.
 * init: r23:r22=base of contiguous384-byte writable slots. Buffers unchanged.
 * begin: selected SPI READ with one pending byte, as sparse_prefetch_begin.
 *   Consumes exactly one prefix if idle and space is free. Valid prefix arms
 *   pointer/remaining for a bounded receiver; returns status24, length22.
 *   Bad prefix latches FAULT until init, and cannot write any packet slot.
 * publish: caller has advanced pointer and reduced remaining using the bounded
 *   receiver. Publishes only BUSY with remaining=0. Returns status24.
 * take: returns status24, pointer23:22 and length20 (zero on EMPTY).
 *   Releases the preceding display slot ONLY when a READY successor exists.
 *   A successful take owns its immutable bytes until the next successful take.
 * No operation changes external RAM, palette data or canonical source state.
 */
#include "row_queue.h"
.macro ROW_ENTER
    push r28
    push r29
    movw r28,r24
.endm
.macro ROW_RETURN
    pop r29
    pop r28
    ret
.endm
.section .text.spy_row_queue_init,"ax",@progbits
.global spy_row_queue_init
spy_row_queue_init:
    movw r26,r24
    st X+,r22
    st X+,r23
    ldi r18,SPY_ROW_QUEUE_BYTES-2
.Lrow_init_clear:
    st X+,r1
    dec r18
    brne .Lrow_init_clear
    movw r26,r24
    adiw r26,SPY_ROW_QUEUE_DISPLAY
    ldi r18,SPY_ROW_QUEUE_NONE
    st X,r18
    clr r24
    ret

/* Y=state, r18=index0..2 -> r23:r22=slot address. */
.section .text.spy_row_queue_slot,"ax",@progbits
.Lrow_slot:
    lsr r18
    ldi r22,0
    ror r22
    mov r23,r18
    ld r18,Y
    add r22,r18
    ldd r18,Y+1
    adc r23,r18
    ret

.section .text.spy_row_queue_begin,"ax",@progbits
.global spy_row_queue_begin
spy_row_queue_begin:
    ROW_ENTER
    clr r22
    ldd r18,Y+SPY_ROW_QUEUE_BUSY
    cpi r18,SPY_ROW_QUEUE_FAULT
    breq .Lrow_begin_fault
    tst r18
    brne .Lrow_begin_active
    ldd r18,Y+SPY_ROW_QUEUE_READY
    ldd r19,Y+SPY_ROW_QUEUE_DISPLAY
    cpi r19,SPY_ROW_QUEUE_NONE
    breq .Lrow_begin_capacity
    inc r18
.Lrow_begin_capacity:
    cpi r18,SPY_ROW_QUEUE_SLOTS
    brsh .Lrow_begin_full
    /* The existing write-first receiver supplies the sixteen-clock wait and
     * leaves the first body byte pending. Use state, never a packet slot, as
     * prefix scratch so a malformed count cannot change displayed bytes. */
    movw r24,r28
    adiw r24,SPY_ROW_QUEUE_REMAINING
    ldi r22,1
    call spy_spi_pipeline_read
    ldd r22,Y+SPY_ROW_QUEUE_REMAINING
    cpi r22,14
    brlo .Lrow_begin_bad
    cpi r22,101
    brsh .Lrow_begin_bad
    sbrc r22,0
    rjmp .Lrow_begin_bad
    ldd r18,Y+SPY_ROW_QUEUE_TAIL
    movw r30,r28
    adiw r30,SPY_ROW_QUEUE_LENGTHS
    add r30,r18
    adc r31,r1
    st Z,r22
    call .Lrow_slot
    std Y+SPY_ROW_QUEUE_POINTER,r22
    std Y+SPY_ROW_QUEUE_POINTER+1,r23
    ldi r18,1
    std Y+SPY_ROW_QUEUE_BUSY,r18
    ldd r22,Y+SPY_ROW_QUEUE_REMAINING
    clr r24
    ROW_RETURN
.Lrow_begin_bad:
    ldi r18,SPY_ROW_QUEUE_FAULT
    std Y+SPY_ROW_QUEUE_BUSY,r18
    clr r22
.Lrow_begin_fault:
    ldi r24,SPY_ROW_QUEUE_FAULT
    ROW_RETURN
.Lrow_begin_active:
    ldi r24,SPY_ROW_QUEUE_ACTIVE
    ROW_RETURN
.Lrow_begin_full:
    ldi r24,SPY_ROW_QUEUE_FULL
    ROW_RETURN

.section .text.spy_row_queue_publish,"ax",@progbits
.global spy_row_queue_publish
spy_row_queue_publish:
    ROW_ENTER
    ldd r18,Y+SPY_ROW_QUEUE_BUSY
    cpi r18,SPY_ROW_QUEUE_FAULT
    breq .Lrow_publish_fault
    tst r18
    breq .Lrow_publish_idle
    ldd r18,Y+SPY_ROW_QUEUE_REMAINING
    tst r18
    brne .Lrow_publish_pending
    ldd r18,Y+SPY_ROW_QUEUE_TAIL
    inc r18
    cpi r18,SPY_ROW_QUEUE_SLOTS
    brlo .Lrow_publish_tail
    clr r18
.Lrow_publish_tail:
    std Y+SPY_ROW_QUEUE_TAIL,r18
    std Y+SPY_ROW_QUEUE_BUSY,r1
    ldd r18,Y+SPY_ROW_QUEUE_READY
    inc r18
    std Y+SPY_ROW_QUEUE_READY,r18
    clr r24
    ROW_RETURN
.Lrow_publish_fault:
    ldi r24,SPY_ROW_QUEUE_FAULT
    ROW_RETURN
.Lrow_publish_idle:
    ldi r24,SPY_ROW_QUEUE_IDLE
    ROW_RETURN
.Lrow_publish_pending:
    ldi r24,SPY_ROW_QUEUE_PENDING
    ROW_RETURN

.section .text.spy_row_queue_take,"ax",@progbits
.global spy_row_queue_take
spy_row_queue_take:
    ROW_ENTER
    clr r20
    clr r22
    clr r23
    ldd r19,Y+SPY_ROW_QUEUE_READY
    tst r19
    breq .Lrow_take_empty
    ldd r18,Y+SPY_ROW_QUEUE_HEAD
    std Y+SPY_ROW_QUEUE_DISPLAY,r18
    movw r30,r28
    adiw r30,SPY_ROW_QUEUE_LENGTHS
    add r30,r18
    adc r31,r1
    ld r20,Z
    mov r21,r18
    call .Lrow_slot
    inc r21
    cpi r21,SPY_ROW_QUEUE_SLOTS
    brlo .Lrow_take_head
    clr r21
.Lrow_take_head:
    std Y+SPY_ROW_QUEUE_HEAD,r21
    dec r19
    std Y+SPY_ROW_QUEUE_READY,r19
    clr r24
    ROW_RETURN
.Lrow_take_empty:
    ldi r24,SPY_ROW_QUEUE_EMPTY
    ROW_RETURN
