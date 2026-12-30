/* Single-sector writer adapted from kernel/bootlib.s by Sandor Zsuga.
 * GPL-3.0-or-later, as the original. Shared services come from BL5 sdlib.s.
 * Private interface only: reserved BL5 write vectors remain RET instructions.
 * Production uses SD_Write_Packet in sdlib.s, beside its shared returns;
 * this generic writer is test-only and shares that writer's finish routine.
 */
#include <avr/io.h>

.section .text.sdwrite,"ax",@progbits
.global SD_Write_Multi_Block, SD_Write_Multi_Stop
; Unified CMD25 multi-block SD writer (works for count=1 single-sector writes AND
; count=2..255 bursts!). Always reads from page-aligned res_sd_sector (0x0E00..0x0FFF)
; and computes SD CRC16 on every 512 B block.
; Input: r17 bit 0 = 1 (start CMD25 with LBA in r23:r20, clears r17) or 0 (next block).
; Preserves r1:r16, r18:r19, X and Y. Clobbers r0, r17, r20:r25, Z and arithmetic flags.
SD_Write_Multi_Block:
	sbrs  r17, 0
	rjmp  sdwrite_next
	clr   r17
	rcall sdlib_prep_lba
	sbrs  r25, 0
	rjmp  sdlib_ret_fl_01
	ldi   r24, 25
	rcall SD_Command
	breq  sdwrite_blk
	rjmp  sdlib_ret_fl_02r

sdwrite_next:
	ldi   ZL, lo8(res_sd_sector)
	ldi   ZH, hi8(res_sd_sector)
	cbi   _SFR_IO_ADDR(PORTD), PD6
sdwrite_blk:
	rcall sdlib_wait_spi_with_FF
	ldi   r24, 0xFC
	out   _SFR_IO_ADDR(SPDR), r24
	clr   r24
	clr   r25
sdwrite_data:
	ld    r22, Z+
	rcall sdlib_wait_spi
	out   _SFR_IO_ADDR(SPDR), r22
	rcall SD_CRC16_Byte
	cpi   ZH, hi8(res_sd_sector + 512)
	brne  sdwrite_data
	rcall sdlib_wait_spi
	out   _SFR_IO_ADDR(SPDR), r25
	rcall sdlib_wait_spi
	out   _SFR_IO_ADDR(SPDR), r24
	rcall sdwrite_finish
	breq  1f
SD_Write_Multi_Abort:
	; Multi-block error: send CMD12 stop-transmission and preserve error code in r24.
	push  r24
	ldi   r24, 12
	rcall SD_Command
	rcall sdwrite_wait_ready
	pop   r24
	rjmp  sdlib_ret_fl_c
1:
	ret

; Cleanly close an open CMD25 multi-block write run with 0xFD Stop-Tran token.
SD_Write_Multi_Stop:
	cbi   _SFR_IO_ADDR(PORTD), PD6
	rcall sdlib_wait_spi_with_FF
	ldi   r24, 0xFD
	out   _SFR_IO_ADDR(SPDR), r24
	rcall sdlib_wait_spi
	rcall sdlib_wait_spi_with_FF
	rjmp  sdwrite_wait_ready
