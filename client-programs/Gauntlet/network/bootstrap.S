#include <avr/io.h>
#if GAUNTLET_UZENET && !GAUNTLET_C_REFERENCE
.section .text.Bootstrap,"ax",@progbits
.global Bootstrap
.type Bootstrap,@function
Bootstrap:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lboot_start))
    ldi r31,hi8(pm(.Lboot_start))
    jmp __prologue_saves__+22
.Lboot_start:
    ldi r28,lo8(serial)
    ldi r29,hi8(serial)
    call Now
    movw r14,r24
    movw r16,r24
    ldd r24,Y+32
    ldd r25,Y+33
    sub r16,r24
    sbc r17,r25
    cpi r16,lo8(5001)
    ldi r24,hi8(5001)
    cpc r17,r24
    brlo .Lboot_receive
    ldi r24,1
    call Fail
    rjmp .Lboot_done
.Lboot_receive:
    ldi r24,32
    mov r13,r24
.Lboot_rx:
    call GnUartRead
    sbrc r25,7
    rjmp .Lboot_stage
    ldd r19,Y+38
    cpi r19,5
    brne 1f
    cpi r24,62
    brne 1f
    ldi r18,1
    std Y+35,r18
1:  cpi r19,2
    breq .Lboot_ok
    cpi r19,4
    brne .Lboot_rx_next
.Lboot_ok:
    ldd r18,Y+26
    ldi r30,lo8(.Lboot_reply)
    ldi r31,hi8(.Lboot_reply)
    add r30,r18
    adc r31,r1
    lpm r19,Z
    cp r24,r19
    breq 2f
    clr r18
    cpi r24,79
    brne 3f
2:  inc r18
3:  cpi r18,4
    brne 4f
    ldi r19,1
    std Y+35,r19
    clr r18
4:  std Y+26,r18
.Lboot_rx_next:
    dec r13
    brne .Lboot_rx
.Lboot_stage:
    ldd r24,Y+38
    tst r24
    brne .Lboot_nonzero
    cpi r16,lo8(1105)
    ldi r24,hi8(1105)
    cpc r17,r24
    brlo .Lboot_early_done
    rjmp .Lboot_text
.Lboot_nonzero:
    cpi r24,1
    breq .Lboot_guard
    cpi r24,3
    breq .Lboot_guard
    ldd r25,Y+35
    tst r25
    breq .Lboot_early_done
    cpi r24,5
    brlo .Lboot_text
    call GnUartTxIdle
    tst r24
    breq .Lboot_early_done
    ldi r24,30
    clr r25
    call Baud
    movw r24,r28
    movw r22,r14
    ldi r20,13
    ldi r18,2
    call um_start
    ldi r24,2
    sts s240_workspace+1117,r24
    sts s240_workspace+1885,r14
    sts s240_workspace+1886,r15
.Lboot_early_done:
    rjmp .Lboot_done
.Lboot_guard:
    call GnUartTxIdle
    tst r24
    breq .Lboot_early_done
    ldd r24,Y+35
    tst r24
    brne 1f
    inc r24
    std Y+35,r24
    rjmp .Lboot_since
1:  ldd r24,Y+38
    cpi r24,1
    brne 2f
    cpi r16,lo8(1105)
    ldi r24,hi8(1105)
    cpc r17,r24
    brlo .Lboot_early_done
    rjmp .Lboot_text
2:  cpi r16,102
    cpc r17,r1
    brlo .Lboot_early_done
    ldd r24,Y+41
    tst r24
    brne .Lboot_text
    ldi r24,30
    clr r25
    call Baud
.Lboot_text:
    ldd r24,Y+38
    lsl r24
    ldi r30,lo8(.Lboot_commands)
    ldi r31,hi8(.Lboot_commands)
    add r30,r24
    adc r31,r1
    lpm r16,Z+
    lpm r17,Z
.Lboot_tx:
    ldd r18,Y+41
    movw r30,r16
    add r30,r18
    adc r31,r1
    lpm r24,Z
    tst r24
    breq .Lboot_advance
    call um_write
    tst r24
    breq .Lboot_done
    ldd r24,Y+41
    inc r24
    std Y+41,r24
    rjmp .Lboot_tx
.Lboot_advance:
    std Y+41,r1
    std Y+26,r1
    std Y+35,r1
    ldd r24,Y+38
    inc r24
    std Y+38,r24
.Lboot_since:
    std Y+32,r14
    std Y+33,r15
.Lboot_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,7
    jmp __epilogue_restores__+22
.Lboot_commands: .word .Lboot_escape,.Lboot_at,.Lboot_baud,.Lboot_at,.Lboot_send
.Lboot_escape: .asciz "+++"
.Lboot_at: .asciz "AT\r\n"
.Lboot_baud: .asciz "AT+UART_CUR=115200,8,1,0,0\r\n"
.Lboot_send: .asciz "AT+CIPSEND\r\n"
.Lboot_reply: .ascii "OK\r\n"
.balign 2
.size Bootstrap,.-Bootstrap
#endif
