/* Draw the real 128-slot native actor plane. Mirror scan excludes empty,
 * static-object and nonordinary slots without one SPI command per empty
 * record. flags bit0 controls visibility; bit2 is the saved drawn phase.
 * C ABI: context r25:r24, result 0 success / compositor capacity status.
 */
#include "word-scratch.h"
#include "word-layout.h"
.section .progmem.data.fc_word_monster_frames,"a",@progbits
.Lword_monster_frames:
    .word 0,24,48,72,96,176,120,144,200
.section .text.FullColorWordMonsters,"ax",@progbits
.global FullColorWordMonsters
.type FullColorWordMonsters,@function
FullColorWordMonsters:
    .irp n,4,5,8,9,10,12,13,14,16,17,28,29
    push r\n
    .endr
    movw r12,r24
    movw r30,r24
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    .rept 3
    lsr r23
    ror r22
    lsr r25
    ror r24
    .endr
    mov r4,r22
    mov r5,r24
    clr r24
    ldi r22,lo8(15808)
    ldi r23,hi8(15808)
    ldi r20,lo8(FC_WORD_SOURCE)
    ldi r21,hi8(FC_WORD_SOURCE)
    ldi r18,128
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(FC_WORD_SOURCE)
    ldi r27,hi8(FC_WORD_SOURCE)
    ldi r28,lo8(FC_WORD_ACTOR_BITS)
    ldi r29,hi8(FC_WORD_ACTOR_BITS)
    clr r20
    ldi r24,16
1:  ldi r25,8
2:  ld r18,X+
    subi r18,18
    cpi r18,9
    ror r22
    dec r25
    brne 2b
    st Y+,r22
    or r20,r22
    dec r24
    brne 1b
    tst r20
    brne 3f
    rjmp .Lword_monster_complete
3:
    /* The floor family mask/id survive all ordinary and alpha actors in
     * their reserved scratch bytes. Load once for the complete slot scan. */
    ldi r24,3
    ldi r22,lo8(FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET)
    ldi r23,hi8(FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET)
    ldi r20,lo8(FC_WORD_ACTOR_INFO)
    ldi r21,hi8(FC_WORD_ACTOR_INFO)
    ldi r18,6
    clr r19
    call SpiRamReadInto
    ldi r28,lo8(FC_WORD_ACTOR_BITS)
    ldi r29,hi8(FC_WORD_ACTOR_BITS)
    clr r8
.Lword_monster_group:
    ld r10,Y+
    tst r10
    brne .Lword_monster_nonempty
    ldi r24,8
    add r8,r24
    sbrs r8,7
    rjmp .Lword_monster_group
    rjmp .Lword_monster_complete
.Lword_monster_nonempty:
#if FC_WORD_GAME && FC_WORD_PICTURE_REUSE
    lds r24,hero_background+25
    tst r24
    breq 8f
    ldi r26,lo8(FC_WORD_ACTOR_COMMANDS)
    ldi r27,hi8(FC_WORD_ACTOR_COMMANDS)
    ldi r24,32
9:  st X+,r1
    dec r24
    brne 9b
8:
#endif
    ldi r24,8
    mov r9,r24
.Lword_monster_slot:
    sbrs r10,0
    rjmp .Lword_monster_next
    ldi r18,8
    mov r24,r8
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-96064)
    sbci r23,hi8(-96064)
    ldi r24,1
    ldi r20,lo8(FC_WORD_ACTOR_RECORD)
    ldi r21,hi8(FC_WORD_ACTOR_RECORD)
    ldi r18,8
    clr r19
    call SpiRamReadInto
    lds r24,FC_WORD_ACTOR_RECORD+5
    sbrs r24,0
    rjmp .Lword_monster_next
    lds r24,FC_WORD_ACTOR_RECORD
    sub r24,r4
    andi r24,63
    /*240+fineX<=247 pixels; tile31 is outside every visible field. */
    cpi r24,31
    brlo 3f
    cpi r24,63
    breq 3f
    rjmp .Lword_monster_next
3:  lds r24,FC_WORD_ACTOR_RECORD+1
    cpi r24,60
    brlo 4f
    rjmp .Lword_monster_next
4:  mov r25,r24
    inc r25
    cp r25,r5
    brsh 5f
    rjmp .Lword_monster_next
5:  mov r25,r5
    /*184+fineY<=191 pixels; tile24 is only background backing. */
    subi r25,-24
    cp r24,r25
    brlo 6f
    rjmp .Lword_monster_next
6:  lds r18,FC_WORD_ACTOR_RECORD+3
    /* Native S,SE,E,NE,N,NW,W,SW -> atlas N,NE,E,SE,S,SW,W,NW. */
    neg r18
    subi r18,-4
    andi r18,7
    lds r24,FC_WORD_ACTOR_RECORD+5
    sbrc r24,2
    subi r18,-8
    mov r14,r18
#if FC_WORD_GAME && FC_WORD_PICTURE_REUSE
    lds r24,hero_background+25
    tst r24
    breq 8f
    mov r30,r8
    andi r30,7
    lsl r30
    lsl r30
    subi r30,lo8(-FC_WORD_ACTOR_COMMANDS)
    ldi r31,hi8(FC_WORD_ACTOR_COMMANDS)
    lds r24,FC_WORD_ACTOR_RECORD
    st Z+,r24
    lds r24,FC_WORD_ACTOR_RECORD+1
    ori r24,128 /* Explicit visibility distinguishes kind0 from no command. */
    st Z+,r24
    lds r24,FC_WORD_ACTOR_RECORD+2
    st Z+,r24
    st Z,r14
8:
#endif
    movw r16,r12
    lds r24,FC_WORD_ACTOR_RECORD
    lds r22,FC_WORD_ACTOR_RECORD+1
    lds r20,FC_WORD_ACTOR_RECORD+2
    call FullColorWordActorFloorKnown
    tst r24
    breq .Lword_monster_next
    /* Unresident, clipped, non-floor and overlapping actors preserve
     * background/earlier pixels through the exact alpha compositor. */
    lds r30,FC_WORD_ACTOR_RECORD+2
    subi r30,18
    lsl r30
    ldi r31,0
    subi r30,lo8(-(.Lword_monster_frames))
    sbci r31,hi8(-(.Lword_monster_frames))
    lpm r20,Z+
    lpm r21,Z
    add r20,r14
    adc r21,r1
    lds r24,FC_WORD_ACTOR_RECORD
    clr r25
    lds r22,FC_WORD_ACTOR_RECORD+1
    clr r23
    .rept 3
    lsl r24
    rol r25
    lsl r22
    rol r23
    .endr
    movw r18,r12
    call FullColorWordOverlay
    tst r24
    brne .Lword_monster_return
.Lword_monster_next:
    inc r8
    lsr r10
    dec r9
    breq 7f
    rjmp .Lword_monster_slot
7:
#if FC_WORD_GAME && FC_WORD_PICTURE_REUSE
    lds r24,hero_background+25
    tst r24
    breq 8f
    mov r24,r8
    call FullColorWordStoreActorGroup
8:
#endif
    sbrs r8,7
    rjmp .Lword_monster_group
.Lword_monster_complete:
    clr r24
.Lword_monster_return:
    .irp n,29,28,17,16,14,13,12,10,9,8,5,4
    pop r\n
    .endr
    ret
.size FullColorWordMonsters,.-FullColorWordMonsters
