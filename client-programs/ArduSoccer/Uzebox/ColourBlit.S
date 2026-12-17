/* Horizontal bit-mask compositor for the two 1bpp colour planes.
 * The C wrapper clips bounds before calling. Adjacent shifted source bytes
 * share one carry, so overlapping destination bytes are written only once.
 */
#include <avr/io.h>
#include <defines.h>

.global ColourBlitRows0
.section .text.ColourBlitRows0
ColourBlitRows0:
    push r2
    push r3
    push r16
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourBlitRows0_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
ColourBlitRows0_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourBlitRows0_mask_done
    and r23,r14
ColourBlitRows0_mask_done:
    tst r16
    breq ColourBlitRows0_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourBlitRows0_paint
ColourBlitRows0_aligned:
    mov r22,r23
ColourBlitRows0_paint:
    tst r22
    breq ColourBlitRows0_zero
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    rjmp ColourBlitRows0_advance
ColourBlitRows0_zero:
    adiw XL,1
    adiw YL,1
ColourBlitRows0_advance:
    dec r19
    brne ColourBlitRows0_byte
    tst r12
    breq ColourBlitRows0_next
    mov r22,r21
    tst r22
    breq ColourBlitRows0_next
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
ColourBlitRows0_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    brne ColourBlitRows0_row
    clr r1
    pop r29
    pop r28
    pop r16
    pop r3
    pop r2
    ret

.size ColourBlitRows0,.-ColourBlitRows0

.global ColourBlitRows1
.section .text.ColourBlitRows1
ColourBlitRows1:
    push r2
    push r3
    push r16
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourBlitRows1_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
ColourBlitRows1_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourBlitRows1_mask_done
    and r23,r14
ColourBlitRows1_mask_done:
    tst r16
    breq ColourBlitRows1_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourBlitRows1_paint
ColourBlitRows1_aligned:
    mov r22,r23
ColourBlitRows1_paint:
    tst r22
    breq ColourBlitRows1_zero
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    rjmp ColourBlitRows1_advance
ColourBlitRows1_zero:
    adiw XL,1
    adiw YL,1
ColourBlitRows1_advance:
    dec r19
    brne ColourBlitRows1_byte
    tst r12
    breq ColourBlitRows1_next
    mov r22,r21
    tst r22
    breq ColourBlitRows1_next
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
ColourBlitRows1_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    brne ColourBlitRows1_row
    clr r1
    pop r29
    pop r28
    pop r16
    pop r3
    pop r2
    ret

.size ColourBlitRows1,.-ColourBlitRows1

.global ColourBlitRows2
.section .text.ColourBlitRows2
ColourBlitRows2:
    push r2
    push r3
    push r16
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourBlitRows2_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
ColourBlitRows2_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourBlitRows2_mask_done
    and r23,r14
ColourBlitRows2_mask_done:
    tst r16
    breq ColourBlitRows2_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourBlitRows2_paint
ColourBlitRows2_aligned:
    mov r22,r23
ColourBlitRows2_paint:
    tst r22
    breq ColourBlitRows2_zero
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
    rjmp ColourBlitRows2_advance
ColourBlitRows2_zero:
    adiw XL,1
    adiw YL,1
ColourBlitRows2_advance:
    dec r19
    brne ColourBlitRows2_byte
    tst r12
    breq ColourBlitRows2_next
    mov r22,r21
    tst r22
    breq ColourBlitRows2_next
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
ColourBlitRows2_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    brne ColourBlitRows2_row
    clr r1
    pop r29
    pop r28
    pop r16
    pop r3
    pop r2
    ret

.size ColourBlitRows2,.-ColourBlitRows2

.global ColourBlitRows3
.section .text.ColourBlitRows3
ColourBlitRows3:
    push r2
    push r3
    push r16
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourBlitRows3_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
ColourBlitRows3_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourBlitRows3_mask_done
    and r23,r14
ColourBlitRows3_mask_done:
    tst r16
    breq ColourBlitRows3_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourBlitRows3_paint
ColourBlitRows3_aligned:
    mov r22,r23
ColourBlitRows3_paint:
    tst r22
    breq ColourBlitRows3_zero
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
    rjmp ColourBlitRows3_advance
ColourBlitRows3_zero:
    adiw XL,1
    adiw YL,1
ColourBlitRows3_advance:
    dec r19
    brne ColourBlitRows3_byte
    tst r12
    breq ColourBlitRows3_next
    mov r22,r21
    tst r22
    breq ColourBlitRows3_next
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
ColourBlitRows3_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    brne ColourBlitRows3_row
    clr r1
    pop r29
    pop r28
    pop r16
    pop r3
    pop r2
    ret

