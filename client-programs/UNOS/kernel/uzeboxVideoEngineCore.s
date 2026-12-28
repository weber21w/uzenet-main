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
	V2 Changes:
	-Sprite engine
	-Reset console with joypad
	-ReadJoypad() now return int instead of char
	-NTSC timing more accurate
	-Use of conditionals (see defines.h)
	-Many small improvements

	V3 Changes:
	-Major Refactoring: All video modes in their own files
	-New video modes: 3,4,6,7,8
	-EEPROM functions
	-Assembly functions in their own sections to save flash
	-Added Vsync User callback
	-UART Receive buffer & functions
	-Color burst offset control
*/

#include <avr/io.h>
#include "defines.h"
#if UOS_REMOTE
#include "../remote/uart_rx.inc"
#endif


#define addr 0
#define tileIndex 2

;Public methods
.global TIMER1_COMPA_vect
.global TIMER1_COMPB_vect
.global SetTile
.global SetFont
.global RestoreTile
.global LoadMap
.global ClearVram
.global CopyTileToRam
.global GetVsyncFlag
.global ClearVsyncFlag
.global SetTileTable
.global SetFontTable
.global SetTileMap
.global ReadJoypad
#if SNES_MOUSE == 1 && !defined(NO_EXT_JOYPAD)
.global ReadJoypadExt
#endif
.global BlitSprite
#ifndef NO_EEPROM
.global WriteEeprom
.global ReadEeprom
#endif
.global WaitUs
.global SetSpritesTileTable
#ifndef NO_BOOT_COLOR_ADJUST
.global SetColorBurstOffset
#endif
.global SetUserPreVsyncCallback
.global SetUserPostVsyncCallback
.global UartInitRxBuffer
.global SetFontTilesIndex

;Public variables
.global curr_frame
.global sync_pulse
.global sync_phase
.global curr_field
.global tile_table_lo
.global tile_table_hi
.global burstOffset
.global vsync_phase
.global joypad1_status_lo
.global joypad2_status_lo
.global render_lines_count
#if SNES_MOUSE == 1 && !defined(NO_EXT_JOYPAD)
.global joypad1_status_hi
.global joypad2_status_hi
#endif


;*** IMPORTANT ***
;Some video modes MUST have some variables aligned on a 8-bit boudary.
;This is done by putting uzeboxVideoEngineCore.o as first in the linking 
;phase and insure a location of 0x100.
#include VMODE_ASM_SOURCE

.section .bss
	.align 1

	sync_phase:  .byte 1 ;0=pre-eq, 1=eq, 2=post-eq, 3=hsync, 4=vsync
	sync_pulse:	 .byte 1
	vsync_flag:  .byte 1	;set 30 hz
	curr_field:	 .byte 1	;0 or 1, changes at 60hz
	curr_frame:  .byte 1	;odd or even frame

	vsync_phase:    .byte 1

	pre_vsync_user_callback:  .word 1 ;pointer to function
	post_vsync_user_callback: .word 1 ;pointer to function

	; 0 disables Mode 3 completely while the DAC is black; nonzero keeps the
	; fixed compile-time raster geometry. This avoids the unstable runtime
	; partial-height Mode 3 path used in pass117.
	render_lines_count: .byte 1

	tile_table_lo:	.byte 1
	tile_table_hi:	.byte 1


	#if VRAM_ADDR_SIZE == 1
		font_tile_index:.byte 1 
	#endif 

	;last read results of joypads
	joypad1_status_lo:	.byte 1
						.byte 1
#if SNES_MOUSE == 1 && !defined(NO_EXT_JOYPAD)
	joypad1_status_hi:	.byte 1
						.byte 1
#endif

	joypad2_status_lo:	.byte 1
						.byte 1
#if SNES_MOUSE == 1 && !defined(NO_EXT_JOYPAD)
	joypad2_status_hi:	.byte 1
						.byte 1
#endif


	burstOffset:		.byte 1



.section .text
	
	sync_func_vectors:	.word pm(do_pre_eq)
						.word pm(do_eq)
						.word pm(do_post_eq)
						.word pm(do_hsync)


;************
; HSYNC
;************
do_hsync:
	cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ; HDRIVE sync pulse low
	ldi ZL,2
	rjmp .
	call update_sound ; inline mixer raises sync at 136 clocks

	; Set HDRIVE to normal rate
	ldi ZL,hi8(HDRIVE_CL)
	sts _SFR_MEM_ADDR(OCR1AH),ZL
	
	ldi ZL,lo8(HDRIVE_CL)
	sts _SFR_MEM_ADDR(OCR1AL),ZL

	ldi ZL,SYNC_PHASE_PRE_EQ
	ldi ZH,SYNC_PRE_EQ_PULSES
	rcall update_sync_phase

#if defined(UZEOS_SPI_ARBITER)
	/* UNOS owns SPI. Raise the framebuffer claim three normal scanlines before
	 * the first active line, but only while rendering is enabled. Foreground
	 * transfers are chunked and close before active scanout begins. */
	lds ZH,render_lines_count
	tst ZH
	breq 9f
	lds ZH,sync_pulse
	cpi ZH,(SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+2)
	brne 9f
	ldi ZH,1
	sts uos_spi_video_request,ZH
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	/* Release PA7 open-drain HIGH 3 scanlines (190 us) before active pixel 0 so
	 * any in-flight 1.79 Mbps ESP8266 burst drains completely during blanking. */
	cbi _SFR_IO_ADDR(DDRA),PA7
