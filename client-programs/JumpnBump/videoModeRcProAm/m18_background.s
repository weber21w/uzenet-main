/* Foreground SPI/flash row restoration. The loading guard excludes the SPI
 * raster; audio interrupts remain enabled and never touch SPI.
 * void JnbFetchBackgroundRows(u16 address,u8 bank,u8 rows,u8 *destination)
 * r25:24 address, r22 bank, r20 rows (1..8), r19:18 destination.
 * SPI runs at F_CPU/2. Every transfer has >=16 clocks before its read.
 * Call-clobbered registers only; r1 is unchanged. Row-pointer stride is 88.
 */
#include <avr/io.h>
#include "../audio/jnb_edge_cache.h"
.macro SPI_WAIT16
    ldi r23,5
1:  dec r23
    brne 1b
    rjmp .
.endm
.macro SPI_SEND reg
    out _SFR_IO_ADDR(SPDR),\reg
    SPI_WAIT16
.endm
.section .text.JnbFetchBackgroundRows,"ax",@progbits
.global JnbFetchBackgroundRows
.type JnbFetchBackgroundRows,@function
JnbFetchBackgroundRows:
    movw r26,r18
    ldi r19,3
2:
    cbi _SFR_IO_ADDR(PORTA),PA4
    SPI_SEND r19
    SPI_SEND r22
    SPI_SEND r25
    SPI_SEND r24
    SPI_SEND r1
    in r30,_SFR_IO_ADDR(SPDR)
    SPI_SEND r1
    in r31,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTA),PA4
    .rept 8
        lpm r0,Z+
        st X+,r0
    .endr
    subi r24,lo8(-88)
    sbci r25,hi8(-88)
    dec r20
    brne 2b
    ret
.size JnbFetchBackgroundRows,.-JnbFetchBackgroundRows

/* Same ABI, but read two aligned row pointers and write their packed 24-bit
 * edge-cache representation. No C multiply/shift/call sequence per pointer. */
.section .text.JnbRestoreEdgeRows,"ax",@progbits
.global JnbRestoreEdgeRows
.type JnbRestoreEdgeRows,@function
JnbRestoreEdgeRows:
    movw r26,r18
    ldi r19,3
3:
    cbi _SFR_IO_ADDR(PORTA),PA4
    SPI_SEND r19
    SPI_SEND r22
    SPI_SEND r25
    SPI_SEND r24
    SPI_SEND r1
    in r18,_SFR_IO_ADDR(SPDR)
    SPI_SEND r1
    in r21,_SFR_IO_ADDR(SPDR)
    SPI_SEND r1
    in r30,_SFR_IO_ADDR(SPDR)
    SPI_SEND r1
    in r31,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTA),PA4
    .rept 3
        lsr r21
        ror r18
    .endr
    st X+,r18
    lsl r30
    rol r31
    andi r30,240
    or r21,r30
    st X+,r21
    st X+,r31
    subi r24,lo8(-88)
    sbci r25,hi8(-88)
    dec r20
    brne 3b
    ret
.size JnbRestoreEdgeRows,.-JnbRestoreEdgeRows

/* Read a horizontal span's pointers in one SPI transaction per scanline.
 * address=24, bank=22, rows=20, first destination row=18, columns=16.
 * Destination tiles are consecutive, 64 bytes apart; rows advance 8 bytes.
 * Rows=1..8, columns=1..31; source scanline stride=88. */
.section .text.JnbFetchBackgroundSpan,"ax",@progbits
.global JnbFetchBackgroundSpan
.type JnbFetchBackgroundSpan,@function
JnbFetchBackgroundSpan:
    /* All state fits in call-clobbered registers. This is important under
     * M18ProcessSprites' C frame plus an interrupt: no additional stack. */
    movw r30,r24
    movw r24,r18
    movw r18,r30
    mov r21,r20
    dec r21
    .rept 5
        lsl r21
    .endr
    mov r20,r22
    mov r22,r16
    or r21,r22             /* high bits: remaining rows-1; low bits: columns */
.macro SPAN_SEND reg
    out _SFR_IO_ADDR(SPDR),\reg
    ldi r31,5
1:  dec r31
    brne 1b
    rjmp .
.endm
.Lbackground_span_row:
    ldi r30,3
    cbi _SFR_IO_ADDR(PORTA),PA4
    SPAN_SEND r30
    SPAN_SEND r20
.Lbackground_span_address:
    SPAN_SEND r19
    movw r26,r24
    out _SFR_IO_ADDR(SPDR),r18
    /* The low address byte is now on the wire. Prepare the next row while
     * it transfers: source +88 with bank carry, destination +8. Both carry
     * paths take four clocks; ADIW takes two. The remaining wait is ten
     * clocks, so the transfer still gets its full 16-clock settling time. */
    subi r18,lo8(-88)
    sbci r19,hi8(-88)
    brcs .Lbackground_span_bank
    inc r20
.Lbackground_span_bank:
    adiw r24,8
    ldi r31,3
1:  dec r31
    brne 1b
    rjmp .
    SPAN_SEND r1
    in r30,_SFR_IO_ADDR(SPDR)
    SPAN_SEND r1
    in r31,_SFR_IO_ADDR(SPDR)
