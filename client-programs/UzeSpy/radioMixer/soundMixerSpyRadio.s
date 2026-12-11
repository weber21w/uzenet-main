/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/

/*
 * UzeNet Radio PCM output mixer.
 *
 * The application fills the bank not currently being played.  This UzeSpy
 * variant retains the kernel's UART=2 half-duplex RX/TX service so chat, game
 * setup and radio packets can share one 115200-baud ESP8266 connection while
 * PCM is playing.
 *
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

//Public variables
.global mixer

.section .bss

mix_buf: 	  .space MIX_BUF_SIZE
mix_pos:	  .space 2
mix_bank: 	  .space 1 ;0=first half,1=second half
mix_block:	  .space 1

sound_enabled:.space 1

.section .init6,"ax",@progbits

/*
 * MIXER_TYPE_CUSTOM is not initialized by uzeboxCore.c.  Initialize the PCM
 * ring before kernel Initialize() enables interrupts in .init8.  AVR init
 * sections fall through, so this deliberately has no RET.
 */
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

;**********************
; Mix sound and process music track
; NOTE: registers r18-r27 are already saved by the caller
;***********************
process_music:
	;Flip mix bank & set target bank adress for mixing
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
	eor	r0,r18
	sts mix_bank,r0
	
	ldi r18,2
	sts mix_block,r18	

	ret


;**********************************
; Optimized sound output (cannot be called during double rate sync)
; NO MIDI
; Destroys: Z,r16,r17
; Cycles: 28
;**********************************
update_sound_buffer_fast:
	lds ZL,mix_pos
	lds ZH,mix_pos+1
			
	ld r16,Z+		;load next sample
	;subi r16,128	;convert to unsigned
	nop
	lds r17,sound_enabled
	sbrs r17,0
	ldi r16,0x80
	sts _SFR_MEM_ADDR(OCR2A),r16 ;output PCM, or silence during SD writes

	;compare+wrap=8 cycles fixed
	ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
	cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
	cpc ZH,r16
	;12

	ldi r16,lo8(mix_buf)
	ldi r17,hi8(mix_buf)
	brlo .+2
	movw ZL,r16

	sts mix_pos,ZL
	sts mix_pos+1,ZH		

	ret ;24+4=28


;************************
; Regular sound output used during hblanks.
; Handles MIDI.
; In: ZL = video phase (1=pre-eq/post-eq, 2=hsync)
; Destroys: ZH
; Cycles: VSYNC = 73
;         HSYNC = 140
;***********************
update_sound:
	push r16
	push r17
	push r18
	push ZL

	lds ZL,mix_pos
	lds ZH,mix_pos+1
			
	ld r16,Z+
	lds r17,sound_enabled
	sbrs r17,0
	ldi r16,0x80
	sts _SFR_MEM_ADDR(OCR2A),r16 ;output PCM, or silence during SD writes

	;compare+wrap=8 cycles fixed
	ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
	cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
	cpc ZH,r16

	ldi r16,lo8(mix_buf)
	ldi r17,hi8(mix_buf)

	brlo .+2
	movw ZL,r16

	sts mix_pos,ZL
	sts mix_pos+1,ZH	


#if UART == 2
	; Kernel-compatible half-duplex UART service (28 cycles fixed).
	; RX wins over TX when both are ready so incoming ESP traffic cannot overrun.
	lds r0,_SFR_MEM_ADDR(UCSR0A)
	sbrs r0,RXC0
	rjmp uart2_tx_check
	rjmp uart2_rx_in

uart2_rx_in:
	ldi ZL,lo8(uart_rx_buf)
	ldi ZH,hi8(uart_rx_buf)
	lds r18,uart_rx_head
	clr r1
	add ZL,r18
	adc ZH,r1
	inc r18
	andi r18,(UART_RX_BUFFER_SIZE-1)
	lds r0,_SFR_MEM_ADDR(UDR0)
	st Z,r0
	sts uart_rx_head,r18
	lpm ZL,Z
	rjmp .
	rjmp uart2_end

uart2_tx_check:
	; An interrupt can arrive between MUL and the caller's CLR r1.
	; Form the pointer without assuming r1 is zero (same six cycles).
	lds r18,uart_tx_tail
	mov ZL,r18
	clr ZH
	subi ZL,lo8(-(uart_tx_buf))
	sbci ZH,hi8(-(uart_tx_buf))
	lds r0,_SFR_MEM_ADDR(UCSR0A)
	lds r16,uart_tx_head
	cp r16,r18
	sbrs r0,UDRE0
	rjmp uart2_tx_wt
	brne uart2_tx_out

uart2_tx_wt:
	nop
	lpm ZL,Z
	lpm ZL,Z
	rjmp uart2_end

uart2_tx_out:
	ld r0,Z
	sts _SFR_MEM_ADDR(UDR0),r0
	inc r18
	andi r18,(UART_TX_BUFFER_SIZE-1)
	sts uart_tx_tail,r18

uart2_end:
#else
	#error UzeSpy radio mixer requires UART=2
#endif

	pop ZL
	pop r18
	pop r17
	pop r16

	;*** Video sync update ***
	sbrc ZL,0								;pre-eq/post-eq sync
	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN	;TCNT1=0xAC
	sbrs ZL,0								
	rjmp .+2
	ret

	ldi ZH,20
	dec ZH
	brne .-4
	rjmp .

	;*** Video sync update ***
	sbrc ZL,1								;hsync
	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN	;TCNT1=0xF0
	sbrs ZL,1								
	rjmp .

	ret 

