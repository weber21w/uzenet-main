/* GPL-3.0-or-later. Hand-written frame/input/HUD presentation, AVR ABI.
 * Input queue: ISR owns head, foreground owns tail. No interrupt masks.
 * HUD/snapshot storage remains foreground-owned; no SPI in CaptureInput. */
#include <avr/io.h>
#include "hud_layout.h"
#include "loader_runtime.inc"
#include "loader_macros.inc"
.section .progmem.PresentationTables,"a",@progbits
.balign 2
#include "presentation_tables.inc"
UiDigits: .word 0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf
.balign 2

.section .text.DialoguePhase,"ax",@progbits
.global DialoguePhase
.type DialoguePhase,@function
DialoguePhase:
    lds r18,game_menu
    cpi r18,3
    breq 1f
    clr r24
    ret
1:  lds r24,game_prefight
    lds r25,game_prefight+1
    sbiw r24,1
    ldi r22,lo8(300)
    ldi r23,hi8(300)
    call __udivmodhi4
    lds r18,dialogue_pages
    clr r24
    cp r22,r18
    brsh 1f
    mov r24,r22
    inc r24
1:  ret
.size DialoguePhase,.-DialoguePhase
.section .text.DesiredMusic,"ax",@progbits
.global DesiredMusic
.type DesiredMusic,@function
DesiredMusic:
    lds r18,game_menu
    cpi r18,2
    brne 1f
    lds r24,loaded_music
    cpi r24,21
    breq 2f
    ldi r24,255
2:  ret
1:  cpi r18,3
    brne 1f
    call DialoguePhase
    tst r24
    ldi r24,(L_FIGHTER_COUNT+1)
    breq 2f
    ldi r24,22
2:  ret
1:  tst r18
    ldi r24,L_FIGHTER_COUNT
    brne 2f
    ldi r24,1
    jmp FighterIdentity
2:  ret
.size DesiredMusic,.-DesiredMusic
.section .text.SelectMusic,"ax",@progbits
.global SelectMusic
.type SelectMusic,@function
SelectMusic:
    call DesiredMusic
    sts loaded_music,r24
    jmp AudioSelectTrack
.size SelectMusic,.-SelectMusic
.section .text.FrameWindow,"ax",@progbits
.global FrameWindow
.type FrameWindow,@function
FrameWindow:
    lds r18,game_menu
    cpi r18,1
    breq 1f
    ldi r26,lo8(walk_scanrows)
    ldi r27,hi8(walk_scanrows)
    ldi r24,L_FIRST_RENDER_LINE
    ldi r22,L_SFA2_VISIBLE_HEIGHT
    rjmp 2f
1:  ldi r26,lo8(walk_scanrows+L_SFA2_SELECT_CROP*3)
    ldi r27,hi8(walk_scanrows+L_SFA2_SELECT_CROP*3)
    ldi r24,(L_FIRST_RENDER_LINE+L_SFA2_SELECT_CROP)
    ldi r22,L_SFA2_SELECT_HEIGHT
2:  sts walk_scanstart+1,r27
    sts walk_scanstart,r26
    jmp SetRenderingParameters
.size FrameWindow,.-FrameWindow

.section .text.UpdatePalette,"ax",@progbits
.global UpdatePalette
.type UpdatePalette,@function
UpdatePalette:
    lds r26,walk_front
    lds r27,walk_front+1
    sbiw r26,61
    subi r26,lo8(-(history_bg))
    sbci r27,hi8(-(history_bg))
    ld r18,X
    cpi r18,253
    breq .Lpalette_ko
    ldi r24,L_SUPER_BG_COLOR
    cpi r18,1
    breq .Lpalette_store
    cpi r18,254
    breq .Lpalette_store
    clr r24
    rjmp .Lpalette_store
