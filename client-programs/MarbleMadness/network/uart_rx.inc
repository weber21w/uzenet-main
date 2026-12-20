/* 36 cycles on all paths; r16/r0/Z scratch. Producer serialized by video ISR.
 * Stop at <=15 free slots: negotiated 13-byte ESP tail + two hardware bytes.
 * The 32-byte ring is aligned, GPIOR0 is its producer index.
 */
.macro MM_UART_RX
 lds r16,_SFR_MEM_ADDR(UCSR0A)
 sbrs r16,RXC0
 rjmp .Lrx_none\@
 mov r0,r16
 in ZL,_SFR_IO_ADDR(GPIOR0)
 subi ZL,lo8(-(net_rx))
 ldi ZH,hi8(net_rx)
 lds r16,_SFR_MEM_ADDR(UDR0)
 st Z+,r16
 andi ZL,31
 out _SFR_IO_ADDR(GPIOR0),ZL
 lds r16,net_rx_tail
 sub r16,ZL
 dec r16
 andi r16,31
 cpi r16,16
 brsh .Lrx_room\@
 cbi _SFR_IO_ADDR(DDRA),7
 clr r16
 sts net_serial+35,r16
 rjmp .Lrx_flow_done\@
.Lrx_room\@:
 WAIT_CYCLES 6
.Lrx_flow_done\@:
 lds r16,net_uart_error
 or r16,r0
 andi r16,(1<<FE0)|(1<<DOR0)|(1<<UPE0)
 sts net_uart_error,r16
 rjmp .Lrx_done\@
.Lrx_none\@:
#ifdef MM_CAMPAIGN_NET
 /* Reopen CTS here after the foreground drains the ring. This is the only
    flow-control writer during campaign polling, so no foreground CLI span
    can delay an equalizing/sync interrupt or race a received byte. */
 lds r16,net_serial+34
 subi r16,5
 cpi r16,2
 brsh .Lrx_inactive\@
 in ZL,_SFR_IO_ADDR(GPIOR0)
 lds r16,net_rx_tail
 sub r16,ZL
 dec r16
 andi r16,31
 cpi r16,16
 brlo .Lrx_pause\@
 sbi _SFR_IO_ADDR(DDRA),7
 ldi r16,1
 sts net_serial+35,r16
 WAIT_CYCLES 11
 rjmp .Lrx_done\@
.Lrx_pause\@:
 cbi _SFR_IO_ADDR(DDRA),7
 clr r16
 sts net_serial+35,r16
 WAIT_CYCLES 10
 rjmp .Lrx_done\@
.Lrx_inactive\@:
 WAIT_CYCLES 25
#else
 WAIT_CYCLES 31
#endif
.Lrx_done\@:
.endm
.macro MM_UART_SAVED
 push r16
 MM_UART_RX
 pop r16
.endm
