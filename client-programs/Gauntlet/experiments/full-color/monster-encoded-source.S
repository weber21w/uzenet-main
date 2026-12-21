/* Internal draw-path ABI: validated common Monster* r25:r24. Fetch once per
 * admitted actor. Return pointer to first of four fixed 40-byte commands;
 * caller advances the pointer by 40 between pieces.
 * Fetch all 160 bytes once into 0x520..0x5bf, preserving admission metadata
 * at 0x5c8 and the candidate bitmap at 0x501. No new static SRAM.
 */
#include "spi-layout.h"
.section .text.FullColorMonsterEncodedSource,"ax",@progbits
.global FullColorMonsterEncodedSource
.type FullColorMonsterEncodedSource,@function
FullColorMonsterEncodedSource:
    movw r30,r24
    ldd r18,Z+2
    subi r18,18
    swap r18
    ldd r19,Z+3
    andi r19,7
    ldi r20,4
    eor r19,r20
    or r18,r19
    ldd r19,Z+5
    sbrc r19,2
    ori r18,8
    ldi r19,160
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-FC_MONSTER_COMMAND_BASE)
    sbci r23,hi8(-FC_MONSTER_COMMAND_BASE)
    ldi r24,(FC_MONSTER_COMMAND_BASE >> 16)
    ldi r20,0x20
    ldi r21,5
    ldi r18,160
    clr r19
    call SpiRamReadInto
    ldi r24,0x20
    ldi r25,5
    ret
.size FullColorMonsterEncodedSource,.-FullColorMonsterEncodedSource