.Lpalette_ko:
    call GetVsyncCounter
    sbrs r24,2
    rjmp .Lpalette_white
    call GetVsyncCounter
    sbrs r24,3
    rjmp .Lpalette_dark
    ldi r24,7
    rjmp .Lpalette_store
.Lpalette_dark:
    ldi r24,245
    rjmp .Lpalette_store
.Lpalette_white:
    ldi r24,255
.Lpalette_store:
    sts walk_palette+15,r24
    ret
.size UpdatePalette,.-UpdatePalette

.section .text.CaptureInput,"ax",@progbits
.global CaptureInput
.type CaptureInput,@function
CaptureInput:
    lds r18,capture_input_enabled
    tst r18
    brne 1f
    ret
1:  call UpdatePalette
    call HapticTick
#if SFA2_NET
    lds r18,network
    tst r18
    breq 1f
    ret
#endif
1:  push r16
    push r17
    /* AVR C evaluates the second pad first. Both hardware words are latched. */
    ldi r24,1
    call ReadJoypad
    call GameController
    movw r16,r24
    clr r24
    call ReadJoypad
    call GameController
    lds r18,input_queue+16
    lds r19,input_queue+17
    mov r20,r18
    sub r20,r19
    cpi r20,8
    brne .Linput_append
    lds r21,input_queue+18
    cpi r21,255
    breq .Linput_done
    inc r21
    sts input_queue+18,r21
    rjmp .Linput_done
.Linput_append:
    mov r26,r18
    andi r26,7
    lsl r26
    clr r27
    subi r26,lo8(-(input_queue))
    sbci r27,hi8(-(input_queue))
    st X+,r24
    st X,r25
    adiw r26,19
    st X+,r16
    st X,r17
    /* Publish only after both complete16-bit controller words. */
    inc r18
    sts input_queue+16,r18
    inc r20
    lds r21,input_queue+19
    cp r21,r20
    brsh .Linput_done
    sts input_queue+19,r20
.Linput_done:
    pop r17
    pop r16
    ret
.size CaptureInput,.-CaptureInput

.section .text.RowCamera,"ax",@progbits
.global RowCamera
.type RowCamera,@function
RowCamera:
    lds r18,super_bg
    cpi r18,253
    brne 1f
    ldi r24,120
    ret
1:  cpi r18,2
    brlo 1f
    ret
1:  cpi r22,L_WALK_SCROLL_PREFIX
    brlo 1f
    mov r30,r22
    clr r31
    subi r30,lo8(-(UiScrollRates-L_WALK_SCROLL_PREFIX))
    sbci r31,hi8(-(UiScrollRates-L_WALK_SCROLL_PREFIX))
    lpm r22,Z
    rjmp 2f
1:  ldi r22,L_WALK_SCROLL_CONSTANT
2:  clt
    subi r24,120
    brcc 1f
    set
    neg r24
1:  mul r24,r22
    mov r18,r1
    ldi r19,128
    add r0,r19
    clr r20
    adc r18,r20
    clr r1
    lsl r18
    ldi r24,120
    brts 1f
    add r24,r18
    ret
1:  sub r24,r18
    ret
.size RowCamera,.-RowCamera

.section .text.BackgroundAddress,"ax",@progbits
.global BackgroundAddress
.type BackgroundAddress,@function
BackgroundAddress:
    cpi r24,254
    brne 1f
    LI32 r22,r23,r24,r25,L_VS_BG_SLOT
    ret
1:  cpi r24,253
    brne 1f
    LI32 r22,r23,r24,r25,L_KO_BG_SLOT
    ret
1:  cpi r24,248
    brlo .Lbackground_general
    subi r24,248
    rcall UiImageOffset
    ADDI32 r22,r23,r24,r25,L_Z_BG_OFFSET
    ret
.Lbackground_general:
    cpi r24,128
    brlo 1f
    cpi r24,160
    brsh 1f
    subi r24,128
    rcall UiImageOffset
    lds r18,game+27
    tst r18
    brne 2f
    ADDI32 r22,r23,r24,r25,L_MENU_IDLE_SLOT
    ret
