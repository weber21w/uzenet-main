/* Rejection only: sample diagonal RGB pixels in all8 rows, folding both
 * color nibbles. Equality always compares all64 actual RGB pixels. */
.section .text.MmDirectTileHash,"ax",@progbits
.global MmDirectTileHash
.type MmDirectTileHash,@function
MmDirectTileHash:
 movw r26,r24
 clr r24
 clr r25
 ldi r31,hi8(direct_pair_lut)
 ldi r20,2
2:
 ldi r19,4
1:
 ld r30,X
 adiw r26,5
 ld r18,Z
 mov r21,r18
 swap r21
 eor r18,r21
 add r25,r18
 add r24,r25
 dec r19
 brne 1b
 sbiw r26,4
 dec r20
 brne 2b
 eor r24,r25
 andi r24,31
 ret
.size MmDirectTileHash,.-MmDirectTileHash
