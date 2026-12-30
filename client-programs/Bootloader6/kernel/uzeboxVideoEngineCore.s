/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
 *  Optimized and trimmed to the game by Sandor Zsuga (Jubatian), 2016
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
	Changes
	---------------------------------------------
	See http://code.google.com/p/uzebox/source/browse/trunk/README.txt
*/

#include <avr/io.h>
#include "defines.h"



;
; Global assembly delay macro for 0 to 1535 cycles
; Parameters: reg = Registerto use in inner loop (will be destroyed)
;             clocks = CPU clocks to wait
;
.macro WAIT reg, clocks
.if     (\clocks) >= 768
	ldi   \reg,    0
	dec   \reg
	brne  .-4
.endif
.if     ((\clocks) % 768) >= 9
	ldi   \reg,    ((\clocks) % 768) / 3
	dec   \reg
	brne  .-4
.if     ((\clocks) % 3) == 2
	rjmp  .
.elseif ((\clocks) % 3) == 1
	nop
.endif
.elseif ((\clocks) % 768) == 8
#if defined(FAST_RX) || defined(THIN_CLIENT)
	rcall joypad_wait_ret
	nop
#else
	lpm   \reg,    Z
	lpm   \reg,    Z
	rjmp  .
#endif
.elseif ((\clocks) % 768) == 7
#if defined(FAST_RX) || defined(THIN_CLIENT)
	rcall joypad_wait_ret ; RCALL + the shared RET is exactly seven cycles
#else
	lpm   \reg,    Z
	rjmp  .
	rjmp  .
#endif
.elseif ((\clocks) % 768) == 6
	lpm   \reg,    Z
	lpm   \reg,    Z
.elseif ((\clocks) % 768) == 5
	lpm   \reg,    Z
	rjmp  .
.elseif ((\clocks) % 768) == 4
	rjmp  .
	rjmp  .
.elseif ((\clocks) % 768) == 3
	lpm   \reg,    Z
.elseif ((\clocks) % 768) == 2
	rjmp  .
.elseif ((\clocks) % 768) == 1
	nop
.endif
.endm



#if defined(FAST_RX) || defined(THIN_CLIENT)
; Reuse the controller's DEC/BRNE/RET loop for constant waits. This is
; smaller for these call sites while retaining their exact cycle counts.
.macro WAIT_ZL clocks
	ldi ZL, ((\clocks) - 7) / 3
	rcall joypad_wait_loop
	WAIT ZL, ((\clocks) - 7) % 3
.endm
#endif
#ifdef FAST_RX
; Reuse the bar's exact-delay routine for sync waits. LDI + RCALL + RET
; overhead is 14 cycles; each logical step adds ten cycles. The routine
; polls UART every five steps. VSYNC saves r18 once around all its waits.
.macro RX_WAIT reg, clocks
.if (\clocks) >= 14
	ldi r18, ((\clocks) - 14) / 10
	rcall Loading_Delay
	WAIT \reg, ((\clocks) - 14) % 10
.else
	WAIT \reg, \clocks
.endif
.endm
#else
#define RX_WAIT WAIT
#endif

;Public methods
.global TIMER1_COMPA_vect
.global TIMER1_COMPB_vect
.global GetVsyncFlag
.global ClearVsyncFlag
.global WaitVsync, WaitVsync_One
.global SetRenderingParameters
.global SetRenderingParameters_Default
.global ClearRAM
.global ReadJoypad
.global ReadJoypadExt
#ifdef THIN_CLIENT
.global ReadJoypad32
#endif
.global ReadEeprom_Head
.global ReadEeprom
.global WaitUs
.global UartInitRxBuffer
.global IsRunningInEmulator

;Public variables
.global sync_pulse
.global sync_flags
.global joypad1_status_lo
.global joypad2_status_lo
.global first_render_line_tmp
.global render_lines_count_tmp


;Includes the video mode selected by
;the -DVIDEO_MODE compile switch
#include VMODE_ASM_SOURCE

#ifdef TEXTURED_BAR
; Keep tile 124 in the alignment space before the UART ring. Put joypad
; bytes after the fixed buffers so res_sd_sector stays page aligned.
.section .bss.joypad,"aw",@nobits
#else
.section .bss
#endif
	.align 1

	; Retain the old six-byte top-of-RAM reservation. Render bounds are
	; build-time constants; FAST_RX keeps its line counter in GPIOR2.
	; 0x10FF contains the sound sample. VSYNC uses GPIOR0 bit 6.

#if defined(FAST_RX) || defined(THIN_CLIENT)
.equ	sync_pulse, _SFR_MEM_ADDR(GPIOR2)
#else
.equ	sync_pulse, RAM_RESERVED + 0 ; Scanline counter
#endif
.equ	sync_flags, _SFR_MEM_ADDR(GPIOR0) ; b6: frame rendered; other bits untouched

.equ	first_render_line,      RAM_RESERVED + 2
.equ	render_lines_count,     RAM_RESERVED + 3

