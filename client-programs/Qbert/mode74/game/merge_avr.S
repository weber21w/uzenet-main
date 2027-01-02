/* Fast original-size sprite cell merging. Bit-exact C reference: merge.c.
 * AVR ABI: dst r25:24, src r23:22, ROM mask r21:20, rows r18,
 * columns r16, flags r14. The input registers r14/r16 stay unchanged. */
.section .text.StockMergeRoi,"ax",@progbits
.global StockMergeRoi
.type StockMergeRoi,@function
.macro MERGE_LOOP odd,masked
.Lrow\@:
 mov r19,r16
.Lpixel\@:
 ld r22,X+
 .if \odd
 ld r23,X
 swap r22
 andi r22,0xf0
 swap r23
 andi r23,0x0f
 or r22,r23
 .endif
 .if \masked
 lpm r25,Z+
 mov r23,r25
 andi r23,0xf0
 breq .Lmasklow\@
 andi r22,0x0f
.Lmasklow\@:
 andi r25,0x0f
 breq .Lcolor\@
 andi r22,0xf0
.Lcolor\@:
 .endif
 tst r22
 breq .Ltransparent\@
 ld r24,Y
 mov r23,r22
 andi r23,0xf0
 breq .Llow\@
 andi r24,0x0f
.Llow\@:
 mov r23,r22
 andi r23,0x0f
 breq .Lstore\@
 andi r24,0xf0
.Lstore\@:
 or r24,r22
 st Y+,r24
 rjmp .Lnext\@
.Ltransparent\@:
 adiw r28,1
.Lnext\@:
 dec r19
 brne .Lpixel\@
 add r26,r20
 adc r27,r1
 add r28,r21
 adc r29,r1
 .if \masked
 add r30,r21
 adc r31,r1
 .endif
 dec r18
 brne .Lrow\@
 rjmp .Ldone
.endm
StockMergeRoi:
 push r28
 push r29
 movw r28,r24
 movw r26,r22
 movw r30,r20
 ldi r20,6
 sub r20,r16
 ldi r21,4
 sub r21,r16
 sbrc r14,0
 rjmp .Lodd
 sbrc r14,1
 rjmp .Leven_mask
 MERGE_LOOP 0,0
.Leven_mask:
 MERGE_LOOP 0,1
.Lodd:
 sbrc r14,1
 rjmp .Lodd_mask
 MERGE_LOOP 1,0
.Lodd_mask:
 MERGE_LOOP 1,1
.Ldone:
 pop r29
 pop r28
 ret
.size StockMergeRoi,.-StockMergeRoi
