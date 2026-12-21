/* Turn eight canonical commands into four-cell region masks. The region
 * occupies SOURCE[100]; commands and results use the actor scratch. Pixel
 * coordinates are tile aligned, X wraps, and native row59 has no lower cell.
 * Return the OR of all masks in r24. Only Y needs saving; no SPI or new RAM.
 */
#include "word-scratch.h"
#if FC_WORD_SOURCE & 255
#error Patch mask region requires a page-aligned source buffer
#endif
.section .text.FullColorWordPatchMasks,"ax",@progbits
.global FullColorWordPatchMasks
.type FullColorWordPatchMasks,@function
FullColorWordPatchMasks:
    push r28
    push r29
    ldi r26,lo8(FC_WORD_ACTOR_COMMANDS)
    ldi r27,hi8(FC_WORD_ACTOR_COMMANDS)
    ldi r28,lo8(FC_WORD_ACTOR_RECORD)
    ldi r29,hi8(FC_WORD_ACTOR_RECORD)
    clr r0
.Lpatch_mask_slot:
    ld r18,X+
    ld r21,X+
    adiw r26,2
    sbrs r21,7
    rjmp .Lpatch_mask_empty
    andi r21,127
    cpi r21,60
    brlo 1f
    rjmp .Lpatch_mask_empty
1:  mov r20,r21
    cpi r20,25
    brlo 2f
    subi r20,25
    cpi r20,25
    brlo 2f
    subi r20,25
2:  lsl r20
    lsl r20
    mov r30,r20
    ldi r31,hi8(FC_WORD_SOURCE)
    mov r19,r18
    andi r19,7
    .rept 3
    lsr r18
    .endr
    andi r18,3
    mov r20,r18
    inc r20
    andi r20,3
    add r30,r18
    ld r22,Z
    sub r30,r18
    add r30,r20
    ld r23,Z
    sub r30,r20
    clr r24
    clr r25
    cpi r21,59
    breq .Lpatch_mask_align
    subi r30,-4
    cpi r30,100
    brlo 3f
    subi r30,100
3:  add r30,r18
    ld r24,Z
    sub r30,r18
    add r30,r20
    ld r25,Z
.Lpatch_mask_align:
    tst r19
    breq .Lpatch_mask_pack
4:  lsr r23
    ror r22
    lsr r25
    ror r24
    dec r19
    brne 4b
.Lpatch_mask_pack:
    andi r22,3
    andi r24,3
    .rept 3
    lsl r24
    .endr
    or r22,r24
    rjmp .Lpatch_mask_store
.Lpatch_mask_empty:
    clr r22
.Lpatch_mask_store:
    st Y+,r22
    or r0,r22
    cpi r28,lo8(FC_WORD_ACTOR_RECORD+8)
    breq .Lpatch_mask_done
    rjmp .Lpatch_mask_slot
.Lpatch_mask_done:
    mov r24,r0
    pop r29
    pop r28
    ret
.size FullColorWordPatchMasks,.-FullColorWordPatchMasks
