/* Original ending $E7F1..$EBAF, score $FBEB..$FD3E, labels $FDC0..$FE43
 * and ending noise $FF6F..$FFC6. Native AVR; ROM bytes are data only.
 * r25:r24=loaded ZP, r22=raw source X for indexed helpers, r20=raw A/Y.
 * r24=status, r22=logical Y for animation helpers. Preserve r2-r17/Y/r1=0.
 * Device I/O and instruction work require production driver bindings.
 */
#include "source_abi.h"
.macro EPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    mov r17,r20
    call \target
    mov r22,r17
    SLEAVE
.endm
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro GFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
    GUARD
.endm
.macro PAL name
    SCALL \name
    GUARD
.endm
.macro READ base,index
    ldi r22,lo8(\base)
    ldi r23,hi8(\base)
    add r22,\index
    adc r23,r1
    call spy_data_read
.endm
.macro JEQ target
    brne .Lskip\@
    jmp \target
.Lskip\@:
.endm
.macro JNE target
    breq .Lskip\@
    jmp \target
.Lskip\@:
.endm
.macro IWRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_action_io_write
    mov r24,r25
    GUARD
.endm
EPUBLIC spy_ending_e7f1,.Le7f1
EPUBLIC spy_ending_clear_e849,.Le849
EPUBLIC spy_ending_sequence_e857,.Le857
EPUBLIC spy_ending_swap_e895,.Le895
EPUBLIC spy_ending_phase_end_e89e,.Le89e
EPUBLIC spy_ending_position_e8ce,.Le8ce
EPUBLIC spy_ending_takeoff_e8f2,.Le8f2
EPUBLIC spy_ending_phase_e91d,.Le91d
EPUBLIC spy_ending_animate_e961,.Le961
EPUBLIC spy_ending_frame_wrap_e9c9,.Le9c9
EPUBLIC spy_ending_frame_reset_e9d0,.Le9d0
EPUBLIC spy_ending_sound_e9da,.Le9da
EPUBLIC spy_ending_effect_e9f5,.Le9f5
EPUBLIC spy_ending_motion_ea01,.Lea01
EPUBLIC spy_ending_horizontal_ea27,.Lea27
EPUBLIC spy_ending_pair_ea3d,.Lea3d
EPUBLIC spy_ending_extra_ea64,.Lea64
EPUBLIC spy_ending_background_eb4f,.Leb4f
EPUBLIC spy_ending_row_pointer_ebad,.Lebad
EPUBLIC spy_ending_score_fbeb,.Lfbeb
EPUBLIC spy_ending_score_position_fbfa,.Lfbfa
EPUBLIC spy_ending_level_fc0e,.Lfc0e
EPUBLIC spy_ending_time_fc34,.Lfc34
EPUBLIC spy_ending_elapsed_fc6e,.Lfc6e
EPUBLIC spy_ending_text_fd1a,.Lfd1a
EPUBLIC spy_ending_button_fdc0,.Lfdc0
EPUBLIC spy_ending_text_args_fddb,.Lfddb
EPUBLIC spy_ending_header_fdf2,.Lfdf2
EPUBLIC spy_ending_noise_start_ff6f,.Lff6f
EPUBLIC spy_ending_noise_tick_ff9e,.Lff9e
EPUBLIC spy_ending_noise_stop_ffb8,.Lffb8
EPUBLIC spy_ending_noise_shift_ffc1,.Lffc1
.section .text.spy_ending_wait_ea82,"ax",@progbits
.global spy_ending_wait_ea82
spy_ending_wait_ea82:
    SENTER
    mov r17,r20
    call .Lea82
    SLEAVE

.section .text.spy_ending,"ax",@progbits
.Le7f1:
    ZGET r18,0xd3
    andi r18,0xf0
    ZSET 0xd3,r18
    ldi r18,255
    ZSET 0x6c,r18
    GFX 0
    ldi r20,255
    DWRITE 0x057a
    movw r24,r14
    ldi r22,2
    call spy_palette_select_c539
    GUARD
    PAL spy_player_palettes_c5d3
    ZGET r18,0x1d
    sbrc r18,3
    rjmp .Le816
    ZGET r18,0x3d
    sbrs r18,3
    jmp .Lok
    ldi r18,1
    rjmp .Le826
.Le816:
    clr r18
.Le826:
    ZSET 0xbb,r18
    call .Leb4f
    GUARD
    call .Le849
    GUARD
    call .Lfbeb
    GUARD
    GFX 10
    GFX 2
    clr r20
    DWRITE 0x057a
    PAL spy_palette_fade_in_febe
    rjmp .Le857