#endif
9:
#endif

	sbrs ZL,0
	rcall render

	sbrs ZL,0
	rjmp not_vsync

	;invoke vsync stuff
	
	;push C-call registers
	push r18
	push r19
	push r20
	push r21
	push r22
	push r23
	push r24
	push r25
	push r26
	push r27

	sei ;must enable ints for hsync pulses
	clr r1
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	rcall .Leq_uart_drain_save
#endif

	;process user pre callback
	lds ZL,pre_vsync_user_callback+0
	lds ZH,pre_vsync_user_callback+1
	cp  ZL,r1
	cpc ZH,r1
	breq .+2 
	icall

	;invoke stuff the video mode may have to do
	call VideoModeVsync	

	;refresh buttons states
	#if CONTROLLERS_VSYNC_READ == 1
		call ReadControllers
	#endif 
	
	#if SNES_MOUSE == 1
		call ProcessMouseMovement
	#endif

	;process music (music, envelopes, etc)
	call MixSound
	clr r1
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	rcall .Leq_uart_drain_save
#endif

	;process user post callback
	lds ZL,post_vsync_user_callback+0
	lds ZH,post_vsync_user_callback+1
	cp  ZL,r1
	cpc ZH,r1
	breq .+2 
	icall

	pop r27
	pop r26
	pop r25
	pop r24
	pop r23
	pop r22
	pop r21
	pop r20
	pop r19
	pop r18

not_vsync:
#if UOS_REMOTE
	call UosUartBlank
#elif UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	rcall .Leq_uart_drain_save
#endif
	ret


;**** RENDER ****
render:
	push ZL

	; Black-load fast path. Normal video pays exactly three extra cycles here;
	; Mode 3's fixed entry delay is shortened by the same three cycles. A zero
	; count skips the entire renderer without changing its geometry.
	lds ZL,render_lines_count
	tst ZL
	breq render_end

	lds ZL,sync_pulse
	cpi ZL,SYNC_HSYNC_PULSES-FIRST_RENDER_LINE
	brsh render_end

	cpi ZL,SYNC_HSYNC_PULSES-FIRST_RENDER_LINE-FRAME_LINES
	brlo render_end

#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	/* push_loop (203 clks) + sub_video_mode_uzos prologue pushes entry gap past
	 * 336 clks at 1.79 Mbps; drain one byte here before saving r1..r29. */
	rcall .Leq_uart_drain_save
#endif

	;push r1-r29
	ldi ZL,29
	clr ZH
push_loop:
	ld r0,Z	;load value from register file
	push r0
	dec ZL
	brne push_loop	

	call VMODE_FUNC

	;pop r1-r29
	ldi ZL,1
	clr ZH
pop_loop:
	pop r0
	st Z+,r0 ;store value to register file
	cpi ZL,30
	brlo pop_loop	
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	sbi _SFR_IO_ADDR(DDRA),PA7
#endif

/*

	push r1
	push r2
	push r3
	push r4
	push r5

	push r6
	push r7
	push r8
	push r9

	push r10
	push r11
	push r12
	push r13

	push r14
	push r15
	push r16
	push r17

	push r18
	push r19
	push r20
	push r21

	push r22
	push r23
	push r24
	push r25

	push XL
	push XH
	push YL
	push YH 
	
	call VMODE_FUNC

	pop YH
	pop YL
	pop XH
	pop XL

	pop r25
	pop r24
	pop r23
	pop r22

	pop r21
	pop r20
	pop r19
	pop r18

	pop r17
	pop r16
	pop r15
	pop r14

	pop r13
	pop r12
	pop r11
	pop r10

	pop r9
	pop r8
	pop r7
	pop r6

	pop r5
	pop r4
	pop r3
	pop r2
	pop r1
*/

render_end:
	pop ZL
	ret





;***************************************************************************
; Video sync interrupt
; 4 cycles to invoke 
;
;***************************************************************************
TIMER1_COMPA_vect:
/*
	push ZH;2
	push ZL;2

	;save flags & status register
	in ZL,_SFR_IO_ADDR(SREG);1
	push ZL ;2		

	;Read timer offset since rollover to remove cycles 
	;and conpensate for interrupt latency.
	;This is nessesary to eliminate frame jitter.

	lds ZL,_SFR_MEM_ADDR(TCNT1L)
	subi ZL,0x0e ;MIN_INT_LATENCY

	cpi ZL,1
	brlo .		;advance PC to next instruction

	cpi ZL,2
	brlo .		;advance PC to next instruction

	cpi ZL,3
	brlo .		;advance PC to next instruction

 	cpi ZL,4
	brlo .		;advance PC to next instruction

	cpi ZL,5
	brlo .		;advance PC to next instruction

	cpi ZL,6
	brlo .		;advance PC to next instruction

	cpi ZL,7
	brlo .		;advance PC to next instruction
	
	cpi ZL,8
	brlo .		;advance PC to next instruction

	cpi ZL,9
	brlo .		;advance PC to next instruction
*/

	push ZH;2
	push ZL;2

	;save flags & status register
	in ZL,_SFR_IO_ADDR(SREG);1
	push ZL ;2		

	;Read timer offset since rollover to remove cycles 
	;and conpensate for interrupt latency.
	;This is nessesary to eliminate frame jitter.

	lds ZL,_SFR_MEM_ADDR(TCNT1L)
	subi ZL,0x0e ;MIN_INT_LATENCY

	ldi ZH,1
