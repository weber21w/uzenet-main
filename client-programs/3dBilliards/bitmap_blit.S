/* Exact full-row RLE expansion for the 192-pixel, packed 4bpp framebuffer.
 * AVR ABI: r25:r24 = runs, r23:r22 = dst, r20 = mirror. All used registers
 * are call-clobbered; r1 and the callee-saved register set are untouched.
 * Records are validated at asset generation: odd byte count <= 25, strictly
 * increasing endpoints ending at 192, colors 0..15. No SPI or IRQ masking. */
#include <avr/io.h>
.section .text.Pool_ExpandOrbitRow,"ax",@progbits
.global Pool_ExpandOrbitRow
.type Pool_ExpandOrbitRow,@function
Pool_ExpandOrbitRow:
 movw r30,r24
 movw r26,r22
 ld r18,Z+
 lsr r18
 clr r19
.Lrun:
 ld r21,Z+
 ld r22,Z+
 mov r23,r22
 swap r23
 or r23,r22
 mov r24,r21
 sub r24,r19
 sbrs r19,0
 rjmp .Laligned
 ld r25,X
 andi r25,0xf0
 or r25,r22
 st X+,r25
 dec r24
.Laligned:
 mov r19,r21
 mov r25,r24
 lsr r25
 breq .Ltail
.Lpairs:
 st X+,r23
 dec r25
 brne .Lpairs
.Ltail:
 sbrs r24,0
 rjmp .Lnext
 ld r25,X
 andi r25,0x0f
 swap r22
 or r25,r22
 st X,r25
.Lnext:
 dec r18
 brne .Lrun
 tst r20
 breq .Ldone
 /* In-place horizontal reflection reverses bytes and swaps their nibbles. */
 movw r30,r26
 sbiw r30,1
 subi r26,lo8(96)
 sbci r27,hi8(96)
 ldi r18,48
.Lmirror:
 ld r21,X
 ld r22,Z
 swap r21
 swap r22
 st X+,r22
 st Z,r21
 sbiw r30,1
 dec r18
 brne .Lmirror
.Ldone:
 ret
.size Pool_ExpandOrbitRow,.-Pool_ExpandOrbitRow
