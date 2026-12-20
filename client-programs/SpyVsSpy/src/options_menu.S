/* Original options screen $E56E, controls $E6A4..$E74A and text $FD3F.
 * All code native AVR; assets read from the original cached ROM.
 * r25:r24=source ZP, return r24=status. Preserve r2-r17/Y, r1=0.
 * Menu edge polls use the same sample callback as original graphics services.
 */
#include "source_abi.h"
.macro OGFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
.endm
.macro OGUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro OREAD address,index
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    add r22,\index
    adc r23,r1
    call spy_data_read
.endm
.macro OPOLL index
    movw r24,r14
    ldi r20,\index
    call spy_pad_edge_e663
.endm
.macro OEFFECT command
    movw r24,r14
    ldi r20,\command
    call spy_effect_start_cd3d
.endm
SPUBLIC spy_options_menu_e56e,.Lmenu
SPUBLIC spy_options_loop_e5ab,.Lloop
SPUBLIC spy_options_labels_e5fb,.Llabels
SPUBLIC spy_options_help_fd3f,.Lhelp
SPUBLIC spy_mode_up_e6a4,.Lmode_up
SPUBLIC spy_mode_down_e6b4,.Lmode_down
SPUBLIC spy_mode_cursor_e6c4,.Lmode_cursor
SPUBLIC spy_mode_cycle_e6e1,.Lmode_cycle
SPUBLIC spy_level_up_e703,.Llevel_up
SPUBLIC spy_level_down_e713,.Llevel_down
SPUBLIC spy_level_sprites_e723,.Llevel_sprites
SPUBLIC spy_player_modes_9a29,.Lplayer_modes
SPUBLIC spy_ai_objectives_fae8,.Lobjectives

.section .text.spy_options_helpers,"ax",@progbits
.Lmenu:
    OGFX 7
    OGUARD
    OGFX 7
    OGUARD
    SCALL spy_ui_base_818a
    OGUARD
    ldi r20,255
    DWRITE 0x057a
    movw r24,r14
    ldi r22,1
    call spy_palette_select_c539
    OGUARD
    ZSET 0xbb,r1
    call .Lhelp
    OGUARD
    call .Llabels
    OGUARD
    OGFX 7
    OGUARD
    OGFX 10
    OGUARD
    OGFX 2
    OGUARD
    clr r20
    DWRITE 0x057a
    SCALL spy_palette_fade_in_febe
    OGUARD
    clr r20
    DWRITE 0x0795
.Lloop:
    DREAD 0x0795
    tst r24
    breq .Literation
    clr r24
    ret
.Literation:
    OPOLL 2
    OGUARD
    DREAD 0x0793
    tst r24
    breq .Lafter_mode_up
    call .Lmode_up
    OGUARD
.Lafter_mode_up:
    OPOLL 3
    OGUARD
    DREAD 0x0794
    tst r24
    breq .Lafter_mode_down
    call .Lmode_down
    OGUARD
.Lafter_mode_down:
    call .Lmode_cursor
    OGUARD
    call .Lmode_cycle
    OGUARD
    OPOLL 0
    OGUARD
    DREAD 0x0791
    tst r24
    breq .Lafter_level_up
    call .Llevel_up
    OGUARD
.Lafter_level_up:
    OPOLL 1
    OGUARD
    DREAD 0x0792
    tst r24
    breq .Lafter_level_down
    call .Llevel_down
    OGUARD
.Lafter_level_down:
    call .Llevel_sprites
    OGUARD
    OGFX 7
    OGUARD
    OPOLL 4
    OGUARD
    rjmp .Lloop

.Lmode_up:
    DREAD 0x07af
    mov r18,r24
    subi r18,2
    SJPL .Lsuccess
    inc r24
    mov r20,r24
    DWRITE 0x07af
    OEFFECT 0
    ret
.Lmode_down:
    DREAD 0x07af
    mov r18,r24
    dec r18
    brmi .Lsuccess
    mov r20,r18
    DWRITE 0x07af
    OEFFECT 0
    ret
.Llevel_up:
    DREAD 0x07b0
    mov r18,r24
    subi r18,7
    brpl .Lsuccess
    OEFFECT 1
    OGUARD
    DREAD 0x07b0
    mov r20,r24
    inc r20
    DWRITE 0x07b0
    clr r24
    ret
