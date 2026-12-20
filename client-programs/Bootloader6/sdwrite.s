/* Single-sector writer adapted from kernel/bootlib.s by Sandor Zsuga.
 * GPL-3.0-or-later, as the original. Shared services come from BL5 sdlib.s.
 * Private interface only: reserved BL5 write vectors remain RET instructions.
 * Production uses SD_Write_Packet in sdlib.s, beside its shared returns;
 * this generic writer is test-only and shares that writer's finish routine.
 */
#include <avr/io.h>

.section .text.sdwrite,"ax",@progbits
.global SD_Write_Sector
; r25:r24: existing 23-byte SD structure; r23:r20: logical sector address.
; Writes 512 bytes from the structure's buffer, with SD command/data CRCs.
; Returns r25:r24 = 0 success, 1 uninitialized, 2 command rejected,
; 3 busy timeout, 4 data rejected. One attempt; caller may retry.
; Preserves r1:r19, X and Y. Clobbers r0, r20:r25, Z and arithmetic flags.
; Caller sets SD-compatible SPI speed and deselects other SPI devices.
SD_Write_Sector:
	movw  ZL, r24
	ld    r25, Z
	sbrs  r25, 0
	rjmp  sdlib_ret_fl_01
	rcall sdlib_get_secbuf_Z
	; Same SDSC byte-address conversion used by BL5's reader.
	sbrc  r25, 1
	rjmp  sdwrite_command
	mov   r23, r22
	mov   r22, r21
	mov   r21, r20
	ldi   r20, 0
	lsl   r21
	rol   r22
	rol   r23
sdwrite_command:
	ldi   r24, 24
	rcall SD_Command
	breq  1f
	rjmp  sdlib_ret_fl_02r
1:
	rcall sdlib_wait_spi_with_FF
	ldi   r24, 0xFE
	out   _SFR_IO_ADDR(SPDR), r24
	clr   r24
	clr   r25
	movw  r20, ZL
	subi  r21, 0xFE
sdwrite_data:
	ld    r22, Z+
	rcall sdlib_wait_spi
	out   _SFR_IO_ADDR(SPDR), r22
	rcall SD_CRC16_Byte
	cp    ZL, r20
	cpc   ZH, r21
	brcs  sdwrite_data
	rcall sdlib_wait_spi
	out   _SFR_IO_ADDR(SPDR), r25
	rcall sdlib_wait_spi
	out   _SFR_IO_ADDR(SPDR), r24
	rjmp  sdwrite_finish
