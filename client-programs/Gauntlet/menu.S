/* Modal UI only: no actor rules, scanline code, or permanent RAM. */
#include "frontend_data.h"
#if !GAUNTLET_TAS_COMPAT
#if !GAUNTLET_STREAM
#error Modal menu assembly requires the streamed descriptor grid
#endif
.section .text.FrontCursor,"ax",@progbits
.global FrontCursor
.type FrontCursor,@function
FrontCursor:
    ldi r18,220
    tst r24
    breq 1f
    subi r18,4
1:  ldi r30,lo8(.Lcursor_rows)
    ldi r31,hi8(.Lcursor_rows)
    ldi r19,1
    ldi r20,5
2:  lpm r26,Z+
    lpm r27,Z+
    st X,r19
    dec r20
    brne 2b
    lds r24,player_count
    dec r24
#if GAUNTLET_UZENET
    lds r25,gauntlet_online
    tst r25
    breq 3f
    ldi r24,4
3:
#endif
    lsl r24
    ldi r30,lo8(.Lcursor_rows)
    ldi r31,hi8(.Lcursor_rows)
    add r30,r24
    adc r31,r1
    lpm r26,Z+
    lpm r27,Z
    st X,r18
    ret
.Lcursor_rows:
    .word s240_workspace+6*256+72
    .word s240_workspace+7*256+10
    .word s240_workspace+7*256+41
    .word s240_workspace+7*256+72
    .word s240_last_map+10
.size FrontCursor,.-FrontCursor

.section .text.FrontTalk,"ax",@progbits
.global FrontTalk
.type FrontTalk,@function
FrontTalk:
    lds r24,game_music_frames
    lds r25,game_music_frames+1
    cpi r24,lo8(376)
    ldi r18,hi8(376)
    cpc r25,r18
    brne 1f
    clr r24
    clr r25
    sts game_music_frames,r24
    sts game_music_frames+1,r25
1:  cpi r24,65
    cpc r25,r1
    brlo 8f
    ret
8:
    mov r18,r24
    andi r18,3
    breq 9f
    ret
9:
    push r16
    mov r16,r24
    lsr r16
    lsr r16
    ldi r26,lo8(s240_workspace+256+7)
    ldi r27,hi8(s240_workspace+256+7)
    movw r20,r26
    ldi r18,16
    ldi r24,192
2:  st X+,r24
    dec r18
    brne 2b
    tst r16
    breq .Ltalk_mouth
    ldi r22,lo8(FRONT_MAP+100)
    ldi r23,hi8(FRONT_MAP+100)
    mov r18,r16
    clr r19
    clr r24
    call SpiRamReadInto
    cpi r16,4
    breq .Ltalk_mouth
    cpi r16,9
    breq .Ltalk_mouth
    ldi r24,0x25
    call GameSound
.Ltalk_mouth:
    cpi r16,16
    brne 3f
    clr r16
3:  cpi r16,3
    brlo 4f
    subi r16,3
    rjmp 3b
4:  ldi r22,lo8(FRONT_MOUTHS)
    ldi r23,hi8(FRONT_MOUTHS)
    add r23,r16
    ldi r20,lo8(s240_cache+64)
    ldi r21,hi8(s240_cache+64)
    ldi r16,8
5:  ldi r24,1
    ldi r18,32
    clr r19
    call SpiRamReadInto
    subi r22,lo8(-32)
    sbci r23,hi8(-32)
    inc r21
    dec r16
    brne 5b
    ldi r26,lo8(s240_workspace+4*256+44)
    ldi r27,hi8(s240_workspace+4*256+44)
    ldi r24,160
    ldi r19,2
6:  ldi r18,4
7:  st X+,r24
    subi r24,-4
    dec r18
    brne 7b
    adiw r26,27
    dec r19
    brne 6b
    pop r16
.Ltalk_done:
    ret
.size FrontTalk,.-FrontTalk

#if !GAUNTLET_PASSWORDS
.section .text.PauseMenu,"ax",@progbits
.global PauseMenu
.type PauseMenu,@function
PauseMenu:
    mov r18,r24
    andi r18,192
    breq .Lpause_action
    ldi r18,128
    sbrc r24,7
    ori r18,1
    sts hud_valid,r18
#if GAUNTLET_FULL_COLOR
    ldi r30,lo8(0x100+20*31)
    ldi r31,hi8(0x100+20*31)
    ldi r19,8
#else
    ldi r30,lo8(s240_workspace+6*256+62)
    ldi r31,hi8(s240_workspace+6*256+62)
    ldi r19,128
#endif
    std Z+6,r19
    std Z+11,r19
    std Z+18,r19
    std Z+23,r19
    sbrc r18,0
    adiw r30,12
#if GAUNTLET_FULL_COLOR
    ldi r19,38
#else
    ldi r19,248
#endif
    std Z+6,r19
#if GAUNTLET_FULL_COLOR
    inc r19
#else
    subi r19,-4
#endif
    std Z+11,r19
.Lpause_action:
    ldi r18,1
    sbrc r24,0
    rjmp .Lpause_result
    andi r24,8
    andi r25,1
    or r24,r25
    breq .Lpause_return
    lds r18,hud_valid
    andi r18,1
    inc r18
.Lpause_result:
    mov r24,r18
.Lpause_return:
    ret
.size PauseMenu,.-PauseMenu
#endif
#endif
