/* Before-visible setup for vertical fine scrolling; not a C ABI function.
 * Input: r10:r11 -> first 31-byte descriptor row, r14:r15 -> active buffer
 * (0x0521 or 0x0561), r25 = fine Y (0..7), r22/r23 = base flash/RAM pages.
 * Copies the current row and fineY*4 bytes of the next row, clears both guard
 * bytes, and leaves the pointers/pages ready for fc_timed_line. The remaining
 * bytes of the next row are filled during the first partial tile's scanlines.
 * Caller supplies at least two descriptor rows. No visible timing contract.
 * Clobbers r18, r24, X/Y/Z and flags; advances r10/r12 and r22/r23.
 * FC_PRIME_FIXED_ZERO removes the fine-Y path for pause-only callers;
 * that variant requires r25=0 and leaves the base row pages unchanged.
 */
.global fc_prime_rows
fc_prime_rows:
    movw r30,r10
    movw r26,r14
    ldi r24,31
1:  ld r18,Z+
    st X+,r18
    dec r24
    brne 1b
    clr r18
    st X,r18
    movw r26,r14
    ldi r18,64
    eor r26,r18
    movw r28,r26
    adiw r28,31
    clr r18
    st Y,r18
#ifndef FC_PRIME_FIXED_ZERO
    mov r24,r25
    lsl r24
    lsl r24
    breq 3f
2:  ld r18,Z+
    st X+,r18
    dec r24
    brne 2b
#endif
3:  movw r10,r30
    movw r12,r26
#ifndef FC_PRIME_FIXED_ZERO
    add r23,r25
    mov r18,r25
    lsl r18
    add r22,r18
#endif
    ret
