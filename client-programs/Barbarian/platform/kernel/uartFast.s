/* UART=3: fixed 66-cycle half-duplex service. Two RX slots, or two TX
 * slots when RX is idle. Only r0,r1,r18,Z are clobbered; mixer owns saves.
 * RX faults are sticky: UPE/FE/DOR bits and bit 7 for software-ring overflow.
 */
.macro uart3_rx_body
 andi r18, 0x1c
 lds r0, uart_rx_faults
 or r0, r18
 sts uart_rx_faults, r0
 lds r18, uart_rx_head
 ldi ZL, lo8(uart_rx_buf)
 ldi ZH, hi8(uart_rx_buf)
 clr r1
 add ZL, r18
 adc ZH, r1
 inc r18
 andi r18, (UART_RX_BUFFER_SIZE-1)
 lds r0, _SFR_MEM_ADDR(UDR0)
 lds r1, uart_rx_tail
 cp r18, r1
 breq .Lfull\@
 st Z, r0
 sts uart_rx_head, r18
 nop
 rjmp .Lrxend\@
.Lfull\@:
 lds r0, uart_rx_faults
 ldi r18, 0x80
 or r0, r18
 sts uart_rx_faults, r0
.Lrxend\@:
.endm
.macro uart3_tx_slot
 lds r18, uart_tx_tail
 mov ZL, r18
 ldi ZH, 0
 subi ZL, lo8(-(uart_tx_buf))
 sbci ZH, hi8(-(uart_tx_buf))
 lds r0, _SFR_MEM_ADDR(UCSR0A)
 lds r1, uart_tx_head
 cp r1, r18
 sbrs r0, UDRE0
 rjmp .Ltxwait\@
 brne .Ltxout\@
.Ltxwait\@:
 lpm r0, Z
 lpm r0, Z
 nop
 rjmp .Ltxend\@
.Ltxout\@:
 ld r0, Z
 sts _SFR_MEM_ADDR(UDR0), r0
 inc r18
 andi r18, (UART_TX_BUFFER_SIZE-1)
 sts uart_tx_tail, r18
.Ltxend\@:
.endm
.global uart_fast_begin, uart_fast_end
uart_fast_begin:
 lds r18, _SFR_MEM_ADDR(UCSR0A)
 sbrs r18, RXC0
 rjmp .Luart3_tx
 uart3_rx_body /* first RX: 4 + 28 = 32 cycles */
 lds r18, _SFR_MEM_ADDR(UCSR0A)
 sbrs r18, RXC0
 rjmp .Luart3_empty
 uart3_rx_body
 rjmp .Luart3_done /* 32 + 32 + 2 = 66 */
.Luart3_empty:
 ldi r18, 9
.Luart3_pad:
 dec r18
 brne .Luart3_pad /* 1 + 26 = 27; second empty slot totals 32 */
 rjmp .Luart3_done
.Luart3_tx:
 uart3_tx_slot
 uart3_tx_slot /* 5 + 23 + 23 = 51 */
 lpm r0, Z
 lpm r0, Z
 lpm r0, Z
 lpm r0, Z
 lpm r0, Z /* +15 = 66 */
.Luart3_done:
uart_fast_end:
.purgem uart3_rx_body
.purgem uart3_tx_slot
