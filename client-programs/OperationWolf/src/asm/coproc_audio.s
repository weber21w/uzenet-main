/* Optional local audio backend. Same NES cues/events, oversampled ESP APU.
 * The RX ring is PCM only while offline; network entry ends this mode first.
 * 3.58 Mbps is used for the write-only initialization burst; steady PCM
 * runs at 275,350 bps for the fixed two-slot scanline receiver.
 * No SPI or blocking serial I/O in an interrupt. GPL-3.0-or-later. */
#include <avr/io.h>
.section .data
.global wolf_coproc_mode
/* Fits the existing gap before the aligned palette: no added static SRAM.
 * 0=unprobed, 1=enhanced, 2=unavailable/fault, 4=suspended for network. */
wolf_coproc_mode: .byte 0
.section .text.wolf_coproc_constants,"ax",@progbits
.Lcp_open:
 .byte 165,1,1,0,8,0,153,158,54,0,1,1,6,0,58
.Lcp_config:
 .byte 165,120,0,5,24,0
 /* Four voices; 2x synthesis at 15,734 Hz output, mono U8, soft clip. */
 .byte 4,2,0,2
 .long 15734,31468
 .word 0
 .byte 255,0,3,220,250,0,0,0
 .word 0
 /* Write-only bootstrap burst ends by restoring the scanline-safe rate. */
 .byte 165,20,0,5,8,0
 .long 275350
 .long 0
.Lcp_envelope:
 .byte 165,121,0,5,68,0
.global wolf_cp_render
wolf_cp_render:
 .byte 165,122,0,4,4,0,6,1,255,0
.Lcp_header_expected:
 .byte 0,1,6,1,10,4,0,240,165
.Lcp_noise:
 /* 2^32 * min(NES noise clock / (4*15734),1); top rates saturate. */
 .word 65535,65535,65535,65535,58241,38827,29120,23296
 .word 18453,14675,9809,7337,4892,3669,1833,916
.section .text.wolf_coproc,"ax",@progbits
.balign 2
.global WolfCoprocInit,WolfCoprocStop,WolfCoprocFrame,WolfCoprocService
.Lcp_uart:
 sts _SFR_MEM_ADDR(UCSR0B),r1
 sts uart_rx_head,r1
 sts uart_rx_tail,r1
 sts uart_rx_faults,r1
 sts uart_tx_head,r1
 sts uart_tx_tail,r1
 ori r22,(1<<TXC0)
 sts _SFR_MEM_ADDR(UCSR0A),r22
 sts _SFR_MEM_ADDR(UBRR0H),r1
 sts _SFR_MEM_ADDR(UBRR0L),r24
 ldi r24,6
 sts _SFR_MEM_ADDR(UCSR0C),r24
 ldi r24,(1<<RXEN0)|(1<<TXEN0)
 sts _SFR_MEM_ADDR(UCSR0B),r24
 ret
.Lcp_break:
 cbi _SFR_IO_ADDR(DDRA),7
 cbi _SFR_IO_ADDR(GPIOR0),0
 cbi _SFR_IO_ADDR(GPIOR0),1
 sts _SFR_MEM_ADDR(UCSR0B),r1
 cbi _SFR_IO_ADDR(PORTD),1
 sbi _SFR_IO_ADDR(DDRD),1
 rcall .Lcp_delay
 sbi _SFR_IO_ADDR(PORTD),1
 /* Allow the module's BREAK handler to return to binary-idle before a
  * new probe. These two 3 ms waits never run during active combat. */
 rcall .Lcp_delay
 rjmp .Lcp_delay
.Lcp_delay:
 ldi r24,lo8(21478)
 ldi r25,hi8(21478)
1:sbiw r24,1
 brne 1b
 ret
.Lcp_settle:
 /* ESP-12F baud handoff can take the full 15 ms after the old-rate reply. */
 ldi r17,5
1:rcall .Lcp_delay
 dec r17
 brne 1b
 ret
