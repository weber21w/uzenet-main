/* SPDX-License-Identifier: GPL-3.0-or-later
 * Receive one native SPRS packet from the pending sequential SPI READ.
 * r25:r24 = destination with 100 writable bytes. No length cache is needed.
 * Mask popcounts determine 68+2*FG bytes; the native producer bounds FG<=16.
 * Success: r24=0, r22=raw length. Invalid mask: r24=1, r22=0, only the
 * four header bytes written; caller must abandon/restart the selected stream.
 * Preserves r1-r17/Y; clobbers r18-r24/X/Z/flags. Requires r1=0.
 * First receive is at entry clock17, header spacing20, first body gap27,
 * body spacing18. One transfer remains pending, including on invalid masks.
 * No source state, external memory or program-flash writes.
 */
#include <avr/io.h>
.macro SPY_PACKET_HEADER_BYTE
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r24
    /* Fixed-cycle 8-bit SWAR popcount. No flash table or branch by mask. */
    mov r19,r24
    lsr r19
    andi r19,0x55
    sub r24,r19
    mov r19,r24
    andi r24,0x33
    lsr r19
    lsr r19
    andi r19,0x33
    add r24,r19
    mov r19,r24
    swap r19
    add r24,r19
    andi r24,15
    add r20,r24
    nop
.endm
.section .text.spy_sparse_packet_read,"ax",@progbits
.global spy_sparse_packet_read
spy_sparse_packet_read:
    movw r26,r24
    clr r20
    .rept 15
    nop
    .endr
    .rept 4
    SPY_PACKET_HEADER_BYTE
    .endr
    cpi r20,17
    brsh .Lpacket_invalid
    mov r22,r20
    lsl r22
    subi r22,lo8(-68)
    mov r18,r22
    subi r18,4
.Lpacket_body:
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r24
    dec r18
    breq .Lpacket_done
    .rept 10
    nop
    .endr
    rjmp .Lpacket_body
.Lpacket_done:
    clr r24
    ret
.Lpacket_invalid:
    clr r22
    ldi r24,1
    ret
