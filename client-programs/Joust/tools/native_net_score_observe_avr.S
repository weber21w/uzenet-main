#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Local score observation. Pending bytes borrow cursor/status/reason. ScoreValue
 * is read-only and returns at most 16,666,650, so compare its low 24 bits with
 * the stored 24-bit pending score. Preserve seat and bit across that call. */
.section .text.JoustScores_Observe,"ax",@progbits
.global JoustScores_Observe
.type JoustScores_Observe,@function
JoustScores_Observe:
    lds r18,ram+JO_DemoMode
    tst r18
    breq .Lobserve_mode
    ret
.Lobserve_mode:
    lds r18,joust_frontend_mode
    subi r18,2
    cpi r18,2
    brlo .Lobserve_flags
    ret
.Lobserve_flags:
    lds r18,net+JN_SCORE_FLAGS
    sbrc r18,4
    ret
    sbrs r18,3
    ret
    push r16
    push r17
    clr r16
.Lobserve_seat:
    ldi r17,2
    tst r16
    breq .Lobserve_lives
    lsl r17
.Lobserve_lives:
    ldi r30,lo8(ram+JO_P0Lives)
    ldi r31,hi8(ram+JO_P0Lives)
    add r30,r16
    adc r31,r1
    ld r18,Z
    sbrs r18,7
    rjmp .Lobserve_alive
    lds r18,net+JN_SCORE_FLAGS
    and r18,r17
    brne .Lobserve_next
    mov r24,r16
    call JoustNet_ScoreValue
    lds r18,net+JN_SCORE_FLAGS
    sbrs r18,5
    rjmp .Lobserve_write
    lds r18,net+JN_CURSOR+1
    lds r19,net+JN_CURSOR+2
    lds r20,net+JN_CURSOR+3
    cp r18,r22
    cpc r19,r23
    cpc r20,r24
    brsh .Lobserve_mark
.Lobserve_write:
    ldi r18,144
    lds r19,ram+JO_Difficulty
    andi r19,3
    or r18,r19
    lds r19,ram+JO_PlayerCount
    tst r19
    breq .Lobserve_store
    ori r18,4
.Lobserve_store:
    sts net+JN_CURSOR,r18
    sts net+JN_CURSOR+1,r22
    sts net+JN_CURSOR+2,r23
    sts net+JN_CURSOR+3,r24
.Lobserve_mark:
    lds r18,net+JN_SCORE_FLAGS
    or r18,r17
    ori r18,32
    sts net+JN_SCORE_FLAGS,r18
    rjmp .Lobserve_next
.Lobserve_alive:
    lds r18,net+JN_SCORE_FLAGS
    mov r19,r17
    com r19
    and r18,r19
    sts net+JN_SCORE_FLAGS,r18
.Lobserve_next:
    inc r16
    lds r18,ram+JO_PlayerCount
    andi r18,1
    cp r18,r16
    brlo .Lobserve_done
    rjmp .Lobserve_seat
.Lobserve_done:
    pop r17
    pop r16
    ret
.size JoustScores_Observe,.-JoustScores_Observe
#endif
