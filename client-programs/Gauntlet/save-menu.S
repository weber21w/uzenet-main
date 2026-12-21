#include <avr/io.h>
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.SaveMenu,"ax",@progbits
.global SaveMenu
.type SaveMenu,@function
/* r12:r13 previous buttons, r14 mode, r15 slot, r16 status.
 * 27 stack bytes retain three nine-byte summaries across modal SD reads.
 * Y is SP+28 between menu iterations, SP+1 while drawing the first slot. */
SaveMenu:
    ldi r26,27
    clr r27
    ldi r30,lo8(pm(.Lsave_start))
    ldi r31,hi8(pm(.Lsave_start))
    jmp __prologue_saves__+20
.Lsave_start:
    mov r14,r24
    clr r15
    ser r16
    mov r12,r16
    mov r13,r16
    call ApuSilence
    sts SpeechEnabled,r1
    sts s240_busy,r1
    clr r24
    clr r22
    call FadeIn
    adiw r28,28
.Lsave_redraw:
    sts s240_enabled,r1
    sbiw r28,27
    clr r17
.Lsave_scan:
    mov r24,r17
    clr r22
    call SaveAccess
    st Y+,r24
    movw r22,r28
    ldi r24,lo8(130560)
    ldi r25,hi8(130560)
    ldi r20,8
    call SpiReadSmall1
    adiw r28,8
    inc r17
    cpi r17,3
    brne .Lsave_scan
    ldi r24,30
    cpse r14,r1
    ldi r24,15
    call SavePanelLoad
    tst r24
    breq .Lsave_display
    call GameError
    ser r16
    rjmp .Lsave_wait
.Lsave_display:
    rcall .Lsave_paint
    ldi r24,36
    ldi r22,192
    call PresentScreen
.Lsave_wait:
.global gauntlet_save_menu_ready
gauntlet_save_menu_ready:
    rcall .Lsave_buttons
    movw r18,r12
    com r18
    com r19
    movw r12,r24
    and r18,r24
    and r19,r25
    sbrc r18,0
    rjmp .Lsave_cancel
    mov r24,r18
    andi r24,240
    breq .Lsave_confirm
    mov r24,r15
    sbrc r18,4
    rjmp .Lsave_previous
    sbrc r18,6
    rjmp .Lsave_previous
    inc r24
    cpi r24,3
    brlo .Lsave_slot
    clr r24
    rjmp .Lsave_slot
.Lsave_previous:
    subi r24,1
    brcc .Lsave_slot
    ldi r24,2
.Lsave_slot:
    mov r15,r24
    cpi r16,255
    breq .Lsave_redraw
    rcall .Lsave_paint
    rjmp .Lsave_wait
.Lsave_confirm:
    andi r18,8
    andi r19,1
    or r18,r19
    breq .Lsave_wait
    tst r14
    brne .Lsave_access
    cpi r16,2
    brne .Lsave_wait
.Lsave_access:
    sts s240_enabled,r1
    mov r24,r15
    mov r22,r14
    call SaveAccess
    cpi r24,2
    breq .Lsave_good
    rcall .Lsave_release
    rjmp .Lsave_redraw
.Lsave_good:
    tst r14
    brne .Lsave_done
    call SaveSelect
.Lsave_done:
    rcall .Lsave_release
    ldi r24,1
    rjmp .Lsave_return
.Lsave_cancel:
    clr r24
.Lsave_return:
    sts s240_enabled,r1
    sbiw r28,1
    ldi r30,8
    jmp __epilogue_restores__+20
.Lsave_release:
    rcall .Lsave_buttons
    andi r24,8
    andi r25,1
    or r24,r25
    brne .Lsave_release
    ret
.Lsave_buttons:
    call WaitFrame
    clr r24
    jmp ReadJoypad
.Lsave_paint:
    sbiw r28,27
    clr r17
.Lsave_draw:
    cp r17,r15
    brne 1f
    ld r16,Y
1:
    ldi r24,6
    mul r17,r24
    mov r24,r0
    clr r1
    subi r24,-5
    mov r18,r17
    sub r18,r15
    call SaveSlotDraw
    adiw r28,9
    inc r17
    cpi r17,3
    brne .Lsave_draw
    ret
.size SaveMenu,.-SaveMenu
/* r24 first detail row, Y nine-byte summary, r18 zero if selected.
 * Modal asset supplies map templates; existing PauseNumber supplies digits. */
.section .text.SaveSlotDraw,"ax",@progbits
.type SaveSlotDraw,@function
SaveSlotDraw:
    push r16
    mov r16,r24
    dec r24
    rcall .Lslot_address
    ldi r24,128
    tst r18
    brne 1f
    lds r24,s240_lut+652
1:  sbiw r26,2
    st X,r24
    ld r23,Y
    ldi r24,44
    mul r23,r24
    mov r22,r0
    clr r1
    mov r24,r16
    rcall .Lslot_row
    subi r22,-22
    mov r24,r16
    inc r24
    rcall .Lslot_row
    cpi r23,2
    brne .Lslot_done
    ldd r20,Y+1
    inc r20
    clr r21
    rcall .Lslot_number_left
    ldd r20,Y+2
    clr r21
    rcall .Lslot_number_right
    inc r16
    ldd r20,Y+5
    ldd r21,Y+6
    rcall .Lslot_number_left
    ldd r20,Y+7
    ldd r21,Y+8
    rcall .Lslot_number_right
.Lslot_done:
    pop r16
    ret
.Lslot_number_left:
    ldi r24,11
    rjmp .Lslot_number
.Lslot_number_right:
    ldi r24,24
.Lslot_number:
    mov r22,r16
    jmp PauseNumber
.Lslot_row:
    rcall .Lslot_address
    ldi r30,lo8(s240_lut+512)
    ldi r31,hi8(s240_lut+512)
    add r30,r22
    adc r31,r1
    ldi r19,22
1:  ld r24,Z+
    st X+,r24
    dec r19
    brne 1b
    ret
.Lslot_address:
    lsl r24
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r24
    adc r31,r1
    lpm r26,Z+
    lpm r27,Z
    adiw r26,4
    ret
.size SaveSlotDraw,.-SaveSlotDraw
#endif
