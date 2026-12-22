#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Confirmed-step bookkeeping. Seat is the existing pure score-flags query.
 * Nothing stays live across Name: its callback may change the menu/score state.
 * Keep the debugger's step-done boundary before name/score/next scheduling. */
.section .text.JoustNet_Complete,"ax",@progbits
.global JoustNet_Complete
.type JoustNet_Complete,@function
JoustNet_Complete:
    lds r24,joust_network_phase
    cpi r24,JN_STEP
    breq .Lcomplete_active
    ret
.Lcomplete_active:
    lds r24,net+JN_PREVIEW
    lds r25,net+JN_PREVIEW+1
    mov r18,r25
    andi r18,192
    cpi r18,192
    breq .Lcomplete_preview_store
    tst r18
    breq .Lcomplete_retire
    subi r25,64
    rjmp .Lcomplete_preview_store
.Lcomplete_retire:
    mov r18,r25
    andi r18,48
    breq .Lcomplete_disable
    lds r18,net+JN_SCORE_FLAGS
    andi r18,1
    ldi r26,lo8(joust_buttons)
    ldi r27,hi8(joust_buttons)
    add r26,r18
    adc r27,r1
    ld r20,X
    mov r18,r20
    lsr r18
    lsr r18
    andi r18,3
    mov r19,r20
    andi r19,48
    breq 1f
    ori r18,4
1:  andi r20,192
    breq 2f
    ori r18,8
2:  mov r19,r24
    andi r19,15
    cp r19,r18
    brne .Lcomplete_disable
    /* Twelve queue bits shifted four places become one byte; the high byte
     * contains only the decremented count. No variable shift or loop. */
    swap r24
    andi r24,15
    mov r18,r25
    swap r18
    andi r18,240
    or r24,r18
    andi r25,48
    subi r25,16
    rjmp .Lcomplete_preview_store
.Lcomplete_disable:
    ori r25,192
.Lcomplete_preview_store:
    sts net+JN_PREVIEW+1,r25
    sts net+JN_PREVIEW,r24
    lds r18,net+JN_STATUS
    andi r18,15
    sts net+JN_STATUS,r18
    lds r24,joust_network_frame
    lds r25,joust_network_frame+1
    adiw r24,1
    sts joust_network_frame+1,r25
    sts joust_network_frame,r24
    lds r18,joust_chat+23
    ori r18,64
    sts joust_chat+23,r18
.global joust_network_step_done
joust_network_step_done:
    nop
    lds r18,joust_frontend_mode
    andi r18,3
    cpi r18,3
    brne .Lcomplete_score
    lds r18,joust_title_option
    sbrc r18,6
    rjmp .Lcomplete_score
    clr r24
    call JoustNet_Name
    movw r26,r24
    ldi r18,16
    ldi r19,32
3:  st X+,r19
    dec r18
    brne 3b
    lds r18,joust_title_option
    ori r18,64
    sts joust_title_option,r18
.Lcomplete_score:
    lds r18,net+JN_SCORE_FLAGS
    mov r19,r18
    andi r19,1
    ldi r26,lo8(ram+JO_P0Lives)
    ldi r27,hi8(ram+JO_P0Lives)
    add r26,r19
    adc r27,r1
    ld r20,X
    sbrc r20,7
    rjmp .Lcomplete_dead
    andi r18,253
    sts net+JN_SCORE_FLAGS,r18
    jmp JoustNet_CompleteStep
.Lcomplete_dead:
    andi r18,18
    brne .Lcomplete_step
    lds r18,ram+JO_DemoMode
    tst r18
    brne .Lcomplete_step
    ldi r24,JN_SCORE_QUEUE
    sts joust_network_phase,r24
    ret
.Lcomplete_step:
    jmp JoustNet_CompleteStep
.size JoustNet_Complete,.-JoustNet_Complete
#endif
