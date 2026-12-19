/*
 *  Common data resources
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



.section .bss


;
; SD card and FAT structure
;
; res_sd_struct
;
; This is defined in kernel/uzeboxCore.s to allow for passing such a
; structure as init parameter to the bootloader, used to request loading a
; new application by user applications.
;



;
; Sector buffer
;
.global res_sd_sector
res_sd_sector:
	.space 512

	; Spare workspace used by the optional background status prototype.
	; Loading now reuses res_sd_sector; no header retention is needed.
.global res_flash_sector
res_flash_sector:
	.space 512

;
; Sixteen cached first clusters for the visible page
;
.global res_file_list
res_file_list:
	.space 16 * 4



.section .text

#ifdef FAST_RX
; Compact fixed error panel. E1/E2 work with the built-in font; E3 (empty
; list) is reached only after the SD font has loaded. Bare E is transfer error.
.global res_text_prguzeerr, res_text_waitsd, res_text_empty, res_text_noram
.equ res_text_prguzeerr, 0
.equ res_text_waitsd, '1' - 32
.equ res_text_empty, '3' - 32
.equ res_text_noram, '2' - 32
.global Graphics_Message, Res_Graphics_CopyROM
Graphics_Message:
	rcall Graphics_ClearVRAM
	ldi XL, lo8(vram + 9 * 38 + 3)
	ldi XH, hi8(vram + 9 * 38 + 3)
Res_Graphics_CopyROM:
	ldi r24, 'E' - 32
	st X+, r24
	st X+, r21
	ret
#else
; Keep the short strings together before code so all profiles share a page.
.global res_text_prguzeerr
.global res_text_waitsd
.global res_text_empty
.global res_text_noram
.equ	res_text_prguzeerr, RGCR_data_prguzeerr
.equ	res_text_waitsd,    RGCR_data_waitsd
.equ	res_text_empty,     RGCR_data_empty
.equ	res_text_noram,     RGCR_data_year

RGCR_data_list:

RGCR_data_prguzeerr:
	.byte ('E' - 32) | 0x80 ; Transfer/program failure, including fallback font

RGCR_data_waitsd:
	.byte 'E' - 32, ('1' - 32) | 0x80

RGCR_data_empty:
	.byte 'E' - 32, 'M' - 32, 'P' - 32, 'T' - 32, ('Y' - 32) | 0x80

RGCR_data_year:
	.byte 'E' - 32, ('2' - 32) | 0x80

RGCR_data_end:

.balign 2



;
; Common error panel. r21 holds the message selector across ClearVRAM.
; Both routines below are private UI helpers, outside the fixed BL5 API.
;
.global Graphics_Message
Graphics_Message:
	rcall Graphics_ClearVRAM
	ldi   XL, lo8(vram + 9 * 38 + 3)
	ldi   XH, hi8(vram + 9 * 38 + 3)
	; Fall through to the message copier.

;
; Copies text terminated by bit 7 of its last tile. r21 supplies the low
; ROM address; all messages share a flash page. X is the destination and
; advances by the byte count. Clobbers r20, Z and T.
;
.global Res_Graphics_CopyROM
Res_Graphics_CopyROM:
	; Private UI callers maintain the zero register r1.
	mov   ZL,      r21
	ldi   ZH,      hi8(RGCR_data_list)
RGCR_copy:
	lpm   r20,     Z+
	bst   r20,     7
	andi  r20,     0x7F
	st    X+,      r20
	brtc  RGCR_copy
	ret



#endif /* FAST_RX */
