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
    /* Overall 5000 ms timeout against gn_last_reply (s240_workspace+1885). */
    lds r16,s240_workspace+1885
    lds r17,s240_workspace+1886
    movw r24,r14
    sub r24,r16
    sbc r25,r17
    cpi r24,lo8(5001)
    ldi r18,hi8(5001)
    cpc r25,r18
    brlo .Lboot_dispatch
.Lboot_fail:
    ldi r24,1
    call Fail
    rjmp .Lboot_done
.Lboot_dispatch:
    ldd r18,Y+38                /* net_boot = serial.tag */
    tst r18
    brne .Lboot_nonzero
    /* Stage 0: wait 1000 ms after reset release, then start PA7 entry at 9600. */
    ldd r16,Y+32                /* net_since = serial.since */
    ldd r17,Y+33
    movw r24,r14
    sub r24,r16
    sbc r25,r17
    cpi r24,lo8(1000)
    ldi r18,hi8(1000)
    cpc r25,r18
    brlo .Lboot_done
    movw r24,r28
    movw r22,r14
    ldi r20,13
    ldi r18,2
    call um_start
    ldi r18,1
    std Y+38,r18
    rjmp .Lboot_done
.Lboot_nonzero:
    cpi r18,3
    brne .Lboot_pump
    /* Stage 3: hold flow paused for 34 ms, switch UART to 115200, enter N_ENTRY. */
    movw r24,r28
    clr r22
    call um_flow
    ldd r16,Y+32
    ldd r17,Y+33
    movw r24,r14
    sub r24,r16
    sbc r25,r17
    cpi r24,34
    cpc r25,r1
    brlo .Lboot_done
    ldi r24,30
    clr r25
    call Baud
    std Y+38,r1                 /* serial.tag = 0 */
    ldi r24,2                   /* N_ENTRY */
    sts s240_workspace+1117,r24
    sts s240_workspace+1885,r14
    sts s240_workspace+1886,r15
    rjmp .Lboot_done
.Lboot_pump:
    ldi r16,32
.Lboot_loop:
    movw r24,r28
    call GnUartFlow
    movw r24,r28
    movw r22,r14
    ldi r20,8
    call um_poll
    ldd r24,Y+34                /* serial.phase */
    cpi r24,7                   /* UM_FAULT */
    breq .Lboot_fail
    call GnUartRead
    sbrc r25,7
    rjmp .Lboot_next
    mov r22,r24
    movw r24,r28
    call um_byte
    tst r24
    breq .Lboot_next
    ldd r18,Y+38
    cpi r18,2
    brne .Lboot_next
    cpi r24,6
    brne .Lboot_fail
    ld r18,Y                    /* serial.rx.data[0] */
    cpi r18,0x89                /* UN_SET_BAUD_REPLY */
    brne .Lboot_fail
    movw r24,r28
    clr r22
    call um_flow
    ldi r18,3
    std Y+38,r18
    std Y+32,r14
    std Y+33,r15
    rjmp .Lboot_done
.Lboot_next:
    dec r16
    brne .Lboot_loop
    ldd r18,Y+39                /* serial.pending */
    tst r18
    breq .Lboot_check_ready
    ldd r18,Y+40                /* serial.length */
    tst r18
    brne .Lboot_done
    ldd r16,Y+32
    ldd r17,Y+33
    movw r24,r14
    sub r24,r16
    sbc r25,r17
    cpi r24,250
    cpc r25,r1
    brlo .Lboot_done
    std Y+39,r1                 /* clear pending before re-sending */
    rjmp .Lboot_send_baud
.Lboot_check_ready:
    ldd r18,Y+38
    cpi r18,1
    brne .Lboot_done
    ldd r18,Y+34                /* serial.phase */
    cpi r18,6                   /* UM_READY */
    brne .Lboot_done
    ldd r18,Y+40                /* serial.length */
    tst r18
    brne .Lboot_done
.Lboot_send_baud:
    movw r24,r28                /* s = &serial */
    movw r22,r28                /* body = serial.rx.data */
    ldi r18,0x00                /* 115200 = 0x0001c200 */
    ldi r19,0xc2
    ldi r20,0x01
    clr r21
    call um_set_baud
    tst r24
    breq .Lboot_done
    ldi r18,2
    std Y+38,r18
    std Y+32,r14
    std Y+33,r15
.Lboot_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,7
    jmp __epilogue_restores__+22
.size Bootstrap,.-Bootstrap
#endif
