#include "../UzenetRadio/radio_uart_config.h"
/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Shared 1-sample/line custom mixer for FujiNet client games that link
 *  UzenetRadio/radio_uart.c. Keeps VSYNC=68 / HSYNC=135 sync timing while
 *  polling UART0 into radio_rx_buf via the cycle-exact 64-cycle radio_rx_slot.
 */

#include <avr/io.h>
#include <defines.h>

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global mix_pos
.global mix_buf
.global mix_bank
.global sound_enabled
.global update_sound
.global mixer

.section .bss

mix_buf:      .space MIX_BUF_SIZE
mix_pos:      .space 2
mix_bank:     .space 1
mix_block:    .space 1
sound_enabled:.space 1

.section .init6,"ax",@progbits

radio_mixer_early_init:
	ldi ZL,lo8(mix_buf)
	ldi ZH,hi8(mix_buf)
	ldi r18,0x80
	ldi r26,lo8(MIX_BUF_SIZE)
	ldi r27,hi8(MIX_BUF_SIZE)
1:
	st Z+,r18
	sbiw r26,1
	brne 1b

	ldi r18,lo8(mix_buf)
	sts mix_pos,r18
	ldi r18,hi8(mix_buf)
	sts mix_pos+1,r18
	clr r18
	sts mix_bank,r18
	sts mix_block,r18

.section .text

process_music:
	lds r0,mix_bank
	tst r0
	brne set_hi_bank
	ldi XL,lo8(mix_buf)
	ldi XH,hi8(mix_buf)
	rjmp end_set_bank
set_hi_bank:
	ldi XL,lo8(mix_buf+MIX_BANK_SIZE)
	ldi XH,hi8(mix_buf+MIX_BANK_SIZE)
end_set_bank:
	ldi r18,1
	eor r0,r18
	sts mix_bank,r0
	ldi r18,2
	sts mix_block,r18
	ret

update_sound_buffer_fast:
	lds ZL,mix_pos
	lds ZH,mix_pos+1
	ld r16,Z+
	nop
	sts _SFR_MEM_ADDR(OCR2A),r16
	ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
	cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
	cpc ZH,r16
	ldi r16,lo8(mix_buf)
	ldi r17,hi8(mix_buf)
	brlo .+2
	movw ZL,r16
	sts mix_pos,ZL
	sts mix_pos+1,ZH
	ret

; Cycles: VSYNC = 68, HSYNC = 135 (matches -DAUDIO_OUT_VSYNC_CYCLES=68 -DAUDIO_OUT_HSYNC_CYCLES=135)
update_sound:
	push r16
	push r17
	push r18
	push ZL

	lds ZL,mix_pos
	lds ZH,mix_pos+1

	ld r16,Z+
	sts _SFR_MEM_ADDR(OCR2A),r16

	ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
	cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
	cpc ZH,r16
	ldi r16,lo8(mix_buf)
	ldi r17,hi8(mix_buf)
	brlo .+2
	movw ZL,r16

	sts mix_pos,ZL
	sts mix_pos+1,ZH

	.rept 12
	rjmp .
	.endr

	pop ZL
	pop r18
	pop r17
	pop r16

	sbrc ZL,0
	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
	sbrs ZL,0
	rjmp .+2
	rjmp radio_rx_twice_tail

	rcall radio_rx_slot

	sbrc ZL,1
	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
	sbrs ZL,1
	rjmp .
	rjmp radio_rx_once_tail

radio_rx_twice_tail:
	rcall radio_rx_slot
radio_rx_once_tail:
	rcall radio_rx_slot
	ret

; Exactly 64 cycles INCLUDING RCALL, matching UzenetRadio/radio_uart.c.
.global radio_rx_slot
radio_rx_slot:
	push r16
	push ZL
	lds r1,_SFR_MEM_ADDR(UCSR0A)
	sbrs r1,RXC0
	rjmp radio_rx_empty
	lds r16,radio_rx_faults
	or r16,r1
	sts radio_rx_faults,r16
	lds ZL,radio_rx_head
	lds ZH,radio_rx_head+1
	lds r0,_SFR_MEM_ADDR(UDR0)
	st Z+,r0
	cpi ZL,lo8(radio_rx_buf+RADIO_RX_BYTES)
	ldi r16,hi8(radio_rx_buf+RADIO_RX_BYTES)
	cpc ZH,r16
	brne radio_rx_no_wrap
	ldi ZL,lo8(radio_rx_buf)
	ldi ZH,hi8(radio_rx_buf)
	lds r16,radio_rx_wrap_epoch
	inc r16
	sts radio_rx_wrap_epoch,r16
	rjmp radio_rx_wrapped
radio_rx_no_wrap:
	WAIT r16,8
radio_rx_wrapped:
	lds r16,radio_rx_tail_slot
	sbrc r16,0
	rjmp radio_rx_tail_second
	lds r16,radio_rx_tail
	cp ZL,r16
	lds r16,radio_rx_tail+1
	cpc ZH,r16
	rjmp radio_rx_tail_compared
radio_rx_tail_second:
	lds r16,radio_rx_tail+2
	cp ZL,r16
	lds r16,radio_rx_tail+3
	cpc ZH,r16
	nop
radio_rx_tail_compared:
	breq radio_rx_full
	sts radio_rx_head,ZL
	sts radio_rx_head+1,ZH
	rjmp radio_rx_done
radio_rx_full:
	lds r16,radio_rx_faults
	ori r16,1
	sts radio_rx_faults,r16
radio_rx_done:
	pop ZL
	pop r16
	ret
radio_rx_empty:
	WAIT ZL,42
	rjmp radio_rx_done