.Le849:
    clr r16
.Le849_loop:
    movw r26,r14
    subi r26,lo8(-0x8c)
    sbci r27,hi8(-0x8c)
    add r26,r16
    adc r27,r1
    st X,r1
    inc r16
    cpi r16,16
    brne .Le849_loop
    jmp .Lok
.Le857:
    clr r20
    DWRITE 0x07e2
    clr r16
.Le85e:
    cpi r16,22
    JEQ .Le887
    call .Le8ce
    GUARD
    cpi r16,10
    brne .Le86c
    call .Le8f2
    GUARD
.Le86c:
    cpi r16,9
    brne .Le877
    ZGET r18,0x67
    subi r18,lo8(-0x90)
    ZSET 0x67,r18
.Le877:
    call .Le895
    GUARD
    call .Le91d
    GUARD
    call .Le895
    GUARD
    inc r16
    call .Le89e
    GUARD
    rjmp .Le85e
.Le887:
    GFX 7
    ldi r20,0x30
    SCALL spy_ending_wait_ea82
    GUARD
    PAL spy_view_toggle_cc77
    jmp .Lok
.Le895:
    cpi r16,9
    JNE .Lok
    PAL spy_view_toggle_cc77
    jmp .Lok
.Le89e:
    cpi r16,13
    breq .Le8b2
    cpi r16,14
    breq .Le8bc
    cpi r16,19
    breq .Le8ca
    cpi r16,21
    JEQ .Le9f5
    jmp .Lok
.Le8b2:
    ldi r18,16
    ZSET 0xdd,r18
    ldi r20,1
    DWRITE 0x07e2
    jmp .Lok
.Le8bc:
    GFX 7
    ldi r20,0x30
    DWRITE 0x0567
    PAL spy_palette_submit_c58e
    jmp .Lok
.Le8ca:
    rjmp .Lffb8
.Le8ce:
    cpi r16,0
    breq .Le8ce_first
    cpi r16,14
    JNE .Lok
    ldi r18,15
    rjmp .Le8db
.Le8ce_first:
    ldi r18,0xe8
.Le8db:
    ZSET 0x67,r18
    ZGET r18,0xbb
    tst r18
    ldi r18,0x62
    breq .Le8e8
    ldi r18,0xca
.Le8e8:
    ZSET 0x68,r18
    cpi r16,14
    JNE .Lok
    PAL spy_view_toggle_cc77
    jmp .Lok
.Le8f2:
    GFX 7
    ldi r20,0x50
    SCALL spy_ending_wait_ea82
    GUARD
    ZGET r18,0xe2
    tst r18
    brne .Le903
    call .Lff6f
    GUARD
.Le903:
    ldi r20,0xd2
    SCALL spy_ending_wait_ea82
    GUARD
    call .Lffc1
    GUARD
    ldi r18,64
    ZSET 0x67,r18
    ZGET r18,0xbb
    tst r18
    ldi r18,0x47
    breq .Le91a
    ldi r18,0xaf
.Le91a:
    ZSET 0x68,r18
    jmp .Lok
.Le91d:
    call .Le9da
    GUARD
    cpi r16,4
    brne .Le92e
    GFX 7
    ldi r20,0x50
    SCALL spy_ending_wait_ea82
    GUARD
.Le92e:
    READ 0xea89,r16
    mov r20,r24
    DWRITE 0x07b7
    READ 0xea9f,r16
    mov r20,r24
    DWRITE 0x07b8
    READ 0xeab5,r16
    ZSET 0x8e,r24
    READ 0xeacb,r16
    ZSET 0x94,r24
    READ 0xeae1,r16
    ZSET 0x92,r24
    READ 0xeaf7,r16
    ZSET 0x93,r24
    READ 0xeb0d,r16
    ZSET 0x95,r24
    READ 0xeb23,r16
    ZSET 0x98,r24
    READ 0xeb39,r16
    ZSET 0x9a,r24
.Le961:
    clr r17
.Le963:
    tst r17
    JNE .Lok
    ZGET r18,0x90
    READ 0x07b7,r18
    mov r18,r24
    ZGET r19,0xbb
    tst r19
    breq .Le993
    cpi r18,0xb8
    breq .Le990
    cpi r18,0xc6
    breq .Le990
    cpi r18,0xc8
    breq .Le990
    cpi r18,0xd2
    breq .Le990
    cpi r18,0xd4
    breq .Le990
    cpi r18,0xd6
    breq .Le990
    subi r18,lo8(-29)
    rjmp .Le993
.Le990:
    inc r18
