/*
 *  Graphics support functions
 *  Copyright (C) 2017 Sandor Zsuga (Jubatian)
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
*/



#include <avr/io.h>
#include "kernel/defines.h"
#include "include/uzenet_display.h"

.global progress_row, progress_column, progress_cells, progress_line
.equ progress_row, BL6_PROGRESS_ROW
.equ progress_column, BL6_PROGRESS_COLUMN
.equ progress_cells, BL6_PROGRESS_CELLS
.equ progress_line, BL6_PROGRESS_LINE



.section .text


#ifndef BAR_DEMO
; Flash progress shares the painter's entry instead of jumping to it.
.global Prog_Uze_progress
#ifdef TEXTURED_BAR
.global Prog_Uze_progress_init
Prog_Uze_progress_init:
	rcall Bar_Request
	clr   r16
#endif
Prog_Uze_progress:
	mov   r24, r16
	mov   r22, r12
#endif

; Draw r24/r22 complete across the progress row (0 <= r24 <= r22 <= 255).
; A 16-bit product and repeated subtraction need no divide helper. Preserves T and all persistent registers.
; Clobbers r0:r1 (zero), r18:r19, r24:r25, X. T is preserved.
.global Graphics_Progress
Graphics_Progress:
#ifdef FAST_RX
	ldi r18, 128
	mul r24, r18
	movw r24, r0
	clr r1
	ldi r18, 255
1:
	inc r18
	sub r24, r22
	sbc r25, r1
	brcc 1b
	sts loading_progress, r18
	ret
#else
#ifdef TEXTURED_BAR
	lds   r18, bar_row
	ldi   r19, 38
	mul   r18, r19
	ldi   XL, lo8(vram)
	ldi   XH, hi8(vram)
	add   XL, r0
	adc   XH, r1
	clr   r1
#else
	ldi   XL, lo8(vram + BL6_PROGRESS_ROW * 38 + BL6_PROGRESS_COLUMN)
	ldi   XH, hi8(vram + BL6_PROGRESS_ROW * 38 + BL6_PROGRESS_COLUMN)
#endif
	ldi   r18, BL6_PROGRESS_CELLS
	ldi   r19, 123
	mul   r24, r18
	movw  r24, r0
	clr   r1
1:
	sub   r24, r22
	sbc   r25, r1
	brcc  2f
#ifdef TEXTURED_BAR
	ldi   r19, 124
#else
	clr   r19
#endif
2:
	st    X+, r19
	dec   r18
	brne  1b
	ret
#endif
#ifndef BAR_DEMO
; Clears the VRAM. Use this instead of ClearVRAM as it uses the ClearRAM
; function in the kernel added for the bootloader.
;
.global Graphics_ClearVRAM
Graphics_ClearVRAM:
	sts   icon_valid, r1   ; Clearing a panel also hides its icon/highlight.
#ifdef FAST_RX
	cbi _SFR_IO_ADDR(GPIOR0), 7
#endif
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	ldi   r24,     (VRAM_SIZE & 0xFF)
	ldi   r25,     (VRAM_SIZE >> 8)
	rjmp  ClearRAM

#endif



;
