/*
 *  Bootloader 6 (ESP8266 Thin-Client) - Startup, Probe, Offline Fallback & Flasher
 *  Preserves 100% of the BL5/BL6 BootLib ABI (0xF000 vectors, 0xFF90/0xFFAA,
 *  Bootld_Request via T flag, res_sd_struct at 0x10E9..0x10FF).
 *  Licensed under GPL-3.0-or-later.
 */

#include <avr/io.h>
#include "kernel/uart.h"
#include "kernel/defines.h"


.section .text

.global main
.global Res_Prog_Uze_Nw
.global Prog_Uze_Boot_Game
.global Thin_Error_Flash
.global bl6_uart_tx
.global bl6_uart_tx_flush
.global bl6_read_ee_flags

main:
	rcall thin_disp_reset
	rcall ReadEeprom_Head
	mov   r9,      r24
	brtc  1f
	rjmp  main_bootld_req_bypass
1:
#if BL_UART == 0
	; Pulse ESP8266 RST low for 1 frame (~16.7 ms), then release open-drain pull-up
	sbi   _SFR_IO_ADDR(DDRD), PD3
	rcall WaitVsync_One
	cbi   _SFR_IO_ADDR(DDRD), PD3
#endif

	; 45-frame button/key check (~0.75 s); mask out bits 12..15 (SNES mouse signature)
	ldi   r16,     45
main_cread_loop:
	rcall thin_vsync_joy
	andi  r25,     0x0F
	or    r24,     r25
	or    r24,     r21              ; Any keyboard scancode also enters loader
	brne  main_enter_loader
	dec   r16
	brne  main_cread_loop

	; Guard blank flash (0x00 or 0xFF)
	clr   ZL
	clr   ZH
	lpm   r24,     Z
	inc   r24
	cpi   r24,     2
	brlo  main_enter_loader

	; Boot flashed app if EEPROM[0x16] != 0 and != 2 (2 = return-to-ROM armed)
	mov   r24,     r9
	cpi   r24,     2
	breq  main_enter_loader
	cpse  r9,      r1
	rjmp  Prog_Uze_Boot_Game

main_enter_loader:
	; UART0 is already configured @ 9600 baud 8N1 by io_table.
	; Probe ESP8266 @ 9600 baud: 60 attempts x 4 frames (~4.0 s max for cold ESP boot; <1 frame if ready)
	; TX: 1B 'B' 'L' '6'   RX: 1B 'U' 'N' <baud_cfg 0..20>
	ldi   r16,     60
	ldi   ZL,      lo8(str_probe_rx)
probe_attempt:
	push  ZL
	ldi   ZL,      lo8(str_probe_tx)
	ldi   ZH,      hi8(str_probe_tx)
	ldi   r18,     4
1:
	lpm   r24,     Z+
	rcall bl6_uart_tx
	dec   r18
	brne  1b

	pop   ZL
	cbi   _SFR_IO_ADDR(GPIOR0), 6
	ldi   r18,     4
probe_rx_wait:
	push  ZL
	rcall bl6_uart_rx_try           ; Lock-free read from HSYNC-polled 128 B rx_ring
	pop   ZL
	ldi   ZH,      hi8(str_probe_rx)
	brcc  probe_chk_vsync

	cpi   ZL,      lo8(str_probe_rx + 3)
	breq  probe_got_baud
	lpm   r25,     Z+
	cp    r24,     r25
	breq  probe_rx_wait

probe_mismatch:
	ldi   ZL,      lo8(str_probe_rx)
	cpi   r24,     0x1B
	brne  probe_rx_wait
	inc   ZL
	rjmp  probe_rx_wait

probe_got_baud:
	cpi   r24,     21
	brsh  probe_mismatch
	; 0: U2X=0,UBRR=0 (1.79M); 1: U2X=0,UBRR=1 (895k); 2: U2X=1,UBRR=0 (3.58M)
	; 3..20: U2X=0, UBRR=cfg (e.g. 7=223.7k, 15=111.9k, 17=99.4k overrun-proof HW baud)
	rcall bl6_uart_tx_flush         ; Clobbers r25 -> flush BEFORE loading r25!
	clr   r25
	cpi   r24,     2
	brne  1f
	ldi   r25,     (1 << BL_U2X)
	clr   r24
