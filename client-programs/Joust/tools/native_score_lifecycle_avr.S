#include "native_net_queries_avr.h"
#if WITH_UZENET
.section .text.JoustScores_LocalBegin,"ax",@progbits
.global JoustScores_LocalBegin
.type JoustScores_LocalBegin,@function
JoustScores_LocalBegin:
    call JoustNet_Playing
    tst r24
    brne .Llocal_done
    lds r18,joust_network_phase
    subi r18,JN_WAITING
    cpi r18,JN_ROOM-JN_WAITING+1
    brlo .Llocal_done
    lds r24,net+JN_SCORE_FLAGS
    andi r24,249
    sbrs r24,3
    rjmp .Llocal_start
    cpi r18,lo8(-JN_WAITING)
    brne .Llocal_store
.Llocal_start:
    call JoustNet_Start
    ldi r24,JN_SCORE_ONLY
.Llocal_store:
    sts net+JN_SCORE_FLAGS,r24
.Llocal_done:
    ret
.size JoustScores_LocalBegin,.-JoustScores_LocalBegin

.section .text.JoustScores_Close,"ax",@progbits
.global JoustScores_Close
.type JoustScores_Close,@function
JoustScores_Close:
    lds r24,net+JN_SCORE_FLAGS
    sbrs r24,3
    ret
    call JoustNet_Stop
    sts net+JN_SCORE_FLAGS,r1
    ret
.size JoustScores_Close,.-JoustScores_Close

.section .text.JoustScores_Board,"ax",@progbits
.global JoustScores_Board
.type JoustScores_Board,@function
JoustScores_Board:
    /* Preserve all board bits across Playing, Start and three independent
     * workspace borrows. Nothing else remains live across callbacks. */
    push r16
    mov r16,r24
    call JoustNet_Playing
    tst r24
    brne .Lboard_done
    lds r18,net+JN_SCORE_FLAGS
    sbrs r18,3
    rjmp .Lboard_start
    lds r18,joust_network_phase
    tst r18
    brne .Lboard_clear
.Lboard_start:
    call JoustNet_Start
    ldi r18,JN_SCORE_ONLY
    sts net+JN_SCORE_FLAGS,r18
.Lboard_clear:
    call JoustNet_Workspace
    movw r30,r24
    ldi r18,112
.Lboard_zero:
    st Z+,r1
    dec r18
    brne .Lboard_zero
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-110)
    sbci r31,hi8(-110)
    ldi r18,JN_USCORE_PENDING
    st Z,r18
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-111)
    sbci r31,hi8(-111)
    st Z,r16
    /* Reload flags after the last borrow; retain its unrelated mutations. */
    lds r18,net+JN_SCORE_FLAGS
    ori r18,64
    sts net+JN_SCORE_FLAGS,r18
.Lboard_done:
    pop r16
    ret
.size JoustScores_Board,.-JoustScores_Board
#endif