.Lcp_rom:
 movw r30,r28
 lpm r24,Z+
 movw r28,r30
 call UartSendChar
 dec r17
 brne .Lcp_rom
.Lcp_drain:
 lds r24,uart_tx_head
 lds r25,uart_tx_tail
 cp r24,r25
 brne .Lcp_drain
 lds r24,_SFR_MEM_ADDR(UCSR0A)
 sbrs r24,TXC0
 rjmp .Lcp_drain
 ret
.Lcp_read:
 push r16
 push r17
 ldi r16,lo8(30000)
 ldi r17,hi8(30000)
1:call UartReadChar
 sbrs r25,7
 rjmp 2f
 subi r16,1
 sbci r17,0
 brne 1b
2:pop r17
 pop r16
 ret
WolfCoprocInit:
 lds r24,wolf_coproc_mode
 cpi r24,1
 brne .+2
 rjmp .Lcp_init_return
 cpi r24,2
 brne .+2
 rjmp .Lcp_init_return
 lds r24,wolf_net_state
 tst r24
 breq .+2
 rjmp .Lcp_init_return
 push r16
 push r17
 push r28
 push r29
 rcall .Lcp_break
 ldi r24,185
 ldi r22,0
 rcall .Lcp_uart
 sbi _SFR_IO_ADDR(DDRA),7
 ldi r28,lo8(.Lcp_open)
 ldi r29,hi8(.Lcp_open)
 ldi r17,15
 rcall .Lcp_rom
 /* Full capability reply leaves at 9600 before the requested fast baud.
  * Reading it here avoids any high-speed reply in the scanline receiver. */
 ldi r28,lo8(wolf_cp_packet)
 ldi r29,hi8(wolf_cp_packet)
 ldi r17,27
 clr r16
1:rcall .Lcp_read
 sbrc r25,7
 rjmp .Lcp_init_fail
 st Y+,r24
 eor r16,r24
 ldi r18,8
2:lsr r16
 brcc 3f
 ldi r24,140
 eor r16,r24
3:dec r18
 brne 2b
 dec r17
 brne 1b
 tst r16
 breq .+2
 rjmp .Lcp_init_fail
 lds r24,wolf_cp_packet
 cpi r24,165
 breq .+2
 rjmp .Lcp_init_fail
 lds r24,wolf_cp_packet+1
 cpi r24,129
 breq .+2
 rjmp .Lcp_init_fail
 lds r24,wolf_cp_packet+4
 cpi r24,20
 breq .+2
 rjmp .Lcp_init_fail
 lds r24,wolf_cp_packet+9
 sbrs r24,1
 rjmp .Lcp_init_fail
 /* 3,579,545 bps: write-only APU config, followed by SET_BAUD. */
 ldi r24,0
 ldi r22,2
 rcall .Lcp_uart
 rcall .Lcp_settle
 ldi r28,lo8(.Lcp_config)
 ldi r29,hi8(.Lcp_config)
 ldi r17,44
1:movw r30,r28
 lpm r24,Z+
 movw r28,r30
2:lds r25,_SFR_MEM_ADDR(UCSR0A)
 sbrs r25,UDRE0
 rjmp 2b
 ldi r25,(1<<TXC0)|(1<<U2X0)
 sts _SFR_MEM_ADDR(UCSR0A),r25
 sts _SFR_MEM_ADDR(UDR0),r24
 dec r17
 brne 1b
 rcall .Lcp_drain
 ldi r24,12
 ldi r22,2
 rcall .Lcp_uart
 rcall .Lcp_settle
 ldi r30,lo8(.Lcp_envelope)
 ldi r31,hi8(.Lcp_envelope)
 ldi r26,lo8(wolf_cp_packet)
 ldi r27,hi8(wolf_cp_packet)
 ldi r24,6