1:
	cli
	out   _SFR_IO_ADDR(GPIOR1), r1  ; Reset RX ring cleanly for new baud rate
	sts   cur_buf + 255, r1
	sts   _SFR_MEM_ADDR(BL_UCSRA), r25
	sts   _SFR_MEM_ADDR(BL_UBRRL), r24
	sei
	rjmp  BL6_RPC_Loop

probe_chk_vsync:
	sbis  _SFR_IO_ADDR(GPIOR0), 6
	rjmp  probe_rx_wait
	cbi   _SFR_IO_ADDR(GPIOR0), 6
	dec   r18
	brne  probe_rx_wait
	dec   r16
	brne  probe_attempt

	; ------------------------------------------------------------------
	; Offline Fallback: strictly locate and flash UN_TOOL.UZE from SD root
	; ------------------------------------------------------------------
	clr   r16                       ; err offset 0 = "NO SD" (callee-saved across FAT calls!)
	rcall Res_FAT_Init
	brne  offline_err_jmp
	ldi   r16,     6                ; err offset 6 = "NO UN_TOOL.UZE"
	rcall Res_sd_struct_r25_r24
	rcall FAT_Select_Root

offline_sector_loop:
	rcall Res_FAT_Read_Sector
	brne  offline_err_jmp
	ldi   YL,      lo8(res_sd_sector)
	ldi   YH,      hi8(res_sd_sector)
offline_entry_loop:
	ld    r24,     Y
	tst   r24
	breq  offline_err_jmp
	ldd   r24,     Y + 11
	andi  r24,     0x18
	brne  offline_next_entry

	movw  XL,      YL
	ldi   ZL,      lo8(str_untool_83)
	ldi   ZH,      hi8(str_untool_83)
	ldi   r18,     11
1:
	ld    r24,     X+
	lpm   r25,     Z+
	cp    r24,     r25
	brne  offline_next_entry
	dec   r18
	brne  1b

	rcall Res_sd_struct_r25_r24
	movw  r22,     YL
	rcall FAT_Get_File_Cluster      ; Returns r25:r24 (high), r23:r22 (low)
	movw  r20,     r22
	movw  r22,     r24
	rcall Res_FAT_Select_Cluster
	rjmp  Res_Prog_Uze_Nw

offline_next_entry:
	adiw  YL,      32
	cpi   YH,      hi8(res_sd_sector + 512)
	brne  offline_entry_loop
	rcall Res_FAT_Next_Sector
	breq  offline_sector_loop
offline_err_jmp:
	rjmp  Thin_Show_Error

; ------------------------------------------------------------------
; Bootld_Request & SD .uze flasher
; ------------------------------------------------------------------
main_bootld_req_bypass:
	ldi   r24,     4                ; bit 2: check SPI RAM custom bar mailbox (0x1FF00)
	sts   ui_ctrl + 4, r24
	rcall Res_FAT_Init
	brne  Thin_Error_Flash

Res_Prog_Uze_Nw:
	rcall Res_FAT_Read_Sector
	brne  Thin_Error_Flash
	subi  ZH,      2
	ldd   r24,     Z + 8
	ldd   r25,     Z + 9
	ldd   r22,     Z + 10
	ldd   r23,     Z + 11
	or    r22,     r23
	brne  Thin_Error_Flash
	sbiw  r24,     1
	cpi   r25,     0xF0
	brsh  Thin_Error_Flash
	lsr   r25
	inc   r25
	mov   r12,     r25

	; Default bar geometry: row 11, col 3, 32 cells (64 half-steps)
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	ldi   r24,     11
	std   Z + 8,   r24
	ldi   r24,     3
	std   Z + 9,   r24
	ldi   r24,     32
	std   Z + 10,  r24

	; If ESP8266 did not pre-render the flashing modal (ui_ctrl[4] bit 1 == 0),
	; initialize a clean black screen + progress bar glyphs 112/113/114 in ram_font.
	; If Bootld_Request set bit 2, also check the SPI RAM custom bar mailbox @ 0x1FF00.
	ldd   r17,     Z + 4
	std   Z + 4,   r1
	sbrs  r17,     1
	rcall prog_init_standalone
	sbrc  r17,     2
	rcall prog_check_spiram_bar

	clr   r16
	rcall prog_draw_bar
	sbrc  r17,     2                ; Bootld_Request only: optional 4.25s safety delay
	rcall prog_maybe_safe_delay
