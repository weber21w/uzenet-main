#include "../radio_uart_config.h"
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
 * The application fills the bank not currently being played.  UART receive is
 * sampled during every regular audio/sync call so ESP8266 traffic does not
 * depend on application polling latency.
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
mix_bank: 	  .space 1 ;monotonic completed-bank epoch
mix_block:	  .space 1

sound_enabled:.space 1

.section .init6,"ax",@progbits

/*
 * MIXER_TYPE_CUSTOM is not initialized by uzeboxCore.c.  Initialize the PCM
 * ring before kernel Initialize() enables interrupts in .init8.  AVR init
 * sections fall through, so this deliberately has no RET.
 */
radio_mixer_early_init:
    /* Announce the DAC clock before Initialize() enables its interrupts.
     * Hardware skips these data words in two cycles without touching I/O. */
    rjmp 99f
    .word 0x4355,0x4848,(0x86 | (RADIO_AUDIO_SAMPLES_PER_LINE << 8))
    .word (0xffff ^ (0x86 | (RADIO_AUDIO_SAMPLES_PER_LINE << 8)))
99:
	ldi ZL,lo8(mix_buf)
	ldi ZH,hi8(mix_buf)
	ldi r18,0x80
	ldi r26,lo8(MIX_BUF_SIZE)
	ldi r27,hi8(MIX_BUF_SIZE)
#if RADIO_HARDWARE_BENCH == 2 || RADIO_HARDWARE_BENCH == 3
    clr r19
#endif
1:
#if RADIO_HARDWARE_BENCH == 2 || RADIO_HARDWARE_BENCH == 3
    ldi r18,64

#if RADIO_HARDWARE_BENCH == 2
    sbrc r19,1
#else
    sbrc r19,0
#endif
    ldi r18,192
    inc r19
#endif
	st Z+,r18
	sbiw r26,1
	brne 1b

	ldi r18,lo8(mix_buf)
	sts mix_pos,r18
	ldi r18,hi8(mix_buf)
	sts mix_pos+1,r18
	clr r18
	sts mix_bank,r18
	ldi r18,88
    sts mix_block,r18

.section .text

;**********************
; Mix sound and process music track
; NOTE: registers r18-r27 are already saved by the caller
;***********************
process_music:
	ret


;**********************************
; Optimized sound output (cannot be called during double rate sync)
; NO MIDI
; Destroys: Z,r16,r17
; Cycles: 24
;**********************************
update_sound_buffer_fast:
	lds ZL,mix_pos
	lds ZH,mix_pos+1
			
	ld r16,Z+		;load next sample
	;subi r16,128	;convert to unsigned
	nop
	sts _SFR_MEM_ADDR(OCR2A),r16 ;output sound byte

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

	ret ;20+4=24


;************************
; Regular sound output used during hblanks.
; Handles MIDI.
; In: ZL = video phase (1=pre-eq/post-eq, 2=hsync)
; Destroys: ZH
; Cycles: PRE/POST = 216, EQ = 221
;         HSYNC = 156
;***********************
update_sound:
	push r16
	push r17
	push r18
	push ZL

	lds ZL,mix_pos
	lds ZH,mix_pos+1
			
	ld r16,Z+
	sts _SFR_MEM_ADDR(OCR2A),r16 ;output sound byte
    ld r16,Z+
    out _SFR_IO_ADDR(GPIOR2),r16
    ld r16,Z+
    out _SFR_IO_ADDR(GPIOR1),r16

    ; Three 264-byte banks: every 88 lines publish a single-byte epoch.
    ; Epoch and wrap branches have fixed budgets, preserving the sync edge.
    ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
    cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
    cpc ZH,r16
    ldi r16,lo8(mix_buf)
    ldi r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16
    lds r16,mix_block
    dec r16
    brne radio_mix_same_bank
    ldi r16,88
    lds r17,mix_bank
    inc r17
    sts mix_bank,r17
    rjmp radio_mix_bank_ready
radio_mix_same_bank:
    WAIT r17,7
radio_mix_bank_ready:
    sts mix_block,r16

	sts mix_pos,ZL
	sts mix_pos+1,ZH	


    pop ZL
    ; Bank publication replaces the old arming prefix; retain two pad cycles.
    WAIT r16,2
    pop r18
    pop r17
    pop r16

    sbrs ZL,0
    rjmp radio_normal_sync
    nop
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    rjmp radio_vertical_arm_tail
radio_normal_sync:
    nop
    nop
    rcall radio_rx_slot
    sbrc ZL,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,1
    rjmp .
