/*
 *  Directory listing functions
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


.section .text



/* Private directory scan. r20=1 finds the font, 2 checks autoflash,
 * 0x80 counts all ROMs and caches the 16-entry page containing r17:r16.
 * Returns r25:r24=count (saturates at 65535), r7=cached entries (0..16).
 * Z is set exactly when the returned 16-bit count is zero.
 * A successful font lookup also returns r20=0 (completed name comparison).
 * Preserves r4:r5 and r9:r17; clobbers r2:r3, r6:r8, Y and
 * the usual FAT scratch registers. No public BL5 API changes.
 */
.global DIR_Match, Res_DIR_List, Res_DIR_Font
Res_DIR_List:
Res_DIR_Font:
DIR_Match:
	mov   r6, r20          ; 0x80=page/count, 1=font, 2=autoflash
	clr   r2
	clr   r3              ; Total matching entries
	clr   r7              ; Entries cached on this page
	ldi   YL, lo8(res_file_list)
	ldi   YH, hi8(res_file_list)
	rcall Res_sd_struct_r25_r24
	rcall FAT_Select_Root

	clr   r8
	; Only the entry within a sector matters; wrap every 256 entries.
	rjmp  DIR_List_nextsec ; Read the first sector without advancing

DIR_List_loop:

	inc   r8

	; If dir. entry low 4 bits are zero, that's the beginning of a 512
	; byte sector which has to be loaded.

	mov   ZL,      r8
	andi  ZL,      0x0F
	brne  DIR_List_secloaded

	rcall Res_FAT_Next_Sector
	brne  DIR_List_ret
DIR_List_nextsec:
	rcall Res_FAT_Read_Sector
	brne  DIR_List_ret
	; The page-aligned read ends with ZL=0, matching this sector's first slot.

DIR_List_secloaded:

	; The appropriate sector of the root directory is loaded in the
	; sector buffer. Try to match the file.

	; Sector buffer is page aligned: (entry & 15) * 32, with carry
	; selecting the second RAM page of the sector. ZL already holds the slot
	; from the boundary check, or zero from the just-completed sector read.
	swap  ZL
	lsl   ZL
	ldi   ZH,      hi8(res_sd_sector)
	adc   ZH,      r1

	ldi   XL,      lo8(res_sd_struct)
	ldi   XH,      hi8(res_sd_struct)
	rcall FAT_Get_File_Cluster_XZ

	cp    r22,     r1      ; (r1 is zero)
	cpc   r23,     r1
	cpc   r24,     r1
	cpc   r25,     r1
	breq  DIR_List_loop    ; Start cluster zero: Invalid entry, continue

	ldd   r20,     Z + 0   ; First char: Check if file is valid
	cpi   r20,     0x20    ; Not a valid ASCII character
	brcs  DIR_List_loop
	cpi   r20,     0xE5    ; Erased file marker
	breq  DIR_List_loop
	cpi   r20,     0x5F    ; Underscore. MAC OS X dotfiles appear like this
	breq  DIR_List_loop
	sbrc  r6, 0
	rjmp  DIR_Font_match
	; UZE is also the first three bytes of the font's filename.
	ldi   r20, 3
	adiw  ZL, 8
	rjmp  DIR_Name_match

; Between the sector reads and count checks, all exits fit short branches.
DIR_List_ret:
	movw  r24, r2
	sbiw  r24, 0          ; Both font and browser callers test for an empty scan
	ret

DIR_Font_match:
	; Exact UZE header + padded 60 KiB program + two theme sectors.
	ldd   r18, Z + 28
	ldd   r19, Z + 29
	cpi   r19, 0xF6
	brne  DIR_Font_skip
	ldd   r19, Z + 30
	or    r18, r19
	ldd   r19, Z + 31
	or    r18, r19
	brne  DIR_Font_skip
	ldi   r20, 11
DIR_Name_match:
	movw  XL, ZL
	ldi   ZL, lo8(font_filename)
	ldi   ZH, hi8(font_filename)
	rcall DIR_Compare_Name
	brne  DIR_Font_skip
	; Cluster registers were obtained before comparing the name.
DIR_Matched:
	; The theme editor remains selectable but isn't a game for autoflash.
	sbrs  r6, 1           ; Only mode 2 is the automatic one-game check
	rjmp  DIR_Matched_game
	sbiw  XL, 11          ; Undo the extension comparison's directory pointer
	sbiw  ZL, 3           ; Font filename begins with the matched UZE bytes
	ldi   r20, 8
	rcall DIR_Compare_Name
	breq  DIR_Font_skip    ; Exclude the exact theme name from autoflash only
DIR_Matched_game:
	; Font/autoflash cache their first one/two matches. Normal browsing
	; caches only indices sharing the selection's upper twelve bits.
	sbrs  r6, 7
	rjmp  DIR_Store
	mov   r18, r2
	eor   r18, r16
	andi  r18, 0xF0
	brne  DIR_Count
	cp    r3, r17
	brne  DIR_Count
DIR_Store:
	st    Y+, r22
	st    Y+, r23
	st    Y+, r24
	st    Y+, r25
	inc   r7
DIR_Count:
	ldi   r18, 0xFF
	sub   r2, r18
	sbc   r3, r18
	cp    r2, r18
	cpc   r3, r18
	breq  DIR_List_ret    ; Stop at 65535, before counting an unaddressable ROM
	cp    r7, r6
	breq  DIR_List_ret
DIR_Font_skip:
	rjmp DIR_List_loop

; Compare r20 bytes of RAM X against flash Z; Z flag reports equality.
; Shared by the extension, full theme filename and autoflash exclusion.
DIR_Compare_Name:
	ld    r18, X+
	lpm   r19, Z+
	cp    r18, r19
	brne  1f
	dec   r20
	brne  DIR_Compare_Name
1:
	ret

.global font_filename
font_filename:
	.ascii "UZENET  UZE"
	.balign 2
