/* First live common-monster traversal. Entirely foreground-owned HUD scratch.
 * Clean world descriptors are flash IDs; RAM descriptors mark cells already
 * allocated this refresh, so overlapping monsters share the same RAM cell.
 * Hero reserves the final ten slots. Clipped actors are pending a later pass.
 */
#include "spi-layout.h"
.section .text.FullColorLiveMonsters,"ax",@progbits
.global FullColorLiveMonsters
.type FullColorLiveMonsters,@function
FullColorLiveMonsters:
    .irp n,12,13,14,17,28,29
    push r\n
    .endr
#ifdef FC_SINGLE_BACKGROUND_PATTERN
    /* Generated when the actor policy admits exactly one native pattern.
     * Share its clean cache slot with the later hero background setup. */
    ldi r24,(FC_BACKGROUND_TILES_BASE >> 16)
    ldi r22,lo8(FC_BACKGROUND_TILES_BASE+FC_SINGLE_BACKGROUND_PATTERN*32)
    ldi r23,hi8(FC_BACKGROUND_TILES_BASE+FC_SINGLE_BACKGROUND_PATTERN*32)
    ldi r20,63
    call FullColorTileLoad
#endif
    /* Put/PutMotion maintain this production kind mirror. Convert all
     * 128 entries to a 16-byte candidate bitmap before frame scratch is
     * reused; no record limit and no per-empty-slot SPI transaction. */
    clr r24
    ldi r22,lo8(15808)
    ldi r23,hi8(15808)
    ldi r20,0x20
    ldi r21,5
    ldi r18,128
    clr r19
    call SpiRamReadInto
    ldi r26,0x20
    ldi r27,5
    ldi r28,1
    ldi r29,5
    ldi r24,16
1:  ldi r25,8
2:  ld r18,X+
    subi r18,18
    cpi r18,3
    ror r22
    dec r25
    brne 2b
    st Y+,r22
    dec r24
    brne 1b
#ifndef FC_SINGLE_BACKGROUND_PATTERN
    ldi r18,255
    sts 0x5de,r18
#endif
    ldi r28,1
    ldi r29,5
    clr r12
    clr r17
.Llive_group:
    ld r14,Y+
    ldi r18,8
    mov r13,r18
.Llive_next:
    sbrs r14,0
    rjmp .Llive_advance
    ldi r18,8
    mul r12,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-96064)
    sbci r23,hi8(-96064)
    ldi r24,1
    ldi r20,0xe8
    ldi r21,5
    ldi r18,8
    clr r19
    call SpiRamReadInto
    ldi r24,0xe8
    ldi r25,5
    mov r22,r17
    call FullColorMonsterDraw
    mov r17,r24
    tst r25
    brne .Llive_return
.Llive_advance:
    inc r12
    lsr r14
    dec r13
    brne .Llive_next
    sbrs r12,7
    rjmp .Llive_group
    mov r24,r17
    clr r25
.Llive_return:
    .irp n,29,28,17,14,13,12
    pop r\n
    .endr
    ret
.size FullColorLiveMonsters,.-FullColorLiveMonsters

/* Monster* r25:r24, next free slot r22. Return next slot r24/status r25:
 * 0 success/skipped, 1 cache full, 2 background outside active RAM palette.
 * Preflight prevents a failed actor from changing either map or cache.
 * Fully-contained actors only: columns0..29, rows0..22 of the coarse view.
 */
.section .text.FullColorMonsterDraw,"ax",@progbits
.global FullColorMonsterDraw
.type FullColorMonsterDraw,@function
FullColorMonsterDraw:
    .irp n,12,13,14,16,17,28,29
    push r\n
    .endr
    movw r28,r24
    mov r17,r22
    ldd r18,Y+2
    subi r18,18
    cpi r18,3
    brlo 1f
    rjmp .Ldraw_skip
1:
    ldd r18,Y+5
    sbrs r18,0
    rjmp .Ldraw_skip
    lds r18,fc_camera_x
    lds r19,fc_camera_x+1
    .rept 3
    lsr r19
    ror r18
    .endr
    ld r20,Y
    sub r20,r18
    andi r20,63
    cpi r20,30
    brlo 1f
    rjmp .Ldraw_skip