.equ	first_render_line_tmp,  RAM_RESERVED + 4
.equ	render_lines_count_tmp, RAM_RESERVED + 5

#ifndef THIN_CLIENT
	; Last read results of joypads

	joypad1_status_lo:        .space 2
	joypad1_status_lo_t:      .space 2
#if P2_DISABLE == 0
	joypad2_status_lo:        .space 2
	joypad2_status_lo_t:      .space 2
#endif

#if TRUE_RANDOM_GEN == 1
	random_value:             .space 2
#endif
#endif

.section .text



; General concepts:
;
; This is the bootloader, so aim to be small rather than efficient. For this,
; the whole VSync generation is performed with waits instead of an interrupt
; system.
;
; GPIOR1 holds the UART ring's read index. FAST_RX uses GPIOR2 for the line
; counter and stacks SREG; the other profiles save SREG in GPIOR2.
;
; GPOIR0 is used as follows which may be adapted by later kernels:
;
; bit 0: 68 cycles wide low pulse (normally used by the inline mixer)
; bit 1: 136 cycles wide low pulse (normally used by the inline mixer)
; bit 2: A VSync double rate rising pulse which requires no mixer operation
; bit 3: Within odd field if set (for 262p and 262p+ it is always clear)
; bit 4: "262p+", enable temporal interference cancellation
; bit 5: "525i", enable true interlaced signal generation
;
; Bits 4 and 5 may be stored and restored from EEPROM
;
; Additionally for this bootloader, the followings are defined:
;
; bit 7: FAST_RX loading screen (unused in the normal build).
; bit 5: FAST_RX payload owns SPI (the bootloader does not use 525i).



;
; OCR1A Interrupt entry
;
TIMER1_COMPA_vect:

	; Two cycles, matching the former NOP + OUT before the timer sample.
	push  ZL
	lds   ZL,      _SFR_MEM_ADDR(TCNT1L) ; Timer: 0x08 - 0x0D (5cy jitter)

	sbrc  ZL,      2
	rjmp  .+8              ; 0x0D ( 5) or 0x0C ( 6)
	sbrc  ZL,      1
	rjmp  .+4              ; 0x0B ( 7) or 0x0A ( 8)
	nop
	rjmp  .                ; 0x09 ( 9) or 0x08 (10)
	sbrs  ZL,      0
	rjmp  .

	; An lds of TCNT1L here would result 0x14

	; A fall which requires mixer operation. Depending on required pulse
	; width (68, 136 or 774 cycles) the mixer has to be instructed. There
	; is a bug in the original kernel that the 68 cycle wide pulse is one
	; cycle longer in the mixer, which is compensated by calling it one
	; cycle sooner. This compensation is not present here (so the mixer
	; has to be fixed to use with this kernel). Since the mixer is
	; designed to perform the rise of SYNC, clear the OCR1B interrupt flag
	; here (to discard the rise interrupt request).

	in    ZL,      _SFR_IO_ADDR(SREG)
#if defined(FAST_RX) || defined(THIN_CLIENT)
	push  ZL
	nop                    ; Preserve the falling sync edge before saving ZH
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	push  ZH
#else
	out   _SFR_IO_ADDR(GPIOR2), ZL
	push  ZH
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
#endif
	push  r0
	push  r1
	rcall update_sound     ; update_sound is accessible by rcall with proper linking order

	; Normal 136 cycle wide pulses: count them, call video mode where
	; appropriate, transition to vsync on the end running vsync tasks.

#if defined(FAST_RX) || defined(THIN_CLIENT)
	; update_sound returned the decremented counter and its Z flag.
	rjmp  .                ; Keep all dispatch and VSYNC-entry cycles unchanged
#else
	lds   ZL,      sync_pulse
	dec   ZL
	sts   sync_pulse, ZL
#endif
	breq  sync_vsync_transfer

#ifdef FAST_RX
	sbic _SFR_IO_ADDR(GPIOR0), 7
	rjmp Loading_Line
#elif defined(THIN_CLIENT)
	sbic _SFR_IO_ADDR(GPIOR0), 7
	rjmp Thin_Blank_Line
#endif
	ldi   ZH,      (SYNC_HSYNC_PULSES - 1 - FIRST_RENDER_LINE)
#ifndef THIN_CLIENT
	nop                    ; Preserve rasterizer entry cycle
#endif
	sub   ZL,      ZH
	breq  sync_vmode
#if defined(THIN_CLIENT) && (BL_UART == 0)
	cpi   ZL,      1                ; y = -1 (63.5 us before Active Video): PAUSE PA7!
	brne  1f
	cbi   _SFR_IO_ADDR(DDRA), PA7
1:
#endif
#if !defined(FAST_RX) && !defined(THIN_CLIENT)
	brcc  sync_ctrl
#endif

	; Normal lines after vmode

	rjmp  sync_ret



sync_vmode:

	; Enter video mode

