/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
 *  Optimized and trimmed to the bootloader by Sandor Zsuga (Jubatian), 2017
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

#include <avr/io.h>
#include "uart.h"
#include "defines.h"



.section .bss


;
; Bootloader request may be used to populate res_sd_struct, so it is placed
; in the protected RAM region above the stack (no init clearing). It is also
; placed at the very end of the RAM so when doing a bootloader request, always
; an upwards copy has to be performed. This is particularly important when the
; caller passes the structure from its stack which might overlap with this
; region.
;
.global res_sd_struct
.equ	res_sd_struct, 0x1100 - 23
;	.space 1               ; SD status flags
;	.space 2               ; Sector buffer pointer
;	.space 1               ; Cluster size
;	.space 2               ; Address of FAT
;	.space 4               ; Address of data
;	.space 4               ; Address of root directory
;	.space 4               ; First cluster of current file
;	.space 4               ; Current cluster of current file
;	.space 1               ; Current sector of current file



.global bl_uart_port, bl_uart_status, bl_uart_control, bl_uart_baud, bl_uart_data
.equ bl_uart_port, BL_UART
.equ bl_uart_status, _SFR_MEM_ADDR(BL_UCSRA)
.equ bl_uart_control, _SFR_MEM_ADDR(BL_UCSRB)
.equ bl_uart_baud, _SFR_MEM_ADDR(BL_UBRRL)
.equ bl_uart_data, _SFR_MEM_ADDR(BL_UDR)

.section .text


;
; I/O initialization table. Values are in pairs to support setting up ports
; guarded by 4 cycle timeouts. Keep the original peripheral setup order.
;
io_table:
	.byte _SFR_MEM_ADDR(MCUSR),  0x00  ; Clear reset cause to allow turning WD off
#ifdef FAST_RX
	.byte _SFR_MEM_ADDR(GPIOR0), 0x02  ; Normal HSYNC from the first timer interrupt
#else
	.byte _SFR_MEM_ADDR(GPIOR0), 0x00  ; Clear GPIOR0 (for video)
#endif

	.byte _SFR_MEM_ADDR(WDTCSR), (1 << WDCE) | (1 << WDE)
	.byte _SFR_MEM_ADDR(WDTCSR), 0x00  ; Turn off Watchdog (prescaler at 16ms)

	.byte _SFR_MEM_ADDR(CLKPR),  (1 << CLKPCE)
	.byte _SFR_MEM_ADDR(CLKPR),  0x00  ; Make sure running with no prescaler

	.byte _SFR_MEM_ADDR(MCUCR),  (1 << IVCE)
	.byte _SFR_MEM_ADDR(MCUCR),  (1 << IVSEL) ; Select Bootloader for IT vectors

	.byte _SFR_MEM_ADDR(SPL),    ((RAM_RESERVED - 1) & 0xFF)
	.byte _SFR_MEM_ADDR(SPH),    ((RAM_RESERVED - 1) >> 8) ; Stack location

	.byte _SFR_MEM_ADDR(TCCR1B), 0x00  ; Stop timers
	.byte _SFR_MEM_ADDR(TCCR0B), 0x00
	.byte _SFR_MEM_ADDR(TIMSK0), 0x00 ; Bootloader uses only Timer1 interrupts

	.byte _SFR_MEM_ADDR(PRR),    (1 << PRTWI) | (1 << PRADC) ; Turn off TWI and ADC (not used in a Uzebox)
	.byte _SFR_MEM_ADDR(DDRC),   0xFF  ; Video DAC

	.byte _SFR_MEM_ADDR(DDRD),   BL_DDRD ; Audio, SD CS, LED, selected UART TX
	.byte _SFR_MEM_ADDR(PORTD),  BL_PORTD

	; Setup port A for joypads (THIN_CLIENT also drives PA4 SPI RAM CS high from reset)
#ifdef THIN_CLIENT
	.byte _SFR_MEM_ADDR(DDRA),   0x1C  ; CLK, Latch, and PA4 (SPI RAM CS) as outputs
#else
	.byte _SFR_MEM_ADDR(DDRA),   0x0C  ; Set only control lines (CLK, Latch) as outputs
