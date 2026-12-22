#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Ordinary replies after setup/join dispatch. status r24, n r22, v r20:r21.
 * 0 breaks RX after failure, 1 continues RX, 2 returns the entire pump.
 * No saved registers or local frame; callbacks may clobber all call-used regs. */
.section .text.JoustNet_RoomReply,"ax",@progbits
.global JoustNet_RoomReply
.type JoustNet_RoomReply,@function
JoustNet_RoomReply:
    movw r30,r20
    lds r18,joust_network_phase
    cpi r24,JN_UM_OK
    breq .Lroom_ok
    cpi r18,JN_END
    brne .Lroom_error
    cpi r24,JN_UM_ERROR
    brne .Lroom_error
    cpi r22,4
    brne .Lroom_error
    ldd r19,Z+3
    cpi r19,3
    breq .Lroom_stop
.Lroom_error:
    cpi r22,4
    brne .Lroom_fail
    ldd r19,Z+3
    andi r19,15
    ori r19,32
    sts net+JN_REASON,r19
.Lroom_fail:
    call JoustNet_Fail
    clr r24
    ret
.Lroom_stop:
    call JoustNet_Stop
    ldi r24,2
    ret
.Lroom_ok:
    cpi r18,JN_WAITING
    brne .Lroom_wait
    cpi r22,10
    brne .Lroom_fail
    ldd r19,Z+3
    cpi r19,1
    breq .Lroom_metadata
    cpi r19,2
    brne .Lroom_fail
.Lroom_metadata:
    ldd r20,Z+4
    cpi r20,1
    breq .Lroom_version
    cpi r20,3
    brne .Lroom_fail
.Lroom_version:
    ldd r20,Z+5
    cpi r20,1
    brne .Lroom_fail
    lsr r19
    sts net+JN_SCORE_FLAGS,r19
    /* Seed loads follow the score store, including aliasing reply storage. */
    ldd r19,Z+6
    ldd r20,Z+7
    ldd r21,Z+8
    eor r19,r21
    ldd r21,Z+9
    eor r20,r21
    sts net+JN_CURSOR+1,r20
    sts net+JN_CURSOR,r19
    ldi r18,JN_ROOM
    rjmp .Lroom_phase
.Lroom_wait:
    cpi r18,JN_WAIT
    brne .Lroom_short
    cpi r22,5
    brne .Lroom_fail
    ldi r18,JN_RUN
    sts joust_network_phase,r18
    lds r18,net+JN_STATUS
    andi r18,240
    ori r18,JN_STATUS_RUNNING
    sts net+JN_STATUS,r18
    rjmp .Lroom_continue
.Lroom_short:
    cpi r22,3
    brne .Lroom_fail
    cpi r18,JN_BARRIER
    breq .Lroom_next
    cpi r18,JN_CHECK
    breq .Lroom_next
    cpi r18,JN_FINISH
    breq .Lroom_finish
    cpi r18,JN_END
    breq .Lroom_stop
    rjmp .Lroom_fail
.Lroom_next:
    ldi r18,JN_NEXT
    rjmp .Lroom_phase
.Lroom_finish:
    ldi r18,JN_FINISH_NEXT
.Lroom_phase:
    sts joust_network_phase,r18
.Lroom_continue:
    ldi r24,1
    ret
.size JoustNet_RoomReply,.-JoustNet_RoomReply
#endif
