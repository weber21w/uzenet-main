/* Project-local UART=3 variant: keep r1 zero before scanout/HUD math.
 * Derived from the shared Uzebox UART service (GPL-3.0-or-later).
 * RX, TX and full-ring paths retain exactly 72 cycles. */
/* UART=3: fixed 72-cycle half-duplex service. Two RX slots, or two TX
 * slots when RX is idle. Only r0,r1,r18,Z are clobbered; mixer owns saves.
 * RX faults are sticky: UPE/FE/DOR bits and bit 7 for software-ring overflow.
 */
#if UART3_PA7_FLOW && ((SOUND_MIXER != MIXER_TYPE_INLINE) || SOUND_CHANNEL_5_ENABLE || (AUDIO_OUT_HSYNC_CYCLES != 226) || (AUDIO_OUT_VSYNC_CYCLES != 226))
#error UART3_PA7_FLOW requires four-channel inline mixing and 226-cycle budgets.
#endif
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
 clr r1
 rjmp .Lrxend\@
.Lfull\@:
 lds r18, uart_rx_faults
 ori r18, 0x80
 sts uart_rx_faults, r18
 clr r1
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
 lds r18,wolf_net_flow_pause
 tst r18
 breq .Luart3_legacy_rx
 rjmp .Luart3_network_flow
.Luart3_legacy_rx:
 nop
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
 lds r18,wolf_net_flow_pause
 tst r18
 breq .Luart3_legacy_tx
 clr r1
 lpm r0,Z
 rjmp .Luart3_network_flow
.Luart3_legacy_tx:
 nop
 uart3_tx_slot /* Including dispatch: 5 + 23 + 6 + 23 = 57. */
 lpm r0, Z
 lpm r0, Z
 lpm r0, Z
 lpm r0, Z
 clr r1
 rjmp .Luart3_done /* Same 15-cycle legacy tail. */
.Luart3_network_flow:
 /* Entered endpoints use one RX/TX slot at 115200 baud. Only pause here;
  * foreground um_flow owns resumption, including deliberate baud holds.
  * reserve includes the negotiated tail and hardware FIFO headroom. */
 lds r18,uart_rx_head
 lds r0,uart_rx_tail
 sub r18,r0
 andi r18,127
 lds ZL,wolf_serial+37
 ldi ZH,127
 sub ZH,ZL
 cp r18,ZH
 brlo .Luart3_network_idle
 sts wolf_serial+35,r1
 cbi _SFR_IO_ADDR(DDRA),7
 rjmp .Luart3_network_pad
.Luart3_network_idle:
 lpm r0,Z
 rjmp .Luart3_network_pad
.Luart3_network_pad:
 .rept 5
 lpm r0,Z
 .endr
 nop
.Luart3_done:
#if UART3_PA7_FLOW
/* Optional open-drain PA7 receive pause, 16 cycles on every path. A nonzero
 * threshold is armed only after custom-mode entry. Foreground resumes after
 * draining; ISR can only pause. Reserve the ESP tail, AVR hardware bytes and
 * one-byte overshoot from the two-slot service. PORTA must already be LOW.
 * Mixer timing must include these 16 cycles; default UART=3 is unchanged. */
.global uart_flow_begin, uart_flow_end
uart_flow_begin:
 lds r18, uart_rx_head
 lds r0, uart_rx_tail
 sub r18, r0
 andi r18, (UART_RX_BUFFER_SIZE-1)
 lds r0, uart_rx_pause_level
 tst r0
 breq .Lflow_disabled
 cp r18, r0
 brlo .Lflow_idle
 cbi _SFR_IO_ADDR(DDRA), PA7
 rjmp uart_flow_end
.Lflow_idle:
 nop
 rjmp uart_flow_end
.Lflow_disabled:
 lpm r0, Z
 rjmp uart_flow_end
uart_flow_end:
#endif
uart_fast_end:
.purgem uart3_rx_body
.purgem uart3_tx_slot