#ifdef FAST_RX
	WAIT_ZL 242 - AUDIO_OUT_HSYNC_CYCLES ; loading dispatch adds two cycles
#elif defined(THIN_CLIENT)
	WAIT_ZL 243 - (AUDIO_OUT_HSYNC_CYCLES) ; sbic GPIOR0.7 adds one cycle over nop
#else
	WAIT  ZH,      244 - (AUDIO_OUT_HSYNC_CYCLES) ; RCALL below saves one cycle
#endif

	; Push registers r2 -> r29

	ldi   ZL,      2
	clr   ZH
sync_vmode_push:
	ld    r0,      Z+
	push  r0
	cpi   ZL,      30
	brne  sync_vmode_push

	rcall VMODE_FUNC      ; Entire bootloader fits within relative-call range

	; Note: Video generator should clear the OCR1A and OCR1B interrupt
	; flags before returning.

	; Pop registers and be done with it

	ldi   ZL,      30
	clr   ZH
sync_vmode_pop:
	dec   ZL
	pop   r0
	st    Z,       r0
	brne  sync_vmode_pop
#if defined(THIN_CLIENT) && (BL_UART == 0)
	sbic  _SFR_IO_ADDR(GPIOR0), 5
	sbi   _SFR_IO_ADDR(DDRA), PA7   ; Resume ESP TX immediately after Active Video if RPC open
#endif
	rjmp  sync_vmode_ret



sync_vsync_transfer:

;      +--> We are here (after sound output)
;      |
;  1820=>0
; _|0~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~|1684_|1752~
; ~~~~~~~~~~~~~~~~~~|774__|842~~~~~~~~~~~~~~~~~~|1684_|1752~
; ~~~~~~~~~~~~~~~~~~|774__|842~~~~~~~~~~~~~~~~~~|1684_|1752~
; ~~~~~~~~~~~~~~~~~~|774__|842~~~~~~~~~~~~~~~~~~|1684_______
; ____________|638~~|774__________________|1548~|1684_______
; ____________|638~~|774__________________|1548~|1684_______
; ____________|638~~|774__________________|1548~|1684_|1752~
; ~~~~~~~~~~~~~~~~~~|774__|842~~~~~~~~~~~~~~~~~~|1684_|1752~
; ~~~~~~~~~~~~~~~~~~|774__|842~~~~~~~~~~~~~~~~~~|1684_|1752~
; ~~~~~~~~~~~~~~~~~~|774__|842~~~~~~~~~~~~~~~~~~|1684_______
;                                                |
;                        Mixer is called here <--+
;                        (Also return here after last call)

#ifdef FAST_RX
	push r18
	push r19
	ldi r19, 18
	RX_WAIT ZL, 1666
; Six equalizing, six broad, then six equalizing pulses. Each half-line
; is exactly 910 cycles. The bootloader keeps GPIOR0.1 set throughout;
; explicit edges replace the old mixer calls during this sync sequence.
sync_vsync_halfline:
	cbi _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	mov r18, r19
	subi r18, 7
	cpi r18, 6
	brlo sync_vsync_broad
	rcall Uart_Service
	WAIT_ZL 25
	sbi _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT ZL, 835
	rjmp sync_vsync_next
sync_vsync_broad:
	RX_WAIT ZL, 767
	sbi _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT ZL, 131
sync_vsync_next:
	dec r19
	brne sync_vsync_halfline
	nop ; Match the taken branch on all preceding half-lines
	cbi _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT ZL, 134
	sbi _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	pop r19
	pop r18
#elif defined(THIN_CLIENT)
	; Compact 18-halfline VSYNC generator (6 eq + 6 broad + 6 eq + 136cy HSYNC).
	; Saves ~100 bytes over sync_vsync_mix_* with exact 910-cycle half-lines.
	push  r18
	push  r19
#if BL_UART == 0
	cbi   _SFR_IO_ADDR(DDRA), PA7   ; 2 cy: PAUSE ESP TX 58.5 us before VSYNC halflines!
#endif
	ldi   r19,     18
	rcall joypad_delay              ; 775 cycles (including rcall)
	rcall bl6_rx_poll               ; 26 cy exact (drains any in-flight byte before VSYNC)
	rcall joypad_delay              ; 775 cycles (1576 total)
#if BL_UART == 0
	WAIT_ZL 92                      ; 1576 + 92 + 7 = 1675 -> exact 1820 cy from prev edge
#else
	rcall bl6_rx_poll               ; 26 cy exact (1602 total)
	WAIT_ZL 68                      ; 1670 + 5 push/ldi = 1675 -> exact 1820 cy from prev edge
#endif
thin_vsync_halfline:
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; T = 0 (done T = 2)
	; Continuous 15.734 kHz audio through VSYNC: output 1 sample every 2 half-lines (1820 cy).
	sbrs  r19,     0                ; even (18,16..2): 1 cy (T=3) | odd (17,15..1): 2 cy (T=4)
	rjmp  1f                        ; even: 2 cy (T=5)
	WAIT_ZL 27                      ; odd: 27 cy (T=31)
	rjmp  2f                        ; odd: 2 cy (T=33)
