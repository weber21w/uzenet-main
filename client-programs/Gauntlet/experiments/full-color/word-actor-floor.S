/* Resident 16x16 floor path. C ABI x r24,y r22,kind r20,pose r18,
 * context r17:r16. Result0 drawn /1 unresident /2 clipped or occupied.
 * Known uses the batch's six-byte room info; standalone loads it itself.
 * Preserve exact alpha fallback conditions, including both bitmap/map seams.
 */
#include "word-layout.h"
#include "word-scratch.h"
#if !FC_WORD_ACTOR_C_REFERENCE
.section .text.FullColorWordActorFloor,"ax",@progbits
.global FullColorWordActorFloor
.type FullColorWordActorFloor,@function
FullColorWordActorFloor:
    ldi r19,1
    rjmp .Lfloor_entry
.size FullColorWordActorFloor,.-FullColorWordActorFloor
.section .text.FullColorWordActorFloorKnown,"ax",@progbits
.global FullColorWordActorFloorKnown
.type FullColorWordActorFloorKnown,@function
FullColorWordActorFloorKnown:
    clr r19
.Lfloor_entry:
    mov r30,r20
    subi r30,18
    cpi r30,9
    brsh .Lfloor_bad_arguments
    cpi r18,16
    brlo .Lfloor_save
.Lfloor_bad_arguments:
    ldi r24,1
    ret
.Lfloor_save:
    .irp n,12,13,14,15,16,17,28,29
    push r\n
    .endr
    movw r28,r16
    andi r24,63
    mov r12,r24
    mov r13,r22
    mov r14,r20
    mov r15,r18
    tst r19
    breq .Lfloor_info_ready
    ldi r24,3
    ldi r22,lo8(FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET)
    ldi r23,hi8(FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET)
    ldi r20,lo8(FC_WORD_ACTOR_INFO)
    ldi r21,hi8(FC_WORD_ACTOR_INFO)
    ldi r18,6
    clr r19
    call SpiRamReadInto
.Lfloor_info_ready:
    mov r19,r14
    subi r19,18
    lds r26,FC_WORD_ACTOR_INFO+4
    lds r27,FC_WORD_ACTOR_INFO+5
    tst r19
    breq 2f
1:  lsr r27
    ror r26
    dec r19
    brne 1b
2:  sbrs r26,0
    rjmp .Lfloor_unresident
    ldd r26,Y+0
    ldd r27,Y+1
    .rept 3
    lsr r27
    ror r26
    .endr
    mov r19,r12
    sub r19,r26
    andi r19,63
    cpi r19,31
    brlo 3f
    rjmp .Lfloor_blocked
3:  ldd r26,Y+2
    ldd r27,Y+3
    .rept 3
    lsr r27
    ror r26
    .endr
    cp r13,r26
    cpc r1,r27
    brsh 4f
    rjmp .Lfloor_blocked
4:  mov r19,r13
    sub r19,r26
    cpi r19,24
    brlo 5f
    rjmp .Lfloor_blocked
5:  mov r19,r13
    cpi r19,59
    brlo 6f
    rjmp .Lfloor_blocked
6:  ldd r19,Y+12
    sbrs r19,7
    rjmp .Lfloor_patch_ready
    sbrs r19,6
    rjmp .Lfloor_patch_uncached
    lds r24,FC_WORD_ACTOR_BITS
    rjmp .Lfloor_patch_test
.Lfloor_patch_uncached:
    mov r24,r12
    clr r25
    mov r22,r13
    clr r23
    .rept 3
    lsl r24
    rol r25
    lsl r22
    rol r23
    .endr
    call FullColorWordPatchFootprint
.Lfloor_patch_test:
    andi r24,27
    cpi r24,27
    breq .Lfloor_patch_ready
    rjmp .Lfloor_blocked
.Lfloor_patch_ready:
    clr r16
    lds r17,FC_WORD_ACTOR_INFO+2
.Lfloor_row:
    mov r24,r12
    mov r22,r13
    add r22,r16
    call FullColorWordOccupiedPair
    tst r24
    breq 7f
    rjmp .Lfloor_blocked
7:  mov r22,r13
    add r22,r16
    ldi r18,64
    mul r22,r18
    movw r22,r0
    clr r1
    add r22,r12
    adc r23,r1
    subi r22,lo8(-FC_WORD_SCENE_BASE)
    sbci r23,hi8(-FC_WORD_SCENE_BASE)
    mov r18,r12
    cpi r18,63
    breq .Lfloor_map_seam
    ldi r24,3
    ldi r20,0x40
    ldi r21,5
    ldi r18,2
    clr r19
    call SpiRamReadInto
    lds r24,0x540
    cp r24,r17
    brne .Lfloor_row_blocked
    lds r24,0x541
    cp r24,r17
    brne .Lfloor_row_blocked
    rjmp .Lfloor_next_row
.Lfloor_row_blocked:
    rjmp .Lfloor_blocked
.Lfloor_map_seam:
    ldi r24,3
    call SpiRamReadU8
    cp r24,r17
    brne .Lfloor_row_blocked
    subi r22,63
    sbci r23,0
    ldi r24,3
    call SpiRamReadU8
    cp r24,r17
    brne .Lfloor_row_blocked
.Lfloor_next_row:
    inc r16
    cpi r16,2
    breq .Lfloor_atlas
    rjmp .Lfloor_row
.Lfloor_atlas:
    mov r24,r14
    subi r24,18
    ldi r18,6
    mul r24,r18
    mov r23,r0
    clr r22
    ldi r18,96
    mul r15,r18
    add r22,r0
    adc r23,r1
    clr r1
    subi r22,lo8(-(FC_WORD_SCENE_BASE+FC_WORD_ACTORS_OFFSET))
    sbci r23,hi8(-(FC_WORD_SCENE_BASE+FC_WORD_ACTORS_OFFSET))
    ldi r24,3
    ldi r20,0x40
    ldi r21,5
    ldi r18,96
    clr r19
    call SpiRamReadInto
    mov r24,r12
    mov r22,r13
    movw r20,r28
    call FullColorWordActorBlit
    mov r24,r12
    clr r25
    mov r22,r13
    clr r23
    .rept 3
    lsl r24
    rol r25
    lsl r22
    rol r23
    .endr
    ldi r20,27
    clr r21
    call FullColorWordRememberFootprint
    clr r24
    rjmp .Lfloor_return
.Lfloor_unresident:
    ldi r24,1
    rjmp .Lfloor_return
.Lfloor_blocked:
    ldi r24,2
.Lfloor_return:
    .irp n,29,28,17,16,15,14,13,12
    pop r\n
    .endr
    ret
.size FullColorWordActorFloorKnown,.-FullColorWordActorFloorKnown
#endif
