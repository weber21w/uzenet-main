#include "ending_data.h"
#include "asset-catalog.h"
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.SceneLoad,"ax",@progbits
.global SceneLoad
.type SceneLoad,@function
SceneLoad:
    push r16
    mov r16,r24
    sts hud_valid,r1
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    ldi r24,1
    rjmp .Lscene_return
1:  ldi r24,ASSET_ENDING
    call BootFsOpen
    tst r24
    breq 1f
    ldi r24,11
    rjmp .Lscene_return
1:  cpi r16,255
    breq .Lscene_graphics
    ldi r24,4
    mul r16,r24
    movw r22,r0
    clr r1
    subi r22,lo8(-HINT_DIRECTORY)
    sbci r23,hi8(-HINT_DIRECTORY)
    rcall .Lscene_seek16
    tst r24
    brne .Lscene_error
    ldi r24,lo8(s240_workspace+41)
    ldi r25,hi8(s240_workspace+41)
    ldi r22,4
    clr r23
    call ReadExact
    tst r24
    breq .Lscene_error
    ldi r30,lo8(s240_workspace+41)
    ldi r31,hi8(s240_workspace+41)
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    call pf_lseek
    tst r24
    brne .Lscene_error
.Lscene_graphics:
    ldi r22,lo8(ENDING_SCREEN_SIZE)
    ldi r23,hi8(ENDING_SCREEN_SIZE)
    cpi r16,255
    breq 1f
    ldi r22,lo8(HINT_SCREEN_SIZE)
    ldi r23,hi8(HINT_SCREEN_SIZE)
1:  ldi r24,16
    clr r25
    clr r20
    call CompressedAsset
    tst r24
    brne .Lscene_error
    cpi r16,255
    brne .Lscene_tiles
    ldi r22,lo8(ENDING_MUSIC_OFFSET)
    ldi r23,hi8(ENDING_MUSIC_OFFSET)
    rcall .Lscene_seek16
    tst r24
    brne .Lscene_error
    ldi r24,lo8(108225)
    ldi r25,hi8(108225)
    ldi r22,lo8(ENDING_MUSIC_SIZE)
    ldi r23,hi8(ENDING_MUSIC_SIZE)
    ldi r20,1
    call CompressedAsset
    tst r24
    brne .Lscene_error
.Lscene_tiles:
    call GuiScene
    clr r24
    rjmp .Lscene_return
.Lscene_error:
    ldi r24,12
.Lscene_return:
    pop r16
    ret
.Lscene_seek16:
    clr r24
    clr r25
    jmp pf_lseek
.size SceneLoad,.-SceneLoad
.section .text.HintScreen,"ax",@progbits
.global HintScreen
.type HintScreen,@function
HintScreen:
    push r14
    push r15
    push r16
    push r17
    ldi r24,lo8(97088+0xc5)
    ldi r25,hi8(97088+0xc5)
    call SpiReadByte1
    mov r16,r24
    clr r17
    sbrs r16,5
    rjmp 2f
    ldi r17,1
    lds r24,player_count
    cpi r24,1
    breq 1f
    ldi r17,3
1:  lds r24,dead_players
    com r24
    and r17,r24
2:  call SceneBegin
    mov r24,r17
    lds r18,player_count
    cpi r18,1
    breq 1f
    subi r24,-2
1:  call SceneLoad
    sts s240_error,r24
    tst r24
    breq 1f
    call GameError
    rjmp .Lhint_return
1:  andi r16,7
    mov r24,r16
    clr r25
    subi r24,lo8(-HINT_SYMBOLS)
    sbci r25,hi8(-HINT_SYMBOLS)
    call SpiReadByte0
    mov r14,r24
    clr r15
.Lhint_hero:
    mov r24,r15
    cpi r24,2
    brsh .Lhint_show
    lds r24,player_count
    cp r15,r24
    brsh .Lhint_show
    mov r24,r15
    call GameBit
    and r24,r17
    breq .Lhint_next
    ldi r30,lo8(password_key)
    ldi r31,hi8(password_key)
    add r30,r15
    adc r31,r1
    ld r24,Z
    eor r24,r14
    andi r24,31
    ldi r18,16
    mul r24,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-HINT_FONT)
    sbci r25,hi8(-HINT_FONT)
    ldi r22,lo8(s240_hud_map)
    ldi r23,hi8(s240_hud_map)
    ldi r20,16
    call SpiReadSmall0
    ldi r24,40
    mul r15,r24
    movw r24,r0
    clr r1
    add r24,r16
    adc r25,r1
    add r24,r16
    adc r25,r1
    subi r24,lo8(-(3189+120*62+2))
    sbci r25,hi8(-(3189+120*62+2))
    ldi r22,lo8(s240_hud_map)
    ldi r23,hi8(s240_hud_map)
    call GuiWriteTile
.Lhint_next:
    inc r15
    rjmp .Lhint_hero
.Lhint_show:
    call SceneShow
.Lhint_return:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size HintScreen,.-HintScreen
#endif
