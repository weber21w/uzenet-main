/* Foreground UzeNet ring adapters, GPL-3.0-or-later.
 * Video owns RX production, TX consumption, PA7 and READY. Foreground only
 * publishes TX head and RX tail, each with one byte store; no interrupt mask.
 * Layout is also asserted against the public C structs in network.h.
 */
#include <avr/io.h>
#include "network_layout.h"
.section .bss.un_uart,"aw",@nobits
.global un_uart
.type un_uart,@object
un_uart: .space 98
.size un_uart,98

.section .text.um_write,"ax",@progbits
.global um_write
.type um_write,@function
um_write:
    lds r18,un_uart+44
    mov r19,r18
    inc r19
    andi r19,7
    lds r20,un_uart+45
    cp r19,r20
    breq .Ltx_full
    ldi r30,lo8(un_uart+78)
    ldi r31,hi8(un_uart+78)
    add r30,r18
    adc r31,r1
    st Z,r24
    sts un_uart+44,r19
    ldi r24,1
    ret
.Ltx_full:
    clr r24
    ret
.size um_write,.-um_write

.section .text.um_uart_read,"ax",@progbits
.global um_uart_read
.type um_uart_read,@function
um_uart_read:
    lds r18,un_uart+43
    lds r19,un_uart+42
    cp r18,r19
    breq .Lrx_empty
    ldi r30,lo8(un_uart+46)
    ldi r31,hi8(un_uart+46)
    add r30,r18
    adc r31,r1
    ld r22,Z
    inc r18
    andi r18,31
    sts un_uart+43,r18
    ldi r24,lo8(un_uart)
    ldi r25,hi8(un_uart)
    rjmp um_byte
.Lrx_empty:
    clr r24
    ret
.size um_uart_read,.-um_uart_read
