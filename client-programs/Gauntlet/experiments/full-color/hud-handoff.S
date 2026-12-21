/* Eight HUD lines, priming world descriptors only after their overlapping
 * bitmap bytes have been displayed. No extra scanline or static SRAM.
 * Entry: r10 -> first map row, r12=0x0521, r14=0x0501,
 * r22/r23=base flash/RAM pages, r25=fine Y. Exit: world line contract.
 * Always starts world in bank 0x0521. The complete second row is prefetched;
 * pointers rewind to fineY*4 so normal streaming can safely overwrite it.
 * Each inline line is 1820 cycles. Falls through to caller-supplied world
 * lines, avoiding an inter-line CALL/RET gap. Frame caller saves registers.
 */
.macro fc_handoff_line row, count=0, work=0
.global fc_handoff_row\row
fc_handoff_row\row:
    .rept 4
    nop
    .endr
    call fc_hsync_pulse
    movw r28,r14
    clr r2
    ldi r24,11
1:  dec r24
    brne 1b
    nop
    call fc_hud_pixels
    movw r14,r28
    .if \count
    movw r30,r10
    movw r26,r12
    .rept \count
    ld r18,Z+
    st X+,r18
    .endr
    .if \row == 4
    st X,r2
    adiw r26,33
    .endif
    .if \row == 7
    st X,r2
    /* Rewind both next-row pointers by 31-fineY*4. */
    mov r24,r25
    lsl r24
    lsl r24
    ldi r18,31
    sub r18,r24
    sub r30,r18
    sbc r31,r2
    sub r26,r18
    sbc r27,r2
    ldi r18,0x21
    mov r14,r18
    ldi r18,5
    mov r15,r18
    add r23,r25
    mov r18,r25
    lsl r18
    add r22,r18
    .endif
    movw r10,r30
    movw r12,r26
    .endif
#if defined(FC_RUNTIME_ENTRY)
    .if \row == 7
    lds r24,fc_xfine
    andi r24,7
    lsl r24
    ldi r30,lo8(fc_line_entries)
    ldi r31,hi8(fc_line_entries)
    add r30,r24
    adc r31,r2
    lpm r20,Z+
    lpm r21,Z
    .set fc_handoff_extra,14
    .else
    .set fc_handoff_extra,0
    .endif
#else
    .set fc_handoff_extra,0
#endif
    ldi r24,(71-\work-fc_handoff_extra)/3
2:  dec r24
    brne 2b
    .rept (71-\work-fc_handoff_extra)%3
    nop
    .endr
.endm
.global fc_hud_handoff,fc_hud_handoff_end
fc_hud_handoff:
    fc_handoff_line 0
    fc_handoff_line 1
    fc_handoff_line 2,12,52
    fc_handoff_line 3,12,52
    fc_handoff_line 4,7,36
    fc_handoff_line 5,14,60
    fc_handoff_line 6,14,60
    fc_handoff_line 7,3,35
fc_hud_handoff_end:
