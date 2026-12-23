/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
 *  Optimized and trimmed to the bootloader by Sandor Zsuga (Jubatian), 2017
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

;
; Fixed-cycle HSYNC UART service in the former inline mixer slots.
;

#include <avr/io.h>
#include "uart.h"
#include <defines.h>



.global update_sound
.global sound_spos



#ifndef THIN_CLIENT
.section .bss

; 64-byte alignment allows base + index without a carry into ZH.
; Single producer (HSYNC), single consumer (foreground); 63 usable bytes.
.balign 64
.global uart_rx_buf, uart_rx_head, uart_rx_tail, uart_rx_errors
uart_rx_buf:    .space 64
uart_rx_head:   .space 1
.equ uart_rx_tail, _SFR_MEM_ADDR(GPIOR1)
; Sticky BL_UCSRA FE/DOR/UPE bits; bit 0 means ring overflow.
; Timer0 compare B is unused: COM0B and its interrupt are disabled, and
; OCR0A remains the CTC TOP for the video clock. OCR0B is private scratch.
.equ uart_rx_errors, _SFR_MEM_ADDR(OCR0B)
#endif



.equ	sound_spos, RAM_RESERVED + 6 ; At top of RAM above the video bytes



.section .text



;****************************
; Inline sound mixing
; Destroys: Z, r0, r1
; Normal profile: AUDIO_OUT_HSYNC_CYCLES.
; FAST_RX: 134 cycles, including the shared line-counter decrement.
;****************************

update_sound:

#ifdef THIN_CLIENT
	; 15.734 kHz continuous 8-bit unsigned PCM ring buffer (512 B @ audio_buf 0x0C00..0x0DFF),
	; active on ALL 262 scanlines including the 9 VSYNC lines (via bl6_audio_step).
	; OCR0B = rd_pair (0..255), GPIOR0.4 = odd/even byte in pair, ui_ctrl[6] = atomic wr_pair.
	; Also polls UART RX into 128-byte ring @ 0x0980..0x09FF (GPIOR1 = head) every scanline.
	; Exact 134 cycles total (125 before sbi SYNC, +2 sbi, +3 GPIOR2 dec, +4 ret) on ALL paths!
	rcall bl6_audio_step                ; 28 cy exact (OCR2A written at cy 24)
	rcall bl6_rx_poll                   ; 26 cy exact (54)
	ldi   ZL,      21                   ; 1 + 3 + 62 + 4 + 1 = 71 cy -> 125 cy EXACT!
	rcall joypad_wait_loop
	nop
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 cy (127)
	in    ZL,      _SFR_IO_ADDR(GPIOR2) ; 1 cy (128)
	dec   ZL                            ; 1 cy (129)
	out   _SFR_IO_ADDR(GPIOR2), ZL      ; 1 cy (130)
	ret                                 ; 4 cy (134)

; Constant-cycle single PCM sample output to OCR2A (exact 28 cycles including rcall + ret).
; Clobbers ONLY ZL, ZH, r0, r1 (leaves r1 == 0). Called on all 252 HSYNC + 10 VSYNC lines.
.global bl6_audio_step
bl6_audio_step:
	in    ZL,      _SFR_IO_ADDR(OCR0B)  ; 1 cy (rd_pair)
	lds   r0,      ui_ctrl + 6          ; 2 cy (atomic wr_pair)
	cp    ZL,      r0                   ; 1 cy
	breq  audio_empty                   ; 1/2 cy (data: 5, empty: 6)

	; Non-empty path (5 cy):
	ldi   ZH,      hi8(audio_buf)       ; 1 cy (6)
	lsl   ZL                            ; 1 cy (bit 7 -> Carry) (7)
	clr   r1                            ; 1 cy (guarantee r1 == 0 even if FAT mul interrupted) (8)
	adc   ZH,      r1                   ; 1 cy (ZH = 0x0C or 0x0D) (9)
	sbic  _SFR_IO_ADDR(GPIOR0), 4       ; 1/2 cy (even: 11, odd: 10)
	rjmp  audio_odd                     ; 2 cy -> odd at 12

	; Even sample (11 cy):
	sbi   _SFR_IO_ADDR(GPIOR0), 4       ; 2 cy (13)
	ld    r0,      Z                    ; 2 cy (15)
	rjmp  .                             ; 2 cy (17)
	rjmp  audio_out                     ; 2 cy -> audio_out at 19!

audio_odd:                              ; 12 cy
	cbi   _SFR_IO_ADDR(GPIOR0), 4       ; 2 cy (14)
	ldd   r0,      Z + 1                ; 2 cy (16)
	in    ZL,      _SFR_IO_ADDR(OCR0B)  ; 1 cy (17)
	inc   ZL                            ; 1 cy (18)
	out   _SFR_IO_ADDR(OCR0B), ZL       ; 1 cy -> audio_out at 19!

audio_out:                              ; 19 cy
	sts   _SFR_MEM_ADDR(OCR2A), r0      ; 2 cy (21)
	ret                                 ; 4 cy (25 + 3 rcall = 28 cy exact!)

