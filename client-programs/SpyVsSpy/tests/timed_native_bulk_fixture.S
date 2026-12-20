#include "timed_mode13_bulk_fixture.S"
/* Expand every original instruction of an admitted $917A iteration. This is
 * an observation path only: production receives no phase/events from a host.
 * The native routine leaves the original ZP/pointer intact until tracing ends.
 */
.section .text.spy_native_oam_trace,"ax",@progbits
.global spy_native_oam_trace
.macro NRECORD clocks
    ldi r20,\clocks
    mov r24,r2
    call .Tbulk_record
.endm
.macro NLOAD offset,clocks=5
    lds r2,spy_banked_dma_buffer+\offset
    lds r18,spy_banked_dma_buffer+8
    ldi r20,\clocks
.if \offset > 0
    cpi r18,256-\offset
    brlo .Lno_cross\@
    inc r20
.Lno_cross\@:
.endif
    mov r24,r2
    call .Tbulk_record
.endm
spy_native_oam_trace:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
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
    lds r2,spy_banked_dma_buffer+10
    NRECORD 3                 /*917A LDA7B */
    NRECORD 2                 /* CMP40 */
    NRECORD 2                 /* BEQ not taken */
    lsl r2
    NRECORD 2
    lsl r2
    NRECORD 2
    NRECORD 2                 /* TAX */
    NRECORD 2                 /* LDY0 */
    NLOAD 0
    NRECORD 2                 /* CMP80 */
    NRECORD 2                 /* BEQ not taken */
    NRECORD 2                 /* CLC */
    lds r2,spy_banked_dma_buffer+7
    NRECORD 3                 /* ADC7C */
    NRECORD 5                 /* STA0303X */
    NRECORD 2                 /* INY */
    NLOAD 1
    NRECORD 2                 /* CLC */
    lds r2,spy_banked_dma_buffer+4
    inc r2
    NRECORD 3                 /* ADC7D */
    NRECORD 2                 /* SEC */
    dec r2
    NRECORD 2                 /* SBC1 */
    NRECORD 5                 /* STA0300X */
    NRECORD 2                 /* INY */
    NLOAD 2
    NRECORD 5                 /* STA0302X */
    NRECORD 2                 /* INY */
    NLOAD 3
    NRECORD 5                 /* STA0301X */
    lds r2,spy_banked_dma_buffer+8
    NRECORD 3                 /* LDA7F */
    NRECORD 2                 /* CLC */
    ldi r18,4
    add r2,r18
    NRECORD 2                 /* ADC4 */
    NRECORD 3                 /* STA7F */
    lds r2,spy_banked_dma_buffer+9
    NRECORD 3                 /* LDA80 */
    lds r18,spy_banked_dma_buffer+8
    cpi r18,252
    brlo .Lpointer_no_carry
    inc r2
.Lpointer_no_carry:
    NRECORD 2                 /* ADC0 */
    NRECORD 3                 /* STA80 */
    NRECORD 5                 /* INC7B */
    NRECORD 3                 /* JMP917A */
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret

.section .bss
.Lppu_bus_packet: .skip 10
.global spy_m13_bg_dirty
spy_m13_bg_dirty: .skip 1
.section .text.spy_native_ppu_trace,"ax",@progbits
.global spy_native_ppu_trace
.macro PRECORD clocks
    ldi r20,\clocks
    mov r24,r2
    call .Tppu_record
.endm
spy_native_ppu_trace:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r16,r8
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
.Tppu_loop:
    PRECORD 2
    PRECORD 2
    movw r30,r14
    ld r2,Z+
    movw r14,r30
    PRECORD 4
    PRECORD 4
    .irp n,0,1,2,3
    lds r18,service_packet+4+\n
    sts .Lppu_bus_packet+\n,r18
    .endr
    ldi r18,1
    sts .Lppu_bus_packet+4,r18
    ldi r18,7
    sts .Lppu_bus_packet+5,r18
    ldi r18,0x20
    sts .Lppu_bus_packet+6,r18
    sts .Lppu_bus_packet+7,r2
    sts .Lppu_bus_packet+8,r1
    sts .Lppu_bus_packet+9,r1
    ldi r24,lo8(service_bus_hash)
    ldi r25,hi8(service_bus_hash)
    ldi r22,lo8(.Lppu_bus_packet)
    ldi r23,hi8(.Lppu_bus_packet)
    ldi r20,10
    call .Lservice_hash
    PRECORD 2
    PRECORD 3
    dec r16
    brne .Tppu_loop
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
.Tppu_record:
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    breq .Tppu_foreground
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
    ret
.Tppu_foreground:
    jmp .Tbulk_record