.Le993:
    ZSET 0x69,r18
    PAL spy_source_draw_8a19
    call .Lea3d
    GUARD
    call .Lea64
    GUARD
    ZGET r18,0x95
    ZGET r19,0x8f
    add r19,r18
    mov r13,r1
    adc r13,r1
    ZSET 0x8f,r19
    ZGET r18,0x90
    add r18,r13
    ZSET 0x90,r18
    ZGET r18,0x98
    ZGET r19,0x96
    add r19,r18
    mov r13,r1
    adc r13,r1
    ZSET 0x96,r19
    ZGET r18,0x97
    add r18,r13
    ZSET 0x97,r18
    call .Le9c9
    GUARD
    call .Lea01
    GUARD
    GFX 7
    rjmp .Le963
.Le9c9:
    ZGET r18,0x8e
    ZGET r19,0x90
    cp r18,r19
    brmi .Le9d0
    jmp .Lok
.Le9d0:
    call .Le9da
    GUARD
    ZSET 0x8f,r1
    ZSET 0x90,r1
    jmp .Lok
.Le9da:
    cpi r16,1
    breq .Le9ef
    cpi r16,5
    breq .Le9ef
    cpi r16,7
    breq .Le9ef
    cpi r16,20
    breq .Le9fb
    cpi r16,21
    JEQ .Le9f5
    jmp .Lok
.Le9ef:
    ldi r20,8
    rjmp .Leffect
.Le9f5:
    ldi r20,4
.Leffect:
    PAL spy_effect_start_cd3d
    jmp .Lok
.Le9fb:
    ldi r20,1
    PAL spy_direct_audio_d145
    jmp .Lok
.Lea01:
    ZGET r18,0x97
    ZGET r19,0x99
    cp r18,r19
    JEQ .Lok
    ZSET 0x99,r18
    ZGET r18,0x92
    ZGET r19,0x67
    add r19,r18
    ZSET 0x67,r19
    call .Lea27
    GUARD
    ZGET r18,0x94
    dec r18
    ZSET 0x94,r18
    tst r18
    JNE .Lok
    ZSET 0x96,r1
    ZSET 0x97,r1
    ZSET 0x99,r1
    call .Le9d0
    GUARD
    ldi r17,1
    jmp .Lok
.Lea27:
    ZGET r18,0x9a
    ZGET r19,0x9b
    add r19,r18
    mov r13,r1
    adc r13,r1
    ZSET 0x9b,r19
    tst r13
    JEQ .Lok
    ZGET r18,0x93
    ZGET r19,0x68
    add r19,r18
    ZSET 0x68,r19
    ZSET 0x9b,r1
    jmp .Lok
.Lea3d:
    cpi r16,8
    JNE .Lok
    ZGET r18,0x69
    ZGET r19,0xbb
    tst r19
    brne .Lea4e
    subi r18,lo8(-29)
    rjmp .Lea51
.Lea4e:
    subi r18,29
.Lea51:
    ZSET 0x69,r18
    ZGET r12,0x67
    mov r18,r12
    subi r18,lo8(-0x90)
    ZSET 0x67,r18
    PAL spy_source_draw_8a19
    ZSET 0x67,r12
    clr r17
    jmp .Lok
.Lea64:
    cpi r16,4
    SJMI .Lok
    cpi r16,9
    SJPL .Lok
    ldi r18,0x42
    cpi r16,4
    breq .Lea78
    cpi r16,6
    brne .Lea7a
.Lea78:
    ldi r18,0x5a
.Lea7a:
    ZSET 0x69,r18
    PAL spy_source_draw_8a19
    jmp .Lok
.Leb4f:
    ldi r18,0xc6
    ZSET 0x8c,r18
    ldi r18,0xeb
    ZSET 0x8d,r18
    clr r16
.Leb5b:
    ldi r18,2
    ZSET 0x6c,r18
    ZGET r18,0xbb
    tst r18
    ldi r19,0
    ldi r18,2
    breq .Leb75
    ldi r19,1
    ldi r18,15
.Leb75:
    add r18,r16
    ZSET 0x6d,r18
    ZSET 0x6e,r19
    call .Lebad
    GUARD
    GFX 14
    inc r16
    cpi r16,13
    brne .Leb5b
    ldi r18,6
    ZSET 0x6c,r18
    ZGET r18,0xbb
    tst r18
    ldi r18,3
    breq .Leb94
    ldi r18,16
.Leb94:
    ZSET 0x6d,r18
    ldi r18,0x3f
    ZSET 0x6e,r18
    ldi r18,0xed
    ZSET 0x6f,r18
    ldi r18,3
    ZSET 0x70,r18
    GFX 16
    GFX 10
    jmp .Lok