latency_loop:
	cp ZL,ZH
	brlo .		;advance PC to next instruction	
	inc ZH
	cpi ZH,10
	brlo latency_loop

	rcall sync

	pop ZL
	out _SFR_IO_ADDR(SREG),ZL
	pop ZL
	pop ZH
	reti


;***************************************************
; Composite SYNC
;***************************************************

sync:
	push r0
	push r1
			
	ldi ZL,lo8(sync_func_vectors)	
	ldi ZH,hi8(sync_func_vectors)

	lds r0,sync_phase
	lsl r0 ;*2
	clr r1
	
	add ZL,r0
	adc ZH,r1
	
	lpm r0,Z+
	lpm r1,Z
	movw ZL,r0

	icall	;call sync functions

	pop r1
	pop r0
	ret

;*************************************************
; Interrupt that set the sync signal back to .3v
; WIP
;*************************************************
/*
TIMER1_COMPB_vect:
	push ZL

	;save flags & status register
	in ZL,_SFR_IO_ADDR(SREG);1
	push ZL ;2	

	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;68
	lds ZL, _SFR_MEM_ADDR(TIMSK1)
	andi ZL,~(1<<OCIE1B)
	sts _SFR_MEM_ADDR(TIMSK1),ZL ;stop generate interrupt on match
	
	pop ZL
	out _SFR_IO_ADDR(SREG),ZL	
	
	pop ZL
	reti

up_pulse:
	;set sync generator counter on TIMER1
	sts _SFR_MEM_ADDR(OCR1BH),ZH
	sts _SFR_MEM_ADDR(OCR1BL),ZL	
	lds ZL,_SFR_MEM_ADDR(TIMSK1) ;generate interrupt on match
	ori ZL,(1<<OCIE1B)
	sts _SFR_MEM_ADDR(TIMSK1),ZL ;generate interrupt on match
	ret
*/

;*************************************************
; Generate a H-Sync pulse - 136 clocks (4.749us)
; Note: TCNT1 should be equal to 
; 0x68 on the cbi -- old:0x44
; 0xf0 on the sbi -- old:0xcc
;
; Cycles: 144
; Destroys: ZL (r30)
;*************************************************
hsync_pulse:
	cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;2
	ldi ZL,2
	rjmp .
	call update_sound ; inline mixer raises sync at 136 clocks

	lds ZL,sync_pulse
	dec ZL
	sts sync_pulse,ZL
	ret



;**************************
; PRE_EQ pulse
; Note: TCNT1 should be equal to 
; 0x68 on the cbi
; 0xAC on the sbi
; pulse duration: 68 clocks
;**************************
do_pre_eq:
	cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ; HDRIVE sync pulse low

	call update_sound_buffer_2 ; timing-only 62-cycle inline-mixer VSYNC stub

	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;68
#if UOS_REMOTE
	call UosUartBlank
#elif UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	rcall .Leq_uart_drain_save
#endif
	nop

	ldi ZL,SYNC_PHASE_EQ
	ldi ZH,SYNC_EQ_PULSES
	rcall update_sync_phase

//	rcall set_double_rate_HDRIVE
	
	; Set HDRIVE to double rate during VSYNC
	ldi ZL,hi8(HDRIVE_CL_TWICE)
	sts _SFR_MEM_ADDR(OCR1AH),ZL
	
	ldi ZL,lo8(HDRIVE_CL_TWICE)
	sts _SFR_MEM_ADDR(OCR1AL),ZL

	ret

;************
; Serration EQ
; Note: TCNT1 should be equal to 
; 0x68  on the cbi
; 0x36E on the sbi
; low pulse duration: 774 clocks
;************
do_eq:
	cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ; HDRIVE sync pulse low

	call update_sound_buffer_2 ; timing-only 62-cycle inline-mixer VSYNC stub

#if UOS_REMOTE
    /* Consume 100 existing delay clocks, preserving the serration edge.
     * The remaining delay loop is 25 * 4 clocks shorter. */
    push r18
    push r19
    push r20
    UOS_UART_RX_32
    UOS_UART_RX_32
    UOS_UART_TX_24
    pop r20
    pop r19
    pop r18
    ldi ZL,181-9+4-7-25
#elif UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Replace 676-clk serration delay + 3-clk pad (679 clks) with 9 loop drains
     * (69 clks apart) + Drain #10 @ TCNT1=839 + Tail Drain #11 @ TCNT1=875 (36 clks
     * apart -> guarantees 2-byte HW FIFO is 0/2 empty at 875 -> 0 DOR0 across VSync!).
     * Exact clock audit (excluding update_sync_phase):
     *   push(8) + ldi(1) + 9*69-1(620) + pop(2) + rcall21(21) + pop(6) + pad(12) + tail(9) = 679 exact! */
    push r17
    push r18
    push r19
    push r20
    ldi  r20,9
