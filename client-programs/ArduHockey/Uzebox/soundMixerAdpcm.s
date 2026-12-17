/*
 *  Uzebox Kernel
 *  Copyright (C) 2008 - 2009 Alec Bourque
 *                2017 Sandor Zsuga (Jubatian)
 *                     CunningFellow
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

/* Flash-streaming two-voice 2-bit precedent ADPCM mixer.
 * Sync/UART wrapper derived from the GPLv3 Uzebox inline mixer by
 * Alec Bourque, Sandor Zsuga and CunningFellow. Same 172-cycle HSync slot.
 * Decoding is staggered across scanlines: match effects run at 7,867 Hz, while the
 * crowd runs at 3,933 Hz. The held samples are mixed on every line. VSYNC calls the mixer every other half-line.
 * No PCM banks or foreground refill deadline. r1 is zero on every exit.
 */
#include <avr/io.h>
#include <defines.h>
.global update_sound,process_music,sound_enabled,soccerAudioVoices,soccerAudioPhase,SoccerAudioMixerReturn
.section .bss
sound_enabled: .space 1
soccerAudioPhase: .space 1
soccerAudioVoices: .space 18
.section .text
process_music:
    ret

/* Called before the SDK I/O table and before interrupts are enabled. Keep
 * the inherited DAC level, then approach neutral by one PWM unit per 64 us.
 * A bootloader handoff already at 128 stays there; cold boot ramps from zero.
 * The local SDK shadow subsequently writes 128 rather than resetting to zero.
 */
.section .text.SoccerAudioBoot,"ax",@progbits
.global SoccerAudioBoot,SoccerAudioBootComplete
SoccerAudioBoot:
    lds r24,_SFR_MEM_ADDR(OCR2A)
    ldi r25,(1<<COM2A1)|(1<<WGM21)|(1<<WGM20)
    sts _SFR_MEM_ADDR(TCCR2A),r25
    sbi _SFR_IO_ADDR(DDRD),PD7
    ldi r25,1<<CS20
    sts _SFR_MEM_ADDR(TCCR2B),r25
.LbootRamp:
    cpi r24,128
    breq SoccerAudioBootComplete
    brlo .LbootUp
    dec r24
    rjmp .LbootWrite
.LbootUp:
    inc r24
    nop
.LbootWrite:
    sts _SFR_MEM_ADDR(OCR2A),r24
    ldi r26,lo8(453)
    ldi r27,hi8(453)
.LbootDelay:
    sbiw r26,1
    brne .LbootDelay
    rjmp .LbootRamp
SoccerAudioBootComplete:
    ret
.section .text

/* Each channel path begins at cycle 17. Byte refill, packed-code reuse and
 * stopped paths meet the first sync edge at cycle 59. Code decode/idle then
 * meet at cycle 94; the final sync edge starts at cycle 126. Cycle numbers
 * exclude CALL, as does AUDIO_OUT_HSYNC_CYCLES. Pre/post-EQ has the same total; the no-sync path is one cycle shorter,
 * exactly like the stock inline mixer.
 */
.macro VOICE base,crowd=0
    lds r17,\base+5
    tst r17
    breq .Lrefill\@
    dec r17
    sts \base+5,r17
    lds r16,\base+4
    .if \crowd
    WAIT ZL,21
    .else
    WAIT ZL,15
    .endif
    rjmp .Lready\@
.Lrefill\@:
    lds ZL,\base
    lds ZH,\base+1
    .if \crowd
    mov r16,ZL
    or r16,ZH
    breq .Lstopped\@
    .endif
    lds r16,\base+2
    lds r17,\base+3
    cp ZL,r16
    cpc ZH,r17
    .if \crowd
    breq .Lloop\@
    nop
    rjmp .Lfetch\@
.Lloop\@:
    /* The generated loop ends at the exact initial accumulator/state. */
    ldi ZL,lo8(audio_crowd)
    ldi ZH,hi8(audio_crowd)
.Lfetch\@:
    .else
    breq .Lstopped\@
    .endif
    lpm r16,Z+
    sts \base,ZL
    sts \base+1,ZH
    ldi r17,3
    sts \base+5,r17
.Lready\@:
    .if \crowd
    WAIT ZL,10
    .else
    WAIT ZL,16
    .endif
    sbrc r18,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    mov r17,r16
    andi r17,3
    lsl r17
    lsr r16
    lsr r16
    sts \base+4,r16
    lds r16,\base+7
    ldi ZL,8
    mul r16,ZL
    movw ZL,r0
    clr r1
    add ZL,r17
    adc ZH,r1
    subi ZL,lo8(-(soccerAudioDecode))
    sbci ZH,hi8(-(soccerAudioDecode))
    lpm r0,Z+
    lpm r17,Z
    sts \base+7,r17
    lds r16,\base+6
    add r16,r0
    sts \base+6,r16
    rjmp .Lmix