1:
	rcall bl6_audio_step            ; even: 28 cy (T=33, OCR2A at exact T=29!)
2:
	mov   r18,     r19
	subi  r18,     7
	cpi   r18,     6
	brlo  thin_vsync_broad
	WAIT_ZL 31                      ; 68 cy LOW exact (cbi + 31 audio + 4 + 31)
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	rcall joypad_delay              ; 775 cycles
	rcall bl6_rx_poll               ; 26 cy exact (keep UART drained during VSYNC)
	WAIT_ZL 34                      ; 842 cy HIGH -> 910 total
	rjmp  thin_vsync_next
thin_vsync_broad:
	WAIT_ZL 736                     ; 774 cy LOW exact (cbi + 31 audio + 5 + 736)
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	rcall bl6_rx_poll               ; 26 cy exact
	WAIT_ZL 105                     ; 136 cy HIGH -> 910 total
thin_vsync_next:
	dec   r19
	brne  thin_vsync_halfline
	nop
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	rcall bl6_audio_step            ; 28 cy exact (10th VSYNC audio sample -> 262/frame!)
	WAIT_ZL 106                     ; 136 cy normal HSYNC pulse exact (28 + 106 + 2)
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
#if BL_UART == 0
	sbic  _SFR_IO_ADDR(GPIOR0), 5
	sbi   _SFR_IO_ADDR(DDRA), PA7   ; Resume ESP TX immediately after VSYNC if RPC window open
#endif
	pop   r19
	pop   r18
#else
	WAIT ZL, 1026 - AUDIO_OUT_HSYNC_CYCLES
	WAIT ZL, 768
	rcall sync_vsync_mix_68c
	rcall sync_vsync_mix_68c
	rcall sync_vsync_mix_68c
	rcall sync_vsync_mix_inv
	rcall sync_vsync_mix_inv
	rcall sync_vsync_mix_inv
	rcall sync_vsync_mix_68c
	rcall sync_vsync_mix_68c
	rcall sync_vsync_mix_68c
	lpm ZL, Z
	sbi   _SFR_IO_ADDR(GPIOR0), 1 ; 136 cycles wide pulses enabled
	cbi   _SFR_IO_ADDR(GPIOR0), 0 ; 68 cycles wide pulses disabled
	rcall sync_vsync_mix
#endif

	; Rendering bounds never change in the bootloader.
#ifdef THIN_CLIENT
	; Mirror ui_ctrl.video_flags bit 0 into GPIOR0.7 at VSYNC boundary.
	lds   ZL,      ui_ctrl + 4
	cbi   _SFR_IO_ADDR(GPIOR0), 7
	sbrc  ZL,      0
	sbi   _SFR_IO_ADDR(GPIOR0), 7
#endif
	ldi   ZL, (SYNC_HSYNC_PULSES - 1)
#if defined(FAST_RX) || defined(THIN_CLIENT)
	out   _SFR_IO_ADDR(GPIOR2), ZL
#else
	sts   sync_pulse, ZL
#endif

	; TIFR1 is bit-addressable on the 644P. SBI writes one only to OCF1A,
	; clearing that pending flag without disturbing the other timer flags.
	; This epilogue returns one cycle earlier, after the final sync edge.
	sbi   _SFR_IO_ADDR(TIFR1), OCF1A

	; Done

	rjmp  sync_ret



