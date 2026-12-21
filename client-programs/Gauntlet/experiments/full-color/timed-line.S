/* Experimental combined scanline, not installed in the game kernel.
 * Requires fc_hsync_pulse = existing kernel's HSYNC/mixer entry, and a
 * compile-selected FC_LINE_ENTRY from the compact scanout bundle.
 *
 * r10:r11 = next descriptor row source; r12:r13 = inactive buffer write ptr.
 * r14:r15 = active buffer's FIRST descriptor at 0x0521 or 0x0561.
 * r22/r23 = flash/RAM tile-row page; r25 = row within tile, 0..7.
 * First descriptor is followed by 30 lookahead bytes and one guard byte.
 * Copy four bytes per line, three on row 7: 31 bytes over eight lines.
 * Advances tile row automatically and swaps buffers after row 7. The source
 * continues into the next contiguous 31-byte descriptor row.
 *
 * Uses r0, r2..r19, r24, X/Y/Z and flags; requires frame-level register
 * preservation. r10/r12 advance; r14, r22, r23, r25 advance at row boundaries.
 * 1816 cycles entry through RET, or 1820 with a four-cycle CALL.
 * Default includes 60 padding cycles for remaining line bookkeeping.
 * The frame variant uses 57, reserving three cycles for its outer line loop.
 * FC_LAST_MAP optionally redirects the descriptor source after the 24-row
 * map, at a balanced ten-cycle cost taken from this padding.
 */
#ifndef FC_LINE_ENTRY
#define FC_LINE_ENTRY fc0_line_begin
#endif
#ifndef FC_TIMED_ENTRY
#define FC_TIMED_ENTRY fc_timed_line
#endif
#ifndef FC_TAIL_PADDING
#define FC_TAIL_PADDING 60
#endif
.global FC_TIMED_ENTRY
FC_TIMED_ENTRY:
    call fc_hsync_pulse
    movw r30,r10
    movw r26,r12
    cpi r25,7
    breq 1f
    .rept 4
    ld r18,Z+
    st X+,r18
    .endr
    rjmp 2f
1:
    .rept 3
    ld r18,Z+
    st X+,r18
    .endr
    .rept 5
    nop
    .endr
2:
    movw r10,r30
    movw r12,r26
    movw r28,r14
    ld r18,Y+
    lsl r18
    lsl r18
    mov r19,r22
    brcs 3f
    mov r19,r23
3:
#ifdef FC_RUNTIME_ENTRY
    movw r30,r20
#else
    movw r30,r18
#endif
    ldi r27,4
    clr r17
    clr r2
#ifdef FC_RUNTIME_ENTRY
    /* ICALL saves one cycle; the target restores tile Z in that cycle. */
    icall
#else
    call FC_LINE_ENTRY
#endif
    inc r25
    cpi r25,8
    breq 5f
    inc r23
    inc r22
    inc r22
    nop
    nop
    rjmp 6f
5:
    clr r25
    subi r22,14
    subi r23,7
    movw r12,r14
    ldi r24,64
    eor r14,r24
6:
#ifdef FC_LAST_MAP
    /* Stop at the end of the 744-byte map; row 25 is in separate SRAM. */
    movw r30,r10
    cpi r30,lo8(0x100+24*31)
    ldi r24,hi8(0x100+24*31)
    cpc r31,r24
    brne 7f
    ldi r30,lo8(FC_LAST_MAP)
    ldi r31,hi8(FC_LAST_MAP)
    movw r10,r30
    rjmp 8f
7:  nop
    nop
    nop
    nop
8:
#define FC_MAP_COST 10
#else
#define FC_MAP_COST 0
#endif
    ldi r24,(FC_TAIL_PADDING-FC_MAP_COST)/3
4:  dec r24
    brne 4b
    .rept (FC_TAIL_PADDING-FC_MAP_COST)%3
    nop
    .endr
    ret
#undef FC_MAP_COST
