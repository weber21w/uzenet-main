#include <avr/io.h>
.section .text.RcpCheckBuilderAbi,"ax",@progbits
.global RcpCheckBuilderAbi
.type RcpCheckBuilderAbi,@function
RcpCheckBuilderAbi:
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\reg
    .endr
    movw r30,r24
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    ldi r18,(0x60+\reg)
    mov r\reg,r18
    .endr
    icall
    tst r1
    brne .Labi_bad
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    mov r18,r\reg
    cpi r18,(0x60+\reg)
    brne .Labi_bad
    .endr
    ldi r24,1
    rjmp .Labi_restore
.Labi_bad:
    clr r24
    clr r1
.Labi_restore:
    .irp reg,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    ret
.size RcpCheckBuilderAbi,.-RcpCheckBuilderAbi

/* Previous production tile-copy loop, retained only for cycle comparison. */
.section .text.RcpReferenceCopyTile64,"ax",@progbits
.global RcpReferenceCopyTile64
.type RcpReferenceCopyTile64,@function
RcpReferenceCopyTile64:
    movw r26,r24
    movw r30,r22
    ldi r18,16
.Lreference_copy:
    .rept 4
    lpm r0,Z+
    st X+,r0
    .endr
    dec r18
    brne .Lreference_copy
    ret
.size RcpReferenceCopyTile64,.-RcpReferenceCopyTile64

/* Original byte-at-a-time flash-LZ decoder, retained only for comparison. */
.section .text.RcpReferenceExpandCar3,"ax",@progbits
.global RcpReferenceExpandCar3
.type RcpReferenceExpandCar3,@function
RcpReferenceExpandCar3:
    movw r26,r24
    movw r30,r22
    ldi r24,128
.Lexpand_reference_token:
    lpm r18,Z+
    sbrc r18,7
    rjmp .Lexpand_reference_match
    st X+,r18
    dec r24
    brne .Lexpand_reference_token
    ret
.Lexpand_reference_match:
    andi r18,127
    inc r18
    lpm r19,Z+
    sub r24,r19
    movw r22,r30
    movw r30,r26
    sub r30,r18
    sbc r31,r1
.Lexpand_reference_copy:
    ld r18,Z+
    st X+,r18
    dec r19
    brne .Lexpand_reference_copy
    movw r30,r22
    tst r24
    brne .Lexpand_reference_token
    ret
.size RcpReferenceExpandCar3,.-RcpReferenceExpandCar3
