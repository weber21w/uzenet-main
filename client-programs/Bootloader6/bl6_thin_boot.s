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
.global bl6_set_baud
.global thin_vsync_joy

main:
	rcall thin_disp_reset
	rcall ReadEeprom_Head
	mov   r17,     r24
	brtc  1f
	rjmp  main_bootld_req_bypass
1:
	; 45-frame button/key check (~0.75 s); mask out bits 12..15 (SNES mouse signature)
	ldi   r16,     45
	rcall thin_wait_input
	brne  main_enter_loader

	; Guard blank flash (0x00 or 0xFF)
	clr   ZL
	clr   ZH
	lpm   r24,     Z
	inc   r24
	cpi   r24,     2
	brlo  main_enter_loader

	; Boot flashed app if EEPROM[0x16] != 0 and != 2 (2 = return-to-ROM armed)
	cpi   r17,     2
	breq  main_enter_loader
	cpse  r17,     r1
	rjmp  Prog_Uze_Boot_Game

main_enter_loader:
#if BL_UART == 0
	; Universal ~16.7 ms PD1 (TXD0) UART BREAK soft-reset (>= 3 ms):
	; exits Coprocessor / PA7 / passthrough / stale BL6 -> 9600 baud idle
	; while preserving Wi-Fi, saved TLS session, and DRAM boot/return handoffs.
	sts   _SFR_MEM_ADDR(BL_UCSRB), r1
	cbi   _SFR_IO_ADDR(PORTD), PD1
	rcall WaitVsync_One
	sbi   _SFR_IO_ADDR(PORTD), PD1
	ldi   r24,     (1 << BL_RXEN) | (1 << BL_TXEN)
	sts   _SFR_MEM_ADDR(BL_UCSRB), r24
#endif
	; UART0 is configured @ 9600 baud 8N1 by io_table.
	; Probe ESP8266 @ 9600 baud: 60 attempts x 4 frames (~4.0 s max for cold ESP boot; <1 frame if ready)
	; TX: 1B 'B' 'L' '6'   RX: 1B 'U' 'N' <baud_cfg 0..20>
	ldi   r16,     60
probe_attempt:
	ldi   ZL,      lo8(str_probe_tx)
	ldi   ZH,      hi8(str_probe_tx)
	ldi   r18,     4
1:
	lpm   r24,     Z+
	rcall bl6_uart_tx
	dec   r18
	brne  1b

	ldi   ZL,      lo8(str_probe_rx)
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
	rcall bl6_set_baud
	rjmp  BL6_RPC_Loop

; Switch UART0 baud from BL6 baud_cfg (r24 = 0..20) and reset RX ring cleanly.
; 0: U2X=0,UBRR=0 (1.79M); 1: U2X=0,UBRR=1 (895k); 2: U2X=1,UBRR=0 (3.58M)
; 3..20: U2X=0, UBRR=cfg (e.g. 7=223.7k, 15=111.9k, 17=99.4k)
bl6_set_baud:
	cpi   r24,     21
	brsh  2f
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
2:
	ret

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
	breq  Res_Prog_Uze_Nw
	rjmp  Thin_Error_Flash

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

	; Default bar geometry: row 11, col 3, 32 cells (64 half-steps), no anim/hold
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	ldi   r24,     11
	std   Z + 8,   r24
	ldi   r24,     3
	std   Z + 9,   r24
	ldi   r24,     32
	std   Z + 10,  r24
	std   Z + 11,  r1               ; bar_flags = 0 (half-step)
	std   Z + 12,  r1               ; hold_frames = 0 (instant boot)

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
#if BL_BAR_MATCH
	ldi   r17,     3                ; Sticky cell status: bit 1 stays 1 only if all sectors matched
#endif
prog_uze_loop:
	rcall Res_FAT_Next_Sector
	brne  Thin_Error_Flash
	rcall Res_FAT_Read_Sector
	brne  Thin_Error_Flash
	rcall Res_sd_struct_r25_r24
	mov   r22,     r16
	rcall Prog_Sector
	breq  Thin_Error_Flash
#if BL_BAR_MATCH
	and   r17,     r24              ; 3&3=3 (matched), 3&1=1 or 1&3=1 (written)
