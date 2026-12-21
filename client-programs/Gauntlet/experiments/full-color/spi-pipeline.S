/* Isolated 16-byte read probe. TX and RX registers are independently
 * buffered: start the next transfer before consuming the previous byte.
 * C ABI: bank r24,address r23:r22,destination r21:r20. No BSS/stack frame.
 * This timing probe is not used by a released renderer.
 */
#include <avr/io.h>
.section .text.FullColorReadPipelined16,"ax",@progbits
.global FullColorReadPipelined16
.type FullColorReadPipelined16,@function
FullColorReadPipelined16:
    movw r26,r20
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r18,3
    out _SFR_IO_ADDR(SPDR),r18
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r24
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r23
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r22
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r1
    .rept 15
    nop
    .endr
    .rept 16
    out _SFR_IO_ADDR(SPDR),r1
    in r18,_SFR_IO_ADDR(SPDR)
    st X+,r18
    .rept 12
    nop
    .endr
    .endr
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.size FullColorReadPipelined16,.-FullColorReadPipelined16
