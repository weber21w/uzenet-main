/* frame r25:r24. Four ordered ROM message rows, transparent empty glyphs.
 * Seven saved registers, no local array or permanent scratch.
 */
#include "joust_asm_offsets.h"
.section .text.JoustView_MessageGlyphs,"ax",@progbits
.global JoustView_MessageGlyphs
.type JoustView_MessageGlyphs,@function
JoustView_MessageGlyphs:
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r28,r24
    clr r16
.Lmsg_line:
    ldi r30,lo8(ram+JO_MessageLine0Timer)
    ldi r31,hi8(ram+JO_MessageLine0Timer)
    add r30,r16
    adc r31,r1
    ld r18,Z
    cpi r18,255
    brne .Lmsg_active
    ldi r30,lo8(ram+JO_MessageLine0Enable)
    ldi r31,hi8(ram+JO_MessageLine0Enable)
    add r30,r16
    adc r31,r1
    ld r18,Z
    sbrc r18,7
    rjmp .Lmsg_next_line
.Lmsg_active:
    ldi r30,lo8(.Lmsg_rows)
    ldi r31,hi8(.Lmsg_rows)
    add r30,r16
    adc r31,r1
    lpm r13,Z
    ldi r30,lo8(ram+JO_MessageIds)
    ldi r31,hi8(ram+JO_MessageIds)
    add r30,r16
    adc r31,r1
    ld r18,Z
    tst r18
    brne 1f
    rjmp .Lmsg_next_line
1:  dec r18
    ldi r19,16
    mul r18,r19
    movw r14,r0
    clr r1
    ldi r18,lo8(JoustMessageText)
    add r14,r18
    ldi r18,hi8(JoustMessageText)
    adc r15,r18
    clr r17
.Lmsg_char:
    movw r30,r14
    add r30,r17
    adc r31,r1
    lpm r18,Z
    tst r16
    brne .Lmsg_have_char
    lds r19,ram+JO_MessageIds
    cpi r19,1
    brne .Lmsg_have_char
    cpi r17,11
    brne 2f
    lds r18,ram+JO_MessageIds+4
2:  cpi r17,12
    brne .Lmsg_have_char
    lds r18,ram+JO_MessageIds+5
.Lmsg_have_char:
    tst r18
    breq .Lmsg_next_char
    cpi r18,64
    brsh .Lmsg_next_char
    cpi r18,0x17
    brlo .Lmsg_tile
    cpi r18,0x2e
    brsh .Lmsg_tile
    subi r18,0x17
    ldi r30,lo8(.Lmsg_alphabet)
    ldi r31,hi8(.Lmsg_alphabet)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    subi r18,-0x17
.Lmsg_tile:
    subi r18,-0xa0
    ld r30,Y
    ldd r31,Y+1
    mov r19,r30
    or r19,r31
    breq .Lmsg_next_char
    mov r22,r17
    subi r22,-2
    mov r20,r13
    ldd r24,Y+4
    ldd r25,Y+5
    icall
.Lmsg_next_char:
    inc r17
    cpi r17,16
    brne .Lmsg_char
.Lmsg_next_line:
    inc r16
    cpi r16,4
    breq .Lmsg_done
    rjmp .Lmsg_line
.Lmsg_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    ret
.size JoustView_MessageGlyphs,.-JoustView_MessageGlyphs
.section .progmem.joust_view_messages,"a",@progbits
.Lmsg_rows:
    .byte 4,7,9,16
.Lmsg_alphabet:
    .byte 0,1,2,3,4,6,7,8,9,11,12,13,15,17,18,19,20,21,22,23,24,25,10