.size ColourBlitRows3,.-ColourBlitRows3

.global ColourClearPlanes
.section .text.ColourClearPlanes
ColourClearPlanes:
    ldi ZL,lo8(sBuffer)
    ldi ZH,hi8(sBuffer)
    ldi r18,85
1:
    .rept 16
    st Z+,r24
    .endr
    dec r18
    brne 1b
    ldi r18,85
2:
    .rept 16
    st Z+,r22
    .endr
    dec r18
    brne 2b
    ret
.size ColourClearPlanes,.-ColourClearPlanes

.global ColourFillRows0
.section .text.ColourFillRows0
ColourFillRows0:
    push r2
    push r3
    push r28
    push r29
    movw r2,r24
ColourFillRows0_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    mov r23,r18
    cpi r20,1
    brne ColourFillRows0_first
    and r23,r16
ColourFillRows0_first:
    mov r25,r23
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    cpi r20,1
    breq ColourFillRows0_next
    mov r21,r20
    dec r21
    ldi r24,255
ColourFillRows0_middle:
    cpi r21,1
    breq ColourFillRows0_last
    st X+,r1
    st Y+,r1
    dec r21
    rjmp ColourFillRows0_middle
ColourFillRows0_last:
    mov r23,r16
    mov r25,r23
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
ColourFillRows0_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r22
    brne ColourFillRows0_row
    pop r29
    pop r28
    pop r3
    pop r2
    ret
.size ColourFillRows0,.-ColourFillRows0

.global ColourFillRows1
.section .text.ColourFillRows1
ColourFillRows1:
    push r2
    push r3
    push r28
    push r29
    movw r2,r24
ColourFillRows1_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    mov r23,r18
    cpi r20,1
    brne ColourFillRows1_first
    and r23,r16
ColourFillRows1_first:
    mov r25,r23
    com r25
    ld r24,X
    or r24,r23
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    cpi r20,1
    breq ColourFillRows1_next
    mov r21,r20
    dec r21
    ldi r24,255
ColourFillRows1_middle:
    cpi r21,1
    breq ColourFillRows1_last
    st X+,r24
    st Y+,r1
    dec r21
    rjmp ColourFillRows1_middle
ColourFillRows1_last:
    mov r23,r16
    mov r25,r23
    com r25
    ld r24,X
    or r24,r23
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
ColourFillRows1_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r22
    brne ColourFillRows1_row
    pop r29
    pop r28
    pop r3
    pop r2
    ret
.size ColourFillRows1,.-ColourFillRows1

.global ColourFillRows2
.section .text.ColourFillRows2
ColourFillRows2:
    push r2
    push r3
    push r28
    push r29
    movw r2,r24
ColourFillRows2_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    mov r23,r18
    cpi r20,1
    brne ColourFillRows2_first
    and r23,r16
ColourFillRows2_first:
    mov r25,r23
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r23
    st Y+,r24
    cpi r20,1
    breq ColourFillRows2_next
    mov r21,r20
    dec r21
    ldi r24,255
ColourFillRows2_middle:
    cpi r21,1
    breq ColourFillRows2_last
    st X+,r1
    st Y+,r24
    dec r21
    rjmp ColourFillRows2_middle
ColourFillRows2_last:
    mov r23,r16
    mov r25,r23
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r23
    st Y+,r24
ColourFillRows2_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r22
    brne ColourFillRows2_row
    pop r29
    pop r28
    pop r3
    pop r2
    ret
.size ColourFillRows2,.-ColourFillRows2

.global ColourFillRows3
.section .text.ColourFillRows3
ColourFillRows3:
    push r2
    push r3
    push r28
    push r29
    movw r2,r24
ColourFillRows3_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    mov r23,r18
    cpi r20,1
    brne ColourFillRows3_first
    and r23,r16
ColourFillRows3_first:
    ld r24,X
    or r24,r23
    st X+,r24
    ld r24,Y
    or r24,r23
    st Y+,r24
    cpi r20,1
    breq ColourFillRows3_next
    mov r21,r20
    dec r21
    ldi r24,255
ColourFillRows3_middle:
    cpi r21,1
    breq ColourFillRows3_last
    st X+,r24
    st Y+,r24
    dec r21
    rjmp ColourFillRows3_middle
ColourFillRows3_last:
    mov r23,r16
    ld r24,X
    or r24,r23
    st X+,r24
    ld r24,Y
    or r24,r23
    st Y+,r24
ColourFillRows3_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r22
    brne ColourFillRows3_row
    pop r29
    pop r28
    pop r3
    pop r2
    ret