.Leq_drain_lp:
    rcall .Leq_uart_drain_21
    ldi  r19,15
1:  dec  r19
    brne 1b
    dec  r20
    brne .Leq_drain_lp
    pop  r20

    ldi ZH,SYNC_POST_EQ_PULSES
    ldi ZL,SYNC_PHASE_POST_EQ
    rcall update_sync_phase

    rcall .Leq_uart_drain_21
    pop  r19
    pop  r18
    pop  r17

    ldi  ZL,4
2:  dec  ZL
    brne 2b

    /* 9-clock pre-SBI UART0 RX drain using scratch ZL, ZH, r0 (reti at TCNT1=908 <= 909). */
    lds  ZL,_SFR_MEM_ADDR(UCSR0A)           /* 2 */
    sbrs ZL,RXC0                            /* 1 empty / 2 byte */
    rjmp .Leq_tail_no                       /* 2 empty -> 5 */
    lds  r0,_SFR_MEM_ADDR(UDR0)             /* 2 -> 6 (TCNT1=875!) */
    lds  ZL,uzos_uart_rx_wr                 /* 2 -> 8 */
    ldi  ZH,hi8(uzos_uart_rx_ring)          /* 1 -> 9 exact before SBI! */
    sbi  _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN   /* 0x36E exact! */
    st   Z,r0
    inc  ZL
    sts  uzos_uart_rx_wr,ZL
    ret
.Leq_tail_no:                               /* arrived at 5 */
    rjmp .                                  /* 2 -> 7 */
    rjmp .                                  /* 2 -> 9 exact before SBI! */
    sbi  _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN   /* 0x36E exact! */
    ret
#else
    ldi ZL,181-9+4-7
do_eq_delay:
	nop
	dec ZL
	brne do_eq_delay ;135

	rjmp .
	nop

	ldi ZH,SYNC_POST_EQ_PULSES
	ldi ZL,SYNC_PHASE_POST_EQ
	rcall update_sync_phase

	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;136
	ret
#endif

#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
/* Register-preserving UART0 RX drain wrapper for PRE_EQ, POST_EQ, VSync, and render entry. */
.Leq_uart_drain_save:
    push r17
    push r18
.Leq_drain_more:
    lds  r17,_SFR_MEM_ADDR(UCSR0A)
    sbrs r17,RXC0
    rjmp .Leq_drain_done
    lds  r18,_SFR_MEM_ADDR(UDR0)
    lds  ZL,uzos_uart_rx_wr
    ldi  ZH,hi8(uzos_uart_rx_ring)
    st   Z,r18
    inc  ZL
    sts  uzos_uart_rx_wr,ZL
    rjmp .Leq_drain_more
.Leq_drain_done:
    pop  r18
    pop  r17
    ret

/* Exact 21-clock UART0 RX drain helper shared by do_eq and blank HSync (immune to --relax). */
.global uzos_uart_drain_21
uzos_uart_drain_21:
.Leq_uart_drain_21:
    lds  r17,_SFR_MEM_ADDR(UCSR0A)          /* 2 */
    sbrs r17,RXC0                           /* 1 (empty) / 2 (has byte) */
    rjmp 1f                                 /* 2 (empty -> 5) */
    lds  r18,_SFR_MEM_ADDR(UDR0)            /* 2 -> 6 */
    lds  ZL,uzos_uart_rx_wr                 /* 2 -> 8 */
    ldi  ZH,hi8(uzos_uart_rx_ring)          /* 1 -> 9 */
    st   Z,r18                              /* 2 -> 11 */
    inc  ZL                                 /* 1 -> 12 */
    sts  uzos_uart_rx_wr,ZL                 /* 2 -> 14 */
    ret                                     /* 4 -> 18 + 3(rcall) = 21 exact */
1:
    ldi  r19,3                              /* 1 -> 6 */
2:  dec  r19                                /* 1 */
    brne 2b                                 /* 2*2 + 1 = 5 -> 6+3+5 = 14 */
    ret                                     /* 4 -> 18 + 3(rcall) = 21 exact */

.extern uart_rx_rd
.extern uos_coproc_ready

/* Unified single-loop 3.58 Mbps direct-HW burst & 0xA6/0xA5 frame receiver:
 *   uint8_t uzos_uart_rx_burst(uint8_t *dst, uint16_t n, uint16_t max_k)
 *   uint8_t uzos_uart_rx_frame(uint8_t *buf, uint16_t cap, uint16_t max_k)
 * Zero call/return overhead between sync -> header -> payload (12..24 clks << 78 clks/B!),
 * 25 clks/B direct HW loop, drain-to-empty HW FIFO on ring pops, and 19-clk poll up to
 * OCR1A-19 -> worst-case 145-clk blind window < 156 clks @ 3.636 Mbps!
 * Returns: 0 = OK, 1 = timeout, 2 = DOR0, 3 = FE0. */
.global uzos_uart_rx_frame
uzos_uart_rx_frame:
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push YL
    push YH
    movw YL,r24                             /* Y = buf */
    movw XL,r24                             /* X = buf */
    movw r12,r22                            /* r13:r12 = cap */
    ldi  r18,1                              /* stage 1: read 1 sync byte */
    clr  r19
    mov  r11,r18                            /* r11 = 1 */
    rjmp .Lbr_entry_common

