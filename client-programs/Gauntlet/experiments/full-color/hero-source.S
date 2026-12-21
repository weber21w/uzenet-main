/* Shared elf/common-monster source conversion. FC_PRODUCTION_SPI places the
 * atlas above the game image.
 * Reads selected 16x16 frame, emits
 * an 8x8 piece with explicit opacity and active-palette indices. Full-hero
 * mode fetches once, then reuses that buffered frame for all four pieces.
 * C ABI r24=0 success,1 unsupported class/pose. HUD workspace only.
 */
#include "spi-layout.h"
#ifndef FC_HERO_PAIR_REMAP
#define FC_HERO_PAIR_REMAP 0x6c00
#endif
#if defined(FC_FULL_HERO) && !FC_PREBAKED_MONSTERS
.global FullColorMonsterSource
.type FullColorMonsterSource,@function
/* r25:r24 -> native eight-byte Monster. The caller visits pieces 0..3
 * through 0x5e1 in order. Piece zero fetches once; later pieces reuse it.
 * Drawn phase is flags bit2, not bit0 (which marks visible/drawn).
 * Kind18 ghost,19 grunt,20 demon; other/invisible records return 1 without
 * changing source buffers. Native direction wraps modulo eight. */
FullColorMonsterSource:
    movw r30,r24
    ldd r18,Z+2
    subi r18,18
    cpi r18,3
    brsh .Lhero_source_rejected
    ldd r20,Z+5
    sbrs r20,0
    rjmp .Lhero_source_rejected
    lds r21,0x5e1
    tst r21
    breq .Lmonster_need_frame
    rjmp .Lhero_frame_ready
.Lmonster_need_frame:
    ldd r19,Z+3
    andi r19,7
    ldi r24,4
    eor r19,r24
    ldi r24,24
    mul r18,r24
    mov r18,r0
    clr r1
    add r18,r19
    sbrc r20,2
    subi r18,-8
    ldi r19,128
    mul r18,r19
    movw r22,r0
    clr r1
    ldi r24,(FC_HERO_ATLAS_BASE >> 16)
    rjmp .Lsource_read
.size FullColorMonsterSource,.-FullColorMonsterSource
#endif
.global FullColorHeroSource
FullColorHeroSource:
#ifdef FC_FULL_HERO
    lds r18,0x5e1
#if FC_COMPACT_HERO
    cpse r18,r1
    rjmp .Lhero_frame_ready
#else
    tst r18
    breq .Lhero_need_frame
    jmp .Lhero_frame_ready
#endif
.Lhero_need_frame:
#endif
    lds r18,fc_actor_class
    cpi r18,3
    brne .Lhero_source_rejected
    lds r18,fc_actor_pose
    cpi r18,24
    brlo 2f
.Lhero_source_rejected:
    ldi r24,1
    ret
2:  ldi r19,4
    eor r18,r19
    /* Atlas base + (507 + pose) * 128. Seed the following bank before
     * SUBI/SBCI: its borrow restores the base bank for offsets below 64K.
     * This handles the pose frames crossing banks without restarting SPI. */
    ldi r19,128
    mul r18,r19
    movw r22,r0
    clr r1
    ldi r24,(FC_HERO_ATLAS_BASE >> 16)+1
    subi r22,lo8(-(507*128))
    sbci r23,hi8(-(507*128))
    sbci r24,0
.Lsource_read:
#ifdef FC_FULL_HERO
    ldi r20,0x20
#else
    ldi r20,1
#endif
    ldi r21,5
    ldi r18,128
    clr r19
    call SpiRamReadInto
#ifdef FC_FULL_HERO
.Lhero_frame_ready:
#endif
    push r28
    push r29
#ifdef FC_FULL_HERO
    ldi r28,0x20
#else
    ldi r28,1
#endif
    ldi r29,5
#ifdef FC_FULL_HERO
    lds r18,0x5e1
    sbrc r18,0
    ori r28,4
    sbrc r18,1
    ori r28,64
#endif
    ldi r26,lo8(FC_PIECE_SOURCE)
    ldi r27,5
    ldi r20,8
3:  st X+,r1
    clr r22
#ifdef FC_FULL_HERO
    ldi r31,hi8(FC_HERO_PAIR_REMAP)
#if FC_COMPACT_HERO
    ldi r21,4
.Lcompact_source_pair:
#else
    .rept 4
#endif
    ld r18,Y+
    mov r30,r18
    /* Carry is set for a zero source nibble. Append those flags and
     * invert once per row to obtain opacity. Saves a 256-byte flash page
     * and seven cycles per row over the second table lookup per pair.
     * Z retains the raw pair while r18 is reused for the nibble tests. */
    cpi r18,16
    rol r22
    andi r18,15
    cpi r18,1
    rol r22
    lpm r18,Z
    st X+,r18
#if FC_COMPACT_HERO
    dec r21
    brne .Lcompact_source_pair
#else
    .endr
#endif
    com r22
#else
    ldi r21,4
4:  ld r18,Y+
    mov r19,r18
    swap r19
    andi r19,15
    lsl r22
    tst r19
    breq 6f
    ori r22,1
6:  mov r30,r19
    ldi r31,hi8(FC_HERO_REMAP)
    lpm r19,Z
    swap r19
    andi r18,15
    lsl r22
    tst r18
    breq 7f
    ori r22,1
7:  mov r30,r18
    ldi r31,hi8(FC_HERO_REMAP)
    lpm r18,Z
    or r18,r19
    st X+,r18
    dec r21
    brne 4b
#endif
    movw r30,r26
    sbiw r30,5
    st Z,r22
    adiw r28,4
    dec r20
    brne 3b
    pop r29
    pop r28
    clr r24
    ret