#endif
	inc   r16
	rcall prog_draw_bar
	cp    r16,     r12
	brne  prog_uze_loop

	; Optional skippable post-flash hold (ui_ctrl[12] = hold_frames from 'B','S' mailbox)
	lds   r16,     ui_ctrl + 12
	tst   r16
	breq  Prog_Uze_Boot_Game
	rcall thin_wait_input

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
	rcall thin_disp_clear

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
; Returns Z = pal_fg (0x0950).
thin_disp_reset:
	ldi   ZL,      lo8(pal_fg)
	ldi   ZH,      hi8(pal_fg)
	ldi   r24,     200
	std   Z + 32,  r24              ; ui_ctrl + 0: icon_y = 200 (hidden)
	std   Z + 34,  r24              ; ui_ctrl + 2: hl_line = 200 (hidden)
	std   Z + 39,  r24              ; ui_ctrl + 7: cur_y = 200 (hidden)
	std   Z + 36,  r1               ; ui_ctrl + 4: video_flags = 0 (text mode)
	ldi   r24,     0xFF
	st    Z,       r24              ; pal_fg[0] = white
	ret

; Reset display + clear ram_font, vram, linecol, and black background.
; Preserves r12, r16, r17, r1 (=0).
thin_disp_clear:
	rcall thin_disp_reset
	std   Z + 16,  r1               ; pal_bg[0] = black
	ldi   XL,      lo8(ram_font)
	ldi   XH,      hi8(ram_font)
	ldi   r24,     lo8(1024 + VRAM_SIZE + 192)
	ldi   r25,     hi8(1024 + VRAM_SIZE + 192)
	rjmp  ClearRAM                  ; Zero ram_font + vram + linecol

; Standalone black-screen progress bar init (offline fallback / Bootld_Request)
; Preserves r12 and r1 (=0).
prog_init_standalone:
	rcall thin_disp_clear
#if BL_BAR_MATCH
	; Build 6x8 bar glyphs 111 (MATCH), 112 (FILL), 113 (EMPTY), 114 (HALF) on rows 1..6
	ldi   XL,      lo8(ram_font + 128 + 111)
	ldi   XH,      hi8(ram_font + 128 + 111)
	ldi   r18,     6
	ldi   r23,     0xFC
1:
	mov   r22,     r23              ; Rows 1 & 6: top/bottom rail for all 4 glyphs
	mov   r24,     r23
	mov   r25,     r23
	cpi   r18,     6
	breq  2f
	cpi   r18,     1
	breq  2f
	ldi   r22,     0xA8             ; Glyph 111 (MATCH): every-other-pixel stripes inside rails
	clr   r25                       ; Glyph 113 (EMPTY): hollow middle = 0x00
	ldi   r24,     0xE0             ; Glyph 114 (HALF): left 3px
2:
	st    X+,      r22              ; 111 MATCH
	st    X+,      r23              ; 112 FILL (always 0xFC)
	st    X+,      r25              ; 113 EMPTY
	st    X,       r24              ; 114 HALF
	subi  XL,      lo8(-(128 - 3))
	sbci  XH,      hi8(-(128 - 3))
	dec   r18
	brne  1b
	ret
#else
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
#endif

; Check 128 KiB SPI RAM 'B','S' custom loading screen mailbox @ 0x1FF00 (uzenet_bar.h).
; Header @ 0x1FF00 (5 B): 'B','S', bar_row(0..23), bar_col(0..37), bar_cells(1..38).
; Payload @ 0x1F400 (2560 B): direct image of AVR SRAM 0x0100..0x0AFF
;   (ram_font[1024] + vram[912] + linecol[192] + pal_fg[16] + pal_bg[16] + ui_ctrl[16] + pad[128] + icon_buf[256]).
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
	; Begin READ @ 0x1FF00
	ldi   r25,     0xFF
	rcall spiram_read_addr
	rcall spiram_xfer
	cpi   r24,     'B'
	brne  spiram_bar_end
	rcall spiram_xfer
	cpi   r24,     'S'
	brne  spiram_bar_end
	; Validate bar_row (<24), bar_col (<38), bar_cells (1..38, col+cells<=38)
	rcall spiram_xfer
	cpi   r24,     24
	brsh  spiram_bar_end
	mov   r19,     r24              ; r19 = bar_row
	rcall spiram_xfer
	mov   r20,     r24              ; r20 = bar_col
	rcall spiram_xfer
	tst   r24
	breq  spiram_bar_end
	mov   r21,     r24              ; r21 = bar_cells
	add   r24,     r20
	brcs  spiram_bar_end
	cpi   r24,     39
	brsh  spiram_bar_end
	; Stream 2,560 B from SPI RAM 0x1F400 -> AVR SRAM 0x0100..0x0AFF
	ldi   r25,     0xF4
	rcall spiram_read_addr
	ldi   XL,      lo8(ram_font)
	ldi   XH,      hi8(ram_font)
