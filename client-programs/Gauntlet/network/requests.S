#include <avr/io.h>
#include "compat.h"
#if GAUNTLET_UZENET && !GAUNTLET_C_REFERENCE
#define PHASE s240_workspace+1117
#define OPERATION s240_workspace+1535
#define OFFSET s240_workspace+1629
.section .text.StateAddress,"ax",@progbits
.global StateAddress
.type StateAddress,@function
StateAddress:
    sbiw r24,16
    movw r22,r24
    clr r25
    clr r24
    ldi r30,lo8(4128)
    ldi r31,hi8(4128)
    cpi r23,30
    brlo 1f
    ldi r30,lo8(4160)
    ldi r31,hi8(4160)
    cpi r22,lo8(11904)
    ldi r18,hi8(11904)
    cpc r23,r18
    brlo 1f
2:  inc r24
    ldi r30,lo8(68800)
    ldi r31,hi8(68800)
    cpi r22,lo8(30336)
    ldi r18,hi8(30336)
    cpc r23,r18
    brlo 1f
3:  ldi r30,lo8(89664)
    ldi r31,hi8(89664)
    cpi r22,lo8(30592)
    ldi r18,hi8(30592)
    cpc r23,r18
    brlo 1f
    ldi r30,lo8(98816)
    ldi r31,hi8(98816)
1:  add r22,r30
    adc r23,r31
    adc r24,r1
    ret
.size StateAddress,.-StateAddress
.section .text.SendOperation,"ax",@progbits
.global SendOperation
.type SendOperation,@function
SendOperation:
    push r16
    push r28
    push r29
    mov r16,r24
    ldi r28,lo8(serial)
    ldi r29,hi8(serial)
    clr r20
    cpi r24,28
    breq .Lrequest_format
    cpi r24,1
    breq .Lrequest_start
    cpi r24,3
    breq .Lrequest_input
    cpi r24,26
    breq .Lrequest_join
    cpi r24,30
    breq .Lrequest_name
    cpi r24,22
    brne .Lrequest_send_jump
    ldi r24,254
    std Y+3,r24
    ldi r20,1
    rjmp .Lrequest_send
.Lrequest_format:
    ldi r24,1
    ldi r25,32
    rjmp .Lrequest_two
.Lrequest_name:
    call NetNameTarget
    ldi r25,13
    rjmp .Lrequest_two
.Lrequest_start:
    ldi r30,lo8(.Lrequest_template)
    ldi r31,hi8(.Lrequest_template)
    movw r26,r28
    adiw r26,3
    ldi r20,21
    mov r18,r20
1:  lpm r24,Z+
    st X+,r24
    dec r18
    brne 1b
    rjmp .Lrequest_send
.Lrequest_input:
    lds r24,input_latched
    dec r24
    lsl r24
    ldi r30,lo8(local_input)
    ldi r31,hi8(local_input)
    add r30,r24
    adc r31,r1
    ld r24,Z+
    ld r25,Z
.Lrequest_two:
    std Y+3,r24
    std Y+4,r25
    ldi r20,2
.Lrequest_send_jump:
    rjmp .Lrequest_send
.Lrequest_join:
    lds r24,PHASE
    cpi r24,4
    breq .Lrequest_send
    lds r24,OFFSET
    lds r25,OFFSET+1
    std Y+3,r24
    std Y+4,r25
    lds r24,PHASE
    cpi r24,10
    brne .Lrequest_mark
    ldi r20,2
    lds r24,view_player
    tst r24
    brne .Lrequest_send
    call JoinWrite
    ldi r20,18
    rjmp .Lrequest_send
.Lrequest_mark:
    cpi r24,9
    ldi r24,255
    brne 1f
    dec r24
1:  std Y+3,r24
    ldi r24,255
    std Y+4,r24
    lds r24,local_input+4
    lds r25,local_input+5
    std Y+5,r24
    std Y+6,r25
    ldi r20,4
.Lrequest_send:
    ldd r24,Y+39
    ldd r25,Y+40
    or r24,r25
    brne .Lrequest_done
    std Y+2,r16
    movw r24,r28
    movw r22,r28
    call um_request
    tst r24
    breq .Lrequest_done
    sts OPERATION,r16
    call Now
    std Y+32,r24
    std Y+33,r25
.Lrequest_done:
    pop r29
    pop r28
    pop r16
    ret
.Lrequest_template:
    .ascii "GAUNTLET"
    .long GAUNTLET_NET_COMPAT
    .byte 0,0,0,0,1,4,0x52,2,0
.balign 2
.size SendOperation,.-SendOperation

.section .text.NetNameTarget,"ax",@progbits
.global NetNameTarget
.type NetNameTarget,@function
/* Pick peer seat (0..3) for UM_DISPLAY_NAME: prefer newly admitted peer,
 * else lowest active peer other than view_player. */
NetNameTarget:
    lds r24,view_player
    call GameBit
    com r24
    lds r18,s240_workspace+1791
    mov r19,r18
    swap r19
    andi r19,15
    and r19,r24
    brne 1f
    mov r19,r18
    andi r19,15
    and r19,r24
    brne 1f
    clr r24
    ret
1:  clr r24
2:  lsr r19
    brcs 3f
    inc r24
    rjmp 2b
3:  ret
.size NetNameTarget,.-NetNameTarget
#endif
