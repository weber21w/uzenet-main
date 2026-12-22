#include <avr/io.h>
/* Same call/timer wrapper for both implementations; only the timer ISR
 * publishes RX buffer/head. It never reads or writes the consumer tail. */
.section .text.RxInvoke,"ax",@progbits
.global RxInvoke
.type RxInvoke,@function
RxInvoke:
    push r16
    push r17
    movw r30,r24
    mov r16,r22
    mov r17,r20
    sts _SFR_MEM_ADDR(TCCR1B),r1
    sts _SFR_MEM_ADDR(TCCR1A),r1
    sts _SFR_MEM_ADDR(TIMSK1),r1
    sts _SFR_MEM_ADDR(TCNT1H),r1
    sts _SFR_MEM_ADDR(TCNT1L),r1
    sts _SFR_MEM_ADDR(OCR1AH),r1
    sts _SFR_MEM_ADDR(OCR1AL),r17
    ldi r18,_BV(OCF1A)
    out _SFR_IO_ADDR(TIFR1),r18
    clr r18
    tst r17
    breq .Lrx_timer_ready
    ldi r18,_BV(OCIE1A)
    sts _SFR_MEM_ADDR(TIMSK1),r18
    ldi r18,_BV(CS10)
.Lrx_timer_ready:
    sts rx_marker,r16
    sts _SFR_MEM_ADDR(TCCR1B),r18
    sei
    icall
    cli
    sts rx_raw,r24
    sts rx_raw+1,r25
    sts rx_zero,r1
    inc r16
    sts rx_marker,r16
    tst r17
    breq .Lrx_timer_done
    sei
.Lrx_irq_wait:
    lds r18,rx_irq_done
    tst r18
    breq .Lrx_irq_wait
    cli
.Lrx_timer_done:
    sts _SFR_MEM_ADDR(TCCR1B),r1
    sts _SFR_MEM_ADDR(TIMSK1),r1
    pop r17
    pop r16
    ret
.size RxInvoke,.-RxInvoke
