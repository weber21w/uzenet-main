#include "dragon_presentation.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.DragonDefeatTick,"ax",@progbits
.global DragonDefeatTick
.type DragonDefeatTick,@function
DragonDefeatTick:
    lds r24,dragon_scene
    tst r24
    brne .Ldeath_active
    lds r24,gauntlet_level
    cpi r24,99
    brne .Ldeath_return
    lds r24,interaction_work
    tst r24
    brne .Ldeath_return
    ldi r24,0x80
    call DragonRead
    andi r24,192
    cpi r24,128
    brne .Ldeath_return
    ldi r24,0x81
    call DragonRead
    sbrs r24,7
    ret
    ldi r24,0x82
    call DragonRead
    sbrs r24,7
    ret
    ldi r24,0x80
    ldi r22,192
    call DragonWrite
    ldi r24,0x8a
    clr r22
    call DragonWrite
    ldi r24,1
    sts dragon_scene,r24
    rjmp .Ldeath_music
.Ldeath_active:
    cpi r24,DRAGON_EXPLOSION_FIELDS+1
    brsh .Ldeath_cleanup
    mov r18,r24
    inc r24
    sts dragon_scene,r24
    cpi r18,DRAGON_EXPLOSION_FIELDS
    brsh .Ldeath_return
    mov r24,r18
    lsr r24
    lsr r24
    lsr r24
    clr r25
    subi r24,lo8(-(117746+441))
    sbci r25,hi8(-(117746+441))
    call SpiReadByte1
    andi r18,7
1:  lsr r24
    dec r18
    brpl 1b
    brcc .Ldeath_return
    rjmp .Ldeath_sound
.Ldeath_return:
    ret
.Ldeath_cleanup:
    push r16
    /* Sprite composition borrowed the cache during the frozen cutscene. */
    ldi r24,1
    call NesCache
    ldi r24,0x8a
    call DragonRead
    mov r16,r24
.Ldeath_slot:
    cpi r16,128
    brsh .Ldeath_store
    mov r24,r16
    ldi r25,4
    call NesReadSlow
    inc r16
    cpi r24,60
    breq .Ldeath_erase
    cpi r24,72
    brne .Ldeath_slot
    mov r24,r16
    dec r24
    call ObjectX
    lsr r24
    lsr r24
    subi r24,2
    push r24
    mov r24,r16
    dec r24
    ldi r25,5
    call NesReadSlow
    lsr r24
    lsr r24
    mov r22,r24
    pop r24
    clr r20
    call LevelObject
.Ldeath_erase:
    mov r24,r16
    dec r24
    call EraseObject
.Ldeath_store:
    ldi r24,0x8a
    mov r22,r16
    call DragonWrite
    clr r24
    call NesCache
    cpi r16,128
    pop r16
    brne .Ldeath_return
    sts dragon_scene,r1
.Ldeath_music:
    call GameAudioStart
.Ldeath_sound:
    ldi r24,0x15
    jmp GameSound
.size DragonDefeatTick,.-DragonDefeatTick
#endif