.global uzos_uart_rx_burst
uzos_uart_rx_burst:
    movw XL,r24
    movw r18,r22
    or   r22,r23
    brne 1f
    clr  r24
    ret
1:
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push YL
    push YH
    clr  r11                                /* stage 0: raw burst */
.Lbr_entry_common:
    movw r16,r20                            /* r17:r16 = max_k */
    clr  r15
    or   r20,r21
    brne .Lbr_reload
    inc  r15                                /* max_k == 0 -> single non-blocking poll */
.Lbr_reload:
    /* Determine if outside active scanout band (safe for direct HW UDR0 access). */
    lds  r22,sync_phase
    lds  r23,sync_pulse
    mov  r14,r23
    cpi  r22,3
    brne .Lbr_safe_hw
    lds  r20,uos_coproc_ready
    tst  r20
    breq .Lbr_safe_hw
    cpi  r23,13
    brlo .Lbr_safe_hw
    cpi  r23,229
    brsh .Lbr_safe_hw
    /* Inside active-video band: pop ring only (never touch HW UDR0). */
    lds  ZL,uart_rx_rd
    lds  r20,uzos_uart_rx_wr
    cp   ZL,r20
    brne .Lbr_act_pop
    rjmp .Lbr_tick_reload
.Lbr_act_pop:
    ldi  ZH,hi8(uzos_uart_rx_ring)
    ld   r22,Z
    inc  ZL
    sts  uart_rx_rd,ZL
    st   X+,r22
    subi r18,1
    sbci r19,0
    brne .Lbr_reload
    clt
    rjmp .Lbr_stage_next
.Lbr_safe_hw:
    lds  r24,_SFR_MEM_ADDR(OCR1AL)
    lds  r25,_SFR_MEM_ADDR(OCR1AH)
    lds  ZL,uart_rx_rd
    lds  r20,uzos_uart_rx_wr
    cp   ZL,r20
    brne 5f
    rjmp .Lbr_arm_direct
5:
    /* Ring non-empty: drain ALL pending HW FIFO bytes -> 0/2 empty (crit=24 < 26),
     * pop 2 ring bytes while >=36 clks before cutoff, else spin on UCSR0A right up
     * to OCR1A-26 so worst-case HSync blind window stays <=151 clks < 156 @ 3.636M! */
    sbiw r24,26
    ldi  ZH,hi8(uzos_uart_rx_ring)
.Lbr_ring_hw_lp:
    lds  r20,_SFR_MEM_ADDR(TCNT1L)
    lds  r21,_SFR_MEM_ADDR(TCNT1H)
    cp   r20,r24
    cpc  r21,r25
    brsh .Lbr_pop2_in
    lds  r22,sync_pulse
    cp   r22,r14
    breq 1f
    rjmp .Lbr_reload
1:
    lds  r22,_SFR_MEM_ADDR(UCSR0A)
    sbrs r22,RXC0
    rjmp .Lbr_ring_no_rx
.Lbr_ring_got_rx:
    lds  r20,_SFR_MEM_ADDR(UDR0)
    andi r22,(1<<DOR0)|(1<<FE0)
    breq 2f
    rjmp .Lbr_hw_err
2:
    lds  ZL,uzos_uart_rx_wr
    st   Z,r20
    inc  ZL
    sts  uzos_uart_rx_wr,ZL
    rjmp .Lbr_ring_hw_lp
.Lbr_ring_no_rx:
    /* diff = TCNT1 - (OCR1A-26) is strictly negative (-1820..-1);
     * enter 12-clk UCSR0A tail spin when diff >= -68 (i.e. r21 == 0xFF && r20 >= 0xBC). */
    sub  r20,r24
    sbc  r21,r25
    inc  r21
    brne .Lbr_pop2_in
    cpi  r20,lo8(-68)
    brlo .Lbr_pop2_in
.Lbr_ring_tail:                             /* Final 94 clks before HSync: 12-clk UCSR0A spin! */
    lds  r20,_SFR_MEM_ADDR(TCNT1L)
    lds  r21,_SFR_MEM_ADDR(TCNT1H)
    cp   r20,r24
    cpc  r21,r25
    brsh .Lbr_pop2_in
    lds  r22,_SFR_MEM_ADDR(UCSR0A)
    sbrs r22,RXC0
    rjmp .Lbr_ring_tail
    rjmp .Lbr_ring_got_rx
.Lbr_pop2_in:
    lds  ZL,uart_rx_rd
    lds  r20,uzos_uart_rx_wr
    cp   ZL,r20
    breq .Lbr_ring_empty
    ld   r22,Z
    inc  ZL
    st   X+,r22
    subi r18,1
    sbci r19,0
    breq .Lbr_pop_stage
    cp   ZL,r20
    breq .Lbr_ring_empty
    ld   r22,Z
    inc  ZL
    st   X+,r22
    sts  uart_rx_rd,ZL
    subi r18,1
    sbci r19,0
    breq 7f
    rjmp .Lbr_ring_hw_lp
7:
    clt
    rjmp .Lbr_stage_next
.Lbr_pop_stage:
    sts  uart_rx_rd,ZL
    clt
    rjmp .Lbr_stage_next
