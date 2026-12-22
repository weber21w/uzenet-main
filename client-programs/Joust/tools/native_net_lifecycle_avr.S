#include <avr/io.h>
#include "native_net_queries_avr.h"
#if WITH_UZENET
.section .joust_net_state,"aw",@nobits
.global net
.type net,@object
net:
    .zero JN_STATE_SIZE
.size net,.-net

.section .joust_net_session,"aw",@nobits
.global JoustNet_SessionReusable
.type JoustNet_SessionReusable,@object
JoustNet_SessionReusable:
    .zero 1
.size JoustNet_SessionReusable,.-JoustNet_SessionReusable

.global JoustNet_ExtFlags
.type JoustNet_ExtFlags,@object
JoustNet_ExtFlags:
    .zero 1
.size JoustNet_ExtFlags,.-JoustNet_ExtFlags

.section .text.JoustNet_Init,"ax",@progbits
.global JoustNet_Init
.type JoustNet_Init,@function
JoustNet_Init:
    sts _SFR_MEM_ADDR(UCSR0B),r1
    cbi _SFR_IO_ADDR(DDRA),7
    cbi _SFR_IO_ADDR(PORTA),7
    ret
.size JoustNet_Init,.-JoustNet_Init

/* Configure UART0 and reset RX/TX rings. r24==0 selects 9600 bps (U2X0=1,
 * UBRR0=372) with UART disabled until PA7 ENTRY; nonzero selects UBRR0L=r24
 * and enables RX/TX immediately. Keeps PD1 idle high before enabling TX. */
.section .text.JoustNet_UartInit,"ax",@progbits
.global JoustNet_UartInit
.type JoustNet_UartInit,@function
JoustNet_UartInit:
    sts _SFR_MEM_ADDR(UCSR0B),r1
    sts uart_rx_tail,r1
    sts uart_rx_head,r1
    sts uart_tx_tail,r1
    sts uart_tx_head,r1
    sbi _SFR_IO_ADDR(PORTD),PD1
    sbi _SFR_IO_ADDR(DDRD),PD1
    ldi r18,(1<<U2X0)
    sts _SFR_MEM_ADDR(UCSR0A),r18
    tst r24
    brne 1f
    ldi r18,1
    sts _SFR_MEM_ADDR(UBRR0H),r18
    ldi r18,116
    sts _SFR_MEM_ADDR(UBRR0L),r18
    rjmp 2f
1:  sts _SFR_MEM_ADDR(UBRR0H),r1
    sts _SFR_MEM_ADDR(UBRR0L),r24
2:  ldi r18,(1<<UCSZ01)|(1<<UCSZ00)
    sts _SFR_MEM_ADDR(UCSR0C),r18
    tst r24
    breq 3f
    ldi r18,(1<<RXEN0)|(1<<TXEN0)
    sts _SFR_MEM_ADDR(UCSR0B),r18
3:  ret
.size JoustNet_UartInit,.-JoustNet_UartInit

.section .text.JoustNet_StatusText,"ax",@progbits
.global JoustNet_StatusText
.type JoustNet_StatusText,@function
JoustNet_StatusText:
    lds r24,JoustNet_ExtFlags
    sbrs r24,7
    rjmp .Lst_none
    call JoustNet_Workspace
    subi r24,lo8(-JN_STATUS_OFFSET)
    sbci r25,hi8(-JN_STATUS_OFFSET)
    ret
.Lst_none:
    clr r24
    clr r25
    ret
.size JoustNet_StatusText,.-JoustNet_StatusText

/* Convert the free-running field counter to the transport's millisecond
 * clock, retaining unsigned 16-bit wraparound. */
.section .text.JoustNet_Now,"ax",@progbits
.global JoustNet_Now
.type JoustNet_Now,@function
JoustNet_Now:
    call GetVsyncCounter
    ldi r18,17
    mul r18,r24
    mov r24,r0
    mov r19,r1
    mul r18,r25
    mov r25,r19
    add r25,r0
    clr r1
    ret
.size JoustNet_Now,.-JoustNet_Now

