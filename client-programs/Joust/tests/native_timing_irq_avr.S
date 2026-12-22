#include <avr/io.h>
.section .text.TimingRunWithIRQ,"ax",@progbits
.global TimingRunWithIRQ
.type TimingRunWithIRQ,@function
TimingRunWithIRQ:
    movw r30,r24
    cli
    sts TCCR1B,r1
    sts TIMSK1,r1
    sts TCNT1H,r1
    sts TCNT1L,r1
    sts OCR1AH,r1
    sts OCR1AL,r22
    ldi r18,(1<<OCF1A)
    sts TIFR1,r18
    sts TCCR1A,r1
    ldi r18,(1<<OCIE1A)
    sts TIMSK1,r18
    ldi r18,((1<<WGM12)|(1<<CS10))
    sts TCCR1B,r18
    sei
    icall
    cli
    sts TCCR1B,r1
    sts TIMSK1,r1
    ret
.size TimingRunWithIRQ,.-TimingRunWithIRQ