2:  ADDI32 r22,r23,r24,r25,L_SELECT_BG_OFFSET
    ret
1:  cpi r24,2
    brsh .Lbackground_menu
    tst r24
    breq 1f
    LI32 r22,r23,r24,r25,L_SUPER_BG_OFFSET
    ret
1:  LI32 r22,r23,r24,r25,L_WALK_BG_OFFSET
    ret
.Lbackground_menu:
    subi r24,2
    rcall UiImageOffset
    ADDI32 r22,r23,r24,r25,L_SELECT_BG_OFFSET
    ret
.size BackgroundAddress,.-BackgroundAddress
.section .text.UiImageOffset,"ax",@progbits
.type UiImageOffset,@function
UiImageOffset:
    ldi r18,100
    mul r24,r18
    clr r22
    mov r23,r0
    mov r24,r1
    clr r25
    clr r1
    ret
.size UiImageOffset,.-UiImageOffset

.section .text.SetEffect,"ax",@progbits
.global SetEffect
.type SetEffect,@function
/* e=r24:25, active=r22, x=r20:21, face=r18, height=r16. Leaf. */
SetEffect:
    movw r30,r24
    std Z+2,r1
    lds r26,camera
    sub r20,r26
    sbc r21,r1
    andi r20,254
    tst r22
    breq .Leffect_done
    lds r24,game_menu
    tst r24
    brne .Leffect_done
    ldi r24,160
    clr r25
    cp r20,r24
    cpc r21,r25
    brge .Leffect_done
    ldi r24,lo8(-(L_PROJECTILE_WIDTH-1))
    ldi r25,255
    cp r20,r24
    cpc r21,r25
    brlt .Leffect_done
    clr r22
    sbrs r21,7
    rjmp 1f
    mov r22,r20
    neg r22
    add r20,r22
    adc r21,r1
1:  std Z+3,r22
    ldi r24,L_PROJECTILE_WIDTH
    sub r24,r22
    movw r26,r20
    add r26,r24
    adc r27,r1
    ldi r25,161
    cp r26,r25
    cpc r27,r1
    brlo 1f
    ldi r24,160
    sub r24,r20
1:  std Z+2,r24
    lds r24,camera
    add r20,r24
    adc r21,r1
    std Z+0,r20
    std Z+1,r21
    std Z+4,r18
    ldi r24,(L_WALK_FEET-8)
    sub r24,r16
    std Z+5,r24
.Leffect_done:
    ret
.size SetEffect,.-SetEffect

.section .text.MenuFrame,"ax",@progbits
.global MenuFrame
.type MenuFrame,@function
MenuFrame:
    lds r30,game_player
    clr r31
    subi r30,lo8(-(UiIdleCounts))
    sbci r31,hi8(-(UiIdleCounts))
    lpm r22,Z
    clr r23
    lds r24,game+20
    lds r25,game+21
    call __udivmodhi4
    /* remainder=r24:25. Read-only player/table are stable during snapshot. */
    ldi r30,lo8(UiIdleCounts)
    ldi r31,hi8(UiIdleCounts)
    lds r18,game_player
    clr r22
    clr r23
    tst r18
    breq 2f
1:  lpm r19,Z+
    add r22,r19
    adc r23,r1
    dec r18
    brne 1b
2:  add r24,r22
    adc r25,r23
    ori r25,128
    ret
.size MenuFrame,.-MenuFrame

/* Private pixel core preserves r19..21 and r24, but may change color r22.
 * The normal public ABI permits those scratch registers to be clobbered. */
.section .text.HudPixel,"ax",@progbits
.global HudPixel
.type HudPixel,@function
HudPixel:
    mov r26,r24
    lsr r26
    clr r27
    subi r26,lo8(-(walk_cache))
    sbci r27,hi8(-(walk_cache))
    ld r18,X
    sbrc r24,0
    rjmp 1f
    andi r18,15
    swap r22
    andi r22,240
    rjmp 2f