audio_empty:                            ; 6 cy
	ldi   ZH,      0x80                 ; 1 cy (DC mid-rail silence) (7)
	mov   r0,      ZH                   ; 1 cy (8)
	clr   r1                            ; 1 cy (9)
	rcall joypad_wait_ret               ; 7 cy (16)
	nop                                 ; 1 cy (17)
	rjmp  audio_out                     ; 2 cy -> audio_out at 19!

; Constant-cycle UART RX poll into 128-byte ring @ 0x0980..0x09FF (GPIOR1 = head 0..127).
; Guards against overwriting unread data when ring is full (next_head == rx_tail @ 0x0BFF).
; Clobbers ONLY r0, ZL, ZH (preserves r1 == 0). Exact 26 cycles including rcall + ret!
.global bl6_rx_poll
bl6_rx_poll:                            ; rcall = 3 cy
	lds   r0,      _SFR_MEM_ADDR(BL_UCSRA) ; 2 (5)
	sbrs  r0,      BL_RXC               ; 1/2 (6/7)
	rjmp  rx_poll_nop18                 ; 2 (8) -> +18 = 26 cy
	in    ZL,      _SFR_IO_ADDR(GPIOR1) ; 1 (8)
	inc   ZL                            ; 1 (9)
	andi  ZL,      0x7F                 ; 1 (10)
	lds   r0,      cur_buf + 255        ; 2 (12) (rx_tail)
	cp    ZL,      r0                   ; 1 (13)
	breq  rx_poll_nop11                 ; 1/2 (14/15) -> +11 = 26 cy
	out   _SFR_IO_ADDR(GPIOR1), ZL      ; 1 (15) (commit new head)
	dec   ZL                            ; 1 (16) (old head; 0->0xFF -> 0x09FF)
	ori   ZL,      0x80                 ; 1 (17) (0x0980..0x09FF)
	ldi   ZH,      0x09                 ; 1 (18)
	lds   r0,      _SFR_MEM_ADDR(BL_UDR); 2 (20)
	st    Z,       r0                   ; 2 (22)
	ret                                 ; 4 (26)
rx_poll_nop18:
	rcall joypad_wait_ret               ; 7 cy
rx_poll_nop11:
	rcall joypad_wait_ret               ; 7 cy
	ret                                 ; 4 cy

#else

#ifdef FAST_RX
	; VSYNC now generates its own edges. This helper only emits ordinary
	; HSYNC, so neither of the old selectable pulse widths needs a branch.
	; Three fixed-cycle polls fill the old delay slots. Their total
	; duration retains the original rising sync edge.
	rcall Uart_Service
	rcall Uart_Service
#else
	; Combined former mixer (19) and sync delay (39), with identical timing.
	WAIT  ZL,      58

	;--- Video sync update ( 68 cy LOW pulse) ---
	sbic  _SFR_IO_ADDR(GPIOR0), 0
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	;--------------------------------------------
#endif

	; Fixed 33-cycle USART1 receive slot, including r18 preservation.
	; Always drain UDR on reception, even if the software ring is full.
uart_rx_slot:
#ifdef FAST_RX
	rcall Uart_Service
	rcall joypad_wait_ret
	rcall joypad_wait_ret
#else
	push  r18
	lds   r18,     _SFR_MEM_ADDR(BL_UCSRA)
	sbrs  r18,     BL_RXC
	rjmp  uart_rx_empty
	lds   r0,      _SFR_MEM_ADDR(BL_UDR)
	andi  r18,     (1 << BL_FE) | (1 << BL_DOR) | (1 << BL_UPE)
	in    ZL,      _SFR_IO_ADDR(OCR0B)
	or    r18,     ZL
	out   _SFR_IO_ADDR(OCR0B), r18
	rjmp  .                  ; Restore the two cycles saved by IN/OUT
	lds   ZL,      uart_rx_head
	mov   r18,     ZL
	inc   r18
	andi  r18,     63
	in    ZH,      _SFR_IO_ADDR(GPIOR1)
	nop                      ; Keep received/full paths at the original cycle count
	cp    r18,     ZH
	breq  uart_rx_full
	ldi   ZH,      hi8(uart_rx_buf)
	subi  ZL,      lo8(-(uart_rx_buf))
	st    Z,       r0
	sts   uart_rx_head, r18
	rjmp  uart_rx_done
uart_rx_full:
	in    ZL,      _SFR_IO_ADDR(OCR0B)
	ori   ZL,      1
	out   _SFR_IO_ADDR(OCR0B), ZL
	rjmp  .                  ; Full-ring path keeps its original timing too
	rjmp  uart_rx_done
uart_rx_empty:
	WAIT  ZL,      24
uart_rx_done:
	pop   r18
	WAIT  ZL,      33
#endif
uart_rx_slot_end:

	;--- Video sync update (136 cy LOW pulse) ---
#ifndef FAST_RX
	sbic  _SFR_IO_ADDR(GPIOR0), 1
#endif
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	;--------------------------------------------

