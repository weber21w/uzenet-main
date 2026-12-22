/* Prepartitioned opacity: two OR masks per dy, top and bottom. ABI leaf.
 * Equivalent to visiting all eight source rows, with only two flash reads. */
.section .text.JoustPartitionCoverage,"ax",@progbits
.global JoustPartitionCoverage
.type JoustPartitionCoverage,@function
JoustPartitionCoverage:
    /* Preserve full x in r22; only its low three bits select alignment.
     * Any nonzero flip selects the left-shifted masks. */
    mov r30,r22
    andi r30,7
    tst r18
    breq .Lpartition_mask_index
    subi r30,-8
.Lpartition_mask_index:
    ldi r31,0
    subi r30,lo8(-(JoustLeftMasks))
    sbci r31,hi8(-(JoustLeftMasks))
    lpm r19,Z
    mov r21,r19
    com r21
    movw r30,r24
    lsl r20
    add r30,r20
    adc r31,r1
    lpm r18,Z+
    lpm r20,Z
    clr r24
    mov r25,r18
    and r25,r19
    breq 4f
    ori r24,4
4:  and r18,r21
    breq 5f
    ori r24,8
5:  mov r25,r20
    and r25,r19
    breq 6f
    ori r24,16
6:  and r20,r21
    breq 7f
    ori r24,32
7:  ret
.size JoustPartitionCoverage,.-JoustPartitionCoverage

/* Shared with the normal-cell blitter. A fixed 16-byte flash table replaces
 * two variable-count shift loops; no RAM copy and no alignment padding. */
.section .progmem.data.JoustLeftMasks,"a",@progbits
.global JoustLeftMasks
.type JoustLeftMasks,@object
JoustLeftMasks:
    .byte 255,127,63,31,15,7,3,1
    .byte 255,254,252,248,240,224,192,128
.size JoustLeftMasks,.-JoustLeftMasks
