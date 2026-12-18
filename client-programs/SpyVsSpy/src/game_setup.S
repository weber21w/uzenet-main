/* Original $84F3 game initialization and $FB1B intro, native AVR.
 * r25:r24=loaded source zero page. E663 also takes source Y in r20.
 * Return r24=status; E663 returns edge in r22. Preserve r2-r17/Y, r1=0.
 * All graphics/controller/delay boundaries use explicit native callbacks.
 * This code does not define a gameplay timestep or a source NMI scheduler.
 */
#include "source_abi.h"
.macro GGFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
.endm
.macro GGUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro GREAD address,index
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    add r22,\index
    adc r23,r1
    call spy_data_read
.endm
SPUBLIC spy_game_init_84f3,.Lgame_init
SPUBLIC spy_rooms_init_8560,.Lrooms
SPUBLIC spy_level_intro_fb1b,.Lintro
SPUBLIC spy_level_text_fb6f,.Llevel_text
SPUBLIC spy_level_text_fb8e,.Llabel1
SPUBLIC spy_level_wait_fbc1,.Lwait
SPUBLIC spy_clock_hud_init_82e7,.Lclock
.section .text.spy_level_text_fbab,"ax",@progbits
.global spy_level_text_fbab
spy_level_text_fbab:
    SENTER
    mov r17,r20
    call .Llabel2
    SLEAVE
.section .text.spy_pad_edge_e663,"ax",@progbits
.global spy_pad_edge_e663
spy_pad_edge_e663:
    SENTER
    mov r17,r20
    call .Ledge
    SLEAVE

.section .text.spy_game_setup_helpers,"ax",@progbits
.Lgame_init:
    SCALL spy_scene_clear_8542
    GGUARD
    SCALL spy_world_clear_cbff
    GGUARD
    SCALL spy_players_init_9974
    GGUARD
    SCALL spy_world_seed_843a
    GGUARD
    ZGET r18,0x5d
    lsl r18
    GREAD 0xc105,r18
    ZSET 0xbc,r24
    ZGET r18,0x5d
    lsl r18
    inc r18
    GREAD 0xc105,r18
    ZSET 0xbd,r24
    ldi r20,255
    DWRITE 0x057a
    movw r24,r14
    ldi r22,1
    call spy_palette_select_c539
    GGUARD
    call .Lintro
    GGUARD
    SCALL spy_scene_clear_8542
    GGUARD
    SCALL spy_ui_init_8229
    GGUARD
    ldi r20,255
    DWRITE 0x057a
    movw r24,r14
    ldi r22,1
    call spy_palette_select_c539
    GGUARD
    SCALL spy_health_init_8890
    GGUARD
    call .Lrooms
    GGUARD
    SCALL spy_player_palettes_c5d3
    GGUARD
    call .Lclock
    GGUARD
    clr r20
    DWRITE 0x057a
    SCALL spy_palette_fade_in_febe
    ret
.Lrooms:
    ZSET 0xbb,r1
    SCALL spy_room_draw_ca89
    GGUARD
    ldi r18,1
    ZSET 0xbb,r18
    SCALL spy_room_draw_ca89
    ret
.Lclock:
    SCALL spy_clock_init_82e7
    /* The original initialization always requests HUD rendering. The native
     * timer helper returns that request explicitly rather than drawing. */
    SCALL spy_gfx_hud_8407
    ret

.Lintro:
    ZGET r18,0xe2
    tst r18
    SJNE .Lintro_done
    ldi r18,255
    ZSET 0xea,r18
    ldi r18,13
    ZSET 0x2a,r18
    ZSET 0x4a,r18
    SCALL spy_player_palettes_c5d3
    GGUARD
    movw r24,r14
    clr r22
    call spy_map_view_dad1
    GGUARD
    ldi r18,1
    ZSET 0x44,r18
    movw r24,r14
    ldi r22,32
    call spy_map_view_dad1
    GGUARD
    ZSET 0x44,r1
    ZSET 0x2a,r1
    ZSET 0x4a,r1
    call .Llevel_text
    GGUARD
    call .Llabel1
    GGUARD
    ZGET r18,0x5d
    mov r19,r18
    subi r19,2
    brmi .Lintro_flush
    cpi r18,3
    breq .Lintro_flush
    call .Llabel2
    GGUARD