1:  andi r18,240
2:  or r18,r22
    st X,r18
    ret
.size HudPixel,.-HudPixel
.section .text.HudDigit,"ax",@progbits
.global HudDigit
.type HudDigit,@function
HudDigit:
    mov r30,r22
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(UiDigits))
    sbci r31,hi8(-(UiDigits))
    lpm r18,Z+
    lpm r21,Z
    mov r19,r20
    lsl r19
    add r19,r20
    ldi r20,12
    sub r20,r19
    tst r20
    breq 2f
1:  lsr r21
    ror r18
    dec r20
    brne 1b
2:  mov r20,r18
    ldi r19,3
1:  ldi r22,L_HUD_DARK
    sbrc r20,2
    ldi r22,L_HUD_LIGHT
    call HudPixel
    inc r24
    lsl r20
    dec r19
    brne 1b
    ret
.size HudDigit,.-HudDigit

.macro UI_SAVE
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
.endm
.macro UI_RESTORE
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
.endm
.section .text.HudRow,"ax",@progbits
.global HudRow
.type HudRow,@function
HudRow:
    UI_SAVE
    clr r8
    ldi r18,2
    mov r9,r18
    lds r18,hud_sides
    cpi r18,2
    brne 1f
    inc r8
1:  cpi r18,1
    brne 1f
    dec r9
1:  lds r20,hud_pending
    lds r21,hud_pending+1
    ldi r18,1
    clr r19
    clr r10
.Lhud_bit:
    movw r22,r20
    and r22,r18
    and r23,r19
    or r22,r23
    brne 1f
    lsl r18
    rol r19
    inc r10
    rjmp .Lhud_bit
1:  com r18
    com r19
    and r20,r18
    and r21,r19
    sts hud_pending+1,r21
    sts hud_pending,r20
    or r20,r21
    brne 1f
    sts hud_sides,r1
1:  lds r24,hud_opponent
    cpi r24,128
    brlo .Lhud_combat
    cpi r24,192
    brlo 1f
    cpi r24,248
    brsh 1f
    subi r24,190
1:  call BackgroundAddress
    ldi r18,200
    mul r10,r18
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    adc r25,r1
    ADDI32 r22,r23,r24,r25,60
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    ldi r18,80
    clr r19
    call AudioRead
    ldi r18,80
    mul r10,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-L_WALK_HUD_OFFSET)
    sbci r23,hi8(-L_WALK_HUD_OFFSET)
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    ldi r18,80
    clr r19
    clr r24
    rjmp .Lhud_write
.Lhud_combat:
    mov r11,r8
.Lhud_side:
    ldi r18,40
    mul r11,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(walk_cache))
    sbci r27,hi8(-(walk_cache))
    ldi r18,(L_HUD_DARK*17)
    ldi r19,40
1:  st X+,r18
    dec r19
    brne 1b
    ldi r18,4
    tst r11
    breq 1f
    ldi r18,94
1:  mov r12,r18
    mov r30,r11
    clr r31
    mov r18,r10
    cpi r18,3
    brsh 1f
    subi r30,lo8(-(hud_hp))
    sbci r31,hi8(-(hud_hp))
    ld r18,Z
    ldi r24,144
    sub r24,r18
    rjmp 2f
1:  subi r30,lo8(-(hud_super))
    sbci r31,hi8(-(hud_super))
    ld r24,Z
2:  ldi r18,62
    mul r24,r18
    movw r24,r0
    clr r1
    ldi r22,144
    clr r23
    call __udivmodhi4
    mov r13,r22
    mov r18,r10
    cpi r18,3
    brlo .Lhud_bar
    cpi r18,4
    breq .Lhud_bar
    cpi r18,5
    breq .Lhud_bar
    rjmp .Lhud_marks