.Lebad:
    ZGET r18,0x8d
    ZSET 0x70,r18
    ZGET r18,0x8c
    ZSET 0x6f,r18
    ldi r19,29
    add r18,r19
    mov r13,r1
    adc r13,r1
    ZSET 0x8c,r18
    ZGET r18,0x8d
    add r18,r13
    ZSET 0x8d,r18
    jmp .Lok

/* Original result labels and byte-oriented elapsed-time conversion. */
.Lfbeb:
    call .Lfdf2
    GUARD
    call .Lfbfa
    GUARD
    call .Lfc0e
    GUARD
    call .Lfc34
    GUARD
    ZGET r16,0x1c
    jmp .Lok
.Lfbfa:
    ZGET r18,0xbb
    ZSET 0x1c,r18
    tst r18
    ldi r18,20
    breq .Lfc0b
    ldi r18,7
.Lfc0b:
    ZSET 0xec,r18
    jmp .Lok
.Lfc0e:
    ldi r18,10
    ZSET 0xeb,r18
    ldi r22,lo8(0xfbe0)
    ldi r23,hi8(0xfbe0)
    call .Lcopy_label
    ldi r18,255
    ZSET 0x12,r18
    ZGET r18,0x5d
    subi r18,lo8(-0x31)
    ZSET 0x13,r18
    ldi r18,0x80
    ZSET 0x14,r18
    rjmp .Lfd1a
.Lcopy_label:
    clr r13
.Lcopy_label_next:
    call spy_data_read
    movw r26,r14
    subi r26,lo8(-0x0d)
    sbci r27,hi8(-0x0d)
    add r26,r13
    adc r27,r1
    st X,r24
    cpi r24,0x80
    breq .Lcopy_label_done
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    inc r13
    rjmp .Lcopy_label_next
.Lcopy_label_done:
    ret
.Lfc34:
    ldi r22,lo8(0xfbe6)
    ldi r23,hi8(0xfbe6)
    call .Lcopy_label
    ldi r18,255
    ZSET 0x11,r18
    ZSET 0x12,r18
    clr r13
.Lfc4d:
    ldi r22,lo8(0x0400)
    ldi r23,hi8(0x0400)
    ZGET r18,0x1c
    tst r18
    breq .Lfc_clock
    subi r22,lo8(-6)
    sbci r23,hi8(-6)
.Lfc_clock:
    add r22,r13
    adc r23,r1
    call spy_data_read
    movw r26,r14
    subi r26,lo8(-0x13)
    sbci r27,hi8(-0x13)
    add r26,r13
    adc r27,r1
    st X,r24
    inc r13
    mov r18,r13
    cpi r18,5
    brne .Lfc4d
    call .Lfc6e
    ldi r18,0x80
    ZSET 0x18,r18
    rjmp .Lfd1a
.Lfc6e:
    ldi r18,0x6a
    ZGET r19,0x17
    sub r18,r19
    cpi r18,0x3a
    brne .Lfc79
    ldi r18,0x30
.Lfc79:
    ZSET 0x17,r18
    ldi r18,0x65
    ZGET r19,0x16
    sub r18,r19
    ZSET 0x16,r18
    ZGET r18,0x17
    cpi r18,0x30
    brne .Lfc8a
    ZGET r18,0x16
    inc r18
    ZSET 0x16,r18
.Lfc8a:
    DREAD 0x07af
    cpi r24,2
    breq .Lfca9
    ZGET r13,0x5d
    lsl r13
    READ 0x8331,r13
    subi r24,0x30
    ZSET 0x1b,r24
    inc r13
    READ 0x8331,r13
    subi r24,0x30
    ZSET 0x19,r24
    rjmp .Lfcb1
.Lfca9:
    ldi r18,1
    ZSET 0x1b,r18
    ldi r18,5
    ZSET 0x19,r18
.Lfcb1:
    ZGET r18,0x19
    ZGET r19,0x1b
.Lfcb5:
    subi r18,lo8(-10)
    dec r19
    brne .Lfcb5
    ZSET 0x19,r18
    ZGET r18,0x14
    subi r18,0x30
    ZSET 0x1a,r18
    ZGET r19,0x13
    subi r19,0x30
.Lfccc:
    subi r18,lo8(-10)
    dec r19
    brne .Lfccc
    ZSET 0x1a,r18
    ZGET r18,0x17
    cpi r18,0x30
    brne .Lfce3
    ZGET r18,0x16
    cpi r18,0x30
    breq .Lfce5
.Lfce3:
    ZGET r18,0x1a
    inc r18
    ZSET 0x1a,r18
