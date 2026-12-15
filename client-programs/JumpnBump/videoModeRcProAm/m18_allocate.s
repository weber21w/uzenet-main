#ifndef M18_RAM_TILES
#define M18_RAM_TILES 36
#endif
/* Allocate sorted unique touched columns and publish a sparse row stream.
 * columns=24, count=22 (0..31), row-map=20, output index=18.
 * Return next output index. Caller bounds the stream to 255 bytes and columns
 * to 0..30. Preserve untouched map entries and sticky overflow on success.
 * Loading guard owns the compositor state; raster/audio timing is unchanged.
 */
.section .text.M18AllocateSpriteColumns,"ax",@progbits
.global M18AllocateSpriteColumns
.type M18AllocateSpriteColumns,@function
M18AllocateSpriteColumns:
    push r28
    push r29
    movw r30,r24
    ldi r28,lo8(rcproam_vm_row_stream)
    ldi r29,hi8(rcproam_vm_row_stream)
    add r28,r18
    adc r29,r1
    lds r18,rcproam_vm_ram_tile_used
    clr r19                 /* previous column + 1; zero for first entry */
    ldi r23,255
    tst r22
    breq .Lallocate_end
.Lallocate_col:
    ld r25,Z+
    movw r26,r20
    add r26,r25
    adc r27,r1
    cpi r18,M18_RAM_TILES
    brsh .Lallocate_overflow
    st X,r18
    mov r24,r25
    sub r24,r19
    st Y+,r24
    st Y+,r18
    inc r18
    mov r19,r25
    inc r19
    rjmp .Lallocate_next
.Lallocate_overflow:
    st X,r23
    ldi r24,1
    sts m18_sprite_overflow,r24
.Lallocate_next:
    dec r22
    brne .Lallocate_col
.Lallocate_end:
    st Y+,r23
    st Y+,r1
    sts rcproam_vm_ram_tile_used,r18
    mov r24,r28
    subi r24,lo8(rcproam_vm_row_stream)
    pop r29
    pop r28
    ret
.size M18AllocateSpriteColumns,.-M18AllocateSpriteColumns