.size ColourFillRows3,.-ColourFillRows3

.global ColourBlitSpriteRows
.section .text.ColourBlitSpriteRows
ColourBlitSpriteRows:
    push r2
    push r3
    push r4
    push r8
    push r9
    push r10
    push r11
    push r16
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
    mov r4,r10
ColourBlitSpriteRows_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    clr r8
    clr r9
    mov r19,r18
ColourBlitSpriteRows_byte:
    lpm r23,Z+
    lpm r24,Z+
    lpm r25,Z+
    tst r4
    breq ColourBlitSpriteRows_white
    sbrc r4,1
    rjmp ColourBlitSpriteRows_referee
    lpm r25,Z+
    adiw ZL,1
    rjmp ColourBlitSpriteRows_loaded
ColourBlitSpriteRows_referee:
    adiw ZL,1
    lpm r25,Z+
    clr r24
    rjmp ColourBlitSpriteRows_loaded
ColourBlitSpriteRows_white:
    adiw ZL,2
    clr r24
ColourBlitSpriteRows_loaded:
    cpi r19,1
    brne ColourBlitSpriteRows_masked
    and r23,r14
    and r24,r14
    and r25,r14
ColourBlitSpriteRows_masked:
    tst r16
    breq ColourBlitSpriteRows_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    mul r24,r16
    mov r10,r1
    or r10,r8
    mov r8,r0
    mul r25,r16
    mov r11,r1
    or r11,r9
    mov r9,r0
    clr r1
    rjmp ColourBlitSpriteRows_paint
ColourBlitSpriteRows_aligned:
    mov r22,r23
    mov r10,r24
    mov r11,r25
ColourBlitSpriteRows_paint:
    tst r22
    breq ColourBlitSpriteRows_zero
    com r22
    ld r24,X
    and r24,r22
    or r24,r10
    st X+,r24
    ld r24,Y
    and r24,r22
    or r24,r11
    st Y+,r24
    rjmp ColourBlitSpriteRows_advance
ColourBlitSpriteRows_zero:
    adiw XL,1
    adiw YL,1
ColourBlitSpriteRows_advance:
    dec r19
    breq ColourBlitSpriteRows_endbytes
    rjmp ColourBlitSpriteRows_byte
ColourBlitSpriteRows_endbytes:
    tst r12
    breq ColourBlitSpriteRows_next
    tst r21
    breq ColourBlitSpriteRows_next
    com r21
    ld r24,X
    and r24,r21
    or r24,r8
    st X,r24
    ld r24,Y
    and r24,r21
    or r24,r9
    st Y,r24
ColourBlitSpriteRows_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    breq ColourBlitSpriteRows_done
    rjmp ColourBlitSpriteRows_row
ColourBlitSpriteRows_done:
    clr r1
    pop r29
    pop r28
    pop r16
    pop r11
    pop r10
    pop r9
    pop r8
    pop r4
    pop r3
    pop r2
    ret
.size ColourBlitSpriteRows,.-ColourBlitSpriteRows

.global ColourClipRows0
.section .text.ColourClipRows0
ColourClipRows0:
    push r2
    push r3
    push r8
    push r10
    push r16
    push r17
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourClipRows0_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
    clr r17
ColourClipRows0_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourClipRows0_mask_done
    and r23,r14
ColourClipRows0_mask_done:
    tst r16
    breq ColourClipRows0_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourClipRows0_paint
ColourClipRows0_aligned:
    mov r22,r23
ColourClipRows0_paint:
    cp r17,r10
    brlo ColourClipRows0_skip
    cp r17,r8
    brsh ColourClipRows0_skip
    tst r22
    breq ColourClipRows0_zero
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    rjmp ColourClipRows0_advance
ColourClipRows0_zero:
    adiw XL,1
    adiw YL,1
ColourClipRows0_advance:
ColourClipRows0_skip:
    inc r17
    dec r19
    brne ColourClipRows0_byte
    tst r12
    breq ColourClipRows0_next
    cp r17,r10
    brlo ColourClipRows0_next
    cp r17,r8
    brsh ColourClipRows0_next
    mov r22,r21
    tst r22
    breq ColourClipRows0_next
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
ColourClipRows0_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    breq ColourClipRows0_done
    rjmp ColourClipRows0_row
ColourClipRows0_done:
    clr r1
    pop r29
    pop r28
    pop r17
    pop r16
    pop r10
    pop r8
    pop r3
    pop r2
    ret

.size ColourClipRows0,.-ColourClipRows0