#endif
	.byte _SFR_MEM_ADDR(PORTA),  BL_PORTA ; Joypad pullups + PA4 high; release ESP GPIO0 on UART0

	; Selected USART, 9600 baud at F_CPU=28636360, 8N1. Enable after RAM clearing.
	.byte _SFR_MEM_ADDR(BL_UCSRB), 0
	.byte _SFR_MEM_ADDR(BL_UCSRA), 0
	.byte _SFR_MEM_ADDR(BL_UBRRH), 0
	.byte _SFR_MEM_ADDR(BL_UBRRL), 185
	.byte _SFR_MEM_ADDR(BL_UCSRC), (1 << BL_UCSZ1) | (1 << BL_UCSZ0)

	; Set up video timing according to display lines (136 cycles LOW pulses)
	.byte _SFR_MEM_ADDR(TCNT1H), 0
	.byte _SFR_MEM_ADDR(TCNT1L), 0

	.byte _SFR_MEM_ADDR(OCR1AH), (1819 >> 8)
	.byte _SFR_MEM_ADDR(OCR1AL), (1819 & 0xFF)

	.byte _SFR_MEM_ADDR(TCCR1B), (1 << WGM12) + (1 << CS10) ; CTC mode, use OCR1A for match
	.byte _SFR_MEM_ADDR(TIMSK1), (1 << OCIE1A)              ; Generate interrupt on match

	; Set clock divider counter for AD725 on TIMER0
	; Outputs 14.31818Mhz (4FSC)
	.byte _SFR_MEM_ADDR(TCCR0A), (1 << COM0A0) + (1 << WGM01) ; toggle on compare match + CTC
	.byte _SFR_MEM_ADDR(OCR0A),  0     ; Divide main clock by 2

	.byte _SFR_MEM_ADDR(TCCR0B), (1 << CS00) ; Enable timer, no pre-scaler

#ifdef THIN_CLIENT
	; 8-bit Fast PWM audio on OC2A (PD7) driven at HSYNC rate (15.7 kHz).
	.byte _SFR_MEM_ADDR(TCCR2A), (1 << COM2A1) | (1 << WGM21) | (1 << WGM20)
	.byte _SFR_MEM_ADDR(TCCR2B), (1 << CS20)
	.byte _SFR_MEM_ADDR(OCR0B),  0   ; Audio ring read pair index
	.byte _SFR_MEM_ADDR(GPIOR1), 0   ; UART RX ring head index (0..127)
	.byte _SFR_MEM_ADDR(GPIOR2), 6   ; Keep video disabled until init finishes
#else
	; No sound mixer: detach PWM and stop Timer2; PORTD already holds audio low.
	.byte _SFR_MEM_ADDR(TCCR2A), 0
	.byte _SFR_MEM_ADDR(TCCR2B), 0
	.byte _SFR_MEM_ADDR(GPIOR1), 0   ; UART tail lives outside cleared SRAM
#endif

	.byte _SFR_MEM_ADDR(DDRB),   (1 << SYNC_PIN) | (1 << VIDEOCE_PIN) | (1 << PB3) | (1 << PB7) | (1 << PB5) ; 4FSC, SCK, MOSI
	.byte _SFR_MEM_ADDR(PORTB),  (1 << SYNC_PIN) | (1 << VIDEOCE_PIN) | (1 << PB6) | (1 << PB2) | (1 << PB1) ; Set sync & chip enable line to hi, MISO and unused pins pull-up

io_table_end:
	; The loop checks the end pointer after each four-byte group. It needs
	; no sentinel; the low byte cannot repeat within this table's length.
.if ((. - io_table) & 3)
.error "io_table requires an even count of register/value entries"
.endif
.if ((io_table_end - io_table) >= 256)
.error "io_table must fit within one low-byte pointer period"
.endif



;
; Interrupt vector table & API call table
; (Things are a bit mixed up here, that the API of the bootloader has to be
; added within the kernel, but I have no other idea how else to make this
; interleaved layout).
;
.section .vectors

	rjmp  Initialize           ; Vector0: Boot
	.byte 0xB0, 0x07           ; API: 0xB007 signature
	.byte 0x10, 0xAD           ; API: 0x10AD signature (Vector1)
	.byte (VERSION >> 8), (VERSION & 0xFF) ; API: Version
	rjmp  SD_CRC7_Byte         ; API (Vector2)
	rjmp  SD_CRC16_Byte        ; API
	rjmp  SD_Wait_FF           ; API (Vector3)
	rjmp  SD_Command           ; API
	rjmp  SD_Release           ; API (Vector4)
	rjmp  SD_Init              ; API
	rjmp  SD_Read_Sector       ; API (Vector5)
	rjmp  SD_Read_Sector_Rt    ; API
	ret                        ; API (Vector6) (Reserved for SD_Write_Sector)
	ret                        ; API (Reserved for SD_Write_Sector_Rt)
	rjmp  FAT_Init             ; API (Vector7)
	rjmp  FAT_Get_Sector       ; API
	rjmp  FAT_Read_Sector      ; API (Vector8)
	ret                        ; API (Reserved for FAT_Write_Sector)
	rjmp  FAT_Next_Sector      ; API (Vector9)
	rjmp  FAT_Reset_Sector     ; API
	rjmp  FAT_Select_Root      ; API (Vector10)
	rjmp  FAT_Select_Cluster   ; API
	rjmp  FAT_Get_File_Cluster ; API (Vector11)
	ret                        ; API (Reserved for a directory listing function)
	rjmp  Bootld_Request       ; API (Vector12)
	rjmp  .-2                  ;
	rjmp  TIMER1_COMPA_vect    ; Vector13: Video



