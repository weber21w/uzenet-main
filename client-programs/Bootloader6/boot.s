/*
 *  Boot-up routine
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


;
; Main entry point. There is no standard C library, I just still call it this
; way (the kernel jumps explicitly to this routine now). This doesn't return.
;
; The 'T' flag if set indicates boot request by a prepared SD structure.
;
.section .text
.global main
main:
#ifdef PAGE_STATUS
	clr r11              ; No valid browser page during startup discovery.
	clr r4               ; Status RX position until a transfer reuses it for CRC.
#endif

	;
	; Booting:
	;
	; Four outcomes are possible:
	;
	; - (1) Booting the last programmed game
	; - (2) Starting the game selector
	; - (3) Programming a game from the SD card
	; - (4) Boorloader request with a prepared SD structure
	;
	; (4) has priority (T flag) over everything: the application requested
	; programming a new .uze file. SD structure is set up for it, the card
	; is already initialized.
	;
	; (3) has priority unless a controller button is pressed. This checks
	; whether there is an SD card in the socket, if so, whether it has a
	; single .uze file. If the card carries a single .uze, assume the user
	; wants to run that.
	;
	; (2) takes place when by the EEPROM there is either no game
	; programmed or by the EEPROM starting the game selector is
	; configured or any button is held down on P1's controller.
	;
	; (1) happens otherwise.
	;

	; Prepare the monochrome tileset for messages

	rcall Tileset_Load

	; Read the raw boot preference; games handle EEPROM initialization.
	rcall ReadEeprom_Head
	mov   r9, r24

	; Check whether a bootloader request was made. If so, program by the
	; already initialized SD structure.

	brts  main_bootld_req_bypass

	; Check controller, if button is held down, start Game Selector. At
	; least waiting one Vsync is necessary for controller data (wait more
	; for power stabilization and sync stablizitation on a display). This
	; detects controller activity within a time frame for smoother
	; soft-resets.

	ldi   r16,     45      ; Collect presses for 45 frames

main_cread_loop:

	rcall Uart_Poll        ; PC may enter upload during the reset window
	rcall WaitVsync_One
	rcall ReadJoypad       ; 1 player (DISABLE_P2 == 1), so no parameters
	or    r24,     r25
	brne  main_nogame      ; Enter the list as soon as a button is pressed
	dec   r16
	brne  main_cread_loop

	; Preserve BL5 automatic flashing when exactly one .uze is present.
	; Only the browser needs the SD theme; flashing uses the built-in bar.
	rcall Res_FAT_Init
	brne  main_nosd
	ldi   r20, 2           ; Stop searching once multiple games are known
	rcall Res_DIR_List
	cpi   r24, 1
	brne  main_nosd
	; The completed startup countdown left r16=0; FAT/directory preserve it.
	; Share selection/programming with Start, bypassing the EEPROM-save path.
	rjmp  game_program

main_bootld_req_bypass:
#ifdef TEXTURED_BAR
	ldi   r24, 1
	sts   bar_pending, r24 ; Optional mailbox is consumed at first progress update
#endif
	rcall Res_FAT_Init     ; Reinit card (needed to set up SPI, does not touch file positions)
	rjmp  Res_Prog_Uze_Nw  ; Same immediate start as ordinary SD flashing

main_nosd:

	; Check ROM: First byte must not be 0x00 or 0xFF. This mostly guards
	; initial programming.

	ldi   ZL,      0
	ldi   ZH,      0
	lpm   r24,     Z
	inc   r24             ; 0xFF -> 0, 0x00 -> 1; both fail the guard
	cpi   r24,     2
	brlo  main_nogame

	; Game may start if Bootloader flag (set nonzero) permits

	cpse  r9,      r1
	rjmp  Prog_Uze_Boot_Game

main_nogame:

	; Entering the game selector is requested

	rjmp  Game_Selector
