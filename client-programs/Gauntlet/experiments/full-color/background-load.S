/* Same inputs as tile uploader; r15 is canonical pattern ID from allocator.
 * Page-aligned FC_BACKGROUND_ALIAS holds an earlier equal-background index.
 * HUD scratch 0x581 holds the first clean slot for each background group.
 * Reuse that slot when present; otherwise upload and register the new slot.
 * Z is caller-scratch: the allocator commits its dictionary entry before
 * this call and does not reuse that pointer. Preserve C-ABI Y only.
 */
.section .text.FullColorBackgroundLoad,"ax",@progbits
.global FullColorBackgroundLoad
.type FullColorBackgroundLoad,@function
FullColorBackgroundLoad:
    mov r30,r15
#if !FC_WORLD_MAP
    subi r30,FC_FLASH_COUNT
#endif
    ldi r31,hi8(FC_BACKGROUND_ALIAS)
    lpm r18,Z
    ldi r30,lo8(0x581)
    ldi r31,hi8(0x581)
    add r30,r18
    /* At most 64 background groups: this addition stays in page five. */
    ld r18,Z
    cpi r18,255
    breq 2f
    rjmp FullColorCacheCopy
2:  st Z,r20
    jmp FullColorTileLoad
.size FullColorBackgroundLoad,.-FullColorBackgroundLoad
/* Source slot r18, destination r20 (both 0..63). C ABI except inputs.
 * Copy a clean prepared background before any overlay is applied. */
.section .text.FullColorCacheCopy,"ax",@progbits
.global FullColorCacheCopy
.type FullColorCacheCopy,@function
FullColorCacheCopy:
    push r28
    push r29
    ldi r19,4
    mul r18,r19
    mov r28,r0
    ldi r29,6
    mul r20,r19
    mov r30,r0
    ldi r31,6
    clr r1
    ldi r24,8
1:  .irp offset,0,1,2,3
    ldd r18,Y+\offset
    std Z+\offset,r18
    .endr
    inc r29
    inc r31
    dec r24
    brne 1b
    pop r29
    pop r28
    ret
.size FullColorCacheCopy,.-FullColorCacheCopy
