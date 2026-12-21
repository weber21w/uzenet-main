/* One bounded UART operation per sync, RX preferred. Exactly 40 cycles on
 * every path. No UART interrupt can disturb the pixel loop. Clobbers the
 * mixer's already-saved r18/r19, Z and r0. TX count is published last by C. */
.macro LINK_UART
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    sbrs r0,RXC0
    rjmp .Llink_tx\@
    lds r0,_SFR_MEM_ADDR(UDR0)
    lds r18,link_rx_head
    mov ZL,r18
    inc r18
    andi r18,31
    lds r19,link_rx_tail
    cp r18,r19
    breq .Llink_full\@
    ldi ZH,0
    subi ZL,lo8(-(link_rx))
    sbci ZH,hi8(-(link_rx))
    st Z,r0
    sts link_rx_head,r18
    /* Pause binary UART while fifteen tail/hardware slots remain. Foreground
       alone resumes PA7. This replaces padding and remains exactly 40 cycles. */
    sub r19,r18
    dec r19
    andi r19,31
    lds r18,net_flow
    tst r18
    breq .Llink_no_flow\@
    cpi r19,16
    brsh .Llink_room\@
    cbi _SFR_IO_ADDR(DDRA),7
    clr r18
    sts net_serial+35,r18
    rjmp .Llink_flow_done\@
.Llink_room\@:
    .rept 4
    nop
    .endr
    rjmp .Llink_flow_done\@
.Llink_no_flow\@:
    .rept 6
    nop
    .endr
    rjmp .Llink_flow_done\@
.Llink_flow_done\@:
    rjmp .Llink_end\@
.Llink_full\@:
    ldi r18,1
    sts link_overflow,r18
    .rept 19
    nop
    .endr
    rjmp .Llink_end\@
.Llink_tx\@:
    sbrs r0,UDRE0
    rjmp .Llink_wait\@
    lds r19,link_tx_count
    and r19,r19
    breq .Llink_empty\@
    lds r18,link_tx_tail
    mov ZL,r18
    ldi ZH,0
    subi ZL,lo8(-(link_tx))
    sbci ZH,hi8(-(link_tx))
    ld r0,Z
    sts _SFR_MEM_ADDR(UDR0),r0
    inc r18
    andi r18,7
    sts link_tx_tail,r18
    lds ZL,link_role
    cpi ZL,3
    breq .Llink_net_tx\@
    dec r19
    nop
    nop
    rjmp .Llink_store_count\@
.Llink_net_tx\@:
    lds r19,net_tx_head
    sub r19,r18
    andi r19,7
.Llink_store_count\@:
    sts link_tx_count,r19
    .rept 2
    nop
    .endr
    rjmp .Llink_end\@
.Llink_empty\@:
    .rept 26
    nop
    .endr
    rjmp .Llink_end\@
.Llink_wait\@:
    .rept 30
    nop
    .endr
    rjmp .Llink_end\@
.Llink_end\@:
.endm