prog_uze_loop:
	rcall Res_FAT_Next_Sector
	brne  Thin_Error_Flash
	rcall Res_FAT_Read_Sector
	brne  Thin_Error_Flash
	rcall Res_sd_struct_r25_r24
	mov   r22,     r16
	rcall Prog_Sector
	breq  Thin_Error_Flash
	inc   r16
	rcall prog_draw_bar
	cp    r16,     r12
	brne  prog_uze_loop

Prog_Uze_Boot_Game:
	cli
	ldi   r24,     (1 << IVCE)
	out   _SFR_IO_ADDR(MCUCR), r24
	out   _SFR_IO_ADDR(MCUCR), r1
	sts   _SFR_MEM_ADDR(BL_UCSRB), r1
	sts   _SFR_MEM_ADDR(TCCR2A), r1
	jmp   0x0000

Thin_Error_Flash:
	ldi   r16,     21               ; err offset 21 = "ERR"

	; ------------------------------------------------------------------
	; Compact Flash-font Error Screen (r16 = byte offset in str_err_table)
	; ------------------------------------------------------------------
Thin_Show_Error:
	rcall thin_disp_reset
	rcall ClearVram

	; Unpack tiny 11-glyph offline mini-font into ram_font (0x0100..0x04FF)
	ldi   ZL,      lo8(offline_mini_font)
	ldi   ZH,      hi8(offline_mini_font)
	ldi   r18,     11
0:
	lpm   XL,      Z+               ; glyph index (0..94)
	ldi   XH,      hi8(ram_font)
	ldi   r19,     7
1:
	lpm   r24,     Z+
	st    X,       r24
	subi  XL,      lo8(-128)
	sbci  XH,      hi8(-128)        ; +128 bytes -> next row of ram_font
	dec   r19
	brne  1b
	dec   r18
	brne  0b

	ldi   XL,      lo8(vram + 11 * 38 + 12)
	ldi   XH,      hi8(vram + 11 * 38 + 12)
	ldi   ZL,      lo8(str_err_table)
	ldi   ZH,      hi8(str_err_table)
	add   ZL,      r16
	adc   ZH,      r1
2:
	lpm   r24,     Z+
	tst   r24
	breq  4f
	subi  r24,     32
	st    X+,      r24
	rjmp  2b
4:
	rcall thin_vsync_joy
	sbrs  r24,     3
	rjmp  4b
	rjmp  main_enter_loader

; Reset display to text mode, hidden icon/highlight/cursor, white-on-black pal[0]
thin_disp_reset:
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	ldi   r24,     200
	st    Z,       r24              ; icon_y = 200 (hidden)
	std   Z + 2,   r24              ; hl_line = 200 (hidden)
	std   Z + 7,   r24              ; cur_y = 200 (hidden)
	std   Z + 4,   r1               ; video_flags = 0 (text mode)
	cbi   _SFR_IO_ADDR(GPIOR0), 7
	ldi   r24,     0xFF
	sts   pal_fg,  r24              ; pal_fg[0] = white
	ret

; Standalone black-screen progress bar init (offline fallback / Bootld_Request)
; Preserves r12 and r1 (=0).
prog_init_standalone:
	rcall thin_disp_reset
	ldi   XL,      lo8(ram_font)
	ldi   XH,      hi8(ram_font)
	ldi   r24,     lo8(1024 + VRAM_SIZE + 192)
	ldi   r25,     hi8(1024 + VRAM_SIZE + 192)
	rcall ClearRAM                  ; Zero ram_font + vram + linecol
	sts   pal_bg,  r1               ; pal_bg[0] = black
	; Build 6x8 bar glyphs 112 (FILL), 113 (EMPTY), 114 (HALF) on rows 1..6
	ldi   XL,      lo8(ram_font + 128 + 112)
	ldi   XH,      hi8(ram_font + 128 + 112)
	ldi   r18,     6
1:
	ldi   r24,     0xFC             ; Glyph 112 (FILL): 6px solid on rows 1..6
	st    X+,      r24
	ldi   r25,     0xFC             ; Rows 1 & 6: top/bottom rail for all 3 glyphs
	cpi   r18,     6
	breq  2f
	cpi   r18,     1
	breq  2f
	clr   r25                       ; Glyph 113 (EMPTY) middle rows = 0x00
	ldi   r24,     0xE0             ; Glyph 114 (HALF) middle rows = left 3px
2:
	st    X+,      r25
	st    X,       r24
	subi  XL,      lo8(-(128 - 2))
	sbci  XH,      hi8(-(128 - 2))
	dec   r18
	brne  1b
	ret

