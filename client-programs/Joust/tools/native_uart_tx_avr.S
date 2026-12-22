#if WITH_UZENET
#if UART_TX_BUFFER_SIZE != 4
#error "Joust UART TX assembly requires the checked four-byte ring"
#endif
/* UART-v4 nonblocking writer. Input byte r24; canonical u8 result r24.
 * Preserve both volatile head reads and the tail read. Publish the new head
 * only after storing its byte, so the UART ISR cannot consume unwritten data.
 * No interrupt masking, local stack, or callee-saved registers. */
.section .text.um_write,"ax",@progbits
.global um_write
.type um_write,@function
um_write:
    lds r25,uart_tx_head
    inc r25
    andi r25,3
    lds r18,uart_tx_tail
    cp r25,r18
    breq .Ltx_full
    lds r30,uart_tx_head
    ldi r31,0
    subi r30,lo8(-(uart_tx_buf))
    sbci r31,hi8(-(uart_tx_buf))
    st Z,r24
    sts uart_tx_head,r25
    ldi r24,1
    ret
.Ltx_full:
    clr r24
    ret
.size um_write,.-um_write
#endif