.section .text.JoustNet_Stop,"ax",@progbits
.global JoustNet_Stop
.type JoustNet_Stop,@function
JoustNet_Stop:
    push r15
    push r16
    push r17
    push r28
    push r29
    push r1
    push r1
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    adiw r28,1                  /* Two borrowed cancel bytes live until TX ends. */
    sts joust_chat+21,r1
    sts JoustNet_SessionReusable,r1
    clr r16                     /* frame count, bounded to 210 */
    clr r17                     /* latest cancel response, if any */
    /* Only attempt warm UM_CANCEL when already at negotiated fast baud. */
    lds r24,JoustNet_ExtFlags
    andi r24,JN_EXT_BAUD_MASK
    cpi r24,JN_EXT_BAUD_READY
    brne .Lstop_finalize
.Lstop_poll:
    lds r24,net+JN_SERIAL_PHASE
    cpi r24,JN_UM_READY
    brne .Lstop_finalize
    cpi r16,210
    breq .Lstop_finalize
    inc r16
    call UartUnreadCount
    ldi r22,31
    sub r22,r24
    rcall .Lstop_net
    call um_flow
    call JoustNet_Now
    movw r22,r24
    rcall .Lstop_net
    ldi r20,32
    call um_poll
    ldi r18,64
    mov r15,r18
.Lstop_receive:
    call UartReadChar
    sbrc r25,7
    rjmp .Lstop_reply
    mov r22,r24
    rcall .Lstop_net
    call um_byte
    cpi r24,2
    brne .Lstop_next_byte
    lds r17,net+1
.Lstop_next_byte:
    dec r15
    brne .Lstop_receive
.Lstop_reply:
    cpi r17,2
    breq .Lstop_finalize
    lds r24,net+JN_SERIAL_LENGTH
    tst r24
    brne .Lstop_wait
    cpi r17,1
    breq .Lstop_finalize
    mov r24,r16
    andi r24,7
    cpi r24,1
    brne .Lstop_wait
    movw r22,r28
    rcall .Lstop_net
    call um_cancel
.Lstop_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lstop_poll
.Lstop_finalize:
    clr r22
    rcall .Lstop_net
    call um_flow
    lds r24,net+JN_SERIAL_LENGTH
    tst r24
    brne .Lstop_reset
    cpi r17,1
    brne .Lstop_reset
    lds r24,JoustNet_ExtFlags
    ldi r18,JN_FAST_UBRR
    sbrc r24,6
    ldi r18,JN_FALLBACK_UBRR
    sts JoustNet_SessionReusable,r18
.Lstop_reset:
    sts JoustNet_ExtFlags,r1
    rcall .Lstop_net
    call um_abort
    sts _SFR_MEM_ADDR(UCSR0B),r1
    rcall .Lstop_net
    call um_abort
    sts joust_network_phase,r1
    sts joust_pressed,r1
    sts joust_pressed+1,r1
    call UzeboxInput_ReadRaw
    sts joust_buttons,r22
    sts joust_buttons+1,r24
    lds r24,JoustNet_SessionReusable
    tst r24
    brne .Lstop_rings
    cbi _SFR_IO_ADDR(PORTD),PD3
    sbi _SFR_IO_ADDR(DDRD),PD3
    ldi r24,2
    clr r25
    call WaitVsync
    cbi _SFR_IO_ADDR(DDRD),PD3
.Lstop_rings:
    call InitUartRxBuffer
    call InitUartTxBuffer
    pop r0
    pop r0
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    ret
.size JoustNet_Stop,.-JoustNet_Stop
.Lstop_net:
    ldi r24,lo8(net)
    ldi r25,hi8(net)
    ret

.section .text.JoustNet_Inputs,"ax",@progbits
.global JoustNet_Inputs
.type JoustNet_Inputs,@function
JoustNet_Inputs:
    push r16
    push r17
    push r28
    push r29
    movw r16,r22
    movw r28,r20
    call JoustNet_Pump
    clr r24
    lds r18,joust_network_phase
    cpi r18,JN_RUN
    brne .Linputs_done
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    brne .Linputs_done
    movw r30,r16
    lds r18,net+JN_RX_INPUT0
    st Z,r18
    lds r18,net+JN_RX_INPUT1
    st Y,r18
    ldi r18,JN_STEP
    sts joust_network_phase,r18
    ldi r24,1
.Linputs_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size JoustNet_Inputs,.-JoustNet_Inputs
#endif
