/* Merge a four-pixel alpha key with an existing DAC lookup word.
 * C ABI: alpha key r25:r24, LUT page r22, code r20. Return room-index key
 * r25:r24. Canonical room tables guarantee every background DAC is mapped.
 * Source zero preserves the background; source index one may be opaque black.
 * No C register saves, SRAM writes, SPI or variable-count shifts.
 */
.section .text.FullColorWordMerge,"ax",@progbits
.global FullColorWordMerge
.type FullColorWordMerge,@function
FullColorWordMerge:
    mov r18,r24
    mov r19,r25
    mov r26,r20
    mov r27,r22
    ldi r31,hi8(fc_word_alpha_index)
.macro word_merge_pixel source,high,result,shift,pixel
    mov r30,\source
    .if \high
    swap r30
    .endif
    andi r30,15
    breq .Lword_transparent\pixel
    ori r30,lo8(fc_word_alpha_index)
    lpm r30,Z
.Lword_merged\pixel:
    .if \shift
    swap r30
    mov \result,r30
    .else
    or \result,r30
    .endif
    inc r26
.endm
    word_merge_pixel r19,1,r25,1,0
    word_merge_pixel r19,0,r25,0,1
    word_merge_pixel r18,1,r24,1,2
    word_merge_pixel r18,0,r24,0,3
    ret
    /* Opaque pixels fall through with the alpha table high byte ready.
     * A transparent pixel temporarily selects the DAC inverse, then restores
     * that high byte before rejoining its nibble pack and pointer advance. */
    .irp pixel,0,1,2,3
.Lword_transparent\pixel:
    ld r30,X
    ldi r31,0
    subi r30,lo8(-(fc_word_dac_index))
    sbci r31,hi8(-(fc_word_dac_index))
    lpm r30,Z
    ldi r31,hi8(fc_word_alpha_index)
    rjmp .Lword_merged\pixel
    .endr
.size FullColorWordMerge,.-FullColorWordMerge