.Lstopped\@:
    .if \crowd
    WAIT ZL,17
    .else
    WAIT ZL,7
    .endif
    rjmp .Lidle\@
.Lidle\@:
    .if \crowd
    WAIT ZL,10
    .else
    WAIT ZL,16
    .endif
    sbrc r18,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    clr r16
    sts \base+6,r16
    sts \base+7,r16
    clr r1
    WAIT ZL,25
    rjmp .Lmix
.endm

update_sound:
    push r18
    push r17
    push r16
    mov r18,ZL
    lds r16,soccerAudioPhase
    inc r16
    andi r16,3
    sts soccerAudioPhase,r16
    sbrs r16,0
    rjmp .Lvoice0
    sbrc r16,1
    rjmp .LholdCrowd
    VOICE soccerAudioVoices+9,1
.Lvoice0:
    nop
    VOICE soccerAudioVoices
.LholdCrowd:
    WAIT ZL,41
    sbrc r18,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    WAIT ZL,31
    rjmp .Lmix
.Lmix:
    lds r16,soccerCrowdGain
    lds r17,soccerAudioVoices+15
    mulsu r17,r16
    mov r17,r1
    clr r1
    lds r16,soccerAudioVoices+6
    asr r16
    add r16,r17
    subi r16,0x80
    sts _SFR_MEM_ADDR(OCR2A),r16
    pop r16
    pop r17
    WAIT ZL,13
    sbrc r18,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    WAIT ZL,9

	lds   r0,      _SFR_MEM_ADDR(UCSR0A)	;2
	sbrs  r0,      RXC0			;3/4 Rx Data in?
	rjmp  uart2_tx_check			;5 No? See if we can Tx
	rjmp  uart2_rx_in			;6 Yes? Skip Tx to keep up with Rx

uart2_rx_in:					;6
	ldi   ZL,    lo8(uart_rx_buf)		;7
	ldi   ZH,    hi8(uart_rx_buf)		;8
	lds   r18,   uart_rx_head		;10

	clr   r1				;11 keep AVR zero register valid for Mode 22
	add   ZL,    r18			;12
	adc   ZH,    r1			;13
	inc   r18				;14
	andi  r18,   (UART_RX_BUFFER_SIZE - 1)	;15 Wrap

	lds   r0,    _SFR_MEM_ADDR(UDR0)	;17
	st    Z,     r0				;19
	sts   uart_rx_head, r18			;21
	lpm   ZL,    Z				;24 ...
	rjmp  .					;26 ...
	rjmp  uart2_end				;28

uart2_tx_check:					;5
	ldi   ZL,    lo8(uart_tx_buf)		;6
	ldi   ZH,    hi8(uart_tx_buf)		;7
	lds   r18,   uart_tx_tail		;9
	clr   r1				;10 Mode 22 needs r1=0 after nested HSYNC
	add   ZL,    r18			;11
	adc   ZH,    r1			;12

	; r0 still contains UCSR0A from the common entry. Keep r1 zero and avoid
	; r16/r17, which the inline mixer has already restored by this point.
	sbrs  r0,    UDRE0			;13/14 Data can be sent?
	rjmp  uart2_tx_not_ready		;15
	lds   r0,    uart_tx_head		;16
	cp    r0,    r18			;17 Is there any data in the buffer to send?
	breq  uart2_tx_empty			;19 when empty, 18 when data present

uart2_tx_out:					;18
	ld    r0,    Z				;20
	sts   _SFR_MEM_ADDR(UDR0), r0		;22
	inc   r18				;23
	andi  r18,   (UART_TX_BUFFER_SIZE - 1)	;24 Wrap
	sts   uart_tx_tail, r18			;26
	rjmp  uart2_end				;28

uart2_tx_empty:					;19
	lpm   ZL,    Z				;22
	rjmp  .					;24
	rjmp  .					;26
	rjmp  uart2_end				;28

uart2_tx_not_ready:				;15
	lpm   ZL,    Z				;18
	lpm   ZL,    Z				;21
	lpm   ZL,    Z				;24
	rjmp  .					;26
	rjmp  uart2_end				;28

uart2_end:					;28

    pop r18
SoccerAudioMixerReturn:
    ret
#include "Generated/AudioDecode.inc"