1:
    lds r18,fc_camera_y
    lds r19,fc_camera_y+1
    .rept 3
    lsr r19
    ror r18
    .endr
    ldd r21,Y+1
    sub r21,r18
    cpi r21,23
    brlo 1f
    rjmp .Ldraw_skip
1:
    ldi r18,31
    mul r21,r18
    movw r12,r0
    clr r1
    add r12,r20
    adc r13,r1
    inc r13
    clr r16
    mov r14,r17
.Ldraw_preflight:
    rcall .Ldraw_cell
    ld r18,Z
    ldi r26,0xc8
    ldi r27,5
    add r26,r16
#ifndef FC_SINGLE_BACKGROUND_PATTERN
    adiw r26,4
    st X,r18
#endif
    cpi r18,64
    brlo .Ldraw_existing
#ifdef FC_SINGLE_BACKGROUND_PATTERN
    cpi r18,64+FC_SINGLE_BACKGROUND_PATTERN
#else
    mov r30,r18
    subi r30,64
    ldi r31,hi8(FC_BACKGROUND_ALIAS)
    lpm r19,Z
    cpi r19,255
#endif
#ifdef FC_SINGLE_BACKGROUND_PATTERN
    breq 1f
#else
    brne 1f
#endif
    rjmp .Ldraw_background_error
1:
    ldi r19,FC_PIECE_FIRST_SLOT
    cp r14,r19
    brlo 1f
    rjmp .Ldraw_capacity_error
1:
    mov r18,r14
    inc r14
.Ldraw_existing:
#ifndef FC_SINGLE_BACKGROUND_PATTERN
    subi r26,4
#endif
    st X,r18
    inc r16
    cpi r16,4
    brlo .Ldraw_preflight
    movw r24,r28
    call FullColorMonsterEncodedSource
    movw r28,r24
    clr r16
.Ldraw_piece:
#ifndef FC_SINGLE_BACKGROUND_PATTERN
    ldi r30,0xcc
    ldi r31,5
    add r30,r16
    ld r22,Z
    sbrs r22,6
    rjmp .Ldraw_background_ready
    subi r22,64
    lds r18,0x5de
    cp r18,r22
    breq .Ldraw_cached_background
    sts 0x5de,r22
    ldi r18,32
    mul r22,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-FC_BACKGROUND_TILES_BASE)
    sbci r23,hi8(-FC_BACKGROUND_TILES_BASE)
    ldi r24,(FC_BACKGROUND_TILES_BASE >> 16)
    ldi r20,63
    call FullColorTileLoad
.Ldraw_cached_background:
    ldi r30,0xc8
    ldi r31,5
    add r30,r16
    ld r20,Z
    ldi r18,63
    call FullColorCacheCopy
.Ldraw_background_ready:
#endif
    rcall .Ldraw_cell
    ldi r26,0xc8
    ldi r27,5
    add r26,r16
    ld r18,X
    st Z,r18
    movw r24,r28
    ldi r30,0xc8
    ldi r31,5
    add r30,r16
    ld r22,Z
#ifdef FC_SINGLE_BACKGROUND_PATTERN
    /* Prior actors own slots below the original next-slot value. Fresh
     * cells have exactly the precomposited floor checked in preflight. */
    cp r22,r17
    brlo .Ldraw_masked_piece
    call FullColorMonsterCopy
    rjmp .Ldraw_piece_done
.Ldraw_masked_piece:
#endif
    call FullColorMonsterBlend
.Ldraw_piece_done:
    adiw r28,40
    inc r16
    cpi r16,4
    brlo .Ldraw_piece
    mov r17,r14
.Ldraw_skip:
    clr r25
    rjmp .Ldraw_return
.Ldraw_capacity_error:
    ldi r25,1
    rjmp .Ldraw_return
.Ldraw_background_error:
    ldi r25,2
.Ldraw_return:
    mov r24,r17
    .irp n,29,28,17,16,14,13,12
    pop r\n
    .endr
    ret
.Ldraw_cell:
    movw r30,r12
    mov r18,r16
    andi r18,1
    add r30,r18
    adc r31,r1
    sbrc r16,1
    adiw r30,31
    ret
.size FullColorMonsterDraw,.-FullColorMonsterDraw
