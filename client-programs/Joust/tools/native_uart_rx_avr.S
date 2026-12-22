#if WITH_UZENET
#if UART_RX_BUFFER_SIZE != 32
#error Native RX reader requires the checked 32-byte ring
#endif
/* Only foreground code writes the RX tail. The RX ISR writes head/buffer,
 * never tail, so one tail snapshot suffices for comparison, read and advance.
 * No interrupt mask, callbacks, local stack, or callee-saved registers.
 * Recover tail+1 from the pointer's low byte after LD, then mask to 0..31. */
.section .text,"ax",@progbits
.global UartReadChar
.type UartReadChar,@function
UartReadChar:
    lds r25,uart_rx_head
    lds r30,uart_rx_tail
    cp r25,r30
    breq .Lrx_empty
    ldi r31,0
    subi r30,lo8(-(uart_rx_buf))
    sbci r31,hi8(-(uart_rx_buf))
    ld r24,Z
    subi r30,lo8(uart_rx_buf-1)
    andi r30,31
    sts uart_rx_tail,r30
    clr r25
    ret
.Lrx_empty:
    ldi r24,255
    ldi r25,255
    ret
.size UartReadChar,.-UartReadChar
#endif
