/* Native FC22 with byte state04/05/06 and caller input0B/0C/07/08/09/0A.
   AVR ABI: state r24:r25,input r22:r23,result r24. No callee-saved registers,
   SPI, persistent workspace or r1 use. */
.section .text.MmNativeRngNext
.global MmNativeRngNext
.type MmNativeRngNext,@function
MmNativeRngNext:
    movw r30,r24
    movw r26,r22
    ld r18,Z
    andi r18,0x48
    subi r18,lo8(-0x38)
    lsl r18
    lsl r18
    ldd r19,Z+2
    rol r19
    std Z+2,r19
    ldd r19,Z+1
    rol r19
    std Z+1,r19
    ld r18,Z
    rol r18
    inc r18
.rept 6
    ld r19,X+
    adc r18,r19
.endr
    ldi r19,13
    adc r18,r19
    st Z,r18
    mov r24,r18
    ret
.size MmNativeRngNext,.-MmNativeRngNext

/* Pure SNES/port bits -> original NES0B/0C; ignore clock/control bits. */
.section .text.RngPad
.global RngPad
.type RngPad,@function
RngPad:
    clr r18
    bst r24,7
    bld r18,0
    bst r24,6
    bld r18,1
    bst r24,5
    bld r18,2
    bst r24,4
    bld r18,3
    bst r24,3
    bld r18,4
    bst r24,2
    bld r18,5
    bst r24,0
    bld r18,6
    bst r25,0
    bld r18,7
    mov r24,r18
    ret
.size RngPad,.-RngPad
