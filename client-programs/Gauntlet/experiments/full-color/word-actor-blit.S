/* Copy one resident 16x16 floor composite (four 24-byte quadrants at 0x540)
 * into the circular SPI viewport. C ABI: world tile x r24,y r22,
 * context r21:r20. Caller
 * preflights residency, clean floor, visibility, and foreground occupancy.
 * No tile slots or alpha decoding, including either viewport seam.
 */
#include "word-layout.h"
.section .text.FullColorWordActorBlit,"ax",@progbits
.global FullColorWordActorBlit
.type FullColorWordActorBlit,@function
FullColorWordActorBlit:
    .irp n,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r16,r24
    andi r16,31
    clr r12
    movw r30,r20
    ldd r18,Z+12
    sbrs r18,5
    rjmp .Lword_actor_column_ready
    inc r12
    ld r18,Z
    .rept 3
    lsr r18
    .endr
    cp r16,r18
    brsh .Lword_actor_column_ready
    subi r16,-32
.Lword_actor_column_ready:
    cpi r22,25
    brlo 1f
    subi r22,25
    cpi r22,25
    brlo 1f
    subi r22,25
1:  mov r13,r22
    lsl r13
    lsl r13
    lsl r13
    ldi r18,lo8(1512)
    mul r22,r18
    movw r14,r0
    ldi r18,hi8(1512)
    mul r22,r18
    add r15,r0
    ldi r18,3
    mul r16,r18
    add r14,r0
    adc r15,r1
    clr r1
    ldi r18,hi8(FC_WORD_VIEW_BASE)
    add r15,r18
    ldi r28,0x40
    ldi r29,5
    ldi r17,16
.Lword_actor_row:
    ldi r30,0
    ldi r31,5
    .irp offset,0,1,2,24,25,26
    ldd r18,Y+\offset
    st Z+,r18
    .endr
    movw r22,r14
    clr r20
    ldi r21,5
    ldi r18,6
    tst r12
    breq .Lword_actor_two_copies
    rcall .Lword_actor_write
    rjmp .Lword_actor_next
.Lword_actor_two_copies:
    cpi r16,31
    breq .Lword_actor_x31
    rcall .Lword_actor_write
    subi r22,lo8(-96)
    sbci r23,hi8(-96)
    ldi r18,6
    cpi r16,30
    brne 2f
    ldi r18,3
2:  rcall .Lword_actor_write
    rjmp .Lword_actor_next
.Lword_actor_x31:
    ldi r18,3
    rcall .Lword_actor_write
    subi r22,lo8(93)
    sbci r23,hi8(93)
    ldi r20,3
    ldi r18,3
    rcall .Lword_actor_write
    subi r22,lo8(-96)
    sbci r23,hi8(-96)
    ldi r18,3
    rcall .Lword_actor_write
.Lword_actor_next:
    dec r17
    breq .Lword_actor_done
    adiw r28,3
    cpi r17,8
    brne 3f
    adiw r28,24
3:  ldi r24,189
    add r14,r24
    adc r15,r1
    inc r13
    ldi r24,200
    cp r13,r24
    brne .Lword_actor_row
    clr r13
    ldi r24,lo8(37800)
    sub r14,r24
    ldi r24,hi8(37800)
    sbc r15,r24
    rjmp .Lword_actor_row
.Lword_actor_done:
    .irp n,29,28,17,16,15,14,13,12
    pop r\n
    .endr
    ret
.Lword_actor_write:
    clr r19
    clr r24
    jmp SpiRamWriteFrom
.size FullColorWordActorBlit,.-FullColorWordActorBlit
