#include <avr/io.h>
#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Pure binary PA7 cold boot at 9600 bps (U2X0=1, UBRR0=372), or warm session
 * reuse at the previously negotiated fast UBRR stored in SessionReusable. */
.section .text.JoustNet_Start,"ax",@progbits
.global JoustNet_Start
.type JoustNet_Start,@function
JoustNet_Start:
    push r16
    ldi r26,lo8(joust_chat)
    ldi r27,hi8(joust_chat)
    ldi r24,26
1:  st X+,r1
    dec r24
    brne 1b
    lds r24,net+JN_SCORE_FLAGS
    sbrs r24,3
    rjmp .Lstart_reset
    lds r24,joust_network_phase
    cpse r24,r1
    call JoustNet_Stop
.Lstart_reset:
    sts _SFR_MEM_ADDR(UCSR0B),r1
    cbi _SFR_IO_ADDR(DDRA),7
    cbi _SFR_IO_ADDR(PORTA),7
    ldi r26,lo8(net)
    ldi r27,hi8(net)
    ldi r24,JN_PREVIEW           /* Last two bytes are overwritten before any call. */
1:  st X+,r1
    dec r24
    brne 1b
    sts joust_network_frame+1,r1
    sts joust_network_frame,r1
    ldi r24,128
    sts net+JN_PREVIEW+1,r24
    sts net+JN_PREVIEW,r1
    sts JoustNet_ExtFlags,r1
    lds r16,JoustNet_SessionReusable
    sts JoustNet_SessionReusable,r1
    mov r24,r16
    call JoustNet_UartInit
    call JoustNet_Now
    movw r22,r24
    ldi r24,lo8(net)
    ldi r25,hi8(net)
    ldi r20,13
    ldi r18,2
    call um_start
    tst r16
    breq .Lstart_connect
    ldi r24,JN_UM_READY
    sts net+JN_SERIAL_PHASE,r24
    ldi r24,JN_EXT_BAUD_READY
    cpi r16,JN_FALLBACK_UBRR
    brne 2f
    ori r24,JN_EXT_FALLBACK
2:  sts JoustNet_ExtFlags,r24
.Lstart_connect:
    ldi r24,1
    sts net+JN_STATUS,r24
    sts joust_network_phase,r24
    pop r16
    ret
.size JoustNet_Start,.-JoustNet_Start
#endif
