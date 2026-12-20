#ifndef UOS_UART_RX_INC
#define UOS_UART_RX_INC
/* One receive opportunity, exactly 32 clocks on EVERY path. No SPI access.
 * r18-r20 and Z are scratch; r22-r27 (video address/data) are preserved.
 * Status MUST be read before UDR: FE/DOR/UPE belong to that FIFO entry.
 * The 512-byte ring uses two pages with atomic byte-pair indices. An odd first
 * byte is immediately visible through uos_uart_half. Every path is 32 clocks.
 */
.macro UOS_UART_RX_32
    lds r18,_SFR_MEM_ADDR(UCSR0A)
    sbrs r18,RXC0
    rjmp .Lrx_empty\@
    lds r19,_SFR_MEM_ADDR(UDR0)
    andi r18,(1<<FE0)|(1<<DOR0)|(1<<UPE0)
    brne .Lrx_error\@
    lds ZL,uos_uart_head
    lds r20,uos_uart_half
    ldi ZH,hi8(uos_uart_rx)
    add ZH,r20
    st Z,r19
    ldi r19,1
    eor r20,r19
    sts uos_uart_half,r20
    brne .Lrx_first\@
    inc ZL
    lds r18,uos_uart_tail
    cp ZL,r18
    breq .Lrx_full\@
    sts uos_uart_head,ZL
    .rept 2
    nop
    .endr
    rjmp .Lrx_end\@
.Lrx_first\@:
    .rept 8
    nop
    .endr
    rjmp .Lrx_end\@
.Lrx_empty\@:
    .rept 25
    nop
    .endr
    rjmp .Lrx_end\@
.Lrx_error\@:
    lds r20,uos_uart_faults
    or r18,r20
    sts uos_uart_faults,r18
    .rept 16
    nop
    .endr
    rjmp .Lrx_end\@
.Lrx_full\@:
    lds r18,uos_uart_faults
    ori r18,1
    sts uos_uart_faults,r18
.Lrx_end\@:
.endm

/* Exactly 24 clocks. TX ring is 64-byte aligned; indices are 0..63. */
.macro UOS_UART_TX_24
    lds r18,_SFR_MEM_ADDR(UCSR0A)
    sbrs r18,UDRE0
    rjmp .Ltx_busy\@
    lds ZL,uos_uart_tx_tail
    lds r18,uos_uart_tx_head
    cp ZL,r18
    breq .Ltx_empty\@
    ldi ZH,hi8(uos_uart_tx)
    ori ZL,lo8(uos_uart_tx)
    ld r18,Z
    sts _SFR_MEM_ADDR(UDR0),r18
    lds ZL,uos_uart_tx_tail
    inc ZL
    andi ZL,63
    sts uos_uart_tx_tail,ZL
    rjmp .Ltx_end\@
.Ltx_busy\@:
    .rept 17
    nop
    .endr
    rjmp .Ltx_end\@
.Ltx_empty\@:
    .rept 11
    nop
    .endr
    rjmp .Ltx_end\@
.Ltx_end\@:
.endm
#endif

