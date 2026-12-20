/* SPDX-License-Identifier: GPL-3.0-or-later
 * Write-first SPI reception: start the next transfer, then read the previous
 * completed receive latch. Requires master SPI2X, a selected sequential READ,
 * one pending byte, r1=0 and exclusive SPI ownership. One byte remains pending.
 * read: r25:r24=destination128, r22=count1..128; return r24=status0/1.
 * packet: r25:r24=destination100; count prefix supplies even14..100 bytes;
 * return r24=status0/1 and r22=packet length/zero on error. No mask validation.
 * Both preserve r1-r17/Y/r25; clobber X/r18/r22/r24/flags (read retains r22).
 * Invalid arguments/prefixes do not write destination. No SPI-memory writes.
 * Native emulation qualification is separate from physical-board validation.
 */
#include <avr/io.h>
#ifndef SPY_PIPELINE_PERIOD
#define SPY_PIPELINE_PERIOD 16
#endif
.macro PIPELINE_WAIT clocks
    .rept (\clocks/2)
    rjmp .
    .endr
    .if (\clocks%2)
    nop
    .endif
.endm
.section .text.spy_spi_pipeline_read,"ax",@progbits
.global spy_spi_pipeline_read
spy_spi_pipeline_read:
    tst r22
    breq .Lpipeline_bad_count
    cpi r22,129
    brsh .Lpipeline_bad_count
    movw r26,r24
    mov r18,r22
    PIPELINE_WAIT 8
    rjmp .Lpipeline_body
.Lpipeline_body:
    out _SFR_IO_ADDR(SPDR),r1
    in r24,_SFR_IO_ADDR(SPDR)
    st X+,r24
    dec r18
    breq .Lpipeline_done
    PIPELINE_WAIT (SPY_PIPELINE_PERIOD-8)
    rjmp .Lpipeline_body
.Lpipeline_done:
    clr r24
    ret
.Lpipeline_bad_count:
    ldi r24,1
    ret

.section .text.spy_spi_pipeline_packet,"ax",@progbits
.global spy_spi_pipeline_packet
spy_spi_pipeline_packet:
    movw r26,r24
    PIPELINE_WAIT 15
    out _SFR_IO_ADDR(SPDR),r1
    in r22,_SFR_IO_ADDR(SPDR)
    cpi r22,14
    brlo .Lpipeline_bad_prefix
    cpi r22,101
    brsh .Lpipeline_bad_prefix
    sbrc r22,0
    rjmp .Lpipeline_bad_prefix
    mov r18,r22
    PIPELINE_WAIT 5
    rjmp .Lpipeline_body
.Lpipeline_bad_prefix:
    clr r22
    ldi r24,1
    ret
