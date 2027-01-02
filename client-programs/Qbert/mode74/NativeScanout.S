/* Native Mode 74-derived scanout. Direct 16-bit pointers replace the stock
 * kernel's three ROM banks. Source tile formats retain 4bpp semantics/colour;
 * an optional expanded flash FG tile uses the otherwise unused palette row 4.
 * No coprocessor graphics, framebuffer readback or SPI scanout is used. */
#include <avr/io.h>

.section .progmem.data,"a",@progbits
.global native_scanline_map
native_scanline_map:
.set row,0
.rept 16
 .byte row,row,row+1,row+1,row+2,row+2,row+3
 .byte row+4,row+4,row+5,row+5,row+6,row+6,row+7
 .set row,row+8
.endr

.section .text
/* Exact timer lock. The nine-word sled cancels polling jitter. All callers
 * arrive before the target; native_late makes a missed deadline observable. */
.macro LOCK target,slot
1: lds r18,TCNT1L
 lds r19,TCNT1H
 cpi r18,lo8(\target)
 ldi r20,hi8(\target)
 cpc r19,r20
 brlo 1b
 subi r18,lo8(\target)
 cpi r18,10
 brlo 2f
 sts native_late+\slot,r18
 ldi r18,9
2: ldi r30,lo8(pm(3f))
 ldi r31,hi8(pm(3f))
 add r30,r18
 adc r31,r1
 ijmp
3:
 .rept 9
 nop
 .endr
.endm

/* Z=tagged source, X=8-byte edge destination. r12=row offset in packed
 * tiles. Uses r16..r19,Y,Z; advances X, leaves its eight RGB pixels in SRAM. */
.L_edge:
 sbrs r31,7
 rjmp .L_edge_ram
 sbrc r30,0
 rjmp .L_edge_fg
 add r30,r12
 .rept 4
 lpm r16,Z+
 mov r28,r16
 ld r17,Y
 st X+,r17
 swap r28
 ld r17,Y
 st X+,r17
 .endr
 ret
.L_edge_ram:
 add r30,r12
 .rept 4
 ld r16,Z+
 mov r28,r16
 andi r28,240
 ori r28,4
 ld r17,Y
 st X+,r17
 mov r28,r16
 andi r28,15
 ori r28,64
 ld r17,Y
 st X+,r17
 .endr
 ret
.L_edge_fg:
 andi r30,254
 add r30,r12
 add r30,r12
 .rept 8
 lpm r28,Z+
 ld r17,Y
 st X+,r17
 .endr
 ret

.global TIMER1_COMPA_vect
TIMER1_COMPA_vect:
 push r0
 in r0,_SFR_IO_ADDR(SREG)
 push r0
 push r1
 clr r1
.irp reg,r24,r25,r30,r31,r18,r19,r20
 push \reg
.endr
 lds r24,native_line
 lds r25,native_line+1
 tst r25
 breq 1f
 jmp .L_blank
1:
 cpi r24,9
 brsh 1f
 jmp .L_vsync
1:
 cpi r24,29
 brsh 1f
 jmp .L_blank
1:
 cpi r24,253
 brlo 1f
 jmp .L_blank
1:
 lds r18,native_enabled
 tst r18
 brne 1f
 jmp .L_blank
1:
 /* Save only registers used by row setup before HSYNC. Defer the first-edge
  * colour registers until the pulse is low; VSYNC uses the smaller C ABI set. */
.irp reg,r12,r14,r15,r16,r17,r21,r22,r23,r26,r27,r28,r29
 push \reg
.endr

 subi r24,29
 ldi r30,lo8(native_scanline_map)
 ldi r31,hi8(native_scanline_map)
 add r30,r24
 adc r31,r1
 lpm r24,Z
 lds r18,native_fine_y
 add r24,r18
 mov r12,r24
 ldi r18,7
 and r12,r18
 lsl r12
 lsl r12
 lsr r24
 lsr r24
 lsr r24
 ldi r18,34
 mul r24,r18
 ldi r26,lo8(native_vram)
 ldi r27,hi8(native_vram)
 add r26,r0
 adc r27,r1
 clr r1
 movw r14,r26
 LOCK 104,0
 cbi _SFR_IO_ADDR(PORTB),0
.irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r13
 push \reg
.endr
 ld r30,X+
 ld r31,X+
 ldi r26,lo8(native_edge_first)
 ldi r27,hi8(native_edge_first)
 ldi r29,hi8(native_palette)
 rcall .L_edge
 /* Finish the exact HSYNC pulse after preparing the first edge. */
 LOCK 240,1
 sbi _SFR_IO_ADDR(PORTB),0
 movw r26,r14
 adiw r26,32
 ld r30,X+
 ld r31,X+
 ldi r26,lo8(native_edge_last)
 ldi r27,hi8(native_edge_last)
 rcall .L_edge
 /* Decode the first two pixels of the second source cell before locking
  * scanout. A packed source also prefetches its next byte. */
 movw r26,r14
 adiw r26,2
 ld r30,X+
 ld r31,X+
 sbrs r31,7
 rjmp .L_first_ram
 sbrc r30,0
 rjmp .L_first_fg
 add r30,r12
 lpm r28,Z+
 ld r8,Y
 swap r28
 ld r9,Y
 lpm r16,Z+
 ldi r24,lo8(pm(.L_boot_bg))
 ldi r25,hi8(pm(.L_boot_bg))
 rjmp .L_first_ready
