/* Foreground motion dispatcher. The four NextCommand fighters formerly
 * nested its large C frame below SequenceCommand's large C frame. This
 * dispatch releases all five saved bytes before tail-entering that logic.
 * Lower/final-roster command logic stays in its C oracle pending conversion.
 * No GPIO, SPI, interrupt mask, or mutable scratch outside its caller frame.
 */
#include <avr/io.h>
.section .text.SequenceCommand,"ax",@progbits
.global SequenceCommand
.type SequenceCommand,@function
/* i=r24, input=r23:r22, edges=r21:r20; result=r24. */
SequenceCommand:
    tst r24
    breq .Ldispatch_player
    lds r18,game_opponent
    cpi r18,3
    brsh .Ldispatch_identity
    inc r18
    cpi r18,3
    brne .Ldispatch_identity
    clr r18
    rjmp .Ldispatch_identity
.Ldispatch_player:
    lds r18,game_player
.Ldispatch_identity:
    subi r18,9
    cpi r18,4
    brlo .Ldispatch_next
    jmp SequenceCommandFallback
.Ldispatch_next:
    push r14
    push r15
    push r16
    push r28
    push r29
    movw r14,r20
    mov r16,r24
    movw r28,r22
    ldi r26,lo8(game)
    ldi r27,hi8(game)
    ldi r30,lo8(game+10)
    ldi r31,hi8(game+10)
    tst r16
    breq 1f
    movw r24,r26
    movw r26,r30
    movw r30,r24
1:  ld r18,X+
    ld r19,X
    ld r20,Z+
    ld r21,Z
    clr r22
    /* face = signed x[i] > x[i^1]; ties retain the zero direction. */
    cp r20,r18
    cpc r21,r19
    brge 1f
    ldi r22,1
1:  movw r24,r28
    call DirectionBits
    mov r18,r24
    mov r24,r16
    movw r22,r28
    movw r20,r14
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    jmp NextCommand
.size SequenceCommand,.-SequenceCommand
