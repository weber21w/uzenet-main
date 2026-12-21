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
 tst r20
 breq .Lrun
 rjmp .Lreverse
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
 /* Four stores per long-run iteration amortize loop control. */
 cpi r25,4
 brlo .Lpair_remainder
.Lpairs:
 st X+,r23
 st X+,r23
 st X+,r23
 st X+,r23
 subi r25,4
 cpi r25,4
 brsh .Lpairs
.Lpair_remainder:
 tst r25
 breq .Ltail
.Lsingle_pair:
 st X+,r23
 dec r25
 brne .Lsingle_pair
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
 ret
.Lreverse:
 /* Fill from the right edge directly; odd endpoints retain the other nibble. */
 subi r26,lo8(-96)
 sbci r27,hi8(-96)
.Lreverse_run:
 ld r21,Z+
 ld r22,Z+
 mov r23,r22
 swap r23
 mov r20,r23
 or r23,r22
 mov r24,r21
 sub r24,r19
 sbrs r19,0
 rjmp .Lreverse_aligned
 ld r25,X
 andi r25,0x0f
 or r25,r20
 st X,r25
 dec r24
.Lreverse_aligned:
 mov r19,r21
 mov r25,r24
 lsr r25
 breq .Lreverse_tail
 cpi r25,4
 brlo .Lreverse_pair_remainder
.Lreverse_pairs:
 st -X,r23
 st -X,r23
 st -X,r23
 st -X,r23
 subi r25,4
 cpi r25,4
 brsh .Lreverse_pairs
.Lreverse_pair_remainder:
 tst r25
 breq .Lreverse_tail
.Lreverse_single_pair:
 st -X,r23
 dec r25
 brne .Lreverse_single_pair
.Lreverse_tail:
 sbrs r24,0
 rjmp .Lreverse_next
 sbiw r26,1
 ld r25,X
 andi r25,0xf0
 or r25,r22
 st X,r25
.Lreverse_next:
 dec r18
 brne .Lreverse_run
 ret
.size Pool_ExpandOrbitRow,.-Pool_ExpandOrbitRow
