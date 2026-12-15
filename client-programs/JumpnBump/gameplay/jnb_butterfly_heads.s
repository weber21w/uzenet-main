/* Refresh the sparse stream heads after late optional cell insertion.
 * Keep the precomputed SPI address, fine phase, tile row and edge patches.
 * The caller has excluded the two special left edge cells. */
.section .text.JnbRefreshHotHeads,"ax",@progbits
.global JnbRefreshHotHeads
.type JnbRefreshHotHeads,@function
JnbRefreshHotHeads:
 .irp reg,r2,r14,r16,r17
    push \reg
 .endr
    lds r17,m18_raster_run_count
    clr r2
    ldi r26,lo8(rcproam_vm_hot_rows)
    ldi r27,hi8(rcproam_vm_hot_rows)
.Lbf_head:
    movw r30,r26
    ldd r18,Z+8
    mov r16,r18
    lsr r16
    lsr r16
    andi r16,7
    swap r18
    lsr r18
    andi r18,7
    mov r14,r18
    mov r22,r2
    ldi r30,lo8(rcproam_vm_row_stream)
    ldi r31,hi8(rcproam_vm_row_stream)
    add r30,r2
    adc r31,r1
1:  ld r18,Z+
    adiw r30,1
    cpi r18,255
    brne 1b
    subi r30,lo8(rcproam_vm_row_stream)
    mov r2,r30
    call M18BuildHotHeader
    dec r17
    brne .Lbf_head
 .irp reg,r17,r16,r14,r2
    pop \reg
 .endr
    ret
.size JnbRefreshHotHeads,.-JnbRefreshHotHeads
