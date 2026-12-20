/* Fixed-time active prefix arming. New transport glue, not a source routine.
 * Caller owns queue/SPI, has DISPLAY and a completed pending receive latch.
 * spy_queue_stream_left is a validated0..240 count of still-unarmed rows;
 * zero disables arming. Only successful prefixes decrement it. Q_BUSY/R21/Z
 * are authoritative while active; pointer/count are saved to RAM at field exit.
 *
 * Entry follows first-cell palette conversion: RGB/masks/X are already live,
 * YH equals spy_packed_palrow[0]; YL can be discarded. On valid arming YH is
 * restored and YL is scratch. Other paths preserve Y. Preserve r0-r20/X;
 * clobber r24/r25/flags. Valid arming sets R21/Z; error clears R21, keeps Z,
 * latches FAULT. An ACTIVE receive copies up to3 body bytes in the former
 * busy padding, at16-clock byte spacing; it never publishes. Fault/full/EOF
 * do not start prefixes. Idle full/EOF and fault paths leave R21/Z and SPI
 * untouched. ACTIVE body service does not depend on the unarmed-row budget.
 * r1 must be zero.
 * r25 returns current READY for the last-cell publisher. All paths53 clocks
 * including RET, excluding caller CALL. Packet masks are not validated here.
 */
.section .text.spy_queue_arm,"ax",@progbits
.global spy_queue_arm
spy_queue_arm:
    lds r24,spy_row_queue_state+SPY_ROW_QUEUE_BUSY
    tst r24
    breq .Larm_check_left
    rjmp .Larm_body
.Larm_check_left:
    lds r25,spy_queue_stream_left
    tst r25
    brne .Larm_check_capacity
    .rept 18
    rjmp .
    .endr
    rjmp .Larm_done
.Larm_check_capacity:
    lds r24,spy_row_queue_state+SPY_ROW_QUEUE_READY
    cpi r24,2
    brlo .Larm_prefix
    .rept 15
    rjmp .
    .endr
    nop
    rjmp .Larm_done
.Larm_prefix:
    out _SFR_IO_ADDR(SPDR),r1
    in r21,_SFR_IO_ADDR(SPDR)
    cpi r21,14
    brlo .Larm_bad_low
    cpi r21,101
    brsh .Larm_bad_high
    sbrc r21,0
    rjmp .Larm_bad_odd
    lds r24,spy_row_queue_state+SPY_ROW_QUEUE_TAIL
    ldi r28,lo8(spy_row_queue_state+SPY_ROW_QUEUE_LENGTHS)
    ldi r29,hi8(spy_row_queue_state+SPY_ROW_QUEUE_LENGTHS)
    add r28,r24
    adc r29,r1
    st Y,r21
    lds r29,spy_packed_palrow
    lsr r24
    ldi r30,0
    ror r30
    mov r31,r24
    subi r30,lo8(-(spy_packed_rows))
    sbci r31,hi8(-(spy_packed_rows))
    ldi r24,1
    sts spy_row_queue_state+SPY_ROW_QUEUE_BUSY,r24
    dec r25
    sts spy_queue_stream_left,r25
    rjmp .Larm_done
.Larm_bad_low:
    rjmp .
    rjmp .Larm_fault
.Larm_bad_high:
    rjmp .Larm_fault
.Larm_bad_odd:
.Larm_fault:
    ldi r24,SPY_ROW_QUEUE_FAULT
    sts spy_row_queue_state+SPY_ROW_QUEUE_BUSY,r24
    clr r21
    .rept 8
    rjmp .
    .endr
    nop
    rjmp .Larm_done
/* The busy path enters at clock6. Only BUSY=1 owns a writable slot.
 * Read clocks11/27/43 are16 apart. No successful body store changes metadata;
 * the existing last pixel cell publishes only after its final byte is stored. */
.Larm_body:
    cpi r24,1
    brne .Larm_busy_fault
    tst r21
    breq .Larm_body_empty
    out _SFR_IO_ADDR(SPDR),r1
    in r24,_SFR_IO_ADDR(SPDR)
    st Z+,r24
    dec r21
    tst r21
    breq .Larm_body_one
    .rept 4
    rjmp .
    .endr
    nop
    out _SFR_IO_ADDR(SPDR),r1
    in r24,_SFR_IO_ADDR(SPDR)
    st Z+,r24
    dec r21
    tst r21
    breq .Larm_body_two
    .rept 4
    rjmp .
    .endr
    nop
    out _SFR_IO_ADDR(SPDR),r1
    in r24,_SFR_IO_ADDR(SPDR)
    st Z+,r24
    dec r21
.Larm_done:
    lds r25,spy_row_queue_state+SPY_ROW_QUEUE_READY
    ret
/* Entry times9/11/18/34 need36/34/27/11 clocks of padding to
 * reach the common return at47. Shared tails keep these guards compact. */
.Larm_busy_fault:
    rjmp .
.Larm_body_empty:
    .rept 3
    rjmp .
    .endr
    nop
.Larm_body_one:
    .rept 8
    rjmp .
    .endr
.Larm_body_two:
    .rept 5
    rjmp .
    .endr
    nop
    rjmp .Larm_done
