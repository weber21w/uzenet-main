/* Compact the 128-slot kind mirror once. The sixteen result bytes retain
 * per-slot eligibility, avoiding another eight-byte SPI read for each group.
 * Return r25:r24 = candidate group mask. No saved registers or new SRAM.
 */
#include "word-scratch.h"
.section .text.FullColorWordCompareReadGroup,"ax",@progbits
.global FullColorWordCompareReadGroup
.type FullColorWordCompareReadGroup,@function
/* ABI: group r24, nonzero eligibility bitmap r22. Fetch only the first
 * through last eligible records. The normalizer ignores all other bytes,
 * and skips HP/due, so the final two due bytes need not be transferred. */
FullColorWordCompareReadGroup:
    tst r22
    breq .Lcompare_read_done
    ldi r18,64
    mul r24,r18
    movw r30,r0
    clr r1
    clr r20
    cpi r22,255
    brne .Lcompare_trim_start
    ldi r18,62
    rjmp .Lcompare_read_address
.Lcompare_trim_start:
    sbrc r22,0
    rjmp .Lcompare_trim_end
    subi r20,-8
    lsr r22
    rjmp .Lcompare_trim_start
.Lcompare_trim_end:
    clr r18
1:  subi r18,-8
    lsr r22
    brne 1b
    subi r18,2
.Lcompare_read_address:
    add r30,r20
    adc r31,r1
    movw r22,r30
    subi r22,lo8(-96064)
    sbci r23,hi8(-96064)
    subi r20,lo8(-FC_WORD_SOURCE)
    ldi r21,hi8(FC_WORD_SOURCE)
    clr r19
    ldi r24,1
    jmp SpiRamReadInto
.Lcompare_read_done:
    ret
.size FullColorWordCompareReadGroup,.-FullColorWordCompareReadGroup

.section .text.FullColorWordCompareKinds,"ax",@progbits
.global FullColorWordCompareKinds
.type FullColorWordCompareKinds,@function
FullColorWordCompareKinds:
    ldi r26,lo8(FC_WORD_SOURCE)
    ldi r27,hi8(FC_WORD_SOURCE)
    movw r30,r26
    ldi r19,16
    clr r24
    clr r25
.Lcompare_kind_group:
    ldi r18,8
.Lcompare_kind_slot:
    ld r21,X+
    subi r21,18
    cpi r21,9
    ror r20
    dec r18
    brne .Lcompare_kind_slot
    st Z+,r20
    lsr r25
    ror r24
    tst r20
    breq 1f
    ori r25,128
1:  dec r19
    brne .Lcompare_kind_group
    /* In-place compaction must finish before moving the bits into the
     * final sixteen bytes of the original source area. */
    ldi r26,lo8(FC_WORD_SOURCE)
    ldi r27,hi8(FC_WORD_SOURCE)
    ldi r30,lo8(FC_WORD_COMPARE_KINDS)
    ldi r31,hi8(FC_WORD_COMPARE_KINDS)
    ldi r18,16
2:  ld r20,X+
    st Z+,r20
    dec r18
    brne 2b
    ret
.size FullColorWordCompareKinds,.-FullColorWordCompareKinds

/* Normalize eight native eight-byte records at SOURCE into four-byte draw
 * commands in place. ABI: coarse camera X r24, Y r22, slot bitmap r20;
 * return r24 = any visible command. SOURCE+64 is the source cursor limit.
 * Match FullColorWordMonsters' visibility and saved animation rules exactly.
 * T holds the aggregate visibility; interrupts preserve SREG as usual.
 */
.section .text.FullColorWordNormalizeGroup,"ax",@progbits
.global FullColorWordNormalizeGroup
.type FullColorWordNormalizeGroup,@function
FullColorWordNormalizeGroup:
    mov r18,r24
    mov r19,r22
    ldi r26,lo8(FC_WORD_SOURCE)
    ldi r27,hi8(FC_WORD_SOURCE)
    movw r30,r26
    clt
.Lcompare_record:
    ld r22,X+
    ld r23,X+
    ld r24,X+
    ld r25,X+
    adiw r26,1
    ld r0,X+
    adiw r26,2
    lsr r20
    brcc .Lcompare_invisible
    sbrs r0,0
    rjmp .Lcompare_invisible
    mov r21,r22
    sub r21,r18
    andi r21,63
    cpi r21,31
    brlo .Lcompare_y
    cpi r21,63
    brne .Lcompare_invisible
.Lcompare_y:
    cpi r23,60
    brsh .Lcompare_invisible
    mov r21,r23
    inc r21
    cp r21,r19
    brlo .Lcompare_invisible
    mov r21,r19
    subi r21,-24
    cp r23,r21
    brsh .Lcompare_invisible
    st Z+,r22
    ori r23,128
    st Z+,r23
    st Z+,r24
    neg r25
    subi r25,-4
    andi r25,7
    sbrc r0,2
    subi r25,-8
    st Z+,r25
    set
    rjmp .Lcompare_next
.Lcompare_invisible:
    .rept 4
    st Z+,r1
    .endr
.Lcompare_next:
    cpi r26,lo8(FC_WORD_SOURCE+64)
    breq .Lcompare_complete
    rjmp .Lcompare_record
.Lcompare_complete:
    clr r24
    bld r24,0
    ret
.size FullColorWordNormalizeGroup,.-FullColorWordNormalizeGroup