1:
	rcall spiram_xfer
	st    X+,      r24
	cpi   XH,      hi8(icon_buf + 256)
	brne  1b
	; Enforce validated bar geometry + safe text-mode/cursor ui_ctrl invariants
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	std   Z + 4,   r1               ; video_flags = 0 (text mode)
	ldi   r24,     200
	std   Z + 7,   r24              ; cur_y = 200 (cursor hidden)
	std   Z + 8,   r19              ; bar_row
	std   Z + 9,   r20              ; bar_col
	std   Z + 10,  r21              ; bar_cells
	; Consume one-shot 'B','S' marker -> 0,0 at 0x1FF00
	ldi   r24,     0x02
	ldi   r25,     0xFF
	rcall spiram_start_addr
	rcall spiram_xfer_0
	rcall spiram_xfer_0
spiram_bar_end:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	ret

spiram_read_addr:
	ldi   r24,     0x03
spiram_start_addr:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	cbi   _SFR_IO_ADDR(PORTA), PA4
	rcall spiram_xfer               ; cmd (0x03 READ or 0x02 WRITE)
	ldi   r24,     0x01
	rcall spiram_xfer
	mov   r24,     r25              ; mid address byte (0xFF or 0xF4)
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

; Paint progress bar at vram[bar_row * 38 + bar_col] (1..38 cells, 2x smooth half-steps
; or optional 4-frame animated leading tip glyphs 115..118). Preserves r12, r16, r1 (=0).
prog_draw_bar:
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	ldd   r19,     Z + 10           ; bar_cells (1..38)
	ldd   r24,     Z + 8            ; bar_row (0..23)
	ldi   r18,     38
	mul   r24,     r18
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	add   XL,      r0
	adc   XH,      r1
	clr   r1
	ldd   r24,     Z + 9            ; bar_col (0..37)
	add   XL,      r24
	adc   XH,      r1
	mov   r18,     r19
	lsl   r18                       ; half_steps_max = bar_cells * 2 (2..76)
	mul   r16,     r18
	movw  r24,     r0
	clr   r1
	ldi   r18,     255
1:
	inc   r18
	sub   r24,     r12
	sbc   r25,     r1
	brcc  1b
	ldd   r25,     Z + 11           ; bar_flags (bit 0 = animated tip 115..118)
	sbrs  r25,     0
	rjmp  2f
	cp    r16,     r12
	brsh  2f
	ori   r18,     1                ; Keep animated tip visible at head while r16 < r12
2:
#if BL_BAR_MATCH
	clr   r20                       ; r20 = 1 if any cell just transitioned to completed
20:
#endif
	ldi   r24,     113              ; BL6_GLYPH_PROG_EMPTY
	cpi   r18,     2
	brlo  3f
	subi  r18,     2
#if BL_BAR_MATCH
	ld    r24,     X                ; Preserve already-completed cells (111 MATCH / 112 FILL)
	cpi   r24,     113
	brlo  4f
	ldi   r20,     1
	ldi   r24,     112              ; BL6_GLYPH_PROG_FILL (written)
	sbrc  r17,     1
	ldi   r24,     111              ; BL6_GLYPH_PROG_MATCH (all sectors in cell matched)
#else
	ldi   r24,     112              ; BL6_GLYPH_PROG_FILL
#endif
	rjmp  4f
3:
	tst   r18
	breq  4f
	ldi   r24,     114              ; BL6_GLYPH_PROG_HALF
	sbrs  r25,     0
	rjmp  5f
	mov   r24,     r16
	andi  r24,     3
	subi  r24,     lo8(-115)        ; Animated tip glyphs 115..118
5:
	clr   r18
4:
	st    X+,      r24
	dec   r19
#if BL_BAR_MATCH
	brne  20b
	sbrc  r20,     0
	ldi   r17,     3                ; Reset sticky accumulator for the next cell
#else
	brne  2b
#endif
	ret

; Wait up to r16 frames for any joypad button or keyboard key.
; Returns Z=0 (brne) if input pressed, Z=1 (breq) if r16 frames elapsed cleanly.
thin_wait_input:
	rcall thin_vsync_joy
	andi  r25,     0x0F
	or    r24,     r25
	or    r24,     r21
	brne  1f
	dec   r16
	brne  thin_wait_input
1:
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
	subi  r24,     0xA0
	cpi   r24,     0x10
	brlo  1f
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