.Lbr_ring_empty:
    sts  uart_rx_rd,ZL
    adiw r24,7                              /* OCR1A - 26 + 7 = OCR1A - 19 */
    rjmp .Lbr_chk_empty
.Lbr_arm_direct:
    /* Ring empty: enter 25-clk/B direct HW loop (cutoff OCR1A-19, crit=16 < 19). */
    sbiw r24,19
.Lbr_chk_empty:
    lds  r20,uzos_uart_rx_wr
    cp   ZL,r20
    breq .Lbr_hw_lp
    rjmp .Lbr_reload
.Lbr_hw_lp:
    lds  r20,_SFR_MEM_ADDR(TCNT1L)
    lds  r21,_SFR_MEM_ADDR(TCNT1H)
    cp   r20,r24
    cpc  r21,r25
    brsh .Lbr_tick_reload
    lds  r22,sync_pulse
    cp   r22,r14
    breq 3f
    rjmp .Lbr_reload
3:
    lds  r22,_SFR_MEM_ADDR(UCSR0A)
    sbrs r22,RXC0
    rjmp .Lbr_hw_spin
    lds  r20,_SFR_MEM_ADDR(UDR0)
    andi r22,(1<<DOR0)|(1<<FE0)
    brne .Lbr_hw_err
    st   X+,r20
    subi r18,1
    sbci r19,0
    brne .Lbr_hw_lp
    set
    rjmp .Lbr_stage_next
.Lbr_tick_reload:
    dec  r15
    breq 4f
    rjmp .Lbr_reload
4:
    subi r16,1
    sbci r17,0
    brcs .Lbr_tmo
    rjmp .Lbr_reload
.Lbr_hw_spin:
    dec  r15
    brne .Lbr_hw_lp
    subi r16,1
    sbci r17,0
    brcc .Lbr_hw_lp
.Lbr_tmo:
    ldi  r24,1
    rjmp .Lbr_ret
.Lbr_hw_err:
    ldi  r24,3
    sbrc r22,DOR0
    ldi  r24,2
    rjmp .Lbr_ret
.Lbr_done_ok:
    clr  r24
.Lbr_ret:
    pop  YH
    pop  YL
    pop  r17
    pop  r16
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  r11
    ret
.Lbr_stage_next:
    /* Zero-overhead stage transition preserving r25:r24 (OCR1A-19) and r14 (sync_pulse)!
     * T=1 returns directly into .Lbr_hw_lp (14..26 clks!); T=0 returns to .Lbr_reload. */
    mov  r20,r11
    tst  r20
    breq .Lbr_done_ok                       /* stage 0: raw burst done */
    cpi  r20,4
    breq .Lbr_done_ok                       /* stage 4: frame payload done */
    cpi  r20,1
    breq .Lbr_st1_sync
    cpi  r20,2
    breq .Lbr_st2_short
    /* stage 3: 5B 0xA5 header complete in Y[1..5] */
    ldd  r18,Y+4                            /* len_lo */
    ldd  r19,Y+5                            /* len_hi */
    ldd  r20,Y+3                            /* flags */
    sbrs r20,2                              /* COPROC_FLAG_NO_CRC == bit 2 (0x04) */
    subi r18,0xFF                           /* +1 CRC footer byte */
    sbrs r20,2
    sbci r19,0xFF
    rjmp .Lbr_st_pay
.Lbr_st1_sync:
    ld   r20,Y
    cpi  r20,0xA6
    breq .Lbr_go_short
    cpi  r20,0xA5
    breq .Lbr_go_long
.Lbr_bad_sync:
    subi r16,1
    sbci r17,0
    brcs .Lbr_tmo
    movw XL,YL
    ldi  r18,1
    clr  r19
    mov  r11,r18                            /* back to stage 1 */
    rjmp .Lbr_resume
.Lbr_go_short:
    ldi  r18,2
    clr  r19
    mov  r11,r18                            /* stage 2: 2B short hdr */
    rjmp .Lbr_resume
.Lbr_go_long:
    ldi  r20,3
    mov  r11,r20                            /* stage 3: 5B long hdr */
    ldi  r18,5
    clr  r19
    rjmp .Lbr_resume
.Lbr_st2_short:
    ldd  r18,Y+2
    clr  r19
.Lbr_st_pay:
    mov  r20,r18
    or   r20,r19
    breq .Lbr_done_ok                       /* 0-byte payload done! */
    movw r20,r18
    subi r20,lo8(-6)
    sbci r21,hi8(-6)
    cp   r12,r20
    cpc  r13,r21
    brlo .Lbr_bad_sync                      /* 6 + pay_len > cap -> resync */
    movw XL,YL
    adiw XL,6                               /* payload always at buf + 6 */
    ldi  r20,4
    mov  r11,r20                            /* stage 4: payload */
.Lbr_resume:
    brtc 6f
    rjmp .Lbr_hw_lp                         /* direct back into 25-clk/B HW loop! */
6:
    rjmp .Lbr_reload
#endif

;************
; POST_EQ
; Note: TCNT1 should be equal to 
; 0x68 on the cbi
; 0xAC on the sbi
; pulse cycles: 68 clocks
;************
do_post_eq:

	cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ; HDRIVE sync pulse low

	call update_sound_buffer_2 ; timing-only 62-cycle inline-mixer VSYNC stub

	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;68