.Lhud_bar:
    mov r30,r11
    clr r31
    subi r30,lo8(-(hud_flash))
    sbci r31,hi8(-(hud_flash))
    ld r17,Z
    clr r14
.Lhud_bar_pixel:
    mov r18,r14
    tst r11
    breq 1f
    ldi r18,61
    sub r18,r14
1:  ldi r22,L_HUD_LIGHT
    mov r19,r10
    cpi r19,3
    brlo .Lhud_life_pixel
    ldi r19,20
    cp r14,r19
    breq .Lhud_divider
    ldi r19,41
    cp r14,r19
    breq .Lhud_divider
    tst r17
    brne .Lhud_bar_draw
.Lhud_life_pixel:
    cp r18,r13
    brsh .Lhud_bar_draw
    ldi r22,L_HUD_LIFE
    rjmp .Lhud_bar_draw
.Lhud_divider:
    ldi r22,L_HUD_DARK
.Lhud_bar_draw:
    mov r24,r12
    add r24,r14
    call HudPixel
    inc r14
    ldi r18,62
    cp r14,r18
    brlo .Lhud_bar_pixel
    ldi r22,L_HUD_LIGHT
    mov r18,r10
    cpi r18,3
    brlo 1f
    ldi r22,L_HUD_LIFE
1:  mov r24,r12
    subi r24,1
    call HudPixel
    ldi r22,L_HUD_LIGHT
    mov r18,r10
    cpi r18,3
    brlo 1f
    ldi r22,L_HUD_LIFE
1:  mov r24,r12
    subi r24,-62
    call HudPixel
.Lhud_marks:
    mov r18,r10
    cpi r18,3
    brsh .Lhud_next_side
    mov r30,r11
    clr r31
    subi r30,lo8(-(hud_wins))
    sbci r31,hi8(-(hud_wins))
    ld r16,Z
    ldi r24,SFA2_WIN_LEFT_FIRST
    tst r11
    breq 1f
    ldi r24,SFA2_WIN_RIGHT_FIRST
1:  ldi r22,L_HUD_DARK
    tst r16
    breq 1f
    ldi r22,L_HUD_LIFE
1:  call HudPixel
    ldi r24,(SFA2_WIN_LEFT_FIRST+2)
    tst r11
    breq 1f
    ldi r24,(SFA2_WIN_RIGHT_FIRST-2)
1:  ldi r22,L_HUD_DARK
    cpi r16,2
    brlo 1f
    ldi r22,L_HUD_LIFE
1:  call HudPixel
.Lhud_next_side:
    inc r11
    cp r11,r9
    brsh 1f
    rjmp .Lhud_side
1:  mov r18,r10
    cpi r18,5
    brsh .Lhud_finish
    mov r11,r8
.Lhud_timer:
    lds r24,hud_seconds
    clr r25
    ldi r22,10
    clr r23
    call __udivmodhi4
    tst r11
    breq 1f
    mov r22,r24
1:  mov r24,r11
    lsl r24
    lsl r24
    subi r24,-76
    mov r20,r10
    call HudDigit
    inc r11
    cp r11,r9
    brlo .Lhud_timer
.Lhud_finish:
    ldi r18,40
    mul r8,r18
    movw r20,r0
    movw r22,r0
    clr r1
    subi r20,lo8(-(walk_cache))
    sbci r21,hi8(-(walk_cache))
    ldi r18,80
    mul r10,r18
    add r22,r0
    adc r23,r1
    clr r1
    subi r22,lo8(-L_WALK_HUD_OFFSET)
    sbci r23,hi8(-L_WALK_HUD_OFFSET)
    mov r18,r9
    sub r18,r8
    ldi r19,40
    mul r18,r19
    mov r18,r0
    clr r19
    clr r1
    clr r24
.Lhud_write:
    /* No caller locals survive the final SPI write. Release the frame first. */
    UI_RESTORE
    jmp AudioWrite
