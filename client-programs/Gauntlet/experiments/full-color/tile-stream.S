/* Foreground stream shared by contiguous aligned overlay commands.
 * Begin: bank r24/address r23:r22. Read: dest r21:r20/count r19:r18>0.
 * Read clocks one pending byte for the following chunk. Blend work may run
 * with CS asserted; it must not use SPI. End discards that pending byte.
 */
#include <avr/io.h>
#include "spi-wait.h"
.global FullColorStreamBegin,FullColorStreamRead,FullColorStreamEnd
.section .text.FullColorStreamBegin,"ax",@progbits
.type FullColorStreamBegin,@function
FullColorStreamBegin:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r25,3
    out _SFR_IO_ADDR(SPDR),r25
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r24
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r23
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r22
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r1
    fc_spi_wait 14
    ret
.size FullColorStreamBegin,.-FullColorStreamBegin
.section .text.FullColorStreamRead,"ax",@progbits
.type FullColorStreamRead,@function
FullColorStreamRead:
    movw r26,r20
1:  in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r24
    subi r18,1
    sbci r19,0
    breq 2f
    .rept 4
    rjmp .
    .endr
    nop
    rjmp 1b
2:  ret
.size FullColorStreamRead,.-FullColorStreamRead
.section .text.FullColorStreamEnd,"ax",@progbits
.type FullColorStreamEnd,@function
FullColorStreamEnd:
    fc_spi_wait 18
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.size FullColorStreamEnd,.-FullColorStreamEnd