#if UOS_REMOTE
	call UosUartBlank
#elif UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
	rcall .Leq_uart_drain_save
#endif

	nop

	ldi ZL,SYNC_PHASE_HSYNC
	ldi ZH,SYNC_HSYNC_PULSES
	rcall update_sync_phase



	lds ZL,sync_pulse
	cpi ZL,(SYNC_POST_EQ_PULSES-1)
	brne noshift
	//cause a shift in the color burst phase
	//on odd frames (NTSC superframe?)
	lds ZL,curr_field
	cpi ZL,1
	nop
	
	lds ZH,burstOffset
	brne peq_odd
	lds ZH,burstOffset
	neg ZH
 peq_odd:

	ldi ZL,hi8(HDRIVE_CL_TWICE) //4
	sts _SFR_MEM_ADDR(OCR1AH),ZL	
	
	ldi ZL,lo8(HDRIVE_CL_TWICE) //4
	add ZL,ZH
	sts _SFR_MEM_ADDR(OCR1AL),ZL
	ret

noshift:
	;restore full line size
	ldi ZL,hi8(HDRIVE_CL_TWICE)
	sts _SFR_MEM_ADDR(OCR1AH),ZL	
	ldi ZL,lo8(HDRIVE_CL_TWICE)
	sts _SFR_MEM_ADDR(OCR1AL),ZL

	ret




;************
; update sync phase
; ZL=next phase #
; ZH=next phases's pulse count
;
; returns: ZL: 0=more pulses in phase
;              1=was the last pulse in phase
; 21c
;***********
update_sync_phase:

	lds r0,sync_pulse
	dec r0
	lds r1,_SFR_MEM_ADDR(SREG)
	sbrc r1,SREG_Z
	mov r0,ZH
	sts sync_pulse,r0	;set pulses for next sync phase

	lds r0,sync_phase
	sbrc r1,SREG_Z
	mov r0,ZL			;go to next phase 
	sts sync_phase,r0
	
	ldi ZL,0
	sbrc r1,SREG_Z
	ldi ZL,1

	ret

;**************************************
; Set HDRIVE to double rate during VSYNC
;**************************************
/*
set_double_rate_HDRIVE:

	ldi ZL,hi8(HDRIVE_CL_TWICE)
	sts _SFR_MEM_ADDR(OCR1AH),ZL
	
	ldi ZL,lo8(HDRIVE_CL_TWICE)
	sts _SFR_MEM_ADDR(OCR1AL),ZL

	ret
*/
;**************************************
; Set HDRIVE to normal rate
;**************************************
/*
set_normal_rate_HDRIVE:

	ldi ZL,hi8(HDRIVE_CL)
	sts _SFR_MEM_ADDR(OCR1AH),ZL
	
	ldi ZL,lo8(HDRIVE_CL)
	sts _SFR_MEM_ADDR(OCR1AL),ZL

	ret
*/


#if VRAM_ADDR_SIZE == 1
	;***********************************
	; CLEAR VRAM 8bit
	; Fill the screen with the specified tile
	; C-callable
	;************************************
	.section .text.ClearVram
	ClearVram:
		//init vram		
		ldi r30,lo8(VRAM_SIZE)
		ldi r31,hi8(VRAM_SIZE)

		ldi XL,lo8(vram)
		ldi XH,hi8(vram)

		ldi r22,RAM_TILES_COUNT


	fill_vram_loop:
		st X+,r22
		sbiw r30,1
		brne fill_vram_loop

		clr r1

		ret

		
	;***********************************
	; SET TILE 8bit mode
	; C-callable
	; r24=X pos (8 bit)
	; r22=Y pos (8 bit)
	; r20=Tile No (8 bit)
	;************************************
	.section .text.SetTile
	SetTile:

		clr r25
		clr r23	

		ldi r18,VRAM_TILES_H

		mul r22,r18		;calculate Y line addr in vram
		add r0,r24		;add X offset
		adc r1,r25
		ldi XL,lo8(vram)
		ldi XH,hi8(vram)
		add XL,r0
		adc XH,r1
		
		#if VIDEO_MODE == 3
			subi r20,~(RAM_TILES_COUNT-1)
		#endif

		st X,r20

		clr r1
	
		ret

	;***********************************
	; SET FONT TILE
	; C-callable
	; r24=X pos (8 bit)
	; r22=Y pos (8 bit)
	; r20=Font tile No (8 bit)
	;************************************
	.section .text.SetFont
	SetFont:
		clr r25

		ldi r18,VRAM_TILES_H

		mul r22,r18		;calculate Y line addr in vram
		
		add r0,r24		;add X offset
		adc r1,r25

		ldi XL,lo8(vram)
		ldi XH,hi8(vram)
		add XL,r0
		adc XH,r1

		lds r21,font_tile_index
		add r20,r21

		st X,r20

		clr r1
	
		ret


	;***********************************
	; SET FONT Index
	; C-callable
	; r24=First font tile index in tile table (8 bit)
	;************************************
	.section .text.SetFontTilesIndex
 	SetFontTilesIndex:
		sts font_tile_index,r24
		ret

#endif


