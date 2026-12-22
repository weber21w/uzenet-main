#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
.macro score_phase phase,dest
    lds r24,joust_network_phase
    cpi r24,\phase
    breq 1f
    rjmp \dest
1:
.endm
.macro score_idle dest
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    breq 1f
    rjmp \dest
1:
.endm
/* time r24:r25 is the pump's refreshed sample. Keep it across every callback;
 * re-read phase, busy state, flags and started at each original C boundary. */
.section .text.JoustNet_ScoreRequests,"ax",@progbits
.global JoustNet_ScoreRequests
.type JoustNet_ScoreRequests,@function
JoustNet_ScoreRequests:
    /* Ordinary gameplay phases need no saved frame or deadline arithmetic. */
    lds r18,joust_network_phase
    subi r18,JN_SCORE_IDLE
    cpi r18,JN_SCORE_ROW_NEXT-JN_SCORE_IDLE+1
    brlo .Lscore_active
    ret
.Lscore_active:
    push r16
    push r17
    push r28
    push r29
    movw r16,r24
    score_phase JN_SCORE_QUEUE,.Lscore_idle
    score_idle .Lscore_idle
    lds r24,net+JN_SCORE_FLAGS
    andi r24,1
    call JoustNet_ScoreValue
    lds r18,ram+JO_Difficulty
    andi r18,3
    ori r18,144
    lds r19,ram+JO_PlayerCount
    tst r19
    breq 2f
    ori r18,4
2:  sts net+JN_REQUEST_ARG3,r18
    sts net+JN_REQUEST_ARG3+1,r22
    sts net+JN_REQUEST_ARG3+2,r23
    sts net+JN_REQUEST_ARG3+3,r24
    ldi r24,JN_SCORE_SEND
    ldi r22,JN_OP_SCORES
    ldi r20,4
    call JoustNet_Request
.Lscore_idle:
    score_phase JN_SCORE_IDLE,.Lscore_row
    score_idle .Lscore_row
    lds r18,net+JN_SCORE_FLAGS
    sbrs r18,5
    rjmp .Lscore_query
    lds r18,net+JN_CURSOR
    sts net+JN_REQUEST_ARG3,r18
    lds r18,net+JN_CURSOR+1
    sts net+JN_REQUEST_ARG3+1,r18
    lds r18,net+JN_STATUS
    sts net+JN_REQUEST_ARG3+2,r18
    lds r18,net+JN_REASON
    sts net+JN_REQUEST_ARG3+3,r18
    ldi r24,JN_SCORE_SEND
    ldi r22,JN_OP_SCORES
    ldi r20,4
    call JoustNet_Request
    tst r24
    breq .Lscore_row
    lds r18,net+JN_SCORE_FLAGS
    andi r18,223
    sts net+JN_SCORE_FLAGS,r18
    rjmp .Lscore_row
.Lscore_query:
    sbrs r18,6
    rjmp .Lscore_row
    lds r18,joust_frontend_mode
    cpi r18,8
    brne .Lscore_row
    call JoustNet_Workspace
    movw r28,r24
    subi r28,lo8(-112)
    sbci r29,hi8(-112)
    ldi r18,JN_USCORE_TOP
    std Y+3,r18
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-111)
    sbci r31,hi8(-111)
    ld r18,Z
    std Y+4,r18
    ldi r18,8
    std Y+5,r18
    ldi r24,JN_SCORE_FETCH
    ldi r20,3
    rcall .Lscore_send
.Lscore_row:
    score_phase JN_SCORE_ROW_NEXT,.Lscore_done
    score_idle .Lscore_done
    lds r18,net+JN_STARTED
    lds r19,net+JN_STARTED+1
    movw r24,r16
    sub r24,r18
    sbc r25,r19
    cpi r24,100
    sbci r25,0
    brlo .Lscore_done
    call JoustNet_Workspace
    movw r28,r24
    subi r28,lo8(-112)
    sbci r29,hi8(-112)
    ldi r18,JN_USCORE_READ
    std Y+3,r18
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-104)
    sbci r31,hi8(-104)
    ld r18,Z+
    std Y+4,r18
    ld r18,Z+
    std Y+5,r18
    ld r18,Z+
    std Y+6,r18
    ld r18,Z
    std Y+7,r18
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-109)
    sbci r31,hi8(-109)
    ld r18,Z
    std Y+8,r18
    ldi r24,JN_SCORE_ROW
    ldi r20,6
    rcall .Lscore_send
.Lscore_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lscore_send:
    ldi r22,JN_OP_SCORES
    movw r18,r28
    jmp JoustNet_SendRequest
.size JoustNet_ScoreRequests,.-JoustNet_ScoreRequests
#endif