1:lpm r25,Z+
 st X+,r25
 dec r24
 brne 1b
 sts uart_rx_tail,r1
 sts uart_rx_head,r1
 sts uart_rx_faults,r1
 out _SFR_IO_ADDR(GPIOR1),r1
 out _SFR_IO_ADDR(GPIOR2),r1
 sts wolf_cp_skip,r1
 ldi r24,84
 sts wolf_cp_tx_at,r24
 ldi r24,1
 sts wolf_coproc_mode,r24
 sbi _SFR_IO_ADDR(GPIOR0),0
 cbi _SFR_IO_ADDR(GPIOR0),1
 rcall WolfCoprocFrame
 rjmp .Lcp_init_done
.Lcp_init_fail:
 rcall .Lcp_fallback
.Lcp_init_done:
 pop r29
 pop r28
 pop r17
 pop r16
.Lcp_init_return:
 ret
.global WolfCoprocFallback
WolfCoprocFallback:
.Lcp_fallback:
 cbi _SFR_IO_ADDR(GPIOR0),0
 cbi _SFR_IO_ADDR(GPIOR0),1
 sts _SFR_MEM_ADDR(UCSR0B),r1
 cbi _SFR_IO_ADDR(DDRA),7
 ldi r24,2
 sts wolf_coproc_mode,r24
 ret
WolfCoprocStop:
 push r24
 push r25
 lds r24,wolf_coproc_mode
 andi r24,3
 breq 1f
 rcall .Lcp_break
 cbi _SFR_IO_ADDR(DDRA),7
 ldi r24,4
 sts wolf_coproc_mode,r24
 sts wolf_cp_packet+75,r1
 sts wolf_cp_packet,r1
1:pop r25
 pop r24
 ret
/* Convert a complete native frame at the 60 Hz publication boundary.
 * SRAM/ROM only; nested scanline interrupts keep their fixed timing. */
WolfCoprocFrame:
 sbic _SFR_IO_ADDR(GPIOR0),0
 rjmp 1f
 ret
1:lds r24,wolf_cp_tx_at
 cpi r24,84
 breq .+2
 rjmp .Lcp_fallback
 push r16
 push r17
 push r28
 push r29
 ldi r28,lo8(wolf_cp_packet+6)
 ldi r29,hi8(wolf_cp_packet+6)
 ldi r30,lo8(wolf_audio_frame)
 ldi r31,hi8(wolf_audio_frame)
 ldi r17,0
.Lcp_voice:
 ldi r24,1
 st Y+,r24
 st Y+,r17
 ldi r24,1
 cpi r17,2
 brlo 1f
 mov r24,r17
1:st Y+,r24
 ld r20,Z+
 ld r21,Z+
 ld r22,Z+
 ldi r23,128
 cpi r17,2
 breq .Lcp_tri
 cpi r17,3
 breq .Lcp_noise_voice
 ld r23,Z+
 rjmp .Lcp_pitch
.Lcp_tri:
 tst r22
 breq 1f
 ldi r22,16
1:rjmp .Lcp_pitch
.Lcp_noise_voice:
 /* Source is the noise amplitude/reload/mode triple, not a DDS word. */
 mov r22,r20
 lsl r22
 andi r23,0
 mov r16,r21
 ldi r30,lo8(.Lcp_noise)
 ldi r31,hi8(.Lcp_noise)
 lds r24,wolf_audio_frame+13
 andi r24,15
 lsl r24
 add r30,r24
 adc r31,r1
 clr r18
 clr r19
 lpm r20,Z+
 lpm r21,Z+
 rjmp .Lcp_record
.Lcp_pitch:
 /* u16 native DDS step -> u32 phase per 2x-oversampled APU sample. */
 clr r18
 clr r19
 lsr r21
 ror r20
 ror r19
.Lcp_record:
 st Y+,r23
 st Y+,r1
 st Y+,r1
 st Y+,r22
 st Y+,r1
 st Y+,r18
 st Y+,r19
 st Y+,r20
 st Y+,r21
 ldi r24,1
 cpi r17,3
 breq 2f
 lds r25,wolf_audio_frame+15
 mov r16,r17
1:lsr r25
 dec r16
 brpl 1b
 brcc 2f
 ori r24,4