.section .text

;
; Kernel initialization
;
.global Initialize_entry
Initialize:

	; Clear r1, r16 (0 = normal boot, 1 = bl6_reenter) and SREG (interrupts disabled)

	clr   r1
	clr   r16
	out   _SFR_IO_ADDR(SREG), r1

Initialize_entry:

	; Initialize I/O registers

	wdr
	ldi   ZL,      lo8(io_table)
	ldi   ZH,      hi8(io_table)
	ldi   XH,      0x00
	ldi   YH,      0x00
Initialize_ioloop:
	lpm   XL,      Z+
	lpm   r2,      Z+
	lpm   YL,      Z+
	lpm   r3,      Z+
	st    X,       r2
	st    Y,       r3
	cpi   ZL,      lo8(io_table_end)
	brne  Initialize_ioloop
Initialize_ioloop_end:

	; Keep video disabled until RAM and USART initialization are complete.
#ifndef THIN_CLIENT
	ldi   r24, 6
#if defined(FAST_RX)
	out   _SFR_IO_ADDR(GPIOR2), r24
#else
	sts   sync_pulse, r24
#endif
#endif

	; Clear the RAM below stack (0x0100..0x0FFF)
#ifdef THIN_CLIENT
	ldi   XL,      0x00
	ldi   XH,      0x01
1:
	st    X+,      r1
	cpi   XH,      0x10
	brne  1b
#else
	ldi   XL,      0x00
	ldi   XH,      0x01    ; Begin: 0x0100
	ldi   r24,     0x00
	ldi   r25,     0x0F    ; Length: 0x0F00 (omit top 256 bytes)
	rcall ClearRAM
	out   _SFR_IO_ADDR(OCR0B), r1 ; UART errors use the otherwise idle compare B register
#endif
#if !defined(THIN_CLIENT) || (BL_UART != 0)
	ldi   r24,     (1 << BL_RXEN) | (1 << BL_TXEN)
	sts   _SFR_MEM_ADDR(BL_UCSRB), r24
#endif

	; Games initialize EEPROM; this loader only reads the boot preference.

	; Enlarge actual display to correct size

	; Bootloader display bounds are fixed at build time.

	; Enable interrupts after RAM, UART, EEPROM read and bounds are ready.
	sei

	; Jump to main ('T' flag still indicates bootloader request)

	rjmp  main



;
; Kernel init with parameters
;
; This can be used to request loading a new game by passing a properly
; populated SD structure pointing at the beginning of the game image (.uze
; file). It doesn't necessary have to be an actual file, it could be part of
; another file.
;
; Inputs:
; r25:r24: SD structure to use, positioned at the beginning of a .uze file
;
Bootld_Request:

	; Clear r1 and SREG (interrupts disabled)

	clr   r1
	out   _SFR_IO_ADDR(SREG), r1

	; Set T indicating bootloader request

	set

	; Copy parameters. This may be a move upwards if the two regions
	; overlap, so a decrementing copy is necessary.

	movw  XL,      r24
	adiw  XL,      23
	ldi   ZL,      lo8(res_sd_struct + 23)
	ldi   ZH,      hi8(res_sd_struct + 23)
	ld    r25,     -X
	st    -Z,      r25
	cpse  r24,     XL
	rjmp  .-8

	; Done, continue normal kernel init

	rjmp  Initialize_entry



;
; Soft reset
;
.global SoftReset
.section .text.SoftReset
SoftReset:

	; First check whether the watchdog is already running, if so, return.
	; This may happen if the soft reset is called from interrupt, which
	; happens if CONTROLLERS_VSYNC_READ is set nonzero.
	; Note that no "wdr" is used, it is unnecessary. If the watchdog
	; resets right when it was enabled, that's all right.

	ldi  ZL,       lo8(_SFR_MEM_ADDR(WDTCSR))
	ldi  ZH,       hi8(_SFR_MEM_ADDR(WDTCSR))
	ld   r24,      Z
	sbrc r24,      WDE     ; Watchdog already enabled?
	ret                    ; If so, return doing nothing (let it time out)
	ldi  r24,      (1 << WDCE) | (1 << WDE)
	ldi  r25,      (1 << WDE) ; Enable Watchdog, 16ms timeout
	cli
	st   Z,        r24
	st   Z,        r25
	sei
	rjmp .-2               ; Halt user program