.size HudRow,.-HudRow

.section .text.GameSnapshot,"ax",@progbits
.global GameSnapshot
.type GameSnapshot,@function
GameSnapshot:
    UI_SAVE
    push r28
    push r29
    ldi r18,254
    mov r9,r18
    lds r24,game+20
    lds r25,game+21
    cpi r24,48
    cpc r25,r1
    brsh 1f
    swap r24
    andi r24,15
    subi r24,-248
    mov r9,r24
1:  call DialoguePhase
    tst r24
    breq 1f
    lds r18,dialogue_pages
    sub r18,r24
    subi r18,-128
    mov r9,r18
1:  lds r18,game_menu
    lds r8,game_player
    cpi r18,2
    brne 1f
    ldi r19,L_FIGHTER_COUNT
    mov r8,r19
1:  clr r10
    cpi r18,3
    breq .Lsnapshot_panel_vs
    tst r18
    breq .Lsnapshot_panel_done
    mov r10,r8
    ldi r19,192
    add r10,r19
    rjmp .Lsnapshot_panel_done
.Lsnapshot_panel_vs:
    mov r10,r9
.Lsnapshot_panel_done:
    clr r11
    lds r18,hud_opponent
    cp r18,r10
    breq 1f
    inc r11
1:  mov r12,r11
    tst r12
    brne 1f
    lds r18,hud_defer
    tst r18
    brne 1f
    inc r12
1:  ldi r18,253
    lds r19,game_super_ko
    tst r19
    brne .Lsnapshot_super
    call GameSuperPause
    clr r18
    tst r24
    breq .Lsnapshot_super
    inc r18
.Lsnapshot_super:
    sts super_bg,r18
    call GameRoundBanner
    lds r18,game_menu
    ldi r19,52
    cpi r18,2
    brne 1f
    ldi r19,96
1:  cpi r18,1
    brne 1f
    ldi r19,18
1:  sts banner_y,r19
    cpi r24,6
    brlo .Lsnapshot_slide
    sts banner,r24
    sts banner_slide,r1
    rjmp .Lsnapshot_camera
.Lsnapshot_slide:
    lds r18,banner
    lds r19,banner_slide
    tst r24
    breq .Lsnapshot_slide_out
    cp r24,r18
    breq 1f
    ldi r19,128
    rjmp 2f
1:  tst r19
    breq 2f
    subi r19,16
2:  sts banner_slide,r19
    sts banner,r24
    rjmp .Lsnapshot_camera
.Lsnapshot_slide_out:
    cpi r18,4
    breq 1f
    cpi r18,5
    brne .Lsnapshot_no_banner
1:  cpi r19,128
    brsh .Lsnapshot_no_banner
    subi r19,-16
    sts banner_slide,r19
    rjmp .Lsnapshot_camera
.Lsnapshot_no_banner:
    sts banner,r1
.Lsnapshot_camera:
    lds r24,game
    lds r25,game+1
    lds r18,game+10
    lds r19,game+11
    add r24,r18
    adc r25,r19
    /* Signed /2 truncates toward zero, including negative odd sums. */
    sbrs r25,7
    rjmp 1f
    adiw r24,1
1:  asr r25
    ror r24
    subi r24,64
    sbci r25,0
    sbrs r25,7
    rjmp 1f
    clr r24
    rjmp 3f
1:  ldi r18,240
    cp r24,r18
    cpc r25,r1
    brlo 2f
    mov r24,r18
2:  andi r24,254
3:  sts camera,r24
    clr r13
    ldi r18,1
    mov r17,r18
    ldi r28,lo8(game)
    ldi r29,hi8(game)
