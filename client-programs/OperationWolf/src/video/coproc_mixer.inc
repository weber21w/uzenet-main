/* Two fixed 32-cycle RX/TX slots. RX headers are discarded only for a
 * foreground-armed APU_RENDER; GPIOR1:2 count its exact PCM payload length.
 * 275,350 baud produces at most two bytes per scanline. */
.macro cp_slot
 lds r18,_SFR_MEM_ADDR(UCSR0A)
 sbrc r18,RXC0
 rjmp .Lcprx\@
 /* RX is empty. Stream the immutable packet at every available TX slot. */
 sbrs r18,UDRE0
 rjmp .Lcpblocked\@
 lds r18,wolf_cp_tx_at
 cpi r18,84
 brsh .Lcpidle\@
 mov ZL,r18
 ldi ZH,0
 cpi r18,74
 brsh .Lcptxrom\@
 subi ZL,lo8(-(wolf_cp_packet))
 sbci ZH,hi8(-(wolf_cp_packet))
 ld r0,Z
 rjmp .Lcptxwrite\@
.Lcptxrom\@:
 subi ZL,lo8(-(wolf_cp_render-74))
 sbci ZH,hi8(-(wolf_cp_render-74))
 lpm r0,Z
.Lcptxwrite\@:
 sts _SFR_MEM_ADDR(UDR0),r0
 inc r18
 sts wolf_cp_tx_at,r18
 cp_wait 5
 rjmp .Lcpend\@
.Lcpblocked\@:
 cp_wait 4
.Lcpidle\@:
 cp_wait 19
 rjmp .Lcpend\@
.Lcprx\@:
 andi r18,0x1c
 breq .Lcpgood\@
 sts uart_rx_faults,r18
 lds r0,_SFR_MEM_ADDR(UDR0)
 cp_wait 19
 rjmp .Lcpend\@
.Lcpheader\@:
 dec r18
 sts wolf_cp_skip,r18
 mov ZL,r18
 ldi ZH,0
 subi ZL,lo8(-(uart_tx_buf))
 sbci ZH,hi8(-(uart_tx_buf))
 st Z,r0
 cp_wait 6
 rjmp .Lcpend\@
.Lcpgood\@:
 lds r0,_SFR_MEM_ADDR(UDR0)
 lds r18,wolf_cp_skip
 tst r18
 brne .Lcpheader\@
 lds r18,uart_rx_head
 mov ZL,r18
 ldi ZH,hi8(uart_rx_buf)
 st Z,r0
 inc r18
 andi r18,127
 sts uart_rx_head,r18
 in ZL,_SFR_IO_ADDR(GPIOR1)
 in ZH,_SFR_IO_ADDR(GPIOR2)
 sbiw r30,1
 out _SFR_IO_ADDR(GPIOR1),ZL
 out _SFR_IO_ADDR(GPIOR2),ZH
 sbi _SFR_IO_ADDR(GPIOR0),1
.Lcpend\@:
.endm
.macro cp_wait clocks
 .if (\clocks)>=3
 ldi ZH,(\clocks)/3
.Lcpwait\@:
 dec ZH
 brne .Lcpwait\@
 .endif
 .rept (\clocks)%3
 nop
 .endr
.endm
.global WolfCoprocMix
WolfCoprocMix:
 push r18
 mov r1,ZL
 lds r0,uart_rx_head
 lds r18,uart_rx_tail
 cp r0,r18
 brne 1f
 rjmp .Lcpempty
1:mov ZL,r18
 ldi ZH,hi8(uart_rx_buf)
 ld r0,Z
 inc r18
 andi r18,127
 sts uart_rx_tail,r18
 WAIT_NOPS 5
.Lcppublish:
 ldi ZH,128
 lds r18,wolf_audio_loaded
 sbrs r18,0
 mov r0,ZH
 lds r18,ApuDac
 subi r18,128
 add r0,r18
 sts _SFR_MEM_ADDR(OCR2A),r0
 mov r18,r1
 clr r1
 cpi r18,1
 brne 1f
 rjmp .Lcpeq
1:cpi r18,4
 brne 1f
 rjmp .Lcpafter
1:cp_wait 82
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 rjmp .Lcpafter
.Lcpeq:
 cp_wait 17
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 WAIT_NOPS 6
.Lcpafter:
 rcall .Lcpuart
 WAIT_NOPS 6
 pop r18
 ret
.Lcpempty:
 lds r18,wolf_audio_loaded
 lds ZH,uart_rx_faults
 or ZH,r18
 sbic _SFR_IO_ADDR(GPIOR0),1
 sts uart_rx_faults,ZH
 ldi ZH,128
 mov r0,ZH
 rjmp .Lcppublish
.Lcpuart:
 cp_slot
 cp_slot
 ret
.purgem cp_slot
.purgem cp_wait