#if !defined(FAST_RX) && !defined(THIN_CLIENT)
sync_ctrl:

	; Lines before display: Read the controllers
	; ZL contains lines until transfer to video (0), which are used the
	; following manner:
	; 18: Raise controller latch pin
	; 17: Release controller latch pin
	; 1-16: Read controller data bits
	; The clock is normally kept low. Rising edges advance the shifer in
	; the controller.

	cpi   ZL,      17
	brcs  sync_ctrl_rd

	; Raise controller latch pin (maybe repeatedly for multiple scanlines,
	; it doesn't really matter); also this path contains the first
	; scanline after VSync, so also reprogram timer as needed.

	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN

	; Release controller latch pin when ZL (line counter) equals 17.

	brne  .+2
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN

	; Done

	rjmp  sync_ret

sync_ctrl_rd:

	; Read controller data bits. Do this along with pushing the sbi of the
	; clock as far back as possible to get a nice wide pulse.
	; Carry is set on entry (enters with a brcs)

	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	lds   r0,      joypad1_status_lo_t + 0
	lds   r1,      joypad1_status_lo_t + 1
	sbic  _SFR_IO_ADDR(JOYPAD_IN_PORT), JOYPAD_DATA1_PIN
	clc
	ror   r1
	ror   r0
	sts   joypad1_status_lo_t + 0, r0
	sts   joypad1_status_lo_t + 1, r1
	cpi   ZL,      1       ; ZL >= 1, so Carry is clear after this
	brne  sync_ctrl_rd1c
	sts   joypad1_status_lo   + 0, r0
	sts   joypad1_status_lo   + 1, r1
sync_ctrl_rd1c:
#if (P2_DISABLE == 0)
	lds   r0,      joypad2_status_lo_t + 0
	lds   r1,      joypad2_status_lo_t + 1
	sbis  _SFR_IO_ADDR(JOYPAD_IN_PORT), JOYPAD_DATA2_PIN
	sec
	ror   r1
	ror   r0
	sts   joypad2_status_lo_t + 0, r0
	sts   joypad2_status_lo_t + 1, r1
	cpi   ZL,      1
	brne  sync_ctrl_rd2c
	sts   joypad2_status_lo   + 0, r0
	sts   joypad2_status_lo   + 1, r1
sync_ctrl_rd2c:
#endif
	lpm   ZL,      Z
	lpm   ZL,      Z
	lpm   ZL,      Z
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN

#endif /* !FAST_RX && !THIN_CLIENT controller polling */
sync_ret:

	pop   r1
	pop   r0

sync_vmode_ret:

	pop   ZH
#if defined(FAST_RX) || defined(THIN_CLIENT)
	pop   ZL
#else
	in    ZL,      _SFR_IO_ADDR(GPIOR2)
#endif
	out   _SFR_IO_ADDR(SREG), ZL
	pop   ZL
	reti



#ifdef FAST_RX
; Most loading lines return to foreground immediately. The bar occupies
; the same final active scanline as the browser, without tile/icon fetches.
Loading_Line:
	cpi ZL, SYNC_HSYNC_PULSES - 1 - FIRST_RENDER_LINE - FRAME_LINES
	breq Loading_Bar
	cpi ZL, SYNC_HSYNC_PULSES - 2 - FIRST_RENDER_LINE - FRAME_LINES
	brne 1f
	sbi _SFR_IO_ADDR(GPIOR0), 6
1:
	rjmp sync_ret
Loading_Bar:
	push r18
	push r19
	RX_WAIT ZL, 163
	rcall Uart_Service
	lds r18, loading_progress
	mov r1, r18
	ldi r19, 0xFF
	tst r18
	breq 1f
	ldi r19, 7
1:
	out VIDEO_PORT, r19
	rcall Loading_Delay
	rjmp . ; Retain the bar edge cycle while testing its sole high width bit
	ldi r19, 0xFF
	sbrc r1, 7
	ldi r19, 7
	out VIDEO_PORT, r19
	ldi r18, 128
	sub r18, r1
	rcall Loading_Delay
	clr r0
	out VIDEO_PORT, r0
	rcall Uart_Service ; Drain both queued bytes at the bar tail
	rcall Uart_Service
	pop r19
	pop r18
	rjmp sync_ret
; r18 logical steps. Exactly 10*r18 + 10 cycles including RET.
; Poll every five steps and in the four-step tail. Total delay remains
; exact; the shorter tails need fewer than 40 cycles.
Loading_Delay:
	subi r18, 5
	brcs 1f
	rcall Uart_Service
	rcall joypad_wait_ret ; Seven cycles plus the two-cycle jump: nine total
	rjmp .
	rjmp Loading_Delay
1:
	subi r18, -5
	breq 3f
	cpi r18, 4
	breq 4f
2:
	WAIT ZL, 7
	dec r18
	brne 2b
3:
	ret
4:
	rcall Uart_Service
	nop
	ret
#endif

#ifdef THIN_CLIENT
; Blank / 8-line progress-bar mode when ui_ctrl.video_flags bit 0 is set.
; Leaves ~90% of CPU time free for foreground bulk UART/SD/SPM transfers while
; maintaining full NTSC sync and a bold 8-scanline progress bar on y=152..159.
Thin_Blank_Line:
	mov   ZH,      ZL
	subi  ZH,      SYNC_HSYNC_PULSES - 1 - FIRST_RENDER_LINE - 159
	cpi   ZH,      8
	brlo  Thin_Progress_Bar
#if BL_UART == 0
	breq  sync_pa7_pause            ; y=151 (63.5 us before bar): pause PA7!
	inc   ZH
	brne  3f
	sbic  _SFR_IO_ADDR(GPIOR0), 5
	sbi   _SFR_IO_ADDR(DDRA), PA7   ; y=160 (immediately after bar): resume PA7 if RPC open!
3:
#endif
	cpi   ZL,      SYNC_HSYNC_PULSES - 1 - FIRST_RENDER_LINE - FRAME_LINES
	brne  1f
	sbi   _SFR_IO_ADDR(GPIOR0), 6
1:
	rjmp  sync_ret
#if BL_UART == 0
sync_pa7_pause:
	cbi   _SFR_IO_ADDR(DDRA), PA7
	rjmp  sync_ret
#endif

Thin_Progress_Bar:
	push  r24
	push  r25
	rcall bl6_rx_poll               ; 26 cy exact
	WAIT_ZL 184                     ; 26 + 184 = 210 cy exact
	ldi   ZL,      lo8(pal_fg)
	ldi   ZH,      hi8(pal_fg)
	ldd   r24,     Z + 2            ; Active theme accent fill (init 0x38 in thin_disp_reset)
	ld    r25,     Z                ; Active theme track color (init 0xFF in thin_disp_reset)
	ldd   r0,      Z + 37           ; ui_ctrl + 5 = progress_px (0..255)
	clr   ZH
3:
	mov   ZL,      r25              ; Theme track
	cp    ZH,      r0
	brsh  4f
	mov   ZL,      r24              ; Theme accent fill
4:
	out   VIDEO_PORT, ZL
	subi  ZH,      -2               ; 128 steps x 8 cy = 1,024 cy (0..254 px)
	brne  3b
	out   VIDEO_PORT, r1            ; Black
	pop   r25
	pop   r24
	rjmp  sync_ret
#endif

#if !defined(FAST_RX) && !defined(THIN_CLIENT)
sync_vsync_mix:
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	lpm   ZL,      Z
	rjmp  .
	rjmp  update_sound     ; update_sound is accessible by rcall with proper linking order

sync_vsync_mix_68c:
	cbi   _SFR_IO_ADDR(GPIOR0), 1 ; 136 cycles wide pulses disabled
	sbi   _SFR_IO_ADDR(GPIOR0), 0 ; 68 cycles wide pulses enabled
	rcall sync_vsync_mix
	RX_WAIT  ZL,      901 - (AUDIO_OUT_HSYNC_CYCLES)
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT  ZL,      66
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT  ZL,      826
	ret

sync_vsync_mix_inv:
	cbi   _SFR_IO_ADDR(GPIOR0), 1 ; 136 cycles wide pulses disabled
	cbi   _SFR_IO_ADDR(GPIOR0), 0 ; 68 cycles wide pulses disabled
	rcall sync_vsync_mix
	RX_WAIT  ZL,      766 - (AUDIO_OUT_HSYNC_CYCLES)
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT  ZL,      134
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT  ZL,      772
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	RX_WAIT  ZL,      120
	ret
#endif



;
; Generate a H-Sync pulse
;
; For use by video modes when rendering a frame
;
; Clobbers: r0, r1, ZL, ZH, T flag
;
hsync_pulse:
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN
	rjmp  .
	rjmp  .
#if defined(FAST_RX) || defined(THIN_CLIENT)
	rjmp  .                ; update_sound's leading wait is two cycles shorter
#endif
	rcall update_sound
#if defined(FAST_RX) || defined(THIN_CLIENT)
	; update_sound already consumed this line, after emitting the sync edge.
	rjmp  .                ; Preserve the rasterizer's 154-cycle call duration
#else
	lds   ZL,      sync_pulse
	dec   ZL
	sts   sync_pulse, ZL
#endif
	ret



;************************************
; This flag is set on each VSYNC by
; the engine. This func is used to
; synchronize the programs on frame
; rate (60hz).
;
; C-callable
;************************************
.section .text.GetVsyncFlag
GetVsyncFlag:
	lds r24,sync_flags
	andi r24,SYNC_FLAG_VSYNC
	ret

;*****************************
; Clear the VSYNC flag.
; 
; C-callable
;*****************************
.section .text.ClearVsyncFlag
ClearVsyncFlag:
	lds r18,sync_flags
	andi r18,~SYNC_FLAG_VSYNC
	sts sync_flags,r18
	ret


;*****************************
; Waits VSYNCs
; C-callable
;     r24: Count of VSYNCs to wait
;*****************************
.section .text.WaitVsync
WaitVsync_One:
#ifdef THIN_CLIENT
	cbi   _SFR_IO_ADDR(GPIOR0), 6
1:
	sbis  _SFR_IO_ADDR(GPIOR0), 6
	rjmp  1b
	ret
#else
	ldi   r24, 1
WaitVsync:
	sbis  _SFR_IO_ADDR(GPIOR0), 6
	rjmp  WaitVsync
	cbi   _SFR_IO_ADDR(GPIOR0), 6
	dec   r24
	brne  WaitVsync
	ret
#endif


;*****************************
; Set rendering bounds
; C-callable
;     r24: First scanline to render
;     r22: Scan lines to render
;*****************************
.section .text.SetRenderingParameters
SetRenderingParameters_Default:
	ldi   r24,     FIRST_RENDER_LINE
	ldi   r22,     FRAME_LINES
SetRenderingParameters:
	sts   first_render_line_tmp, r24
	sts   render_lines_count_tmp, r22
	ret


;*****************************
; Clears a memory region
; Private assembly interface, not a fixed bootlib entry point.
; X: Start of memory region
; r25:r24: Length of memory region (nonzero)
; r1 must be zero. Startup clears it before calling.
; Returns X just past the region and r25:r24=0; sets Z, preserves T.
;*****************************
.section .text.ClearRAM
ClearRAM:
ClearRAM_l:
	st    X+,      r1
	sbiw  r24,     1
	brne  ClearRAM_l
	ret


;*****************************
; Return joypad 1 or 2 buttons status
; C-callable
; r24=joypad No (0 or 1)
; returns: (int) r25:r24
;*****************************
.section .text.ReadJoypad
.global ReadJoypad
#ifdef THIN_CLIENT
.global ReadJoypad32
.global ReadKeyboard
#endif
ReadJoypad:
#ifdef THIN_CLIENT
ReadJoypad32:
#endif

#if defined(FAST_RX) || defined(THIN_CLIENT)
	; Foreground-only polling replaces the sixteen interrupt-side shifts.
	; Interrupts stay enabled; a video interrupt can only lengthen a pulse.
#ifdef THIN_CLIENT
	; Simultaneous P1 + P2 32-bit SNES joypad & Hyperkin/OEM SNES mouse read:
	;   - 27.1 us LATCH, 27.1 us LATCH->CLK, 16.8 us/bit (> 7.9 us Hyperkin min),
	;     27.1 us pause between bits 16 & 17 (> 15.6 us Hyperkin min) AND
	;     27.1 us pause between dy (bit 24) & dx (bit 25).
	;   - Reads PA0 (P1) into r25:r24 / r23:r22 and PA1 (P2) into XH:XL / r20:r19.
	;   - If P2 has a SNES/Hyperkin mouse ((XH & 0xF0) == 0x80), sets GPIOR0.1 and
	;     adopts P2 mouse whenever P1 has no active buttons/mouse/kbd.
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
	rcall joypad_delay              ; 27.1 us LATCH pulse
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
	rcall joypad_delay              ; 27.1 us LATCH->CLK setup (Hyperkin >= 12 us)
	ldi   r20,     16
joypad_bit:
	rcall joypad_clk_bit            ; r0 = ~PINA (bit0 = P1, bit1 = P2)
	lsr   r0
	ror   r25
	ror   r24
	lsr   r0
	ror   XH
	ror   XL
	rcall jp_next_bit
	brne  joypad_bit
	rcall joypad_delay              ; 27.1 us inter-word pause (Hyperkin >= 15.6 us)
	ldi   r20,     16
joypad32_bit:
	rcall joypad_clk_bit            ; r0 = ~PINA (bit0 = P1, bit1 = P2)
	lsr   r0
	rol   r22
	rol   r23
	lsr   r0
	rol   r18
	rol   r19
	rcall jp_next_bit
	brne  joypad32_bit
	; Detect P2 idle-low PS/2 keyboard (XH:XL == 0xFFFF -> r21 = 0xFF)
	mov   r21,     XL
	and   r21,     XH
	; Detect P2 SNES/Hyperkin mouse ((XH & 0xF0) == 0x80)
	mov   ZL,      XH
	andi  ZL,      0xF0
	cpi   ZL,      0x80
	brne  jp_done
	sbi   _SFR_IO_ADDR(GPIOR0), 1   ; Mouse present on P2 (stays set even during P1 presses)
	mov   ZL,      r25
	andi  ZL,      0x8F             ; P1 buttons bits 8..11 or P1 mouse/kbd bit 15
	or    ZL,      r24              ; P1 buttons bits 0..7
	brne  jp_done                   ; P1 active -> deliver P1 input this frame
	movw  r24,     XL               ; Adopt P2 mouse word 1 (0x8000 + L/R + speed)
	movw  r22,     r18              ; Adopt P2 mouse word 2 (dy:dx)
jp_done:
	ret
jp_next_bit:
	dec   r20
	cpi   r20,     8
	brne  1f
	rcall joypad_delay              ; 27.1 us inter-byte pause (Hyperkin-safe)
1:
	tst   r20
	ret
joypad_clk_bit:
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	rcall joypad_fast_delay         ; 8.1 us CLK LOW
	in    r0,      _SFR_IO_ADDR(JOYPAD_IN_PORT)
	com   r0                        ; Active-low -> active-high (bit0=P1, bit1=P2)
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
joypad_fast_delay:
	ldi   ZL,      112              ; 343 cy = 12.0 us (24.5 us/bit, >3x Hyperkin min)
	rjmp  joypad_wait_loop

; Poll Uzebox PS/2 keyboard on Port 1 & Port 2 (Uzebus SEND_END 0x01).
; Only sends Uzebus SEND_END when P1 (0xFFFF) or P2 (r21==0xFF) is an idle-low keyboard,
; so a SNES/Hyperkin mouse on P1 or P2 NEVER sees CLOCK pulsed while LATCH=1.
; Output: r25:r24 = cleared if P1 is keyboard (0xFFFF), r21 = PS/2 scancode (0 if none),
;         GPIOR0 bit 3 (BL6_FLAG_KBD) updated. Preserves r23:r22.
ReadKeyboard:
	cbi   _SFR_IO_ADDR(GPIOR0), 3
	mov   ZL,      r24
	and   ZL,      r25
	inc   ZL
	mov   r0,      ZL               ; r0 == 0 iff P1 is keyboard (0xFFFF)
	breq  kb_poll
	cpi   r21,     0xFF
	breq  kb_poll
	clr   r21
	ret
kb_poll:
	sbi   _SFR_IO_ADDR(GPIOR0), 3
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
	rcall joypad_fast_delay
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	rcall joypad_fast_delay
	ldi   r18,     8
kb_bit_loop:
	cpi   r18,     1
	brne  1f
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
1:
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	lpm   ZL,      Z                ; 3 cy delay (2 B vs rjmp .+nop 4 B)
	in    ZL,      _SFR_IO_ADDR(JOYPAD_IN_PORT)
	lsr   ZL
	rol   r20
	lsr   ZL
	rol   r19
	sbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	dec   r18
	brne  kb_bit_loop
	cbi   _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN

	tst   r0
	brne  1f
	clr   r24
	clr   r25
	cpi   r20,     0xFF
	brne  2f
1:
	clr   r20
	inc   r21
	brne  2f
	cpi   r19,     0xFF
	breq  2f
	mov   r20,     r19
2:
	mov   r21,     r20
	ret
#else
	; One common ~27 us delay exceeds both latch and clock setup times.
	sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
	rcall joypad_delay
	cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_LATCH_PIN
	ldi r18, 16
joypad_bit:
	cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	rcall joypad_delay
	sec
	sbic _SFR_IO_ADDR(JOYPAD_IN_PORT), JOYPAD_DATA1_PIN
	clc
	ror r25
	ror r24
	sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
	rcall joypad_delay
	dec r18
	brne joypad_bit
	ret
#endif
.global joypad_delay
joypad_delay:
	ldi ZL, 0
.global joypad_wait_loop
joypad_wait_loop:
	dec ZL
	brne joypad_wait_loop
	.global joypad_wait_ret
joypad_wait_ret:
	ret
#else

#if P2_DISABLE == 0
	tst   r24
	brne  rj_p2
#endif

	lds   r24,     joypad1_status_lo
	lds   r25,     joypad1_status_lo + 1
readjp_ret:
; Note: Soft reset is removed in the bootloader (no real purpose there)
;	cpi   r24,     (BTN_START | BTN_SELECT | BTN_Y | BTN_B)
;	breq  .+2
	ret
;	jmp   SoftReset

#if P2_DISABLE == 0
rj_p2:
	lds   r24,     joypad2_status_lo
	lds   r25,     joypad2_status_lo + 1
	rjmp  readjp_ret
#endif


#endif /* FAST_RX || THIN_CLIENT */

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


;****************************
; Read byte from EEPROM
; Private bootloader helper: byte address in r24, zero register r1=0.
; Only EEPROM byte 0x16 is used. No fixed bootlib EEPROM entry exists.
; r24 - value read
;****************************
.section .text.ReadEeprom
ReadEeprom_Head:
	ldi   r24, 0x16
#ifdef THIN_CLIENT
.global ReadEeprom_0
ReadEeprom_0:
	clr   r25
#endif
ReadEeprom:

	; Wait for completion of previous write
	sbic  _SFR_IO_ADDR(EECR), EEPE
	rjmp  ReadEeprom
	; Set up address (r25:r24) in address register
#ifdef THIN_CLIENT
	out   _SFR_IO_ADDR(EEARH), r25
#else
	out   _SFR_IO_ADDR(EEARH), r1 ; Private calls only: raw preference at 0x16
#endif
	out   _SFR_IO_ADDR(EEARL), r24
	; No interrupt path touches EEPROM; leave the caller's I/T flags intact.
	; Start eeprom read by writing EERE
	sbi   _SFR_IO_ADDR(EECR), EERE
	; Read data from Data Register
	in    r24,     _SFR_IO_ADDR(EEDR)
	ret


;****************************
; Wait for the specified amount of clocks * 4
; Note this is approximative. 
; C callable
; r25:r24 - clocks to wait
;****************************
.global WaitClocks
.section .text.WaitClocks
WaitClocks:

1:	
	sbiw r24,1
	brne 1b
		
	ret

;****************************
; Turns on the onboard LED on PD4
; C callable
;****************************
.global SetLedOn
.section .text.SetLedOn
SetLedOn:
	sbi _SFR_IO_ADDR(PORTD),PD4
	ret

;****************************
; Turns off the onboard LED on PD4
; C callable
;****************************
.global SetLedOff
.section .text.SetLedOff
SetLedOff:
	cbi _SFR_IO_ADDR(PORTD),PD4
	ret

;****************************
; Toggles the onboard LED on PD4
; C callable
;****************************
.global ToggleLed
.section .text.ToggleLed
ToggleLed:
	sbi _SFR_IO_ADDR(PIND),PD4
	ret