; Check 128 KiB SPI RAM custom loading bar mailbox @ 0x1FF00 (uzenet_bar.h 1:1).
; Layout (29 B): 'B','R', row(0..23), fg, bg, filled[8], empty[8], mask[8].
; Preserves r12 and r1 (=0). Safe when no SPI RAM is present (MISO != 'B').
prog_check_spiram_bar:
	sbi   _SFR_IO_ADDR(PORTD), PD6  ; Deselect SD card
	sbi   _SFR_IO_ADDR(PORTA), PA4
	sbi   _SFR_IO_ADDR(DDRA),  PA4
	; Ensure SPI RAM is in sequential mode (WRMR 0x01, 0x40)
	cbi   _SFR_IO_ADDR(PORTA), PA4
	ldi   r24,     0x01
	rcall spiram_xfer
	ldi   r24,     0x40
	rcall spiram_xfer
	sbi   _SFR_IO_ADDR(PORTA), PA4
	; Begin READ @ 0x1FF00
	ldi   r24,     0x03
	rcall spiram_start_bar
	rcall spiram_xfer
	cpi   r24,     'B'
	brne  spiram_bar_end
	rcall spiram_xfer
	cpi   r24,     'R'
	brne  spiram_bar_end
	rcall spiram_xfer
	cpi   r24,     24
	brsh  spiram_bar_end
	ldi   ZL,      lo8(pal_fg)
	ldi   ZH,      hi8(pal_fg)
	std   Z + 40,  r24              ; ui_ctrl + 8: bar_row = row (0..23)
	std   Z + 41,  r1               ; ui_ctrl + 9: bar_col = 0
	ldi   r18,     38
	std   Z + 42,  r18              ; ui_ctrl + 10: bar_cells = 38 (full width)
	mov   r19,     r24              ; Save bar_row across spiram_xfer
	; Palette slot 15 FG/BG
	rcall spiram_xfer
	std   Z + 15,  r24              ; pal_fg + 15
	rcall spiram_xfer
	std   Z + 31,  r24              ; pal_bg + 15
	; Compute Z = linecol + row * 8
	ldi   r18,     8
	mul   r19,     r18
	ldi   ZL,      lo8(linecol)
	ldi   ZH,      hi8(linecol)
	add   ZL,      r0
	adc   ZH,      r1
	clr   r1
	; filled[8] -> row-interleaved ram_font glyph 112
	ldi   XL,      lo8(ram_font + 112)
	ldi   XH,      hi8(ram_font + 112)
	rcall spiram_read_glyph
	; empty[8] -> row-interleaved ram_font glyph 113
	ldi   XL,      lo8(ram_font + 113)
	ldi   XH,      hi8(ram_font + 113)
	rcall spiram_read_glyph
	; mask[8] -> linecol[row*8 .. row*8+7]
	ldi   r18,     8
1:
	rcall spiram_xfer
	st    Z+,      r24
	dec   r18
	brne  1b
	sbi   _SFR_IO_ADDR(PORTA), PA4
	; Consume one-shot 'B','R' marker -> 0,0 at 0x1FF00
	ldi   r24,     0x02
	rcall spiram_start_bar
	rcall spiram_xfer_0
	rcall spiram_xfer_0
spiram_bar_end:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	ret

spiram_start_bar:
	cbi   _SFR_IO_ADDR(PORTA), PA4
	rcall spiram_xfer               ; cmd (0x03 READ or 0x02 WRITE)
	ldi   r24,     0x01
	rcall spiram_xfer
	ldi   r24,     0xFF
	rcall spiram_xfer
spiram_xfer_0:
	clr   r24
spiram_xfer:
	out   _SFR_IO_ADDR(SPDR), r24
1:
	in    r24,     _SFR_IO_ADDR(SPSR)
	sbrs  r24,     SPIF
	rjmp  1b
	in    r24,     _SFR_IO_ADDR(SPDR)
	ret

spiram_read_glyph:
	ldi   r18,     8
1:
	rcall spiram_xfer
	st    X,       r24
	subi  XL,      lo8(-128)
	sbci  XH,      hi8(-128)
	dec   r18
	brne  1b
	ret