.Llevel_down:
    DREAD 0x07b0
    mov r18,r24
    dec r18
    brmi .Lsuccess
    OEFFECT 1
    OGUARD
    DREAD 0x07b0
    mov r20,r24
    dec r20
    DWRITE 0x07b0
.Lsuccess:
    clr r24
    ret
.Lmode_cursor:
    ldi r18,0x28
    ZSET 0x6c,r18
    ldi r18,0x8d
    ZSET 0x6e,r18
    ldi r18,0x42
    ZSET 0x6f,r18
    DREAD 0x07af
    mov r18,r24
    OREAD 0xe6de,r18
    ZSET 0x6d,r24
    OGFX 8
    ret
.Lmode_cycle:
    OPOLL 5
    OGUARD
    DREAD 0x0796
    tst r24
    brne .Lmode_cycle_edge
    rjmp .Lsuccess
.Lmode_cycle_edge:
    DREAD 0x07af
    mov r20,r24
    inc r20
    DWRITE 0x07af
    DREAD 0x07af
    mov r18,r24
    subi r18,3
    brmi .Lmode_cycle_keep
    clr r20
    DWRITE 0x07af
.Lmode_cycle_keep:
    OEFFECT 0
    OGUARD
    rjmp .Lmode_cursor
.Llevel_sprites:
    ldi r18,0x90
    ZSET 0x6c,r18
    DREAD 0x07b0
    mov r16,r24
.Llevel_sprite:
    cpi r16,255
    brne .Llevel_sprite_draw
    rjmp .Lsuccess
.Llevel_sprite_draw:
    ldi r18,0xb0
    ZSET 0x6d,r18
    ldi r18,0x6f
    ZSET 0x6e,r18
    ldi r18,2
    ZSET 0x6f,r18
    ZGET r18,0x6c
    subi r18,lo8(-8)
    ZSET 0x6c,r18
    OGFX 8
    OGUARD
    dec r16
    rjmp .Llevel_sprite

.Llabels:
    ldi r28,lo8(0xe626)
    ldi r29,hi8(0xe626)
    rjmp .Lfive_texts
.Lhelp:
    ldi r28,lo8(0xfd6e)
    ldi r29,hi8(0xfd6e)
.Lfive_texts:
    clr r16
.Lfive_text:
    ldi r18,2
    ZSET 0x6e,r18
    movw r22,r28
    add r22,r16
    adc r23,r1
    call spy_data_read
    ZSET 0x6c,r24
    movw r22,r28
    subi r22,lo8(-5)
    sbci r23,hi8(-5)
    add r22,r16
    adc r23,r1
    call spy_data_read
    ZSET 0x6d,r24
    mov r18,r16
    lsl r18
    movw r22,r28
    subi r22,lo8(-10)
    sbci r23,hi8(-10)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x6f,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x70,r24
    OGFX 14
    OGUARD
    inc r16
    cpi r16,5
    brne .Lfive_text
    clr r24
    ret

.Lplayer_modes:
    DREAD 0x07af
    lsl r24
    mov r16,r24
    OREAD 0x9a3d,r16
    ZGET r18,0x1d
    or r18,r24
    ZSET 0x1d,r18
    OREAD 0x9a3e,r16
    ZGET r18,0x3d
    or r18,r24
    ZSET 0x3d,r18
    clr r24
    ret
.Lobjectives:
    clr r16
    clr r20
.Lobjectives_clear:
    ldi r22,lo8(0x07b9)
    ldi r23,hi8(0x07b9)
    add r22,r16
    adc r23,r1
    call spy_data_write
    inc r16
    cpi r16,10
    brne .Lobjectives_clear
    ZGET r16,0x5d
    OREAD 0xfad8,r16
    mov r17,r24
    ldi r22,lo8(0x07b9)
    ldi r23,hi8(0x07b9)
    add r22,r17
    adc r23,r1
    call spy_data_read
    mov r12,r24
    OREAD 0xfae0,r16
    or r24,r12
    mov r20,r24
    ldi r22,lo8(0x07b9)
    ldi r23,hi8(0x07b9)
    add r22,r17
    adc r23,r1
    call spy_data_write
    clr r24
    ret