#ifdef FAST_RX
	; Both the interrupt and browser HSYNC callers consume one normal line.
	; Count here after the sync edge; RET preserves the resulting Z flag.
	in    ZL, _SFR_IO_ADDR(GPIOR2)
	dec   ZL
	out   _SFR_IO_ADDR(GPIOR2), ZL
#endif

	; Done

	ret
#endif /* THIN_CLIENT */

#ifdef FAST_RX
; Fixed 34 cycles including RET. r18 is preserved; no flag result.
; Clobbers r0, Z and arithmetic flags; decrements Y in SPI mode.
; Call with interrupts disabled. SPI
; streaming uses fCPU/2 (16 cycles/byte); every caller spaces writes by
; more than 16 cycles. GPIOR0.5 owns SPI only while payload remains.
.global Uart_Service
Uart_Service:
	push r18
	lds r18, _SFR_MEM_ADDR(BL_UCSRA)
	sbrs r18, BL_RXC
	rjmp fast_rx_empty
	lds r0, _SFR_MEM_ADDR(BL_UDR)
	andi r18, (1 << BL_FE) | (1 << BL_DOR) | (1 << BL_UPE)
	in ZL, _SFR_IO_ADDR(OCR0B)
	or r18, ZL
	out _SFR_IO_ADDR(OCR0B), r18
	sbic _SFR_IO_ADDR(GPIOR0), 5
	rjmp fast_rx_spi
	lds ZL, uart_rx_head
	mov r18, ZL
	inc r18
	andi r18, 63
	in ZH, _SFR_IO_ADDR(GPIOR1)
	cp r18, ZH
	breq fast_rx_full
	ldi ZH, hi8(uart_rx_buf)
	subi ZL, lo8(-(uart_rx_buf))
	st Z, r0
	sts uart_rx_head, r18
fast_rx_return:
	pop r18
	ret
fast_rx_full:
	in ZL, _SFR_IO_ADDR(OCR0B)
	ori ZL, 1
	out _SFR_IO_ADDR(OCR0B), ZL
	rjmp fast_rx_return
fast_rx_spi:
	in ZL, _SFR_IO_ADDR(SPSR)
	in ZL, _SFR_IO_ADDR(SPDR)
	out _SFR_IO_ADDR(SPDR), r0
	sbiw YL, 1
	brne 1f
	cbi _SFR_IO_ADDR(GPIOR0), 5
	rjmp 2f
1:
	WAIT ZL, 3
2:
	WAIT ZL, 1
	rjmp fast_rx_return
fast_rx_empty:
	ldi ZL, 4
	rcall joypad_wait_loop ; 19 cycles including LDI/RCALL
	rjmp fast_rx_return
#endif

#ifdef FAST_RX
; Foreground SPI/UART ownership must not delay the timer interrupt. Wait
; with IRQs enabled through the final 64 cycles of a scanline. Every entry
; phase leaves >=49 cycles after return; the protected call through SEI
; takes at most 38 cycles, leaving room for SEI's following instruction.
; Clobbers r0, Z and arithmetic flags.
.global Uart_Lock
Uart_Lock:
	in r0, _SFR_IO_ADDR(GPIOR2)
	lds ZL, _SFR_MEM_ADDR(TCNT1L)
	lds ZH, _SFR_MEM_ADDR(TCNT1H)
	cpi ZL, lo8(1756)
	sbci ZH, hi8(1756)
	brsh Uart_Lock
	; The ISR reads TCNT1L too, replacing the shared high-byte latch.
	; Retry if it ran during the sample. Loading always advances GPIOR2.
	in ZL, _SFR_IO_ADDR(GPIOR2)
	cp r0, ZL
	brne Uart_Lock
	cli
	ret
#endif

#ifndef THIN_CLIENT
; Nonblocking foreground consumer. C set: r24 is a byte; C clear: empty.
; Clobbers r25, Z (also r0 in FAST_RX loading mode). Foreground calls
; have IRQs enabled. Check uart_rx_errors before accepting a staged image.
.global Uart_Read
Uart_Read:
#ifdef FAST_RX
	; Only loading has short per-line interrupts. Keep normal browser
	; producer ownership unchanged, including its full-frame rasterizer.
	sbis _SFR_IO_ADDR(GPIOR0), 7
	rjmp Uart_Read_Buffered
	rcall Uart_Lock
	rcall Uart_Service
	sei
.global Uart_Read_Buffered
Uart_Read_Buffered:
#endif
	in    ZL,      _SFR_IO_ADDR(GPIOR1)
	lds   r25,     uart_rx_head
	cp    ZL,      r25
	breq  uart_read_empty
	ldi   ZH,      hi8(uart_rx_buf)
	subi  ZL,      lo8(-(uart_rx_buf))
	ld    r24,     Z+      ; The aligned pointer increments the tail for free
	andi  ZL,      63
	out   _SFR_IO_ADDR(GPIOR1), ZL
	sec
uart_read_empty:
	; Empty: equality in CP cleared carry. Received byte: SEC set it.
	ret
#endif