.Lfce5:
    ZGET r18,0x16
    cpi r18,0x36
    brne .Lfcf1
    ldi r18,0x30
    ZSET 0x16,r18
    ZGET r18,0x1a
    dec r18
    ZSET 0x1a,r18
.Lfcf1:
    ZGET r18,0x19
    ZGET r19,0x1a
    sub r18,r19
    ZSET 0x19,r18
    ZSET 0x13,r1
    ZSET 0x14,r1
.Lfd00:
    subi r18,10
    brmi .Lfd0a
    ZGET r19,0x13
    inc r19
    ZSET 0x13,r19
    rjmp .Lfd00
.Lfd0a:
    subi r18,lo8(-10)
    subi r18,lo8(-0x30)
    ZSET 0x14,r18
    ZGET r18,0x13
    subi r18,lo8(-0x30)
    ZSET 0x13,r18
    jmp .Lok
.Lfd1a:
    ZSET 0x70,r1
    ldi r18,0x0d
    ZSET 0x6f,r18
    ldi r18,2
    ZSET 0x6e,r18
    ZGET r18,0xec
    ZSET 0x6d,r18
    ZGET r18,0xeb
    ZSET 0x6c,r18
    GFX 14
    ZGET r18,0xec
    inc r18
    ZSET 0xec,r18
    inc r18
    ZSET 0xec,r18
    inc r18
    ZSET 0xec,r18
    jmp .Lok
.Lfdc0:
    ZGET r18,0xbb
    tst r18
    ldi r20,26
    breq .Lfdca
    ldi r20,13
.Lfdca:
    call .Lfddb
    ldi r18,0xe6
    ZSET 0x6f,r18
    ldi r18,0xfd
    ZSET 0x70,r18
    GFX 14
    jmp .Lok
.Lfddb:
    ZSET 0x6d,r20
    ldi r18,10
    ZSET 0x6c,r18
    ldi r18,2
    ZSET 0x6e,r18
    jmp .Lok
.Lfdf2:
    ZGET r18,0xbb
    tst r18
    ldi r20,17
    breq .Lfdfc
    ldi r20,4
.Lfdfc:
    call .Lfddb
    DREAD 0x07af
    mov r13,r24
    lsl r13
    ZGET r18,0xe2
    tst r18
    breq .Lfe08
    ldi r18,6
    mov r13,r18
.Lfe08:
    READ 0xfe1d,r13
    ZSET 0x6f,r24
    READ 0xfe1e,r13
    ZSET 0x70,r24
    GFX 14
    jmp .Lok

/* Direct ending noise register requests, including the source fade tick. */
.Lff6f:
    ldi r20,10
    IWRITE 0x4015
    ldi r20,0x3f
    DWRITE 0x07e3
    IWRITE 0x4004
    ldi r20,0xee
    IWRITE 0x4005
    ldi r20,255
    IWRITE 0x4006
    IWRITE 0x4007
    ldi r20,0x3f
    IWRITE 0x400c
    DWRITE 0x07e3
    ldi r20,15
    IWRITE 0x400e
    clr r20
    IWRITE 0x400f
    jmp .Lok
.Lff9e:
    DREAD 0x07e2
    tst r24
    JEQ .Lok
    ZGET r18,0xdd
    tst r18
    JNE .Lok
    DREAD 0x07e3
    mov r20,r24
    dec r20
    DWRITE 0x07e3
    IWRITE 0x4004
    IWRITE 0x400c
    ldi r18,16
    ZSET 0xdd,r18
    jmp .Lok
.Lffb8:
    clr r20
    DWRITE 0x07e2
    IWRITE 0x4015
    jmp .Lok
.Lffc1:
    ldi r20,0x7e
    IWRITE 0x4005
.Lok:
    clr r24
    ret

/* Post-instruction source-work contract is the same as $F11D's callback.
 * The test adapter services video-only waits at declared poll boundaries;
 * production elapsed time, NMI/audio and scheduling remain unfinished. */
.macro WORK pc,cycles
    ldi r22,lo8(\pc)
    ldi r23,hi8(\pc)
    ldi r20,\cycles
    mov r24,r17
    call spy_work_instruction
    GUARD
.endm
.section .text.spy_ending_wait,"ax",@progbits
.Lea82:
    ZSET 0x84,r17
    WORK 0xea82,3
.Lea84:
    ZGET r17,0x84
    WORK 0xea84,3
    tst r17
    breq .Lea86_done
    WORK 0xea86,3
    rjmp .Lea84
.Lea86_done:
    WORK 0xea86,2
    WORK 0xea88,6
    clr r24
    ret
