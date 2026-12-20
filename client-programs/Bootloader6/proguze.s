/*
 *  Burns a .uze file in the ROM with progress bar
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
#include "uart.h"
#include "kernel/defines.h"


.section .text



;
; Programs a complete .uze file into ROM. All sources use one progress line
; on a cleared black screen, with no selector, icon or metadata.
;
; If programming is successful, the game is started.
;
; Note that the file position is not reset before programming to support
; uploading images contained within other files.
;
; Private entry uses res_sd_struct, with the file already selected.
; Every loader entry initializes its buffer to res_sd_sector; Bootld_Request
; first copies the game's file position into this same private structure.
; Does not return (reboots).
;
.global Prog_Uze_ramloop
Prog_Uze_ramloop:
	ldi   XL, lo8(res_sd_sector)
	ldi   XH, hi8(res_sd_sector)
	rcall upload_copy
	rjmp  Prog_Uze_sector

; Start/autoflash select the cached file, then enter the shared SD path.
.global game_program
game_program:
	mov   r20, r16
	rcall Res_FAT_Select_Cluster_list

; Private fixed-structure callers share Prog_Uze's entry directly.
.global Res_Prog_Uze_Nw, Res_Prog_Uze
Res_Prog_Uze_Nw:
Res_Prog_Uze:

.global Prog_Uze
.global Prog_Uze_Boot_Game
Prog_Uze:

	clt                    ; SD source, versus staged RAM source

	; Load file info

	rcall Res_FAT_Read_Sector
	brne  Prog_Uze_fail
	; Successful reads leave Z just past the sector. Rewind that pointer;
	; subtracting two from its high byte preserves the buffer's low byte.
	subi  ZH, 2
.global Prog_Uze_header
Prog_Uze_header:
	ldd   r24,     Z + 8
	ldd   r25,     Z + 9
	ldd   r22,     Z + 10
	ldd   r23,     Z + 11  ; Program size in r23:r22:r25:r24
	or    r22,     r23
	brne  Prog_Uze_invalid ; Executable size must fit in the low word
	sbiw  r24,     1       ; size - 1: zero wraps to 0xFFFF and is rejected
	cpi   r25,     0xF0
	brsh  Prog_Uze_invalid ; Accept size - 1 < 61440, i.e. size 1..61440
	lsr   r25
	inc   r25              ; ceil(size / 512) = ((size - 1) >> 9) + 1
	mov   r12,     r25     ; r12: Count of sectors to program
.global Prog_Uze_start
Prog_Uze_start:
	; The validated header can now be overwritten by FAT/file data.
#ifdef TEXTURED_BAR
	; The experimental UART path consumes its mailbox before opening SPI RAM.
	; Keep those colors/tiles intact; SD applies its mailbox in progress_init.
	rcall Graphics_ClearVRAM
#else
	rcall Graphics_Loading
#endif
#ifdef TEXTURED_BAR
	rcall Prog_Uze_progress_init
#else
	clr   r16              ; Loading already cleared the empty progress track.
#endif
Prog_Uze_ploop:
	brts  Prog_Uze_ramloop
	rcall Res_FAT_Next_Sector
	brne  Prog_Uze_fail
	rcall Res_FAT_Read_Sector
	brne  Prog_Uze_fail
Prog_Uze_sector:
	rcall Res_sd_struct_r25_r24
	mov   r22,     r16
	rcall Prog_Sector
	; The fixed routine's final AND sets Z exactly for failure (r24=0).
	brne  1f
	brtc  Prog_Uze_fail
	rjmp  upload_failed
1:
	inc   r16
	rcall Prog_Uze_progress
	cp    r16,     r12
	brne  Prog_Uze_ploop
1:
	brtc  Prog_Uze_Boot_Game
.global upload_flash_done
upload_flash_done:
	rcall SpiRam_End
#ifdef GRANT_RX
	rcall upload_finish
#else
	rcall upload_complete
#endif


	; Successfully reaching this point means the game is programmed


	; Boot game

Prog_Uze_Boot_Game:

#ifdef GRANT_RX
	ldi   r24, 0x1d       ; Release ESP boot mode before any application UART use
	rcall upload_send
	rcall upload_tx_complete
#endif
	cli
	ldi   r24,     (1 << IVCE)
	out   _SFR_IO_ADDR(MCUCR), r24
	out   _SFR_IO_ADDR(MCUCR), r1 ; Clear IVSEL: Move vectors to 0x0000
	sts   _SFR_MEM_ADDR(BL_UCSRB), r1 ; Release selected UART to the application
	jmp   0x0000

.global Prog_Uze_fail
Prog_Uze_invalid:
; Only the SD entry reads a UZE header; it cleared T before validation.
; UART validates its raw executable length separately before Prog_Uze_start.
Prog_Uze_fail:

	; Couldn't program the game. Display error

	ldi   r21, lo8(res_text_prguzeerr)
	rcall Graphics_Message

	; Wait 3 secs, then return to the ROM list.

.global Prog_Uze_wait
Prog_Uze_wait:
	ldi   r24,     180
	rcall WaitVsync
	rjmp  Game_Selector