.Lbackground_span_col:
    dec r21
    mov r23,r21
    andi r23,31
    breq .Lbackground_span_last
    /* Clock the next pointer while copying the current row. Four LPM/ST
     * pairs take 20 clocks, exceeding the SPI byte's 16-clock requirement.
     * r23 retains the next low byte; r1 stays zero even across interrupts. */
    out _SFR_IO_ADDR(SPDR),r1
    .rept 4
        lpm r0,Z+
        st X+,r0
    .endr
    in r23,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    .rept 4
        lpm r0,Z+
        st X+,r0
    .endr
    in r31,_SFR_IO_ADDR(SPDR)
    mov r30,r23
    adiw r26,56
    rjmp .Lbackground_span_col
.Lbackground_span_last:
    /* The last pointer is already received. End this read before copying
     * its flash pixels. For another row, hide the next command and bank
     * transfers under two four-pixel copies (20 clocks each >=16). Z and X
     * continue to address the current row until all eight pixels are copied. */
    sbi _SFR_IO_ADDR(PORTA),PA4
    subi r21,32
    brcs .Lbackground_span_final
    or r21,r22
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r23,3
    out _SFR_IO_ADDR(SPDR),r23
    .rept 4
        lpm r0,Z+
        st X+,r0
    .endr
    out _SFR_IO_ADDR(SPDR),r20
    .rept 4
        lpm r0,Z+
        st X+,r0
    .endr
    rjmp .Lbackground_span_address
.Lbackground_span_final:
    .rept 8
        lpm r0,Z+
        st X+,r0
    .endr
    ret
.size JnbFetchBackgroundSpan,.-JnbFetchBackgroundSpan

/* Boot only, before music starts. The caller releases its FAT/PCM scratch.
 * Copy the 15 immutable adjacent-column pairs to packed bank-zero blocks. */
.section .text.JnbBuildEdgeCache,"ax",@progbits
.global JnbBuildEdgeCache
.type JnbBuildEdgeCache,@function
JnbBuildEdgeCache:
 .irp reg,r12,r13,r14,r15,r16,r17,r28
    push \reg
 .endr
    movw r12,r24
    ldi r24,lo8(JNB_EDGE_CACHE_BASE)
    ldi r25,hi8(JNB_EDGE_CACHE_BASE)
    movw r14,r24
    clr r16
    clr r17
    ldi r28,JNB_EDGE_CACHE_PAIRS
.Ledge_cache_pair:
    movw r24,r16
    clr r22
    ldi r20,128
    movw r18,r12
    call JnbRestoreEdgeRows
    movw r24,r16
    subi r24,lo8(-(128*88))
    sbci r25,hi8(-(128*88))
    clr r22
    ldi r20,128
    movw r18,r12
    subi r18,lo8(-384)
    sbci r19,hi8(-384)
    call JnbRestoreEdgeRows
    clr r24
    movw r22,r14
    movw r20,r12
    ldi r18,lo8(JNB_EDGE_CACHE_PAIR_BYTES)
    ldi r19,hi8(JNB_EDGE_CACHE_PAIR_BYTES)
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    sbci r17,hi8(-2)
    ldi r24,hi8(JNB_EDGE_CACHE_PAIR_BYTES)
    add r15,r24
    dec r28
    breq .Ledge_cache_done
    rjmp .Ledge_cache_pair
.Ledge_cache_done:
 .irp reg,r28,r17,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbBuildEdgeCache,.-JnbBuildEdgeCache

/* Patch packed SRAM edge pairs for an entire sprite strip. dest=24,
 * aligned pointers p0=22/p1=20, rows/flags=18 (rows 1..8, bits4/5 select
 * p0/p1). Pointers must fit the renderer's 12-bit pointer>>3 format.
 * Advance pointers by eight bytes per row, preserving the unselected edge.
 * Leaf, zero stack, call-clobbered registers only; r1 stays zero. */
.section .text.M18PatchEdgeStrip,"ax",@progbits
.global M18PatchEdgeStrip
.type M18PatchEdgeStrip,@function
M18PatchEdgeStrip:
    movw r26,r24
    .rept 3
        lsr r23
        ror r22
    .endr
    lsl r20
    rol r21
    mov r19,r18
    andi r19,15
    sbrs r18,4
    rjmp .Lpatch_second
    sbrs r18,5
    rjmp .Lpatch_first
    rjmp .Lpatch_both
.macro PATCH_EDGE_LOOP name,first,second
\name:
 .if \first
    st X,r22
 .endif
    adiw r26,1
 .if \first && \second
    mov r24,r23
    or r24,r20
 .else
    ld r24,X
  .if \first
    andi r24,240
    or r24,r23
  .else
    andi r24,15
    or r24,r20
  .endif
 .endif
    st X+,r24
 .if \second
    st X,r21
 .endif
    adiw r26,1
 .if \first
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
 .endif
 .if \second
    subi r20,lo8(-16)
    sbci r21,hi8(-16)
 .endif
    dec r19
    brne \name
    ret
.endm
PATCH_EDGE_LOOP .Lpatch_first,1,0
PATCH_EDGE_LOOP .Lpatch_second,0,1
PATCH_EDGE_LOOP .Lpatch_both,1,1
.size M18PatchEdgeStrip,.-M18PatchEdgeStrip
