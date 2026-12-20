/* Optional one-shot game progress texture, GPL-3.0-or-later.
 * SPI RAM 0x1FF00: 'B','R', row (0..23), foreground, background,
 * filled[8], empty[8], scanline palette indices[8]. No version field.
 * Game publishes the marker last, in sequential SPI RAM mode. A helper
 * prepares height via the scanline indices. Only bootlib handoffs arm it.
 * Read before the first progress update, after SD/SPI initialization and
 * before a direct-flash SPI stream starts. All transfers are foreground.
 */
#include <avr/io.h>
.section .bss.bar,"aw",@nobits
.global bar_pending, bar_row
bar_pending: .space 1
bar_row: .space 1
.section .text
.global Bar_Request
Bar_Request:
	lds   r18, bar_pending
	tst   r18
	breq  bar_return
	sts   bar_pending, r1
	sbi   _SFR_IO_ADDR(PORTD), PD6
	sbi   _SFR_IO_ADDR(PORTA), PA4
	sbi   _SFR_IO_ADDR(DDRA), PA4
	rcall bar_address
	ldi   r24, 3
	rcall SpiRam_Start
	rcall SpiRam_Transfer
	cpi   r24, 'B'
	brne  bar_end
	rcall SpiRam_Transfer
	cpi   r24, 'R'
	brne  bar_end
	rcall SpiRam_Transfer
	cpi   r24, 24
	brsh  bar_end
	sts   bar_row, r24
	ldi   r18, 8
	mul   r24, r18
	ldi   ZL, lo8(linecol)
	ldi   ZH, hi8(linecol)
	add   ZL, r0
	adc   ZH, r1
	clr   r1
	rcall SpiRam_Transfer
	sts   pal_fg + 15, r24
	rcall SpiRam_Transfer
	sts   pal_bg + 15, r24
	ldi   XL, lo8(progress_tile)
	ldi   XH, hi8(progress_tile)
	rcall bar_copy
	rcall bar_copy
	movw  XL, ZL
	sts   linecol + 191, r1
	rcall bar_copy
	rcall SpiRam_End
	rcall bar_address
	clr   r24
	rjmp  SpiRam_Write       ; Consume marker; network staging leaves tail alone
bar_end:
	rjmp  SpiRam_End
bar_return:
	ret
bar_copy:
	ldi   r18, 8
1:
	rcall SpiRam_Transfer
	st    X+, r24
	dec   r18
	brne  1b
	ret
bar_address:
	ldi   r20, 1
	ldi   r23, 0xFF
	ldi   r22, 0
	ret