;***********************************
; Define the tile data source
; C-callable
; r25:r24=pointer to tiles data
;************************************
.section .text.SetTileTable
SetTileTable:
	sts tile_table_lo,r24
	sts tile_table_hi,r25	
	ret


;************************************
; This flag is set on each VSYNC by
; the engine. This func is used to
; synchronize the programs on frame
; rate (30hz).
;
; C-callable
;************************************
.section .text.GetVsyncFlag
GetVsyncFlag:
	lds r24,vsync_flag
	ret

;*****************************
; Clear the VSYNC flag.
; 
; C-callable
;*****************************
.section .text.ClearVsyncFlag
ClearVsyncFlag:
	clr r1
	sts vsync_flag,r1
	ret


#ifndef NO_BOOT_COLOR_ADJUST
;***********************************
; Offset the color burst per field
; Optimal value is 4
; C-callable
; r24=burst offset in clock cycles
;************************************
.section .text.SetColorBurstOffset
SetColorBurstOffset:
	sts burstOffset,r24
	ret
#endif

;*****************************
; Return joypad 1 or 2 buttons status
; C-callable
; r24=joypad No (0 or 1)
; returns: (int) r25:r24
;*****************************
.section .text.ReadJoypad
ReadJoypad:	
	tst r24
	brne rj_p2
		
	lds r24,joypad1_status_lo
	lds r25,joypad1_status_lo+1
	ret
rj_p2:
	lds r24,joypad2_status_lo
	lds r25,joypad2_status_lo+1	

	ret

;*****************************
; Return joypad 1 or 2 buttons status
; C-callable
; r24=joypad No (0 or 1)
; returns: (int) r25:r24
;*****************************
#if SNES_MOUSE == 1 && !defined(NO_EXT_JOYPAD)
.section .text.ReadJoypadExt
ReadJoypadExt:

	tst r24
	brne rj_p2m
		
	lds r24,joypad1_status_hi
	lds r25,joypad1_status_hi+1
	ret
rj_p2m:
	lds r24,joypad2_status_hi
	lds r25,joypad2_status_hi+1	
	ret
#endif
	
;****************************
; Wait for n microseconds
; r25:r24 - us to wait
; returns: void
;****************************
.section .text.WaitUs
WaitUs:	
	ldi r23,8
	dec 23
	brne .-4 ;~1 us
	nop
	sbiw r24,1
	brne WaitUs

	ret
	
#ifndef NO_EEPROM
;****************************
; Write byte to EEPROM
; extern void WriteEeprom(int addr,u8 value)
; r25:r24 - addr
; r22 - value to write
;****************************

.section .text.WriteEeprom
WriteEeprom:
   ; Wait for completion of previous write
   sbic _SFR_IO_ADDR(EECR),EEPE
   rjmp WriteEeprom
   ; Set up address (r25:r24) in address register
   out _SFR_IO_ADDR(EEARH), r25
   out _SFR_IO_ADDR(EEARL), r24
   ; Write data (r22) to Data Register
   out _SFR_IO_ADDR(EEDR),r22
   cli
   ; Write logical one to EEMPE
   sbi _SFR_IO_ADDR(EECR),EEMPE
   ; Start eeprom write by setting EEPE
   sbi _SFR_IO_ADDR(EECR),EEPE
   sei
   ret


;****************************
; Read byte from EEPROM
; extern unsigned char ReadEeprom(int addr)
; r25:r24 - addr
; r24 - value read
;****************************
.section .text.ReadEeprom
ReadEeprom:
   ; Wait for completion of previous write
   sbic _SFR_IO_ADDR(EECR),EEPE
   rjmp ReadEeprom
   ; Set up address (r25:r24) in address register
   out _SFR_IO_ADDR(EEARH), r25
   out _SFR_IO_ADDR(EEARL), r24
   ; Start eeprom read by writing EERE
   cli
   sbi _SFR_IO_ADDR(EECR),EERE
   ; Read data from Data Register
   in r24,_SFR_IO_ADDR(EEDR)
   sei
   ret
#endif



;****************************
; Sets a callback that will be invoked at
; the very beginning of VSYNC, *before* the kernel's
; processing (ie:controllers reading, sound mixing).
; C callable
; r25:r24 - pointer to C function: void ptr*(void)
;****************************
.section .text.SetUserPreVsyncCallback
SetUserPreVsyncCallback:
	sts pre_vsync_user_callback+0,r24
	sts pre_vsync_user_callback+1,r25
	ret


;****************************
; Sets a callback that will be invoked at
; the very beginning of VSYNC, *after* the kernel
; processing.(ie:controllers reading, sound mixing).
; C callable
; r25:r24 - pointer to C function: void ptr*(void)
;****************************
.section .text.SetUserPostVsyncCallback
SetUserPostVsyncCallback:
	sts post_vsync_user_callback+0,r24
	sts post_vsync_user_callback+1,r25
	ret


//for debug
.global internal_spi_byte
.section .text.internal_spi_byte
internal_spi_byte:

	out _SFR_IO_ADDR(SPDR),r24
	ldi r25,5
	dec r25
	brne .-4 ;wait 15 cycles
	in r24,_SFR_IO_ADDR(SPSR) ;clear flag
	in r24,_SFR_IO_ADDR(SPDR) ;read next pixel
	ret