.Lintro_flush:
    GGFX 2
    GGUARD
    GGFX 10
    GGUARD
    clr r20
    DWRITE 0x057a
    SCALL spy_palette_fade_in_febe
    GGUARD
    call .Lwait
    GGUARD
.Lintro_done:
    ZSET 0xea,r1
    clr r24
    ret

.Llevel_text:
    clr r16
.Llevel_copy:
    GREAD 0xfb07,r16
    movw r26,r14
    subi r26,lo8(-0x8c)
    sbci r27,hi8(-0x8c)
    add r26,r16
    adc r27,r1
    st X,r24
    inc r16
    cpi r16,8
    brne .Llevel_copy
    ZGET r18,0x5d
    subi r18,lo8(-0x31)
    ZSET 0x92,r18
    GREAD 0xfb07,r16
    ZSET 0x6c,r24
    inc r16
    GREAD 0xfb07,r16
    ZSET 0x6d,r24
    tst r24
    brne .Ltext_submit
    /* The supplied table's Y=$0F always takes BNE. Keep the original
     * fall-through to $FB8E for data aliases if it is ever zero. */
.Llabel1:
    clr r17
    rjmp .Llabel_copy_start
.Llabel2:
    /* $FBAB inherits source Y=5 from $FB8E. Raw entry takes Y in r20. */
.Llabel_copy_start:
    clr r16
.Llabel_copy:
    GREAD 0xfb11,r17
    movw r26,r14
    subi r26,lo8(-0x8c)
    sbci r27,hi8(-0x8c)
    add r26,r16
    adc r27,r1
    st X,r24
    inc r17
    inc r16
    cpi r16,3
    brne .Llabel_copy
    GREAD 0xfb11,r17
    ZSET 0x6c,r24
    inc r17
    GREAD 0xfb11,r17
    ZSET 0x6d,r24
    inc r17
.Ltext_submit:
    ldi r18,2
    ZSET 0x6e,r18
    ldi r18,0x8c
    ZSET 0x6f,r18
    ZSET 0x70,r1
    GGFX 14
    ret

.Lwait:
    ldi r18,0x30
    ZSET 0x8d,r18
.Lwait_outer:
    ldi r18,255
    ZSET 0x8c,r18
.Lwait_poll:
    ldi r17,4
    call .Ledge
    GGUARD
    tst r22
    brne .Lwait_done
    ZGET r18,0x8c
    dec r18
    ZSET 0x8c,r18
    tst r18                    /* ZSET's pointer arithmetic replaces flags */
    brne .Lwait_poll
    ZGET r18,0x8d
    dec r18
    ZSET 0x8d,r18
    tst r18
    brne .Lwait_outer
.Lwait_done:
    clr r24
    ret
.Ledge:
    call spy_gfx_sample
    ZSET 9,r24
    ZSET 0x0a,r22
    ZSET 0x0b,r20
    ldi r22,lo8(0x0791)
    ldi r23,hi8(0x0791)
    add r22,r17
    adc r23,r1
    clr r20
    call spy_data_write
    ldi r22,lo8(0x0797)
    ldi r23,hi8(0x0797)
    add r22,r17
    adc r23,r1
    call spy_data_read
    mov r16,r24
    GREAD 0xdbe3,r17
    ZGET r18,9
    and r18,r24
    tst r16
    breq .Ledge_unheld
    tst r18
    brne .Ledge_no_press
    clr r20
    rjmp .Ledge_store_held
.Ledge_unheld:
    tst r18
    breq .Ledge_no_press
    ldi r20,1
.Ledge_store_held:
    ldi r22,lo8(0x0797)
    ldi r23,hi8(0x0797)
    add r22,r17
    adc r23,r1
    call spy_data_write
    tst r20
    breq .Ledge_no_press
    ldi r20,255
    ldi r22,lo8(0x0791)
    ldi r23,hi8(0x0791)
    add r22,r17
    adc r23,r1
    call spy_data_write
    ldi r22,255
    clr r24
    ret
.Ledge_no_press:
    clr r22
    clr r24
    ret
