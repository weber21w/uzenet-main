/* Derived from SpiRamTiles/tiles.s; GPL-3.0.
 * Pixel indices are shared across palettes, so no priority remapping is needed. */
#include <avr/io.h>
#define COMBAT 1
.section .progmem.data.sprite_masks,"a",@progbits
.balign 256
.global sprite_masks
sprite_masks:
.byte 255,240,240,240,240,240,240,240,240,240,240,240,240,240,240,240,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
.section .text.MoleBlitRow,"ax",@progbits
.global MoleBlitRow
MoleBlitRow:
 push r16
 push r28
 push r29
 movw r28,r24
 movw r26,r22
 mov r24,r20
 lsr r24
 add r28,r24
 adc r29,r1
 mov r24,r18
 lsr r24
 add r26,r24
 adc r27,r1
 sbrs r18,0
 rjmp .Lpair
 ld r19,Y
 sbrs r20,0
 swap r19
 andi r19,15
 sbrc r20,0
 adiw r28,1
 inc r20
 dec r16
 rjmp .Lmerge
.Lpair:
 ld r19,Y+
 sbrs r20,0
 rjmp .Laligned
 swap r19
 andi r19,240
 cpi r16,1
 breq .Lsingle
 ld r24,Y
 swap r24
 andi r24,15
 or r19,r24
.Laligned:
 cpi r16,1
 breq .Lsingle
 subi r16,2
 rjmp .Lmerge
.Lsingle:
 andi r19,240
 clr r16
.Lmerge:
#if COMBAT
 tst r19
 breq .Ltransparent
#endif
 mov r30,r19
#if COMBAT
 mov r24,r19
 ldi r31,hi8(sprite_masks)
 lpm r25,Z
#else
 ldi r31,hi8(sprite_colors)
 lpm r24,Z
 inc r31
 lpm r25,Z
#endif
 ld r19,X

 and r19,r25
 com r25
 and r24,r25
 or r19,r24
 st X+,r19
#if COMBAT
 rjmp .Lspan_next
.Ltransparent:
 adiw r26,1
.Lspan_next:
#endif
 tst r16
 brne .Lpair
 pop r29
 pop r28
 pop r16
 ret

#if COMBAT
/* FlushRun(address, cell_map, tile_count, row_byte_offset).
 * Stream cache rows directly to SPI. Pointer work fits between SPI bytes,
 * eliminating the C gather buffer and its extra copy of every dirty pixel. */
.section .text.FlushRun,"ax",@progbits
.global FlushRun
.macro FLUSH_DELAY clocks
 ldi r21,4
991: dec r21
 brne 991b
 .rept \clocks-12
 nop
 .endr
.endm
FlushRun:
 push r16
 push r17
 push r28
 push r29
 movw r16,r24
 movw r28,r22
 cbi _SFR_IO_ADDR(PORTA),4
 ldi r21,2
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 16
 ldi r21,1
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r17
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r16
 nop
 nop
.Lflush_tile:
 ld r21,Y+
 andi r21,127
 ldi r19,32
 mul r21,r19
 movw r30,r0
 clr r1
 subi r30,lo8(-(pixels))
 sbci r31,hi8(-(pixels))
 add r30,r18
 adc r31,r1
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 dec r20
 breq .Lflush_done
 rjmp .Lflush_tile
.Lflush_done:
 FLUSH_DELAY 14
 sbi _SFR_IO_ADDR(PORTA),4
 pop r29
 pop r28
 pop r17
 pop r16
 ret
#endif