; Paint progress bar at vram[bar_row * 38 + bar_col] (32-cell 64-step or 38-cell custom)
; for r16 / r12. Preserves r12, r16, and r1 (=0).
prog_draw_bar:
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	ldd   r19,     Z + 10           ; bar_cells (32 or 38)
	ldd   r24,     Z + 8            ; bar_row (0..23)
	ldi   r18,     38
	mul   r24,     r18
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	add   XL,      r0
	adc   XH,      r1
	clr   r1
	ldd   r24,     Z + 9            ; bar_col (3 or 0)
	add   XL,      r24
	adc   XH,      r1
	cpi   r19,     32
	brne  prog_draw_custom
	ldi   r18,     64
	rcall prog_div_r12
2:
	ldi   r24,     113              ; BL6_GLYPH_PROG_EMPTY
	cpi   r18,     2
	brlo  3f
	ldi   r24,     112              ; BL6_GLYPH_PROG_FILL
	subi  r18,     2
	rjmp  4f
3:
	tst   r18
	breq  4f
	ldi   r24,     114              ; BL6_GLYPH_PROG_HALF
	clr   r18
4:
	st    X+,      r24
	dec   r19
	brne  2b
	ret
prog_draw_custom:
	mov   r18,     r19
	rcall prog_div_r12
6:
	ldi   r24,     113              ; custom empty glyph
	tst   r18
	breq  7f
	ldi   r24,     112              ; custom filled glyph
	dec   r18
7:
	st    X+,      r24
	dec   r19
	brne  6b
	ret

prog_div_r12:
	mul   r16,     r18
	movw  r24,     r0
	clr   r1
	ldi   r18,     255
1:
	inc   r18
	sub   r24,     r12
	sbc   r25,     r1
	brcc  1b
	ret

thin_vsync_joy:
	rcall WaitVsync_One
	rcall ReadJoypad32
	rjmp  ReadKeyboard

bl6_uart_tx:
	rcall bl6_uart_tx_flush
	sts   _SFR_MEM_ADDR(BL_UDR), r24
	ret

bl6_uart_tx_flush:
	lds   r25,     _SFR_MEM_ADDR(BL_UCSRA)
	sbrs  r25,     BL_UDRE
	rjmp  bl6_uart_tx_flush
	ret

; Optional BL5 4.25s runaway-reflash delay on Bootld_Request (EEPROM[0x17] bit 0, default OFF).
prog_maybe_safe_delay:
	rcall bl6_read_ee_flags
	sbrs  r24,     0
	ret
	ldi   r18,     255
1:
	rcall WaitVsync_One
	dec   r18
	brne  1b
	ret

; Read BL6 option flags from EEPROM[0x17] (magic high nibble 0xA0; returns 0 if blank/unset).
; Bit 0 = Safe 4.25s chainload delay (default 0=OFF); Bit 1 = Disable SD CRC16 (default 0=CRC ON).
; Clobbers: r24, r25
bl6_read_ee_flags:
	ldi   r24,     0x17
	clr   r25
	rcall ReadEeprom
	mov   r25,     r24
	andi  r25,     0xF0
	cpi   r25,     0xA0
	breq  1f
	clr   r24
1:
	ret

.section .tail,"a",@progbits
str_probe_tx:
	.byte 0x1B, 'B', 'L', '6'
str_untool_83:
	.ascii "UN_TOOL UZE"
	.balign 2

.section .text
.balign 2
str_probe_rx:
	.byte 0x1B, 'U', 'N'
str_err_table:
	.asciz "NO SD"          ; offset 0 (6 bytes)
	.asciz "NO UN_TOOL.UZE" ; offset 6 (15 bytes)
	.asciz "ERR"            ; offset 21 (4 bytes)
; 11 glyphs x 8 bytes ([glyph_idx, 7 rows]) for offline fallback error text
offline_mini_font:
	.byte '.' - 32, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x60
	.byte 'D' - 32, 0xF0, 0x88, 0x88, 0x88, 0x88, 0x88, 0xF0
	.byte 'E' - 32, 0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0xF8
	.byte 'L' - 32, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xF8
	.byte 'N' - 32, 0x88, 0xC8, 0xE8, 0xB8, 0x98, 0x88, 0x88
	.byte 'O' - 32, 0x70, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70
	.byte 'R' - 32, 0xF0, 0x88, 0x88, 0xF0, 0xE0, 0xB0, 0x98
	.byte 'S' - 32, 0x70, 0x88, 0xC0, 0x70, 0x18, 0x88, 0x70
	.byte 'T' - 32, 0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20
	.byte 'U' - 32, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70
	.byte '_' - 32, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8
	.balign 2