.L_first_ram:
 add r30,r12
 ld r16,Z+
 mov r28,r16
 andi r28,240
 ori r28,4
 ld r8,Y
 mov r28,r16
 andi r28,15
 ori r28,64
 ld r9,Y
 ld r16,Z+
 ldi r24,lo8(pm(.L_boot_ram))
 ldi r25,hi8(pm(.L_boot_ram))
 rjmp .L_first_ready
.L_first_fg:
 andi r30,254
 add r30,r12
 add r30,r12
 lpm r28,Z+
 ld r8,Y
 lpm r28,Z+
 ld r9,Y
 ldi r24,lo8(pm(.L_boot_fg))
 ldi r25,hi8(pm(.L_boot_fg))
.L_first_ready:
 /* Preserve pipeline source/palette across the absolute scanout lock. */
 movw r10,r30
 mov r13,r28
 lds r18,native_fine_x
 ldi r20,9
 mul r18,r20
 ldi r22,lo8(pm(.L_first_pixels))
 ldi r23,hi8(pm(.L_first_pixels))
 add r22,r0
 adc r23,r1
 clr r1
 ldi r30,lo8(native_edge_first)
 ldi r31,hi8(native_edge_first)
 ld r2,Z+
 ld r3,Z+
 ld r4,Z+
 ld r5,Z+
 ld r6,Z+
 ld r7,Z+
 ld r20,Z+
 ld r21,Z+
 /* Store the final two edge colours in unused pointer registers. */
 movw r14,r20
 LOCK 460,2
 movw r30,r22
 ijmp
.L_first_pixels:
.irp reg,r2,r3,r4,r5,r6,r7,r14
 out _SFR_IO_ADDR(PORTC),\reg
 .rept 8
 nop
 .endr
.endr
 out _SFR_IO_ADDR(PORTC),r15
 /* Nine cycles to the first complete tile. Restore the predecoded palette
  * index needed by the BG path before its first low-pixel lookup. */
 movw r30,r24
 ijmp
.L_boot_bg:
 movw r30,r10
 mov r28,r13
 nop
 rjmp .L_bg_0
.L_boot_ram:
 movw r30,r10
 mov r28,r13
 nop
 rjmp .L_ram_0
.L_boot_fg:
 movw r30,r10
 mov r28,r13
 nop
 rjmp .L_fg_0

#include "NativePixels.inc"
.L_middle_done:
 tst r18
 breq .L_zero_edge
 nop
 nop
 nop
 nop
 rjmp 2f
1: ld r8,Z+
 nop
 nop
 nop
2: out _SFR_IO_ADDR(PORTC),r8
 dec r18
 brne 1b
 .rept 6
 nop
 .endr
 out _SFR_IO_ADDR(PORTC),r1
 rjmp .L_advance
.L_zero_edge:
 .rept 5
 nop
 .endr
 out _SFR_IO_ADDR(PORTC),r1
 rjmp .L_advance
.L_blank:
.irp reg,r12,r14,r15,r16,r17,r21,r22,r23,r26,r27,r28,r29,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r13
 push \reg
.endr
 LOCK 104,0
 cbi _SFR_IO_ADDR(PORTB),0
 LOCK 240,1
 sbi _SFR_IO_ADDR(PORTB),0
 rjmp .L_advance
.L_vsync:
.irp reg,r21,r22,r23,r26,r27
 push \reg
.endr
 LOCK 104,0
 cbi _SFR_IO_ADDR(PORTB),0
 call NativeBlankLine
.irp reg,r27,r26,r23,r22,r21
 pop \reg
.endr
 rjmp .L_exit_minimal
.L_advance:
 lds r24,native_line
 lds r25,native_line+1
 adiw r24,1
 cpi r24,lo8(262)
 ldi r18,hi8(262)
 cpc r25,r18
 brlo 1f
 clr r24
 clr r25
 lds r18,native_fields
 lds r19,native_fields+1
 subi r18,255
 sbci r19,255
 sts native_fields,r18
 sts native_fields+1,r19
1: sts native_line,r24
 sts native_line+1,r25
.L_exit:
.irp reg,r13,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2,r29,r28,r27,r26,r23,r22,r21,r17,r16,r15,r14,r12
 pop \reg
.endr
.L_exit_minimal:
.irp reg,r20,r19,r18,r31,r30,r25,r24
 pop \reg
.endr
 pop r1
 pop r0
 out _SFR_IO_ADDR(SREG),r0
 pop r0
 reti
