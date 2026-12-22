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
    /* Overall ~14.3 s timeout against gn_last_reply (s240_workspace+1885). */
    lds r16,s240_workspace+1885
    lds r17,s240_workspace+1886
    sub r24,r16
    sbc r25,r17
    cpi r25,56                  /* 14336 ms overall timeout */
    brlo .Lboot_dispatch
    rjmp .Lboot_fail
.Lboot_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,7
    jmp __epilogue_restores__+22
.Lboot_elapsed:
    ldd r16,Y+32
    ldd r17,Y+33
    movw r24,r14
    sub r24,r16
    sbc r25,r17
    ret
.Lboot_dispatch:
    ldd r18,Y+38                /* net_boot = serial.tag */
    tst r18
    brne .Lboot_nonzero
    /* Stage 0: wait ~1024 ms after reset release, then start PA7 entry at 9600. */
    rcall .Lboot_elapsed
    cpi r25,4
    brlo .Lboot_done
    ldi r17,1
.Lboot_start_pa7:
    movw r24,r28
    movw r22,r14
    ldi r20,13
    ldi r18,2
    call um_start
    std Y+38,r17
    rjmp .Lboot_done
.Lboot_pause:
    movw r24,r28
    clr r22
    jmp um_flow
.Lboot_nonzero:
    cpi r18,3
    breq .Lboot_switch
    cpi r18,5
    brne .Lboot_pump
.Lboot_switch:
    /* Stage 3/5: hold flow paused for 34 ms, switch UART to 149148/115200, enter N_ENTRY. */
    rcall .Lboot_pause
    rcall .Lboot_elapsed
    cpi r24,34
    cpc r25,r1
    brlo .Lboot_done
    ldd r18,Y+38
    ldi r24,23                  /* 149148 bps (U2X0=1) */
    cpi r18,3
    breq 1f
    ldi r24,30                  /* 115200 bps legacy fallback */
1:  clr r25
    call Baud
.Lboot_enter_ready:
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
    breq .Lboot_fault
    call GnUartRead
    sbrc r25,7
    rjmp .Lboot_next
    mov r22,r24
    movw r24,r28
    call um_byte
    tst r24
    breq .Lboot_next
    ldd r18,Y+38
    andi r18,7
    cpi r18,2
    breq .Lboot_rx_baud
    cpi r18,4
    brne .Lboot_next
.Lboot_rx_baud:
    cpi r24,6
    brne .Lboot_rx_err
    ld r19,Y                    /* serial.rx.data[0] */
    cpi r19,0x89                /* UN_SET_BAUD_REPLY */
    brne .Lboot_fail
    rcall .Lboot_pause
    ldd r18,Y+38
    andi r18,7
    inc r18                     /* 2->3 (149148), 4->5 (115200) */
.Lboot_mark:
    std Y+38,r18
    std Y+32,r14
    std Y+33,r15
    rjmp .Lboot_done
.Lboot_rx_err:
    cpi r18,2
    brne .Lboot_fail
    cpi r24,3
    brne .Lboot_fail
    ld r19,Y
    cpi r19,0x7f                /* UN_ERROR */
    brne .Lboot_fail
    ldd r19,Y+1
    cpi r19,9                   /* UN_SET_BAUD */
    brne .Lboot_fail
    ldi r18,4                   /* fall back to 5-byte 115200 */
    std Y+38,r18
    rjmp .Lboot_send_baud
.Lboot_fault:
    ldd r17,Y+38
    mov r19,r17
    andi r19,7
    cpi r19,1                   /* only retry cold-boot PA7 entry */
    brne .Lboot_fail
    cpi r17,0x50                /* up to 5 retries */
    brsh .Lboot_fail
    subi r17,lo8(-16)
    ldi r24,lo8(372)
    ldi r25,hi8(372)
    call Baud
    rjmp .Lboot_start_pa7
.Lboot_fail:
    ldi r24,1
    call Fail
    rjmp .Lboot_done
.Lboot_next:
    dec r16
    breq 1f
    rjmp .Lboot_loop
1:  ldd r18,Y+40                /* serial.length */
    tst r18
    brne .Lboot_done_far
    ldd r18,Y+39                /* serial.pending */
    tst r18
    breq .Lboot_check_ready
    rcall .Lboot_elapsed
    tst r25
    breq .Lboot_done_far        /* ~256 ms retry interval */
    std Y+39,r1
    ldd r17,Y+38
    cpi r17,0x30                /* 3 timeouts with no UN_SET_BAUD reply -> stay at current baud */
    brlo 1f
    rjmp .Lboot_enter_ready
1:  subi r17,lo8(-16)
    std Y+38,r17
    rjmp .Lboot_send_baud
.Lboot_done_far:
    rjmp .Lboot_done
.Lboot_check_ready:
    ldd r18,Y+34                /* serial.phase */
    cpi r18,6                   /* UM_READY */
    brne .Lboot_done_far
    ldi r17,2
    std Y+38,r17
.Lboot_send_baud:
    movw r24,r28                /* s = &serial */
    movw r22,r28                /* body = serial.rx.data */
    ldd r17,Y+38
    mov r19,r17
    andi r19,7
    cpi r19,4
    breq .Lboot_115
    ldi r18,0x9c                /* 149148 = 0x0002469c */
    ldi r19,0x46
    ldi r20,0x02
    ldi r16,12                  /* max_batch = 12 */
    rjmp .Lboot_tx_baud
.Lboot_115:
    clr r18                     /* 115200 = 0x0001c200 */
    ldi r19,0xc2
    ldi r20,0x01
    clr r16                     /* legacy 5-byte payload */
.Lboot_tx_baud:
    clr r21
    call um_set_baud_cap
    tst r24
    breq .Lboot_done_far
    mov r18,r17
    rjmp .Lboot_mark
.size Bootstrap,.-Bootstrap
#endif
