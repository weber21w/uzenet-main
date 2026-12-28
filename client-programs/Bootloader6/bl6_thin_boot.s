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
.global spiram_open_wr
.global spiram_open_rd
.global spiram_xfer
.global spiram_xfer_0
.global spiram_end
.global prog_draw_bar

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
	ldi   r16,     0x07             ; RGB332 Red = NO SD (callee-saved across FAT calls!)
	rcall Res_FAT_Init
	brne  offline_err_jmp
	ldi   r16,     0x3F             ; RGB332 Yellow = NO UN_TOOL.UZE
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
9:
	rjmp  Thin_Error_Flash

Res_Prog_Uze_Nw:
	rcall Res_FAT_Read_Sector
	brne  9b
	subi  ZH,      2
	ldd   r24,     Z + 8
	ldd   r25,     Z + 9
	ldd   r22,     Z + 10
	ldd   r23,     Z + 11
	or    r22,     r23
	brne  9b
	sbiw  r24,     1
	cpi   r25,     0xF0
	brsh  9b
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

	; Default to the fast 8-line blank progress bar (ui_ctrl[4] = 1 -> GPIOR0.7 = 1,
	; ~97% CPU free for ~2.5-3x faster SD flashing), unless bit 1 marks a pre-rendered
	; 38x24 VRAM screen. When Bootld_Request set bit 2, check the SPI RAM 'B','S'
	; custom loader mailbox @ 0x1FF00; if present, prog_check_spiram_bar restores full
	; 38x24 custom graphics (ui_ctrl[4] = 0).
	ldd   r17,     Z + 4
	ldi   r24,     1
	sbrc  r17,     1
	clr   r24
	std   Z + 4,   r24              ; video_flags = BL6_VFLAG_BLANK_PROG (or 0 if bit 1)
	std   Z + 5,   r1               ; progress_px = 0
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

Prog_Uze_Boot_Game:
	cli
	ldi   r24,     (1 << IVCE)
	out   _SFR_IO_ADDR(MCUCR), r24
	out   _SFR_IO_ADDR(MCUCR), r1
	sts   _SFR_MEM_ADDR(BL_UCSRB), r1
	sts   _SFR_MEM_ADDR(TCCR2A), r1
	jmp   0x0000

; ------------------------------------------------------------------
; Compact Color-Coded Error Screen (when ESP8266 unreachable / SD fault)
;   r16 = RGB332 error bar color:
;     0x07 (Red)     = NO SD
;     0x3F (Yellow)  = NO UN_TOOL.UZE
;     0xC7 (Magenta) = FLASH ERR
; ------------------------------------------------------------------
Thin_Error_Flash:
	ldi   r16,     0xC7             ; RGB332 Magenta = Flash error
Thin_Show_Error:
	rcall thin_disp_reset           ; Returns Z = pal_fg (0x0950), r24 = 0xFF
	std   Z + 2,   r16              ; pal_fg[2] = error color
	std   Z + 37,  r24              ; ui_ctrl[5] = 255 (full-width error bar)
	ldi   r24,     1
	std   Z + 36,  r24              ; ui_ctrl[4] = BL6_VFLAG_BLANK_PROG
4:
	rcall thin_vsync_joy
	sbrs  r24,     3                ; Wait for START button to retry
	rjmp  4b
	rcall thin_disp_reset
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

; Check 128 KiB SPI RAM 'B','S' custom loading screen mailbox @ 0x1FF00 (uzenet_bar.h).
; Header @ 0x1FF00 (5 B): 'B','S', bar_row(0..23), bar_col(0..37), bar_cells(1..38).
; Payload @ 0x1F400 (2560 B): direct image of AVR SRAM 0x0100..0x0AFF
;   (ram_font[1024] + vram[912] + linecol[192] + pal_fg[16] + pal_bg[16] + ui_ctrl[16] + pad[128] + icon_buf[256]).
; Preserves r12, r17 and r1 (=0). Safe when no SPI RAM is present (MISO != 'B').
prog_check_spiram_bar:
	ldi   r24,     1
	mov   r13,     r24              ; Bank 1 (0x1xxxx)
	ldi   r24,     0xFF
	mov   r11,     r24              ; 0x1FF00
	mov   r10,     r1
	rcall spiram_open_rd
	rcall spiram_xfer_0
	cpi   r24,     'B'
	brne  spiram_end
	rcall spiram_xfer_0
	cpi   r24,     'S'
	brne  spiram_end
	; Validate bar_row (<24), bar_col (<38), bar_cells (1..38, col+cells<=38)
	rcall spiram_xfer_0
	cpi   r24,     24
	brsh  spiram_end
	mov   r19,     r24              ; r19 = bar_row
	rcall spiram_xfer_0
	mov   r20,     r24              ; r20 = bar_col
	rcall spiram_xfer_0
	tst   r24
	breq  spiram_end
	mov   r21,     r24              ; r21 = bar_cells
	add   r24,     r20
	brcs  spiram_end
	cpi   r24,     39
	brsh  spiram_end
	; Stream 2,560 B from SPI RAM 0x1F400 -> AVR SRAM 0x0100..0x0AFF
	ldi   r24,     0xF4
	mov   r11,     r24
	ldi   r24,     0x03
	rcall spiram_cmd
	ldi   XL,      lo8(ram_font)
	ldi   XH,      hi8(ram_font)
