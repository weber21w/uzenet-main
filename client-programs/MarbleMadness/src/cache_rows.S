#include "config.h"
.section .text.MmDirectCopyCachedTile,"ax",@progbits
.global MmDirectCopyCachedTile
.type MmDirectCopyCachedTile,@function
MmDirectCopyCachedTile:
#if DIRECT_COURSE == 3
 cpi r22,DIRECT_FLASH_ROW_CACHE
 brsh 8f
 ldi r18,32
 mul r22,r18
 movw r22,r0
 clr r1
 subi r22,lo8(-(direct_flash_raw_prefix))
 sbci r23,hi8(-(direct_flash_raw_prefix))
 jmp MmDirectCopyTile
8:
 subi r22,DIRECT_FLASH_ROW_CACHE
 push r17
 push r28
 push r29
 movw r26,r24
 ldi r28,lo8(direct_flash_rows_b)
 ldi r29,hi8(direct_flash_rows_b)
 ldi r19,8
 mul r22,r19
 movw r30,r0
 clr r1
 subi r30,lo8(-(direct_flash_glyph_row_map))
 sbci r31,hi8(-(direct_flash_glyph_row_map))
 lpm r18,Z+
 lpm r19,Z+
 lpm r20,Z+
 lpm r21,Z+
 lpm r22,Z+
 lpm r23,Z+
 lpm r24,Z+
 lpm r25,Z+
 ldi r17,4
.irp rowreg,r18,r19,r20,r21,r22,r23,r24,r25
 mul \rowreg,r17
 movw r30,r28
 add r30,r0
 adc r31,r1
 clr r1
.rept 4
 lpm r0,Z+
 st X+,r0
.endr
.endr
 pop r29
 pop r28
 pop r17
 ret
#else
#ifdef DIRECT_FLASH_RAW_PREFIX
 cpi r22,DIRECT_FLASH_RAW_PREFIX
 brsh 9f
 ldi r18,32
 mul r22,r18
 movw r22,r0
 clr r1
 subi r22,lo8(-(direct_flash_raw_prefix))
 sbci r23,hi8(-(direct_flash_raw_prefix))
 jmp MmDirectCopyTile
9:
#endif
 push r28
 push r29
 movw r26,r24
 ldi r20,lo8(direct_flash_rows_a)
 ldi r21,hi8(direct_flash_rows_a)
 cpi r22,DIRECT_FLASH_ROW_CACHE
 brlo 1f
 ldi r20,lo8(direct_flash_rows_b)
 ldi r21,hi8(direct_flash_rows_b)
1:
 ldi r19,8
 mul r22,r19
 movw r30,r0
 clr r1
 subi r30,lo8(-(direct_flash_glyph_row_map))
 sbci r31,hi8(-(direct_flash_glyph_row_map))
 ldi r23,8
 ldi r19,4
2:
 lpm r18,Z+
 movw r28,r30
 mul r18,r19
 movw r30,r20
 add r30,r0
 adc r31,r1
 clr r1
.rept 4
 lpm r18,Z+
 st X+,r18
.endr
 movw r30,r28
 dec r23
 brne 2b
 pop r29
 pop r28
 ret
#endif
.size MmDirectCopyCachedTile,.-MmDirectCopyCachedTile