2:st Y+,r24
 ldi r24,15
 st Y+,r24
 st Y+,r1
 st Y+,r1
 inc r17
 cpi r17,4
 brsh .+2
 rjmp .Lcp_voice
 ldi r24,5
 st Y+,r24
 ldi r24,3
 st Y+,r24
 ldi r24,7
 st Y+,r24
 ldi r24,3
 lds r25,wolf_audio_frame+13
 sbrc r25,7
 ldi r24,65
 st Y,r24
 ldi r24,1
 sts wolf_audio_ready,r24
 pop r29
 pop r28
 pop r17
 pop r16
.Lcp_frame_return:
 ret
/* Scanline service transmits the immutable packet without foreground gaps.
 * Foreground checks errors; network entry disables this backend first. */
WolfCoprocService:
 sbic _SFR_IO_ADDR(GPIOR0),0
 rjmp 3f
 ret
3: lds r24,uart_rx_faults
 tst r24
 breq 2f
 rjmp .Lcp_fallback
2:ret

/* Foreground scene handoff, with native audio already muted and scanout off.
 * Drain the bounded old reply, discard its samples and re-arm first-byte
 * startup. Counter timeout also handles a removed or stalled module. */
.global WolfCoprocFlush
WolfCoprocFlush:
 sbic _SFR_IO_ADDR(GPIOR0),0
 rjmp 1f
 ret
1:push r16
 call GetVsyncCounter
 mov r16,r24
.Lcp_flush_wait:
 lds r24,uart_rx_faults
 tst r24
 brne .Lcp_flush_fail
 rcall .Lcp_remaining
 brne .Lcp_flush_more
 lds r24,wolf_cp_tx_at
 cpi r24,84
 breq .Lcp_flush_done
.Lcp_flush_more:
 call GetVsyncCounter
 sub r24,r16
 cpi r24,3
 brlo .Lcp_flush_wait
.Lcp_flush_fail:
 rcall .Lcp_fallback
.Lcp_flush_done:
 lds r24,uart_rx_head
 sts uart_rx_tail,r24
 cbi _SFR_IO_ADDR(GPIOR0),1
 pop r16
 ret

/* Publish the previously prepared packet on the SAME 60 Hz boundary as the
 * native hot frame. Constant launch phase avoids FIFO drift when game work
 * takes different amounts of foreground time in alternate fields. */
.global WolfCoprocTick
WolfCoprocTick:
 sbic _SFR_IO_ADDR(GPIOR0),0
 rjmp 1f
 ret
1:lds r24,uart_rx_faults
 tst r24
 brne .Lcp_tick_fail
 lds r24,wolf_cp_tx_at
 cpi r24,84
 brne .Lcp_tick_fail
 rcall .Lcp_remaining
 brne .Lcp_tick_fail
 sbis _SFR_IO_ADDR(GPIOR0),1
 rjmp .Lcp_tick_publish
 ldi r26,lo8(uart_tx_buf+1)
 ldi r27,hi8(uart_tx_buf+1)
 ldi r30,lo8(.Lcp_header_expected)
 ldi r31,hi8(.Lcp_header_expected)
 ldi r18,9
1:ld r24,X+
 lpm r25,Z+
 cp r24,r25
 brne .Lcp_tick_fail
 dec r18
 brne 1b
.Lcp_tick_publish:
 ldi r24,10
 sts wolf_cp_skip,r24
 ldi r24,6
 out _SFR_IO_ADDR(GPIOR1),r24
 ldi r24,1
 out _SFR_IO_ADDR(GPIOR2),r24
 sts wolf_cp_tx_at,r1
 ret
.Lcp_tick_fail:
 rjmp .Lcp_fallback

.Lcp_remaining:
 in r0,_SFR_IO_ADDR(SREG)
 cli
 in r24,_SFR_IO_ADDR(GPIOR1)
 in r25,_SFR_IO_ADDR(GPIOR2)
 out _SFR_IO_ADDR(SREG),r0
 or r24,r25
 ret