.Lsnapshot_fighter:
    ldi r26,lo8(x)
    ldi r27,hi8(x)
    add r26,r13
    adc r27,r1
    ldd r18,Y+0
    lds r19,camera
    sub r18,r19
    st X,r18
    ldi r26,lo8(left)
    ldi r27,hi8(left)
    add r26,r13
    adc r27,r1
    ldd r18,Y+4
    st X,r18
    lds r18,game_menu
    tst r18
    breq .Lsnapshot_pose
    clr r24
    clr r25
    cpi r18,1
    brne .Lsnapshot_frame
    tst r13
    brne .Lsnapshot_frame
    call MenuFrame
    rjmp .Lsnapshot_frame
.Lsnapshot_pose:
    mov r24,r13
    call GamePose
.Lsnapshot_frame:
    ldi r26,lo8(frame_ids)
    ldi r27,hi8(frame_ids)
    add r26,r13
    adc r27,r1
    add r26,r13
    adc r27,r1
    st X+,r24
    st X,r25
    tst r12
    brne 1f
    rjmp .Lsnapshot_effect
1:  mov r18,r13
    ldi r19,1
    eor r18,r19
    ldi r30,lo8(game+56)
    ldi r31,hi8(game+56)
    add r30,r18
    adc r31,r1
    ld r18,Z
    cpi r18,2
    brsh 1f
    clr r18
1:  lds r19,game_menu
    tst r19
    breq 1f
    clr r18
1:  ldi r30,lo8(hud_combo)
    ldi r31,hi8(hud_combo)
    add r30,r13
    adc r31,r1
    st Z,r18
    tst r11
    brne .Lsnapshot_life
    lds r18,hud_phase
    cp r18,r13
    brne .Lsnapshot_wins
.Lsnapshot_life:
    ldi r30,lo8(hud_hp)
    ldi r31,hi8(hud_hp)
    add r30,r13
    adc r31,r1
    ld r18,Z
    ldd r19,Y+5
    cp r18,r19
    breq 1f
    lds r18,hud_pending
    ori r18,7
    call FrontendShared2
1:  st Z,r19
.Lsnapshot_wins:
    ldi r30,lo8(hud_wins)
    ldi r31,hi8(hud_wins)
    add r30,r13
    adc r31,r1
    ld r18,Z
    ldi r26,lo8(game_display_wins)
    ldi r27,hi8(game_display_wins)
    add r26,r13
    adc r27,r1
    ld r19,X
    cp r18,r19
    breq 1f
    lds r18,hud_pending
    ori r18,7
    call FrontendShared2
1:  st Z,r19
    tst r11
    brne .Lsnapshot_meter
    lds r18,hud_phase
    mov r19,r13
    subi r19,-2
    cp r18,r19
    brne .Lsnapshot_effect
.Lsnapshot_meter:
    ldi r30,lo8(game_meter_flash)
    ldi r31,hi8(game_meter_flash)
    add r30,r13
    adc r31,r1
    ld r19,Z
    andi r19,4
    lsr r19
    lsr r19
    ldi r30,lo8(game+135)
    ldi r31,hi8(game+135)
    add r30,r13
    adc r31,r1
    ld r20,Z
    ldi r30,lo8(hud_super)
    ldi r31,hi8(hud_super)
    add r30,r13
    adc r31,r1
    ld r18,Z
    clr r22
    cp r18,r20
    breq 991f
    inc r22
991:st Z,r20
    ldi r26,lo8(hud_flash)
    ldi r27,hi8(hud_flash)
    add r26,r13
    adc r27,r1
    ld r21,X
    st X,r19
    tst r22
    brne .Lsnapshot_meter_dirty
    cp r21,r19
    breq .Lsnapshot_effect
.Lsnapshot_meter_dirty:
    lds r18,hud_pending
    ori r18,48
    call FrontendShared2
