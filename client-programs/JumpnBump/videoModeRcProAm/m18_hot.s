/* Exact-row/audio descriptor: run24, stream22, map_y20:21, map_x18:19,
 * fine_x16, tile_y14, screen_y12, rows10. All eight args are AVR ABI args.
 * Valid complete stream head (up to four bytes); eleven-byte records.
 * Read-only callee-saved arguments; no saved registers, stack or SPI.
 * The edge helper is a tail call and preserves the same ABI contract. */
.section .text.M18BuildHotRun,"ax",@progbits
.global M18BuildHotRun
.type M18BuildHotRun,@function
M18BuildHotRun:
    ldi r25,11
    mul r24,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(rcproam_vm_hot_rows))
    sbci r27,hi8(-(rcproam_vm_hot_rows))
    .rept 3
        lsl r20
        rol r21
    .endr
    add r20,r14
    adc r21,r1
    lds r24,rcproam_vm+4
    lds r25,rcproam_vm+5
    mul r20,r24
    movw r30,r0
    mul r21,r24
    add r31,r0
    mul r20,r25
    add r31,r0
    clr r1
    add r30,r18
    adc r31,r19
    adiw r30,1
    tst r16
    breq .Lhot_address
    adiw r30,1
.Lhot_address:
    lsl r30
    rol r31
    lds r18,rcproam_vm
    lds r19,rcproam_vm+1
    add r30,r18
    adc r31,r19
    lds r18,rcproam_vm+2
    adc r18,r1
    movw r24,r30
    movw r30,r26
    std Z+5,r24
    std Z+6,r25
    std Z+7,r18
    rcall M18BuildHotHeader
    tst r20
    breq .Lhot_done
    lds r24,m18_edge_patch_first
    cp r12,r24
    brsh .Lhot_end
    sts m18_edge_patch_first,r12
.Lhot_end:
    mov r24,r12
    add r24,r10
    lds r25,m18_edge_patch_end
    cp r25,r24
    brsh .Lhot_patch
    sts m18_edge_patch_end,r24
.Lhot_patch:
    mov r18,r10
    sbrc r20,0
    ori r18,16
    sbrc r20,1
    ori r18,32
    mov r19,r21
    mov r24,r22
    ldi r25,64
    mul r24,r25
    movw r20,r0
    mul r19,r25
    movw r22,r0
    clr r1
    mov r24,r14
    lsl r24
    lsl r24
    lsl r24
    add r22,r24
    adc r23,r1
    add r20,r24
    adc r21,r1
    subi r22,lo8(-(rcproam_vm_ram_tiles))
    sbci r23,hi8(-(rcproam_vm_ram_tiles))
    subi r20,lo8(-(rcproam_vm_ram_tiles))
    sbci r21,hi8(-(rcproam_vm_ram_tiles))
    ldi r24,3
    mul r12,r24
    movw r24,r0
    clr r1
    subi r24,lo8(-(m18_exact_edge_ptrs))
    sbci r25,hi8(-(m18_exact_edge_ptrs))
    jmp M18PatchEdgeStrip
.Lhot_done:
    ret
.size M18BuildHotRun,.-M18BuildHotRun

/* Rebuild stream heads after optional cells are inserted. Address/edge data stay unchanged. */
.section .text.M18BuildHotHeader,"ax",@progbits
.global M18BuildHotHeader
.hidden M18BuildHotHeader
.type M18BuildHotHeader,@function
M18BuildHotHeader:
    ldi r30,lo8(rcproam_vm_row_stream)
    ldi r31,hi8(rcproam_vm_row_stream)
    add r30,r22
    adc r31,r1
    ld r18,Z+
    ld r19,Z+
    mov r21,r19             /* original tile-zero index */
    clr r20                /* tile0/tile1 flags */
    tst r18
    brne .Lhot_fine
    ori r20,1
.Lhot_fine:
    tst r16
    breq .Lhot_stream
    sbrs r20,0
    rjmp .Lhot_gap
    ld r18,Z+
    ld r19,Z+
    rjmp .Lhot_second
.Lhot_gap:
    dec r18
.Lhot_second:
    tst r18
    brne .Lhot_stream
    ori r20,2
.Lhot_stream:
    mov r22,r19             /* tile-one/current index */
    st X+,r18
    ldi r25,64
    mul r19,r25
    st X+,r0
    st X+,r1
    clr r1
    st X+,r30
    st X+,r31
    adiw r26,3             /* address already written */
    mov r24,r16
    lsl r24
    lsl r24
    or r24,r20
    mov r25,r14
    .rept 5
        lsl r25
    .endr
    or r24,r25
    st X+,r24
    st X+,r1
    st X+,r1
    ret
.size M18BuildHotHeader,.-M18BuildHotHeader
