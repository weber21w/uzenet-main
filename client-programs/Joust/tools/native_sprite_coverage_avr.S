/* bank=r24, tile=r22, x=r20, y=r18, flip=r16. Preserve the C ABI.
 * JoustPartitionCoverage masks r22 to dx internally and preserves full x,
 * plus r23 (y). Thus clipping needs no callee-saved coordinate register. */
#include <defines.h>
.section .text.JoustSpriteCoverage,"ax",@progbits
.global JoustSpriteCoverage
.type JoustSpriteCoverage,@function
JoustSpriteCoverage:
 mov r23,r18
 mov r18,r16
 lsl r24
 ldi r30,lo8(JoustNativePartitions)
 ldi r31,hi8(JoustNativePartitions)
 add r30,r24
 adc r31,r1
 lpm r24,Z+
 lpm r25,Z
 movw r30,r24
 lpm r26,Z+
 lpm r27,Z+
 ldi r19,8
 mul r22,r19
 add r30,r0
 adc r31,r1
 clr r1
 mov r24,r23
 andi r24,7
 add r30,r24
 adc r31,r1
 lpm r24,Z
 clr r25
 lsl r24
 rol r25
 add r24,r26
 adc r25,r27
 mov r22,r20
 clr r20
 call JoustPartitionCoverage
 lsr r22
 lsr r22
 lsr r22
 cpi r22,19
 brne 1f
 andi r24,~0x28
1: cpi r22,31
 brlo 2f
 andi r24,~0x14
2: lsr r23
 lsr r23
 lsr r23
 cpi r23,SCREEN_TILES_V-1
 brne 3f
 andi r24,~0x30
3: clr r18
 mov r19,r22
 subi r19,4
 cpi r19,12
 brsh 4f
 ori r18,4
4: inc r19
 cpi r19,12
 brsh 5f
 ori r18,8
5: cpi r23,21
 breq .Lcoverage_mask
 cpi r23,20
 brne .Lcoverage_done
 lsl r18
 lsl r18
.Lcoverage_mask:
 com r18
 and r24,r18
.Lcoverage_done:
 ret
.size JoustSpriteCoverage,.-JoustSpriteCoverage