.Lsnapshot_effect:
    mov r30,r13
    lsl r30
    lsl r30
    add r30,r13
    clr r31
    subi r30,lo8(-(game+29))
    sbci r31,hi8(-(game+29))
    ldd r15,Z+3
    lds r18,walk_presentations
    andi r18,2
    or r15,r18
    mov r24,r13
    call GameShotHeight
    ldi r18,5
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,3
    ldi r22,7
    clr r23
    call __udivmodhi4
    mov r14,r22
    mov r24,r13
    call FighterIdentity
    cpi r24,8
    brne 1f
    ldi r18,11
    add r14,r18
1:  mov r30,r13
    lsl r30
    lsl r30
    add r30,r13
    clr r31
    subi r30,lo8(-(game+29))
    sbci r31,hi8(-(game+29))
    ld r20,Z
    ldd r21,Z+1
    subi r20,lo8(L_PROJECTILE_WIDTH/2)
    sbci r21,hi8(L_PROJECTILE_WIDTH/2)
    ldd r22,Z+2
    ldi r24,lo8(effects)
    ldi r25,hi8(effects)
    mov r26,r13
    lsl r26
    add r26,r13
    lsl r26
    add r24,r26
    adc r25,r1
    mov r18,r15
    mov r16,r14
    call SetEffect
    ldi r30,lo8(hit_spark)
    ldi r31,hi8(hit_spark)
    add r30,r13
    adc r31,r1
    ld r14,Z
    mov r22,r14
    andi r22,15
    mov r18,r14
    swap r18
    andi r18,15
    mov r19,r18
    lsl r18
    add r18,r19
    subi r18,-8
    cpi r22,10
    brsh 2f
    inc r18
    cpi r22,4
    brsh 2f
    inc r18
2:  mov r30,r13
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(spark_x))
    sbci r31,hi8(-(spark_x))
    ld r20,Z+
    ld r21,Z
    ldi r24,lo8(effects+12)
    ldi r25,hi8(effects+12)
    mov r26,r13
    lsl r26
    add r26,r13
    lsl r26
    add r24,r26
    adc r25,r1
    ldi r30,lo8(spark_height)
    ldi r31,hi8(spark_height)
    add r30,r13
    adc r31,r1
    ld r16,Z
    call SetEffect
    inc r13
    lsl r17
    adiw r28,10
    ldi r18,2
    cp r13,r18
    brsh 1f
    rjmp .Lsnapshot_fighter
1:  lds r18,game_menu
    tst r18
    breq .Lsnapshot_hud_finish
    mov r19,r9
    cpi r18,3
    breq 1f
    mov r19,r8
    subi r19,-2
1:  sts super_bg,r19
    ldi r19,120
    sts camera,r19
    ldi r19,94
    sts x,r19
    sts left,r1
    cpi r18,1
    brne .Lsnapshot_hud_finish
    ldi r24,lo8(0x8000|L_MENU_CURSOR_FIRST)
    ldi r25,hi8(0x8000|L_MENU_CURSOR_FIRST)
    lds r18,game+20
    sbrs r18,4
    rjmp 1f
    adiw r24,1
1:  sts frame_ids+3,r25
    sts frame_ids+2,r24
    sts left+1,r1
.Lsnapshot_hud_finish:
    tst r12
    breq .Lsnapshot_done
    lds r18,game_seconds
    lds r19,hud_seconds
    cp r18,r19
    breq 1f
    sts hud_seconds,r18
    lds r18,hud_pending
    ori r18,31
    sts hud_pending,r18
    ldi r18,3
    sts hud_sides,r18
1:  lds r18,hud_opponent
    cp r18,r10
    breq 1f
    sts hud_opponent,r10
    ldi r18,63
    sts hud_pending,r18
    sts hud_pending+1,r1
    ldi r18,3
    sts hud_sides,r18
1:  lds r18,hud_phase
    inc r18
    andi r18,3
    sts hud_phase,r18
.Lsnapshot_done:
    lds r18,game+20
    andi r18,31
    sts frame,r18
    pop r29
    pop r28
    UI_RESTORE
    ret
.size GameSnapshot,.-GameSnapshot