1:
	rcall spiram_xfer_0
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
	; Consume one-shot 'B','S' marker -> 0 at 0x1FF00
	ldi   r24,     0xFF
	mov   r11,     r24
	ldi   r24,     0x02
	rcall spiram_cmd
	rcall spiram_xfer_0
spiram_end:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	out   _SFR_IO_ADDR(SPCR), r14   ; Restore prior SD SPCR
	ret

; Open 14.3 MHz SPI RAM sequential session at 24-bit address r13:r11:r10.
; Saves prior SPCR in r14 (preserving SD SPR0 CRC mode) and deselects SD CS (PD6).
; Preserves r10..r13, r16, r17, X, Y, Z.
spiram_open_wr:
	ldi   r24,     0x02
	rjmp  spiram_open
spiram_open_rd:
	ldi   r24,     0x03
spiram_open:
	sbi   _SFR_IO_ADDR(PORTD), PD6  ; Ensure SD card is deselected
	in    r14,     _SFR_IO_ADDR(SPCR) ; Save SD SPCR (including SPR0 CRC flag)
	mov   r15,     r24              ; Save command (0x02 WRITE or 0x03 READ)
	ldi   r24,     (1 << MSTR) | (1 << SPE)
	out   _SFR_IO_ADDR(SPCR), r24   ; 14.3 MHz SPI master
	ldi   r24,     (1 << SPI2X)     ; Note: (1 << SPI2X) == 0x01 == WRMR opcode!
	out   _SFR_IO_ADDR(SPSR), r24
	in    r0,      _SFR_IO_ADDR(SPSR)
	in    r0,      _SFR_IO_ADDR(SPDR) ; Clear any stale SPIF
	cbi   _SFR_IO_ADDR(PORTA), PA4
	rcall spiram_xfer               ; WRMR (0x01)
	ldi   r24,     0x40             ; Sequential mode
	rcall spiram_xfer
	mov   r24,     r15
spiram_cmd:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	cbi   _SFR_IO_ADDR(PORTA), PA4
	rcall spiram_xfer               ; cmd (0x02 or 0x03)
	mov   r24,     r13              ; addr[23:16]
	rcall spiram_xfer
	mov   r24,     r11              ; addr[15:8]
	rcall spiram_xfer
	mov   r24,     r10              ; addr[7:0]
	rjmp  spiram_xfer
spiram_xfer_0:
	clr   r24
spiram_xfer:
	out   _SFR_IO_ADDR(SPDR), r24
	rcall sdlib_wait_spi
	in    r24,     _SFR_IO_ADDR(SPDR)
	ret

; Paint progress bar: updates ui_ctrl[5] (0..255 px) in 8-line blank progress mode,
; or paints vram[bar_row * 38 + bar_col] (1..38 cells, 2x smooth half-steps / animated tip)
; when a 'B','S' SPI RAM custom loading screen is active. Preserves r12, r16, r1 (=0).
prog_draw_bar:
	ldi   ZL,      lo8(ui_ctrl)
	ldi   ZH,      hi8(ui_ctrl)
	ldd   r19,     Z + 10           ; bar_cells (1..38)
	mov   r18,     r19
	lsl   r18                       ; half_steps_max = bar_cells * 2 (2..76)
	ldd   r23,     Z + 4            ; video_flags (bit 0 = BL6_VFLAG_BLANK_PROG)
	sbrc  r23,     0
	ldi   r18,     255              ; 8-line blank bar: 0..255 px (fills 100% of 128-step bar)
	mul   r16,     r18
	movw  r24,     r0
	clr   r1
	ldi   r18,     255
1:
	inc   r18
	sub   r24,     r12
	sbc   r25,     r1
	brcc  1b
	sbrs  r23,     0
	rjmp  prog_draw_vram_bar
	std   Z + 5,   r18              ; ui_ctrl[5] = progress_px (0..255)
	ret
prog_draw_vram_bar:
	ldd   r24,     Z + 8            ; bar_row (0..23)
	ldi   r25,     38
	mul   r24,     r25
	movw  XL,      r0
	subi  XH,      -5               ; vram fixed at 0x0500 (verified by check_thin_layout.py)
	clr   r1
	ldd   r24,     Z + 9            ; bar_col (0..37)
	add   XL,      r24
	adc   XH,      r1
2:
	ldi   r24,     113              ; BL6_GLYPH_PROG_EMPTY
	cpi   r18,     2
	brlo  3f
	subi  r18,     2
	ldi   r24,     112              ; BL6_GLYPH_PROG_FILL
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

; Wait up to r16 frames for any joypad button or keyboard key.
; Returns Z=0 (brne) if input pressed, Z=1 (breq) if r16 frames elapsed cleanly.
thin_wait_input:
	rcall thin_vsync_joy
	sbrc  r25,     7
	andi  r25,     0x03             ; Mouse: only L/R buttons (ignore sig + DPI bits)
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
	lds   r0,      _SFR_MEM_ADDR(BL_UCSRA)
	sbrs  r0,      BL_UDRE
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
	.balign 2