.global ColourClipRows1
.section .text.ColourClipRows1
ColourClipRows1:
    push r2
    push r3
    push r8
    push r10
    push r16
    push r17
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourClipRows1_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
    clr r17
ColourClipRows1_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourClipRows1_mask_done
    and r23,r14
ColourClipRows1_mask_done:
    tst r16
    breq ColourClipRows1_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourClipRows1_paint
ColourClipRows1_aligned:
    mov r22,r23
ColourClipRows1_paint:
    cp r17,r10
    brlo ColourClipRows1_skip
    cp r17,r8
    brsh ColourClipRows1_skip
    tst r22
    breq ColourClipRows1_zero
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    rjmp ColourClipRows1_advance
ColourClipRows1_zero:
    adiw XL,1
    adiw YL,1
ColourClipRows1_advance:
ColourClipRows1_skip:
    inc r17
    dec r19
    brne ColourClipRows1_byte
    tst r12
    breq ColourClipRows1_next
    cp r17,r10
    brlo ColourClipRows1_next
    cp r17,r8
    brsh ColourClipRows1_next
    mov r22,r21
    tst r22
    breq ColourClipRows1_next
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
ColourClipRows1_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    breq ColourClipRows1_done
    rjmp ColourClipRows1_row
ColourClipRows1_done:
    clr r1
    pop r29
    pop r28
    pop r17
    pop r16
    pop r10
    pop r8
    pop r3
    pop r2
    ret

.size ColourClipRows1,.-ColourClipRows1

.global ColourClipRows2
.section .text.ColourClipRows2
ColourClipRows2:
    push r2
    push r3
    push r8
    push r10
    push r16
    push r17
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourClipRows2_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
    clr r17
ColourClipRows2_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourClipRows2_mask_done
    and r23,r14
ColourClipRows2_mask_done:
    tst r16
    breq ColourClipRows2_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourClipRows2_paint
ColourClipRows2_aligned:
    mov r22,r23
ColourClipRows2_paint:
    cp r17,r10
    brlo ColourClipRows2_skip
    cp r17,r8
    brsh ColourClipRows2_skip
    tst r22
    breq ColourClipRows2_zero
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
    rjmp ColourClipRows2_advance
ColourClipRows2_zero:
    adiw XL,1
    adiw YL,1
ColourClipRows2_advance:
ColourClipRows2_skip:
    inc r17
    dec r19
    brne ColourClipRows2_byte
    tst r12
    breq ColourClipRows2_next
    cp r17,r10
    brlo ColourClipRows2_next
    cp r17,r8
    brsh ColourClipRows2_next
    mov r22,r21
    tst r22
    breq ColourClipRows2_next
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
ColourClipRows2_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    breq ColourClipRows2_done
    rjmp ColourClipRows2_row
ColourClipRows2_done:
    clr r1
    pop r29
    pop r28
    pop r17
    pop r16
    pop r10
    pop r8
    pop r3
    pop r2
    ret

.size ColourClipRows2,.-ColourClipRows2

.global ColourClipRows3
.section .text.ColourClipRows3
ColourClipRows3:
    push r2
    push r3
    push r8
    push r10
    push r16
    push r17
    push r28
    push r29
    movw ZL,r24
    movw r2,r22
ColourClipRows3_row:
    movw XL,r2
    movw YL,r2
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
    clr r21
    mov r19,r18
    clr r17
ColourClipRows3_byte:
    lpm r23,Z+
    cpi r19,1
    brne ColourClipRows3_mask_done
    and r23,r14
ColourClipRows3_mask_done:
    tst r16
    breq ColourClipRows3_aligned
    mul r23,r16
    mov r22,r1
    or r22,r21
    mov r21,r0
    clr r1
    rjmp ColourClipRows3_paint
ColourClipRows3_aligned:
    mov r22,r23
ColourClipRows3_paint:
    cp r17,r10
    brlo ColourClipRows3_skip
    cp r17,r8
    brsh ColourClipRows3_skip
    tst r22
    breq ColourClipRows3_zero
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
    rjmp ColourClipRows3_advance
ColourClipRows3_zero:
    adiw XL,1
    adiw YL,1
ColourClipRows3_advance:
ColourClipRows3_skip:
    inc r17
    dec r19
    brne ColourClipRows3_byte
    tst r12
    breq ColourClipRows3_next
    cp r17,r10
    brlo ColourClipRows3_next
    cp r17,r8
    brsh ColourClipRows3_next
    mov r22,r21
    tst r22
    breq ColourClipRows3_next
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
ColourClipRows3_next:
    ldi r24,17
    add r2,r24
    adc r3,r1
    dec r20
    breq ColourClipRows3_done
    rjmp ColourClipRows3_row
