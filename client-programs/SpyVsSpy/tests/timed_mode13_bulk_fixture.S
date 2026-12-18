#include "timed_mode13_fixture.S"
/* Test-only expansion of each guarded batch's individual source work records.
 * Original data read bytes remain in DMA scratch. No phase/time/event inputs
 * are supplied to runtime; source flags and complete RAM are checked separately.
 */
.section .text.spy_bulk_trace,"ax",@progbits
.global spy_bulk_trace
spy_bulk_trace:
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    breq .Tbulk_foreground
    ret
.Tbulk_foreground:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r17,r24
    mov r16,r12
    ldi r18,lo8(spy_banked_dma_buffer)
    mov r14,r18
    ldi r18,hi8(spy_banked_dma_buffer)
    mov r15,r18
    lds r18,SPY_SOURCE_CLOCK_CONTEXT
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    add r18,r13
    adc r19,r1
    adc r20,r1
    adc r21,r1
    sts service_packet+4,r18
    sts service_packet+5,r19
    sts service_packet+6,r20
    sts service_packet+7,r21
.Tbulk_iteration:
    tst r17
    brne .Tbulk_clear
    movw r30,r14
    ld r2,Z+
    movw r14,r30
    ldi r20,4
    mov r24,r2
    rcall .Tbulk_record
    ldi r20,5
    mov r24,r2
    rcall .Tbulk_record
    .rept 2
    ldi r20,2
    mov r24,r2
    rcall .Tbulk_record
    .endr
    ldi r20,3
    mov r24,r2
    rcall .Tbulk_record
    rjmp .Tbulk_next
.Tbulk_clear:
    ldi r20,5
    mov r24,r2
    rcall .Tbulk_record
    .rept 5
    ldi r20,2
    mov r24,r2
    rcall .Tbulk_record
    .endr
    ldi r20,3
    mov r24,r2
    rcall .Tbulk_record
    ldi r20,2                /* Source branch targets $908C, LDA #$F0. */
    mov r24,r2
    rcall .Tbulk_record
.Tbulk_next:
    dec r16
    brne .Tbulk_iteration
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
.Tbulk_record:
    sts service_packet,r1
    sts service_packet+1,r1
    sts service_packet+2,r20
    sts service_packet+3,r24
    lds r18,service_packet+4
    lds r19,service_packet+5
    lds r21,service_packet+6
    lds r24,service_packet+7
    add r18,r20
    adc r19,r1
    adc r21,r1
    adc r24,r1
    sts service_packet+4,r18
    sts service_packet+5,r19
    sts service_packet+6,r21
    sts service_packet+7,r24
    ldi r24,lo8(service_work_hash)
    ldi r25,hi8(service_work_hash)
    ldi r22,lo8(service_packet)
    ldi r23,hi8(service_packet)
    ldi r20,8
    jmp .Lservice_hash

.section .text.spy_m13_wait_trace,"ax",@progbits
.global spy_m13_wait_trace
spy_m13_wait_trace:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r16,r12
    mov r17,r9
    mov r14,r8
    lds r18,SPY_SOURCE_CLOCK_CONTEXT
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    add r18,r13
    adc r19,r1
    adc r20,r1
    adc r21,r1
    sts service_packet+4,r18
    sts service_packet+5,r19
    sts service_packet+6,r20
    sts service_packet+7,r21
.Twait_iteration:
    ldi r20,3
    mov r24,r14
    rcall .Tbulk_record
    cpi r17,8
    brne .Twait_counter
    ldi r20,2
    ldi r24,8
    rcall .Tbulk_record
    ldi r20,3
    ldi r24,8
    rcall .Tbulk_record
    rjmp .Twait_next
.Twait_counter:
    ldi r20,3
    mov r24,r14
    rcall .Tbulk_record
.Twait_next:
    dec r16
    brne .Twait_iteration
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
