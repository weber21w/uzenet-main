/* Packed, transparent 4x8 sprite rows. Inputs follow avr-gcc ABI (row=r24).
 * The row list is already clipped to the original eight-sprite line limit.
 * Span bounds stay in registers; each packed byte is blended directly. */
#include <avr/io.h>
.section .text.WolfDrawSprites,"ax",@progbits
.global WolfDrawSprites
.type WolfDrawSprites,@function
.macro BLEND value,clip=1
    .if \clip
    cp r18,r14
    brlo .Lblend_end\@
    cp r15,r18
    brlo .Lblend_end\@
    .endif
    tst \value
    breq .Lblend_end\@
    mov r30,\value
    ldi r31,hi8(wolf_keep_mask)
    lpm r25,Z
    movw r26,r12
    add r26,r18
    adc r27,r1
    ld r0,X
    and r0,r25
    or r0,\value
    st X,r0
.Lblend_end\@:
.endm
WolfDrawSprites:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    lds r14,span_left
    lds r15,span_right
    ldi r26,lo8(work)
    ldi r27,hi8(work)
    sub r26,r14
    sbc r27,r1
    movw r12,r26
    lds r17,row_count
    tst r17
    brne .Ldraw_next
    jmp .Ldraw_done
.Ldraw_next:
    dec r17
    ldi r30,lo8(row_sprites)
    ldi r31,hi8(row_sprites)
    add r30,r17
    adc r31,r1
    ld r18,Z
    ldi r24,4
    mul r18,r24
    ldi r28,lo8(sprites)
    ldi r29,hi8(sprites)
    add r28,r0
    adc r29,r1
    clr r1
    ld r18,Y+
    ld r19,Y+
    ld r20,Y
    ldd r21,Y+1
    /* A dirty span often intersects only one of the row's sprites. Reject
     * the others before fetching their pixels from the atlas. */
    mov r24,r18
    lsr r24
    cp r15,r24
    brsh 1f
    rjmp .Ldraw_loop
1:
    subi r24,254
    cp r24,r14
    brsh 2f
    rjmp .Ldraw_loop
2:
    mov r22,r20
    andi r22,127
    ldi r23,16
    mul r22,r23
    movw r30,r0
    clr r1
    sbrc r20,7
    subi r31,248
    sbrc r21,0
    subi r31,240
    mov r24,r16
    sub r24,r19
    lsl r24
    add r30,r24
    adc r31,r1
    mov r24,r17
    call WolfReadAtlas
    mov r20,r24
    mov r21,r25
    bst r18,0
    lsr r18
    brts .Ldraw_odd
    /* Coverage spans include every selected sprite's complete footprint.
     * Only sprites clipped by the viewport's right edge need byte bounds. */
    cpi r18,63
    brlo 3f
    rjmp .Ldraw_even_clip
3:
    BLEND r20,0
    inc r18
    BLEND r21,0
    rjmp .Ldraw_loop
.Ldraw_odd:
    cpi r18,62
    brlo 4f
    rjmp .Ldraw_odd_clip
4:
    mov r24,r20
    swap r24
    andi r24,15
    BLEND r24,0
    inc r18
    mov r24,r20
    swap r24
    andi r24,240
    mov r19,r21
    swap r19
    andi r19,15
    or r24,r19
    BLEND r24,0
    inc r18
    mov r24,r21
    swap r24
    andi r24,240
    BLEND r24,0
    rjmp .Ldraw_loop
.Ldraw_even_clip:
    BLEND r20
    inc r18
    BLEND r21
    rjmp .Ldraw_loop
.Ldraw_odd_clip:
    mov r24,r20
    swap r24
    andi r24,15
    BLEND r24
    inc r18
    mov r24,r20
    swap r24
    andi r24,240
    mov r19,r21
    swap r19
    andi r19,15
    or r24,r19
    BLEND r24
    inc r18
    mov r24,r21
    swap r24
    andi r24,240
    BLEND r24
.Ldraw_loop:
    tst r17
    breq .Ldraw_done
    rjmp .Ldraw_next
.Ldraw_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size WolfDrawSprites,.-WolfDrawSprites