radio_vertical_arm_tail:
    ; Arm only after the phase's sync edge. ZH is scratch under this ABI.
    ldi ZH,0xc0
    sbrs ZL,1
    ldi ZH,0x90
    sbrc ZL,2
    ori ZH,0x20
    out _SFR_IO_ADDR(GPIOR0),ZH
    ldi ZH,hi8(RADIO_MID_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BH),ZH
    ldi ZH,lo8(RADIO_MID_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BL),ZH
    ldi ZH,(1<<OCF1B)
    out _SFR_IO_ADDR(TIFR1),ZH
    ldi ZH,(1<<OCIE1A)|(1<<OCIE1B)
    sts _SFR_MEM_ADDR(TIMSK1),ZH
    sbrc ZL,0
    rjmp radio_rx_twice_tail
    sbrc ZL,2
    rjmp radio_rx_once_tail
    ret
radio_rx_twice_tail:
	rcall radio_rx_slot
radio_rx_once_tail:
	rcall radio_rx_slot
	ret

; Exactly 64 cycles INCLUDING RCALL, on empty, data, wrap and full paths.
; r0/r1/ZH are scratch under the hsync_pulse contract; preserve r16 and ZL.
; RXC is checked independently for each of the two slots. Read status before
; UDR so FE/DOR/UPE belong to the byte being consumed. On ring full, drop the
; new byte and latch bit 0, without publishing an overwritten unread slot.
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
	.rept 8
	nop
	.endr
radio_rx_wrapped:
	; Foreground writes the inactive slot, then flips one selector byte.
	; Both selector paths cost 12 cycles, six more than the old masked pair.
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
 


; Half-line PCM for the vertical-sync phases that previously held the sample.
; Same register contract as update_sound, but no sync pin or UART side effects.
.global radio_audio_half
radio_audio_half:
    push r16
    in r16,_SFR_IO_ADDR(GPIOR2)
    sts _SFR_MEM_ADDR(OCR2A),r16
    in r16,_SFR_IO_ADDR(GPIOR1)
    out _SFR_IO_ADDR(GPIOR2),r16
    pop r16
    ret

; Second VSYNC half-line: no sample at the half-line boundary. Schedule the
; third full-line sample 350 timer cycles into this half instead.
.global radio_audio_vertical_half
radio_audio_vertical_half:
    ldi ZH,hi8(RADIO_VERTICAL_THIRD_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BH),ZH
    ldi ZH,lo8(RADIO_VERTICAL_THIRD_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BL),ZH
    ldi ZH,0x90
    sbrc ZL,2
    ori ZH,0x20
    out _SFR_IO_ADDR(GPIOR0),ZH
    ldi ZH,(1<<OCF1B)
    out _SFR_IO_ADDR(TIFR1),ZH
    ldi ZH,(1<<OCIE1A)|(1<<OCIE1B)
    sts _SFR_MEM_ADDR(TIMSK1),ZH
    ret

; Non-rendered ordinary lines need the same third RX opportunity as pixels.
; 116 cycles including vector/dispatch, well before the next sync edge.
; The renderer masks this IRQ and emits PCM/RX inline instead.
.global radio_audio_mid_irq
radio_audio_mid_irq:
    push r0
    in r0,_SFR_IO_ADDR(DATA_PORT)
    push r0
    push r16
    ldi r16,0
    out _SFR_IO_ADDR(DATA_PORT),r16
    in r16,_SFR_IO_ADDR(GPIOR2)
    sts _SFR_MEM_ADDR(OCR2A),r16
    in r16,_SFR_IO_ADDR(SREG)
    push r16
    push r1
    push ZL
    push ZH
    in r16,_SFR_IO_ADDR(GPIOR1)
    out _SFR_IO_ADDR(GPIOR2),r16
    in r16,_SFR_IO_ADDR(GPIOR0)
    sbrc r16,4
    rjmp radio_mid_vertical
    sbrs r16,6
    rjmp radio_mid_disable
    cbi _SFR_IO_ADDR(GPIOR0),6
    ldi r16,hi8(RADIO_THIRD_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BH),r16
    ldi r16,lo8(RADIO_THIRD_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BL),r16
    rjmp radio_mid_rx
radio_mid_vertical:
    sbrs r16,5
    rjmp radio_mid_disable
    cbi _SFR_IO_ADDR(GPIOR0),7
    ldi r16,hi8(RADIO_EQ_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BH),r16
    ldi r16,lo8(RADIO_EQ_COMPARE)
    sts _SFR_MEM_ADDR(OCR1BL),r16
    rjmp radio_mid_done
radio_mid_disable:
    ldi r16,(1<<OCIE1A)
    sts _SFR_MEM_ADDR(TIMSK1),r16
radio_mid_rx:
    sbis _SFR_IO_ADDR(GPIOR0),4
    rcall radio_rx_slot
radio_mid_done:
    pop ZH
    pop ZL
    pop r1
    pop r16
    out _SFR_IO_ADDR(SREG),r16
    pop r16
    pop r0
    out _SFR_IO_ADDR(DATA_PORT),r0
    pop r0
    reti
