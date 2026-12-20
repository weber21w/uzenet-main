/*
 *  Game Selector of the bootloader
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

.section .text
.global Game_Selector
Game_Selector:
#ifdef GRANT_RX
	rcall Uart_Slow
#endif
#ifdef PAGE_STATUS
	clr   r4              ; Discard any partial status reply on selector entry.
#endif
	clr   r11             ; Card/list valid flag
	ldi   r24, 0xFF
	mov   r10, r24        ; Previous buttons
Game_Selector_loop:
	rcall Uart_Poll
	rcall WaitVsync_One
	tst   r11
	brne  game_card_ready
	; A missing card/theme must leave foreground time for UART discovery.
	; Retry only on the poll which sent a probe; keep the ready-card path
	; unchanged and reuse the existing counter instead of another timer.
	; Uart_Poll returns the counter in r18; WaitVsync_One/ISRs preserve it.
	cpi   r18, 59
	brne  Game_Selector_loop
game_retry_card:
	rcall Res_FAT_Init
	brne  game_no_card
	rcall Tileset_SD
	breq  game_no_card
	mov   r11, r24        ; Tileset_SD returned 1: card/list ready
game_first_page:
	clr   r16
	clr   r17             ; Selected ROM, 0..65534
	rjmp  game_load_page

; Keep the error panel within short-branch range of all SD reads.
game_read_error:
game_no_card:
	ldi   r21, lo8(res_text_waitsd)
	rjmp  game_message
game_empty:
	ldi   r21, lo8(res_text_empty)
game_message:
	clr   r11              ; All error paths invalidate the private card state
	rcall Graphics_Message
	rjmp  Game_Selector_loop

game_card_ready:
	cp    r16, r14
	cpc   r17, r15
	brne  1f
	rjmp  game_input
1:
	sts   icon_valid, r1
	mov   r24, r16
	eor   r24, r14
	andi  r24, 0xF0
	brne  game_load_page
	cp    r17, r15
	breq  game_list_ready ; Same page: retain titles/status; refresh details only.
game_load_page:
	ldi   r20, 0x80
	rcall Res_DIR_List
	movw  r12, r24        ; Total count; preserve the scanner's empty-result flag
	breq  game_empty
	cp    r16, r12
	cpc   r17, r13
	brsh  game_first_page ; Card contents changed: rebuild a valid first page
game_redraw:
	rcall Graphics_ClearVRAM
	clr   r8              ; Row within the cached page
	ldi   YL, lo8(vram + 38 + 1)
	ldi   YH, hi8(vram + 38 + 1)
game_list_row:
	; A nonempty directory and in-range selection guarantee a cached row.
	mov   r20, r8
	rcall Res_FAT_Read_Cluster_list
	brne  game_read_error
	movw  XL, YL
	ldi   ZL, lo8(res_sd_sector + 14)
	ldi   ZH, hi8(res_sd_sector + 14)
	rcall Game_Selector_dispfiledata
	movw  YL, XL
#ifdef PAGE_STATUS
	rcall Status_Row
#endif
	inc   r8
	cp    r8, r7
	brlo  game_list_row
game_list_ready:
	movw  r14, r16
	mov   r20, r16
	rcall Res_FAT_Read_Cluster_list
	brne  game_read_error
game_show_title:
	; Share the icon-enable byte with the highlight's first remaining line.
	; List rows 1..16 begin with 184, 176, ... 64 active lines remaining.
	mov   r18, r16
	swap  r18
	lsr   r18
	andi  r18, 0x78       ; Eight times the row within this page
	ldi   r24, 184
	sub   r24, r18
	sts   icon_valid, r24
	ldi   XL, lo8(vram + 18 * 38 + 4)
	ldi   XH, hi8(vram + 18 * 38 + 4)
	ldi   ZL, lo8(res_sd_sector + 46)
	ldi   ZH, hi8(res_sd_sector + 46)
	rcall Game_Selector_dispfiledata
	; Two 32-character description lines, with one blank row above them.
	adiw  XL, 38
	ldi   ZL, lo8(res_sd_sector + 0x153)
	ldi   ZH, hi8(res_sd_sector + 0x153)
	rcall Game_Selector_dispfiledata
	rcall Game_Selector_dispfiledata
	; Current entry and total, right aligned above the list.
	ldi   XL, lo8(vram + 26)
	ldi   XH, hi8(vram + 26)
	movw  r24, r16
	adiw  r24, 1
	rcall game_decimal
	ldi   r21, '/' - 32
	st    X+, r21
	movw  r24, r12
	rcall game_decimal
	rcall game_draw_boot
game_input:
	rcall ReadJoypad
	mov   r22, r24
	eor   r22, r10
	and   r22, r24
	mov   r10, r24
	; Start flashes the displayed selection even if a direction is pressed
	; simultaneously; a page change is drawn before the next input poll.
	mov   r24, r22
	andi  r24, BTN_START | BTN_SELECT
	brne  game_action
	; Horizontal buttons select the first entry of the adjacent 16-ROM
	; page. Fold them into the same forward/backward path as Up/Down.
	ldi   r24, 1
	mov   r18, r22
	andi  r18, BTN_LEFT | BTN_RIGHT
	breq  2f
	ldi   r24, 16
	andi  r16, 0xF0
	lsr   r18
	lsr   r18
	or    r22, r18
2:
	sbrs  r22, 5
	rjmp  1f
	add   r16, r24
	adc   r17, r1
1:
	sbrs  r22, 4
	rjmp  game_check_start
	sub   r16, r24
	sbc   r17, r1
	brcc  game_check_start
	movw  r16, r12
	subi  r16, 1
	sbci  r17, 0
game_check_start:
	cp    r16, r12
	cpc   r17, r13
	brlo  game_start_valid
	clr   r16
	clr   r17
game_start_valid:
	sbrc  r24, 4          ; Page wrap selects the first row of the last page
	andi  r16, 0xF0
	sbrs  r22, 0           ; B toggles which boots first
	rjmp  Game_Selector_loop
	neg   r9              ; Any nonzero raw EEPROM preference toggles to zero
	sbc   r9, r9
	inc   r9
	rcall game_draw_boot
	rjmp  Game_Selector_loop
game_action:
; Foreground-only. The mode is saved when flashing, as in original BL5.
; ReadEeprom leaves address 0x16 selected; no interrupt code uses EEPROM.
	rcall ReadEeprom_Head
	cp    r24, r9
	breq  1f
	out   _SFR_IO_ADDR(EEDR), r9
	cli
	sbi   _SFR_IO_ADDR(EECR), EEMPE
	sbi   _SFR_IO_ADDR(EECR), EEPE
	sei
1:
#ifdef PAGE_STATUS
	sbrc  r22, 3          ; Start wins if both actions were pressed together.
#endif
	rjmp  game_program

#ifdef PAGE_STATUS
game_update:
	mov   r24, r16
	ori   r24, 0xF0       ; Four tag bits distinguish an action from a query.
	rcall Status_Send
	rcall Graphics_Loading
	clr   r11             ; Consume old status replies without drawing them.
1:
	rcall upload_wait
	rcall Status_Byte
	brcs  1b
	cpi   r24, 0x1b
	brne  1b
	; Service entry discards this call's return address, as for Uart_Poll.
	rcall upload_begin
#endif

game_draw_boot:
	ldi   r21, 'B' - 32    ; Bootloader first; any nonzero preference means game
	cpse  r9, r1
	ldi   r21, 'G' - 32
	sts   vram + 1, r21
	ret

Game_Selector_dispfiledata:

	; XH:XL: VRAM target
	; ZH:ZL: Source RAM area

	ldi   r20,     32
Game_Selector_dfd_l:
	ld    r21,     Z+
	subi  r21,     0x20
	cpi   r21,     95
	brcs  .+2
	ldi   r21,     ' ' - 0x20
	st    X+,      r21
	dec   r20
	brne  Game_Selector_dfd_l
	adiw  XL, 6            ; Next 38-column row, same starting column
	ret




; Unsigned r25:r24, five columns, leading spaces. X advances five.
; The five cells must lie within one SRAM page (true for both header fields).
; Clobbers r18, r24:r25 and Z; selection/count registers and T are preserved.
game_decimal:
	mov   r18, XL         ; Five cells remain within this header's RAM page
	adiw  XL, 5
game_digit:
	ldi   ZL, 0xFF
	ldi   ZH, 0xFF
1:
	adiw  ZL, 1
	subi  r24, 10
	sbci  r25, 0
	brcc  1b
	subi  r24, -(10 + '0' - 32) ; Undo the last subtraction and select the glyph
	st    -X, r24
	movw  r24, ZL
	sbiw  r24, 0
	brne  game_digit
2:
	cp    XL, r18
	breq  3f
	st    -X, r1
	rjmp  2b
3:
	adiw  XL, 5
	ret
