/* map_y24:25, map_x22:23, first_col20, columns18, row_map16:17,
 * first_py14, rows12. Caller supplies 1..31 columns within its 31-cell map,
 * nonzero rows and a valid tile-row range. Return 1 if fetched, 0 for the
 * existing C fallback. Save only r16 while repurposing it as the span ABI's
 * column argument; all other callee-saved arguments are read-only. */
.section .text.M18TryBackgroundSpan,"ax",@progbits
.global M18TryBackgroundSpan
.type M18TryBackgroundSpan,@function
M18TryBackgroundSpan:
    lds r30,rcproam_vm+4
    cpi r30,44
    brne .Lsetup_no
    lds r30,rcproam_vm+5
    tst r30
    brne .Lsetup_no
    movw r30,r16
    add r30,r20
    adc r31,r1
    ld r21,Z+
    cpi r21,255
    breq .Lsetup_no
    /* Match the original AVR C's 16-bit wrapping X term. */
    add r22,r20
    adc r23,r1
    lsl r22
    rol r23
    mov r20,r18
    mov r19,r21
    dec r20
    breq .Lsetup_yes
.Lsetup_check:
    inc r19
    ld r0,Z+
    cp r0,r19
    brne .Lsetup_no
    dec r20
    brne .Lsetup_check
    rjmp .Lsetup_yes
.Lsetup_no:
    clr r24
    ret
.Lsetup_yes:
    push r16
    mov r16,r18
    /* map_y * 704, retaining all 24 address bits. */
    ldi r19,192
    mul r24,r19
    movw r26,r0
    clr r30
    mul r25,r19
    add r27,r0
    adc r30,r1
    ldi r19,2
    mul r24,r19
    add r27,r0
    adc r30,r1
    mul r25,r19
    add r30,r0
    clr r1
    /* first_py * 88, then the 16-bit X term and low 24 bits of base. */
    ldi r19,88
    mul r14,r19
    add r26,r0
    adc r27,r1
    clr r1
    adc r30,r1
    add r26,r22
    adc r27,r23
    adc r30,r1
    lds r24,rcproam_vm
    add r26,r24
    lds r24,rcproam_vm+1
    adc r27,r24
    lds r24,rcproam_vm+2
    adc r30,r24
    /* Destination = tiles + ri*64 + first_py*8, modulo pointer width. */
    ldi r24,64
    mul r21,r24
    movw r18,r0
    ldi r24,8
    mul r14,r24
    add r18,r0
    adc r19,r1
    clr r1
    subi r18,lo8(-(rcproam_vm_ram_tiles))
    sbci r19,hi8(-(rcproam_vm_ram_tiles))
    movw r24,r26
    mov r22,r30
    mov r20,r12
    call JnbFetchBackgroundSpan
    pop r16
    ldi r24,1
    ret
.size M18TryBackgroundSpan,.-M18TryBackgroundSpan

/* Same seven-argument ABI and return value. The caller has already checked
 * width 44, a nonempty allocated span and consecutive RAM indices. Keep the
 * full address/destination arithmetic, but do not repeat those checks. */
.global M18FetchBackgroundSpanKnown
.type M18FetchBackgroundSpanKnown,@function
M18FetchBackgroundSpanKnown:
    movw r30,r16
    add r30,r20
    adc r31,r1
    ld r21,Z
    add r22,r20
    adc r23,r1
    lsl r22
    rol r23
    rjmp .Lsetup_yes
.size M18FetchBackgroundSpanKnown,.-M18FetchBackgroundSpanKnown
