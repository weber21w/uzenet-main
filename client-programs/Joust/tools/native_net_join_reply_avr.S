#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Caller gates upload/download/commit. true continues RX, false breaks it.
 * The lobby presenter stays frozen until commit. Carry may change live state:
 * reload cursor after the callback and before advancing the chunk cursor. */
.section .text.JoustNet_JoinReply,"ax",@progbits
.global JoustNet_JoinReply
.type JoustNet_JoinReply,@function
JoustNet_JoinReply:
    cpi r24,JN_UM_OK
    breq .Ljoin_reply_ok
    tst r24
    brne .Ljoin_reply_fail
    cpi r22,3
    brne .Ljoin_reply_fail
.Ljoin_reply_true:
    ldi r24,1
    ret
.Ljoin_reply_fail:
    call JoustNet_Fail
    clr r24
    ret
.Ljoin_reply_ok:
    lds r18,joust_network_phase
    cpi r18,JN_JOIN_COMMIT
    brne .Ljoin_reply_data
    /* Reset is the existing pure inline value: delay 2, queue empty. */
    sts net+JN_PREVIEW,r1
    ldi r18,128
    sts net+JN_PREVIEW+1,r18
    lds r18,net+JN_STATUS
    andi r18,15
    sts net+JN_STATUS,r18
    sts joust_buttons,r1
    sts joust_buttons+1,r1
    lds r18,ram+JO_MenuJoyDebounceTimer
    tst r18
    ldi r24,2
    breq 1f
    ldi r24,7
1:  sts joust_frontend_mode,r24
    ldi r24,JN_NEXT
    sts joust_network_phase,r24
    rjmp .Ljoin_reply_true
.Ljoin_reply_data:
    cpi r18,JN_DOWNLOAD
    breq .Ljoin_reply_download
    cpi r22,3
    brne .Ljoin_reply_fail
    rjmp .Ljoin_reply_advance
.Ljoin_reply_download:
    cpi r22,19
    brne .Ljoin_reply_fail
    movw r30,r20
    adiw r30,3
    clr r22
.Ljoin_reply_byte:
    lds r18,net+JN_CURSOR
    lds r19,net+JN_CURSOR+1
    add r18,r22
    adc r19,r1
    ldi r20,hi8(JO_RAM_BYTES)
    cpi r18,lo8(JO_RAM_BYTES)
    cpc r19,r20
    brsh .Ljoin_reply_tail
    movw r26,r18
    subi r26,lo8(-(ram))
    sbci r27,hi8(-(ram))
    ldi r20,lo8(ram+JO_RAM_BYTES)
    ldi r21,hi8(ram+JO_RAM_BYTES)
    /* No callback occurs in a contiguous RAM run. Keep its pointer live until
     * the boundary, then reload the cursor around the carry callback. */
.Ljoin_reply_ram:
    ld r24,Z+
    st X+,r24
    inc r22
    cpi r22,16
    breq .Ljoin_reply_copied
    cp r26,r20
    cpc r27,r21
    brlo .Ljoin_reply_ram
    rjmp .Ljoin_reply_byte
.Ljoin_reply_tail:
    ld r24,Z+
    breq .Ljoin_reply_carry
    ldi r20,hi8(JO_RAM_BYTES+3)
    cpi r18,lo8(JO_RAM_BYTES+3)
    cpc r19,r20
    brsh .Ljoin_reply_next
    subi r18,lo8(-(joust_network_frame-(JO_RAM_BYTES+1)))
    sbci r19,hi8(-(joust_network_frame-(JO_RAM_BYTES+1)))
    movw r26,r18
    st X,r24
    rjmp .Ljoin_reply_next
.Ljoin_reply_carry:
    push r22
    push r30
    push r31
    call Cpu_SetCarry
    pop r31
    pop r30
    pop r22
.Ljoin_reply_next:
    inc r22
    cpi r22,16
    brne .Ljoin_reply_byte
.Ljoin_reply_copied:
.Ljoin_reply_advance:
    lds r24,net+JN_CURSOR
    lds r25,net+JN_CURSOR+1
    adiw r24,16
    sts net+JN_CURSOR+1,r25
    sts net+JN_CURSOR,r24
    rjmp .Ljoin_reply_true
.size JoustNet_JoinReply,.-JoustNet_JoinReply
#endif
