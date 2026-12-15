/* map_y24:25, map_x22:23, sorted columns20:21, count18 (0..31),
 * row-map16:17, first_py14, rows12. Columns are unique and within 0..30.
 * Group adjacent allocated columns and restore in the original draw order.
 * Try the existing assembly span setup directly; retain the C entry for its
 * fallback. Save seven register bytes plus two transient call arguments;
 * no SRAM, SPI changes or interrupt masking. */
.section .text.M18RestoreSpriteColumns,"ax",@progbits
.global M18RestoreSpriteColumns
.type M18RestoreSpriteColumns,@function
M18RestoreSpriteColumns:
    /* If the complete list satisfies the assembly setup's contract, tail
     * call it with no walker frame and no intermediate C restore frame. */
    tst r18
    brne .Lrestore_probe
    ret
.Lrestore_probe:
    lds r19,rcproam_vm+4
    cpi r19,44
    brne .Lrestore_general
    lds r19,rcproam_vm+5
    tst r19
    brne .Lrestore_general
    movw r30,r20
    movw r26,r16
    ld r19,Z+
    add r26,r19
    adc r27,r1
    mov r0,r18
    push r18
    push r20
    push r21
    ld r21,X+
    cpi r21,255
    breq .Lrestore_probe_failed
    dec r0
    breq .Lrestore_single
.Lrestore_probe_next:
    inc r19
    inc r21
    ld r20,Z+
    cp r20,r19
    brne .Lrestore_probe_failed
    ld r18,X+
    cpi r18,255
    breq .Lrestore_probe_failed
    cp r18,r21
    brne .Lrestore_probe_failed
    dec r0
    breq .Lrestore_single
    rjmp .Lrestore_probe_next
.Lrestore_single:
    pop r21
    pop r20
    pop r18
    movw r30,r20
    ld r20,Z
    jmp M18FetchBackgroundSpanKnown
.Lrestore_probe_failed:
    pop r21
    pop r20
    pop r18
.Lrestore_general:
 .irp reg,r2,r3,r4,r5,r6,r28,r29
    push \reg
 .endr
    movw r2,r24
    movw r4,r22
    movw r28,r20
    mov r6,r18
.Lrestore_group:
    tst r6
    breq .Lrestore_done
    ld r20,Y+
    movw r26,r16
    add r26,r20
    adc r27,r1
    ld r24,X+
    cpi r24,255
    breq .Lrestore_missing
    ldi r18,1
    mov r21,r20
    inc r21
    movw r30,r28
.Lrestore_adjacent:
    cp r18,r6
    brsh .Lrestore_call
    ld r24,Z+
    cp r24,r21
    brne .Lrestore_call
    ld r24,X+
    cpi r24,255
    breq .Lrestore_call
    inc r18
    inc r21
    rjmp .Lrestore_adjacent
.Lrestore_call:
    mov r24,r18
    dec r24
    add r28,r24
    adc r29,r1
    sub r6,r18
    movw r24,r2
    movw r22,r4
    push r18
    push r20
    call M18TryBackgroundSpan
    tst r24
    pop r20
    pop r18
    brne .Lrestore_group
    movw r24,r2
    movw r22,r4
    call m18_init_background_run
    rjmp .Lrestore_group
.Lrestore_missing:
    dec r6
    rjmp .Lrestore_group
.Lrestore_done:
 .irp reg,r29,r28,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
.size M18RestoreSpriteColumns,.-M18RestoreSpriteColumns
