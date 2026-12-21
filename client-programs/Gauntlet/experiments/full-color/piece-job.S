/* Opacity-aware frame command. SPI 243000: eight source rows (opacity plus
 * four raw pairs). Project live world coordinates into HUD scratch after
 * aligned jobs. Allocate compact slots only for touched quadrants.
 * Pose/art selection and full actor-list generation pending.
 */
#include "spi-layout.h"
#ifndef FC_PIECE_SOURCE
#define FC_PIECE_SOURCE 0x503
#define FC_PIECE_SLOTS 0x52b
#endif
#ifdef FC_FULL_HERO
#define FC_MAP_LO r26
#define FC_MAP_HI r27
#else
#define FC_MAP_LO r12
#define FC_MAP_HI r13
#endif
.macro fc_piece_cell bit,delta
    sbrs r16,\bit
    rjmp 8f
#ifdef FC_FULL_HERO
    movw r30,r12
    .if \delta
    adiw r30,\delta
    .endif
    ld r18,Z
    cpi r18,FC_PIECE_FIRST_SLOT
    brlo 6f
    cpi r18,64
    brsh 6f
    sts FC_PIECE_SLOTS+\bit,r18
    rjmp 8f
6:  /* Backgrounds are already prepared, and Z still points at this cell. */
#else
    mov r20,r17
    cpi r17,FC_PIECE_FIRST_SLOT
    breq 7f
    ldi r18,FC_PIECE_FIRST_SLOT
    call FullColorCacheCopy
    rjmp 9f
7:  ldi r24,(FC_BACKGROUND_TILES_BASE >> 16)
    ldi r22,lo8(FC_BACKGROUND_TILES_BASE)
    ldi r23,hi8(FC_BACKGROUND_TILES_BASE)
    call FullColorTileLoad
9:
#endif
    sts FC_PIECE_SLOTS+\bit,r17
#ifndef FC_FULL_HERO
    movw r30,r12
    .if \delta
    adiw r30,\delta
    .endif
#endif
    st Z,r17
    inc r17
8:
.endm
.global FullColorPieceJob
FullColorPieceJob:
#ifndef FC_FULL_HERO
    push r12
    push r13
#endif
    push r16
    push r17
#ifdef FC_LIVE_HERO
    call FullColorHeroSource
    tst r24
    breq .Lpiece_source_ready
    rjmp .Lpiece_rejected
.Lpiece_source_ready:
#else
    ldi r24,(FC_UNALIGNED_COMMAND_BASE >> 16)
    ldi r22,lo8(FC_UNALIGNED_COMMAND_BASE)
    ldi r23,hi8(FC_UNALIGNED_COMMAND_BASE)
    ldi r20,3
    ldi r21,5
    ldi r18,40
    clr r19
    call SpiRamReadInto
#endif
    call FullColorPieceProject
    tst r24
    breq .Lpiece_projected
    rjmp .Lpiece_rejected
.Lpiece_projected:
    lds r22,0x501
    mov r24,r22
    andi r24,7
    lsr r22
    lsr r22
    lsr r22
    lds r20,0x502
    mov r23,r20
    andi r23,7
    lsr r20
    lsr r20
    lsr r20
    ldi r18,31
    mul r20,r18
    movw FC_MAP_LO,r0
    clr r1
    add FC_MAP_LO,r22
    adc FC_MAP_HI,r1
    inc FC_MAP_HI
    ldi r19,255
    tst r24
    breq 2f
1:  lsl r19
    dec r24
    brne 1b
2:  mov r20,r19
    com r20
    clr r16
    /* Scan the destination row directly: [fineY,fineY+8). This avoids
     * adding fineY to an independent source-row counter on every row. */
    mov r17,r23
    subi r23,-8
    ldi r30,lo8(FC_PIECE_SOURCE)
    ldi r31,hi8(FC_PIECE_SOURCE)
3:  ld r18,Z+
    adiw r30,4
    ldi r22,1
    cpi r17,8
    brlo 4f
    ldi r22,4
4:  mov r21,r18
    and r21,r19
    breq 5f
    or r16,r22
5:  lsl r22
    and r18,r20
    breq 6f
    or r16,r22
6:  inc r17
    cp r17,r23
    brne 3b
#ifdef FC_FULL_HERO
    lds r17,0x5e2
    /* Visit TL, TR, BL, BR, initializing omitted quadrants in the same
     * pass. Preserve r16 for the blend admission test. X holds the map base
     * through opacity scanning, then becomes the quadrant-slot pointer.
     * After each pair, Z advances to the next row; the final advance is
     * harmless because Z is caller-scratch and is no longer needed here.
     */
    movw r30,FC_MAP_LO
    ldi r26,lo8(FC_PIECE_SLOTS)
    ldi r27,hi8(FC_PIECE_SLOTS)
    mov r20,r16
    ldi r21,4
.Lpiece_quadrant:
    ldi r18,255
    sbrs r20,0
    rjmp .Lpiece_quadrant_store
    ld r18,Z
    cpi r18,FC_PIECE_FIRST_SLOT
    brlo .Lpiece_quadrant_new
    cpi r18,64
    brlo .Lpiece_quadrant_store
.Lpiece_quadrant_new:
    mov r18,r17
    st Z,r17
    inc r17
.Lpiece_quadrant_store:
    st X+,r18
    adiw r30,1
    lsr r20
    dec r21
    sbrs r21,0
    adiw r30,29
    tst r21
    brne .Lpiece_quadrant
#else
    ldi r18,255
    .irp q,0,1,2,3
    sts FC_PIECE_SLOTS+\q,r18
    .endr
    ldi r17,FC_PIECE_FIRST_SLOT
    fc_piece_cell 0,0
    fc_piece_cell 1,1
    fc_piece_cell 2,31
    fc_piece_cell 3,32
#endif
    tst r16
    breq .Lpiece_no_blend
    ldi r24,lo8(FC_PIECE_SOURCE)
    ldi r25,hi8(FC_PIECE_SOURCE)
    ldi r22,lo8(FC_PIECE_SLOTS)
    ldi r23,hi8(FC_PIECE_SLOTS)
    lds r20,0x501
    andi r20,7
    lds r18,0x502
    andi r18,7
    call FullColorPieceBlend
.Lpiece_no_blend:
#ifdef FC_FULL_HERO
    sts 0x5e2,r17
#endif
    mov r24,r17
    subi r24,FC_PIECE_FIRST_SLOT
    rjmp .Lpiece_return
.Lpiece_rejected:
    clr r24
.Lpiece_return:
    pop r17
    pop r16
#ifndef FC_FULL_HERO
    pop r13
    pop r12
#endif
    ret
