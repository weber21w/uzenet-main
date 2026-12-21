/* C ABI: dst r25:r24 (RAM), src r23:r22 (flash), mask r21:r20 (flash).
 * Eight mask bytes, MSB first. Pixel-unrolled foreground restoration:
 * zero rows do no pixel reads; full rows copy without per-pixel tests.
 * Only Y is callee-saved. r1 remains zero; interrupts remain enabled.
 */
#ifdef MB_RESIDENT_PROTOTYPE
.section .mbslot.helpers,"ax",@progbits
#else
.section .text.MaskTileRows,"ax",@progbits
#endif
.global MaskTileRows
.type MaskTileRows, @function

.macro MB_FOREGROUND_ROW
    movw r30,r20
    lpm r18,Z+
    movw r20,r30
    movw r30,r22
    tst r18
    breq .Lfg_empty\@
    cpi r18,255
    breq .Lfg_full\@
    /* Flash source advances once per pixel. STD uses fixed destination
     * offsets, eliminating eight pointer increments and the shifting loop. */
    .set mb_fg_x,0
    .rept 8
        lpm r0,Z+
        sbrc r18,(7-mb_fg_x)
        std Y+mb_fg_x,r0
        .set mb_fg_x,mb_fg_x+1
    .endr
    rjmp .Lfg_end\@
.Lfg_full\@:
    .set mb_fg_x,0
    .rept 8
        lpm r0,Z+
        std Y+mb_fg_x,r0
        .set mb_fg_x,mb_fg_x+1
    .endr
    rjmp .Lfg_end\@
.Lfg_empty\@:
    adiw r30,8
.Lfg_end\@:
    movw r22,r30
    adiw r28,8
.endm

MaskTileRows:
    push r28
    push r29
    movw r28,r24
#ifdef MB_RESIDENT_MIDI
    ldi r19,8
.Lforeground_rows:
    MB_FOREGROUND_ROW
    dec r19
    brne .Lforeground_rows
#else
    .rept 8
        MB_FOREGROUND_ROW
    .endr
#endif
    pop r29
    pop r28
    ret
.size MaskTileRows, .-MaskTileRows
.text
