#include "config.h"
/* Reset all inverse entries, retaining only immutable background mappings. */
.section .text.MmDirectPairsInit,"ax",@progbits
.global MmDirectPairsInit
.type MmDirectPairsInit,@function
MmDirectPairsInit:
 push r28
 push r29
 ldi r26,lo8(direct_pair_encode)
 ldi r27,hi8(direct_pair_encode)
 ldi r18,32
 ldi r19,255
1:
.rept 8
 st X+,r19
.endr
 dec r18
 brne 1b
 ldi r27,hi8(direct_pair_encode)
 ldi r28,0
 ldi r29,hi8(direct_pair_keys)
 ldi r30,lo8(direct_pair_base_keys)
 ldi r31,hi8(direct_pair_base_keys)
 ldi r20,DIRECT_PAIR_OPAQUE_PAIRS
2:
 lpm r26,Z+
 st X,r28
 st Y,r26
 subi r28,-2
 dec r20
 brne 2b
#if (DIRECT_PAIR_BYTES/2-DIRECT_PAIR_OPAQUE_PAIRS)>0
 ldi r20,(DIRECT_PAIR_BYTES/2-DIRECT_PAIR_OPAQUE_PAIRS)
3:
 lpm r0,Z+
 st Y,r0
 subi r28,-2
 dec r20
 brne 3b
#endif
 ldi r18,DIRECT_PAIR_BYTES/2
 sts direct_pair_count,r18
 pop r29
 pop r28
 ret
.size MmDirectPairsInit,.-MmDirectPairsInit

/* Base entries stay immutable. Retire only pairs admitted in the last field. */
.section .text.MmDirectPairsReset,"ax",@progbits
.global MmDirectPairsReset
.type MmDirectPairsReset,@function
MmDirectPairsReset:
 lds r18,direct_pair_count
 lsl r18
 ldi r30,DIRECT_PAIR_BYTES
 ldi r31,hi8(direct_pair_keys)
 cp r30,r18
 breq 5f
 ldi r27,hi8(direct_pair_encode)
 ldi r19,255
4:
 ld r26,Z
 st X,r19
 subi r30,-2
 cp r30,r18
 brne 4b
5:
 ldi r18,DIRECT_PAIR_BYTES/2
 sts direct_pair_count,r18
 ret
.size MmDirectPairsReset,.-MmDirectPairsReset
