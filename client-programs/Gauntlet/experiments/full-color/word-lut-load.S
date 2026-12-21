/* Load all twelve static word-code pages while the picture is blocked.
 * After a modal screen, restore footprints and reset dynamic hash entries
 * before this full reload. Only borrowed bands have a live dynamic SPI
 * shadow; other dynamic DAC bytes survive ordinary updates in SRAM.
 * Page five belongs to HUD/foreground scratch and is not overwritten here.
 */
#include "word-layout.h"
.section .text.FullColorWordLutLoad,"ax",@progbits
.global FullColorWordLutLoad
.type FullColorWordLutLoad,@function
FullColorWordLutLoad:
#if FC_WORD_GAME
    ldi r18,13
    sts hero_background+16,r18
#endif
    push r16
    push r17
    ldi r16,1
    ldi r17,12
    ldi r22,lo8(FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET)
    ldi r23,hi8(FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET)
1:  ldi r24,((FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET)>>16)
    clr r20
    mov r21,r16
    clr r18
    ldi r19,1
    call SpiRamReadInto
    inc r23
    inc r16
    cpi r16,5
    brne 2f
    inc r16
2:  dec r17
    brne 1b
    pop r17
    pop r16
    ret
.size FullColorWordLutLoad,.-FullColorWordLutLoad

/* The shared NES simulator borrows eight 64-byte bands in these pages.
 * Its writes are committed before drawing. Repair only those bands from
 * the authoritative SPI LUT shadow, including newly allocated words.
 * This costs 512 bytes instead of reloading all 3072 each game update.
 */
.section .text.FullColorWordLutRepair,"ax",@progbits
.global FullColorWordLutRepair
.type FullColorWordLutRepair,@function
FullColorWordLutRepair:
    ldi r24,8
.Lrepair_count:
#if FC_WORD_GAME
    mov r18,r24
    subi r18,-5
    lds r19,hero_background+16
    cp r19,r18
    brsh .Lrepair_marked
    sts hero_background+16,r18
.Lrepair_marked:
#endif
    push r16
    push r17
    ldi r16,6
    mov r17,r24
    ldi r22,lo8(FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET+4*256+136)
    ldi r23,hi8(FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET+4*256+136)
1:  ldi r24,((FC_WORD_SCENE_BASE+FC_WORD_LUT_OFFSET+4*256+136)>>16)
    ldi r20,136
    mov r21,r16
    ldi r18,64
    clr r19
    call SpiRamReadInto
    inc r23
    inc r16
    dec r17
    brne 1b
    pop r17
    pop r16
    ret
.size FullColorWordLutRepair,.-FullColorWordLutRepair

/* Only pages referenced by this dictionary epoch need repair. Static
 * pages end before first_page; dynamic pages end at page when used!=0.
 * Unallocated DAC bytes are written before a future code can reference them.
 * ABI: context r25:r24. Game builds also raise the native-cache highwater
 * in hero_background[16]; standalone contexts need no extra byte. */
.section .text.FullColorWordLutRepairLive,"ax",@progbits
.global FullColorWordLutRepairLive
.type FullColorWordLutRepairLive,@function
FullColorWordLutRepairLive:
    movw r30,r24
    ldd r18,Z+11
    ldd r24,Z+4
    ldd r25,Z+5
    or r24,r25
    brne .Lrepair_live_page
    ldd r18,Z+10
    tst r18
    breq .Lrepair_live_none
    dec r18
.Lrepair_live_page:
    cpi r18,4
    brlo .Lrepair_live_none
    subi r18,3
    cpi r18,9
    brlo 1f
    ldi r18,8
1:  mov r24,r18
    jmp .Lrepair_count
.Lrepair_live_none:
    ret
.size FullColorWordLutRepairLive,.-FullColorWordLutRepairLive
