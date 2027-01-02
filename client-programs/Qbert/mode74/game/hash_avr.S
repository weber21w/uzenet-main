/* Exact FNV-1a multiply modulo 2^32 by 0x01000193. No lookup RAM. */
.section .text.StockHashSpan,"ax",@progbits
.global StockHashSpan
.type StockHashSpan,@function
/* hash r22:r25; bytes r20:r21; count r18:r19; result r22:r25. */
StockHashSpan:
 mov r0,r18
 or r0,r19
 breq 2f
 movw r26,r20
 ldi r20,0x93
1:
 ld r0,X+
 eor r22,r0
 mov r30,r22
 mov r31,r23
 mov r21,r24
 mul r25,r20
 mov r25,r0
 mul r21,r20
 mov r24,r0
 add r25,r1
 mul r31,r20
 mov r23,r0
 add r24,r1
 clr r1
 adc r25,r1
 mul r30,r20
 mov r22,r0
 add r23,r1
 clr r1
 adc r24,r1
 adc r25,r1
 /* Add original hash << 8 and << 24. */
 add r23,r30
 adc r24,r31
 adc r25,r21
 add r25,r30
 subi r18,1
 sbci r19,0
 brne 1b
2:
 ret
.size StockHashSpan,.-StockHashSpan
