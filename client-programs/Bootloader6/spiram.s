/* SPI RAM staging primitives. GPL-3.0-or-later, as the BL5 loader.
 * PA4 is RAM CS. Call after SD initialization has been attempted so the
 * card has entered SPI mode. All calls are foreground-only; HSYNC never
 * touches SPI. End a transaction before returning the bus to SD code.
 * FAST_RX is the exception: upload arms one sequential payload write and
 * transfers exclusive SPI ownership to the UART helper until Y is zero.
 * Address: r20:r23:r22 (bank:middle:low). Clobbers r0, r21, r24, flags.
 */
#include <avr/io.h>
#include "kernel/defines.h"

.section .text
.global SpiRam_Probe, SpiRam_Read, SpiRam_Write
.global SpiRam_Start, SpiRam_Start_Zero, SpiRam_Transfer, SpiRam_End
.global SpiRam_Read_Zero

; Probe addresses 0 and 65536 with different values before reading either.
; Distinguishes absent RAM and power-of-two capacities <=64 KiB from 128 KiB.
; Returns r24=0x55 on success, zero on failure. Not a full RAM test.
; Clobbers r20:r23 as well as the normal SPI clobbers.
SpiRam_Probe:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	sbi   _SFR_IO_ADDR(DDRA), PA4
	sbi   _SFR_IO_ADDR(PORTD), PD6 ; SD deselected
	ldi   r24, (1 << SPE) | (1 << MSTR)
	out   _SFR_IO_ADDR(SPCR), r24
	ldi   r24, (1 << SPI2X)
	out   _SFR_IO_ADDR(SPSR), r24
	in    r0, _SFR_IO_ADDR(SPSR)
	in    r0, _SFR_IO_ADDR(SPDR) ; Clear any SPIF left by SD before first byte
	; Sequential mode for subsequent staged transfers (23LC1024-compatible).
	cbi   _SFR_IO_ADDR(PORTA), PA4
	; r24 is still 0x01 from SPI2X: the write-mode-register opcode.
	rcall SpiRam_Transfer
	ldi   r24, 0x40
	rcall SpiRam_Transfer
	rcall SpiRam_End
	rcall sdlib_cl_r23_r20
	ldi   r24, 0x55
	rcall SpiRam_Write
	inc   r20
	ldi   r24, 0xAA
	rcall SpiRam_Write
	rcall SpiRam_Read
	cpi   r24, 0xAA
	brne  spiram_probe_fail
	clr   r20
	rcall SpiRam_Read
	cpi   r24, 0x55
	breq  spiram_probe_ok
	; 0x55 already reports success (bit 0 set); avoid a redundant load.
spiram_probe_fail:
	clr   r24
spiram_probe_ok:
	ret

SpiRam_Read:
	ldi   r24, 0x03
	rcall SpiRam_Start
	; Any transmitted byte clocks the read data out.
	rjmp  spiram_last_byte

SpiRam_Write:
	mov   r21, r24
	ldi   r24, 0x02
	rcall SpiRam_Start
	mov   r24, r21
spiram_last_byte:
	rcall SpiRam_Transfer
SpiRam_End:
	sbi   _SFR_IO_ADDR(PORTA), PA4
	ret

; Readback, raw flash and command arguments all reopen staging at zero.
; Share the read opcode without another call level or any extra cycles.
SpiRam_Read_Zero:
	ldi   r24, 3
; Start a staging transfer at address zero. Clobbers the address registers.
SpiRam_Start_Zero:
	rcall sdlib_cl_r23_r20
; r24: command (0x02 write / 0x03 read); leaves CS asserted for streaming.
SpiRam_Start:
	cbi   _SFR_IO_ADDR(PORTA), PA4
	rcall SpiRam_Transfer
	mov   r24, r20
	rcall SpiRam_Transfer
	mov   r24, r23
	rcall SpiRam_Transfer
	mov   r24, r22
	; Fall through to transfer the final address byte.

; Full duplex byte, r24 in/out. Read SPSR then SPDR to clear SPIF each time.
; Preserves SREG (callers may retain arithmetic flags across this byte).
SpiRam_Transfer:
	out   _SFR_IO_ADDR(SPDR), r24
	rcall sdlib_wait_spi
	in    r24, _SFR_IO_ADDR(SPDR)
	ret