ColourClipRows3_done:
    clr r1
    pop r29
    pop r28
    pop r17
    pop r16
    pop r10
    pop r8
    pop r3
    pop r2
    ret

.size ColourClipRows3,.-ColourClipRows3

.global ColourBlitColumn0
.section .text.ColourBlitColumn0
ColourBlitColumn0:
    push r28
    push r29
    movw ZL,r24
    movw XL,r22
    movw YL,r22
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
ColourBlitColumn0_row:
    lpm r23,Z+
    and r23,r14
    tst r16
    breq ColourBlitColumn0_aligned
    mul r23,r16
    mov r22,r1
    mov r21,r0
    clr r1
    rjmp ColourBlitColumn0_paint
ColourBlitColumn0_aligned:
    mov r22,r23
    clr r21
ColourBlitColumn0_paint:
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    tst r12
    breq ColourBlitColumn0_next
    mov r22,r21
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X,r24
    ld r24,Y
    and r24,r25
    st Y,r24
ColourBlitColumn0_next:
    adiw XL,16
    adiw YL,16
    dec r20
    brne ColourBlitColumn0_row
    pop r29
    pop r28
    ret
.size ColourBlitColumn0,.-ColourBlitColumn0

.global ColourBlitColumn1
.section .text.ColourBlitColumn1
ColourBlitColumn1:
    push r28
    push r29
    movw ZL,r24
    movw XL,r22
    movw YL,r22
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
ColourBlitColumn1_row:
    lpm r23,Z+
    and r23,r14
    tst r16
    breq ColourBlitColumn1_aligned
    mul r23,r16
    mov r22,r1
    mov r21,r0
    clr r1
    rjmp ColourBlitColumn1_paint
ColourBlitColumn1_aligned:
    mov r22,r23
    clr r21
ColourBlitColumn1_paint:
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    and r24,r25
    st Y+,r24
    tst r12
    breq ColourBlitColumn1_next
    mov r22,r21
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X,r24
    ld r24,Y
    and r24,r25
    st Y,r24
ColourBlitColumn1_next:
    adiw XL,16
    adiw YL,16
    dec r20
    brne ColourBlitColumn1_row
    pop r29
    pop r28
    ret
.size ColourBlitColumn1,.-ColourBlitColumn1

.global ColourBlitColumn2
.section .text.ColourBlitColumn2
ColourBlitColumn2:
    push r28
    push r29
    movw ZL,r24
    movw XL,r22
    movw YL,r22
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
ColourBlitColumn2_row:
    lpm r23,Z+
    and r23,r14
    tst r16
    breq ColourBlitColumn2_aligned
    mul r23,r16
    mov r22,r1
    mov r21,r0
    clr r1
    rjmp ColourBlitColumn2_paint
ColourBlitColumn2_aligned:
    mov r22,r23
    clr r21
ColourBlitColumn2_paint:
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
    tst r12
    breq ColourBlitColumn2_next
    mov r22,r21
    mov r25,r22
    com r25
    ld r24,X
    and r24,r25
    st X,r24
    ld r24,Y
    or r24,r22
    st Y,r24
ColourBlitColumn2_next:
    adiw XL,16
    adiw YL,16
    dec r20
    brne ColourBlitColumn2_row
    pop r29
    pop r28
    ret
.size ColourBlitColumn2,.-ColourBlitColumn2

.global ColourBlitColumn3
.section .text.ColourBlitColumn3
ColourBlitColumn3:
    push r28
    push r29
    movw ZL,r24
    movw XL,r22
    movw YL,r22
    subi YL,lo8(-1360)
    sbci YH,hi8(-1360)
ColourBlitColumn3_row:
    lpm r23,Z+
    and r23,r14
    tst r16
    breq ColourBlitColumn3_aligned
    mul r23,r16
    mov r22,r1
    mov r21,r0
    clr r1
    rjmp ColourBlitColumn3_paint
ColourBlitColumn3_aligned:
    mov r22,r23
    clr r21
ColourBlitColumn3_paint:
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X+,r24
    ld r24,Y
    or r24,r22
    st Y+,r24
    tst r12
    breq ColourBlitColumn3_next
    mov r22,r21
    mov r25,r22
    com r25
    ld r24,X
    or r24,r22
    st X,r24
    ld r24,Y
    or r24,r22
    st Y,r24
ColourBlitColumn3_next:
    adiw XL,16
    adiw YL,16
    dec r20
    brne ColourBlitColumn3_row
    pop r29
    pop r28
    ret
.size ColourBlitColumn3,.-ColourBlitColumn3
