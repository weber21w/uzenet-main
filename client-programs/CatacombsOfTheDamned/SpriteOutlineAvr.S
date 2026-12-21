/* AVR-GCC ABI. No interrupt masking or SPI access; r1 remains zero.
 * Columns contain eight fill bytes followed by eight centre-clear bytes.
 * Keep the C implementation in SpriteOutline.inc as the portable reference. */
#include <avr/io.h>

.section .text.SpriteOutline_PrepareRunsAvr,"ax",@progbits
.global SpriteOutline_PrepareRunsAvr
.type SpriteOutline_PrepareRunsAvr,@function
SpriteOutline_PrepareRunsAvr:
    /* ends/runs r24, initial top r22. Expand 17 ends to 51 bytes backward.
     * Run bytes: first page in bits 4..6, last page in bits 0..2; top mask;
     * bottom mask. Bit 7 marks an empty run; its mask bytes are not read. */
    push r28
    push r29
    movw r26,r24
    movw r28,r24
    adiw r26,16
    adiw r28,48
    ldi r18,17
.Lprepare:
    ld r19,X
    sbiw r26,1
    mov r20,r22
    cpi r18,1
    breq .Lbegin
    ld r20,X
.Lbegin:
    cp r20,r19
    brsh .Lemptyrun
    mov r21,r20
    andi r21,7
    ldi r30,lo8(scaleDrawWriteMasks)
    ldi r31,hi8(scaleDrawWriteMasks)
    add r30,r21
    adc r31,r1
    lpm r21,Z
    neg r21
    std Y+1,r21
    dec r19
    mov r21,r19
    andi r21,7
    ldi r30,lo8(scaleDrawWriteMasks)
    ldi r31,hi8(scaleDrawWriteMasks)
    add r30,r21
    adc r31,r1
    lpm r21,Z
    lsl r21
    dec r21
    std Y+2,r21
    andi r20,0x38
    lsl r20
    lsr r19
    lsr r19
    lsr r19
    or r20,r19
    rjmp .LstoreRun
.Lemptyrun:
    ldi r20,0x80
.LstoreRun:
    st Y,r20
    dec r18
    breq .Lprepared
    sbiw r28,3
    rjmp .Lprepare
.Lprepared:
    pop r29
    pop r28
    ret
.size SpriteOutline_PrepareRunsAvr,.-SpriteOutline_PrepareRunsAvr

.section .text.SpriteOutline_ExpandAvr,"ax",@progbits
.global SpriteOutline_ExpandAvr
.type SpriteOutline_ExpandAvr,@function
SpriteOutline_ExpandAvr:
    /* column r24, opaque r22, white r20, packed runs r18. */
    push r16
    push r17
    push r28
    push r29
    movw r26,r24
    movw r28,r18
    movw r30,r26
    ldi r18,16
1:  st Z+,r1
    dec r18
    brne 1b
    // Transparent source columns remain zero after the clear above.
    mov r18,r22
    or r18,r23
    brne .Lnonempty
    rjmp .Ldone
.Lnonempty:
    ldi r25,17
.Lrow:
    ld r18,Y+
    sbrc r18,7
    rjmp .Lskiprun
    sbrs r22,0
    rjmp .Lskiprun
    ld r16,Y+
    ld r17,Y+
    mov r19,r18
    andi r19,7
    swap r18
    andi r18,7
    movw r30,r26
    add r30,r18
    adc r31,r1
.Lspan:
    cp r18,r19
    brlo .Lfull
    and r16,r17
.Lfull:
    ld r0,Z
    or r0,r16
    st Z,r0
    sbrs r20,0
    rjmp .Lnotwhite
    ldd r0,Z+8
    or r0,r16
    std Z+8,r0
.Lnotwhite:
    cp r18,r19
    breq .Lnext
    adiw r30,1
    inc r18
    ldi r16,255
    rjmp .Lspan
.Lnext:
    /* Rotate, rather than shift: run 16 deliberately samples bit zero again. */
    bst r22,0
    lsr r23
    ror r22
    bld r23,7
    bst r20,0
    lsr r21
    ror r20
    bld r21,7
    dec r25
    breq .Lmasks
    rjmp .Lrow
.Lskiprun:
    adiw r28,2
    rjmp .Lnext
.Lmasks:
    movw r30,r26
    clr r18
    clr r19
    ldi r24,8
    // No white bits were emitted when the source has no white bits.
    or r20,r21
    breq .Lblackmask
.Lmask:
    ld r20,Z
    ldd r21,Z+8
    lsl r18
    mov r22,r20
    rol r22
    lsl r19
    mov r25,r21
    rol r25
    std Z+8,r25
    lsl r19
    mov r23,r25
    rol r23
    or r22,r21
    or r22,r23
    st Z+,r22
    mov r18,r20
    mov r19,r21
    dec r24
    brne .Lmask
    rjmp .Ldone
.Lblackmask:
    ld r20,Z
    lsl r18
    mov r22,r20
    rol r22
    st Z+,r22
    mov r18,r20
    dec r24
    brne .Lblackmask
.Ldone:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size SpriteOutline_ExpandAvr,.-SpriteOutline_ExpandAvr

.section .text.SpriteOutline_BlendAvr,"ax",@progbits
.global SpriteOutline_BlendAvr
.type SpriteOutline_BlendAvr,@function
SpriteOutline_BlendAvr:
    /* dst r24, left r22, middle r20, right r18, first r16, count r14.
     * Copy count/first into call-clobbered registers; only Y needs saving.
     * Caller clips the page range to 0..8; destination stride is 128 bytes. */
    push r28
    push r29
    movw r26,r24
    movw r28,r20
    mov r20,r14
    mov r24,r16
    add r28,r24
    adc r29,r1
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
    add r22,r24
    adc r23,r1
    subi r18,lo8(-8)
    sbci r19,hi8(-8)
    add r18,r24
    adc r19,r1
    tst r20
    breq .Lblenddone
.Lblend:
    movw r30,r22
    ld r21,Z+
    movw r22,r30
    ldd r25,Y+8
    ld r24,Y+
    or r21,r24
    movw r30,r18
    ld r24,Z+
    movw r18,r30
    or r21,r24
    com r21
    ld r0,X
    and r0,r21
    or r0,r25
    st X,r0
    subi r26,lo8(-128)
    sbci r27,hi8(-128)
    dec r20
    brne .Lblend
.Lblenddone:
    pop r29
    pop r28
    ret
.size SpriteOutline_BlendAvr,.-SpriteOutline_BlendAvr
