/* Inclusive, signed-Y-clipped vertical spans in the 128 x 64 page buffer.
 * AVR-GCC ABI: x=r24, y1=r22, y2=r20, pattern=r18.
 * Only call-clobbered registers are used. Interrupts stay enabled. */
#include <avr/io.h>
.section .text.Screen_DrawVLine,"ax",@progbits
.global Screen_DrawVLine
.type Screen_DrawVLine,@function
Screen_DrawVLine:
    sbrc r24,7
    ret
    cp r20,r22
    brge .Lordered
    ret
.Lordered:
    sbrc r20,7
    ret
    cpi r22,64
    brlt .Lvisible
    ret
.Lvisible:
    sbrc r22,7
    clr r22
    cpi r20,64
    brlo .Lclipped
    ldi r20,63
.Lclipped:
    mov r25,r22
    lsr r25
    lsr r25
    lsr r25
    mov r23,r20
    lsr r23
    lsr r23
    lsr r23
    sub r23,r25
    /* page * 128 + x, without a multiply. CLR preserves the carry. */
    mov r27,r25
    lsr r27
    clr r26
    ror r26
    or r26,r24
    ldi r30,lo8(sBuffer)
    ldi r31,hi8(sBuffer)
    add r26,r30
    adc r27,r31
    andi r22,7
    ldi r30,lo8(Screen_bitMaskLut)
    ldi r31,hi8(Screen_bitMaskLut)
    add r30,r22
    adc r31,r1
    lpm r19,Z
    neg r19
    andi r20,7
    ldi r30,lo8(Screen_bitMaskLut)
    ldi r31,hi8(Screen_bitMaskLut)
    add r30,r20
    adc r31,r1
    lpm r21,Z
    lsl r21
    dec r21
    tst r23
    brne .Lmultiple
    and r19,r21
    rjmp .Llast
.Lmultiple:
    ld r0,X
    mov r25,r18
    eor r25,r0
    and r25,r19
    eor r0,r25
    st X,r0
    subi r26,lo8(-128)
    sbci r27,hi8(-128)
    dec r23
    breq .Lbottom
.Lmiddle:
    st X,r18
    subi r26,lo8(-128)
    sbci r27,hi8(-128)
    dec r23
    brne .Lmiddle
.Lbottom:
    mov r19,r21
.Llast:
    ld r0,X
    mov r25,r18
    eor r25,r0
    and r25,r19
    eor r0,r25
    st X,r0
.Lreturn:
    ret
.size Screen_DrawVLine,.-Screen_DrawVLine
