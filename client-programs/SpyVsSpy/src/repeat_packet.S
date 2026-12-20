/* SPDX-License-Identifier: GPL-3.0-or-later
 * Receive one count-prefixed SPRS v2 packet from a pending sequential READ.
 * r25:r24=destination with 100 writable bytes; requires r1=0.
 * Success r24=0,r22=packet bytes14..100 even; copies exactly that many bytes.
 * Invalid prefix r24=1,r22=0; destination is unchanged; restart the stream.
 * Preserves r1-r17/Y/r25; clobbers r18/r22/r24/X/flags. No external writes.
 * This is transport only: packet masks/content are not validated or decoded.
 * Prefix read at entry clock17; packet reads at35+18*k. One read remains
 * pending on success or failure. Blocking baseline, not pixel/SPI overlap.
 */
#include <avr/io.h>
.section .text.spy_repeat_packet_read,"ax",@progbits
.global spy_repeat_packet_read
spy_repeat_packet_read:
    movw r26,r24
    .rept 16
    nop
    .endr
    in r22,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    cpi r22,14
    brlo .Lrepeat_packet_bad
    cpi r22,101
    brsh .Lrepeat_packet_bad
    sbrc r22,0
    rjmp .Lrepeat_packet_bad
    mov r18,r22
    .rept 9
    nop
    .endr
.Lrepeat_packet_body:
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r24
    dec r18
    breq .Lrepeat_packet_done
    .rept 10
    nop
    .endr
    rjmp .Lrepeat_packet_body
.Lrepeat_packet_done:
    clr r24
    ret
.Lrepeat_packet_bad:
    clr r22
    ldi r24,1
    ret
