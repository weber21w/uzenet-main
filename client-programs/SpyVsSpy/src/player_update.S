/* Original scripted inputs, movement inhibition and player collision rules.
 * Native AVR state effects, not a 6502 register/flag interpreter.
 * r25:r24 = loaded source ZP, r22 = actor offset $00/$20 for actor entries.
 * Return r24=0 (2 for unsupported source data I/O); preserve r2-r17/Y, r1=0.
 * Original addresses identify each translation. Source/NMI work time remains
 * the scheduler's responsibility. All tables come from cached source PRG.
 */
#include "source_abi.h"
#include "state_access.h"
.macro PPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
.endm
.macro PLAYER_PTR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm
.macro PAGE4_GET reg,offset
    SPY_STATE_PTR r26,r27,0x400+(\offset)
    add r26,r16
    adc r27,r1
    ld \reg,X
.endm
.macro PAGE4_SET offset,reg
    SPY_STATE_PTR r26,r27,0x400+(\offset)
    add r26,r16
    adc r27,r1
    st X,\reg
.endm
.macro PJEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro DATA_GUARD
    tst r25
    breq .Ldata_ok\@
    ldi r24,2
    ret
.Ldata_ok\@:
.endm
SPUBLIC spy_scripts_8e38,.Lscripts
PPUBLIC spy_script_start_8e3f,.Lscript_start
PPUBLIC spy_script_step_8e68,.Lscript_step
PPUBLIC spy_script_pointer_8eac,.Lscript_pointer
SPUBLIC spy_motion_inhibit_a5ea,.Linhibit_both
PPUBLIC spy_motion_inhibit_a5f1,.Linhibit
SPUBLIC spy_players_overlap_f13c,.Loverlap_both
PPUBLIC spy_player_overlap_f145,.Loverlap
PPUBLIC spy_candidate_overlap_f17a,.Lcandidate_overlap
PPUBLIC spy_overlap_bounds_f191,.Lbounds
PPUBLIC spy_overlap_test_f1ac,.Linside
PPUBLIC spy_overlap_reject_f1f9,.Lreject
SPUBLIC spy_music_idle_9bfa,.Lmusic_idle

.section .text.spy_player_update,"ax",@progbits
/* $8E38..$8EC9: two actors, exact request/start/remaining/terminator order. */
.Lscripts:
    clr r16
    call .Lscript_start
    tst r24
    SJNE .Lreturn
    ldi r16,32
.Lscript_start:
    PLAYER_PTR
    ldd r18,Y+0x1d
    andi r18,0x8f
    cpi r18,0x81
    SJNE .Lsuccess
    PAGE4_GET r18,0x26
    tst r18
    brne .Lscript_step
    PAGE4_GET r18,0x1a
    tst r18
    PJEQ .Lsuccess
    PAGE4_SET 0x26,r18
    PAGE4_SET 0x27,r1
    PAGE4_SET 0x28,r1
    PAGE4_SET 0x29,r1
.Lscript_step:
    PAGE4_GET r18,0x29
    tst r18
    brne .Lscript_emit
    call .Lscript_pointer
    tst r24
    SJNE .Lreturn
    call .Lscript_record
    DATA_GUARD
    PAGE4_SET 0x28,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    DATA_GUARD
    PAGE4_SET 0x29,r24
    PAGE4_GET r18,0x27
    inc r18
    PAGE4_SET 0x27,r18
.Lscript_emit:
    PAGE4_GET r18,0x28
    ldi r22,lo8(0x8eca)
    ldi r23,hi8(0x8eca)
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r16
    brne .Lscript_pad2
    ZSET 0x6a,r24
    rjmp .Lscript_duration
.Lscript_pad2:
    ZSET 0x6b,r24
.Lscript_duration:
    PAGE4_GET r18,0x29
    dec r18
    PAGE4_SET 0x29,r18
    tst r18
    SJNE .Lsuccess
    PAGE4_SET 0x28,r1
    call .Lscript_pointer
    tst r24
    SJNE .Lreturn
    call .Lscript_record
    DATA_GUARD
    cpi r24,0x80
    SJNE .Lsuccess
    PAGE4_SET 0x26,r1
    PAGE4_SET 0x1a,r1
.Lsuccess:
    clr r24
.Lreturn:
    ret
.Lscript_pointer:
    PAGE4_GET r18,0x26
    lsl r18                    /* source ASL wraps before the indexed read */
    ldi r22,lo8(0x8ed1)
    ldi r23,hi8(0x8ed1)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x8c,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x8d,r24
    clr r24
    ret
.Lscript_record:
    PAGE4_GET r18,0x27
    lsl r18                    /* eight-bit Y = record index * 2 */
    ZGET r22,0x8c
    ZGET r23,0x8d
    add r22,r18
    adc r23,r1
    jmp spy_data_read

/* $A5EA/$A5F1: a nonzero action state inhibits both pending motion bits. */
.Linhibit_both:
    clr r16
    call .Linhibit
    ldi r16,32
.Linhibit:
    PLAYER_PTR
    ldd r18,Y+0x37
    tst r18
    PJEQ .Lsuccess
    ldd r18,Y+0x26
    andi r18,0xfc
    std Y+0x26,r18
    rjmp .Lsuccess

/* $F13C..$F211: current overlap followed by candidate overlap. Original
 * BMI tests inspect bit7 of an eight-bit subtraction, not N xor V. */
.Loverlap_both:
    ZSET 0xe8,r1
    clr r16
    call .Loverlap
    ldi r16,32
.Loverlap:
    ZGET r18,0x8b
    tst r18
    PJEQ .Lsuccess
    PLAYER_PTR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lsuccess
    ldd r18,Y+0x25
    sbrs r18,5
    rjmp .Lsuccess
    call .Lbounds
    push r16
    ldi r18,32
    eor r16,r18
    call .Linside
    pop r16
    ZGET r18,0x90
    cpi r18,15
    SJNE .Lsuccess
    call .Lcandidate_overlap
    ZGET r18,0x90
    cpi r18,15
    PJEQ .Lsuccess
    rjmp .Lreject
.Lcandidate_overlap:
    subi r16,lo8(-2)
    call .Lbounds
    push r16
    ldi r18,32
    eor r16,r18
    call .Linside
    pop r16
    subi r16,2
    rjmp .Lsuccess
.Lbounds:
    PLAYER_PTR
    ldd r18,Y+0x1e
    subi r18,6
    ZSET 0x8c,r18
    subi r18,lo8(-12)
    ZSET 0x8d,r18
    ldd r18,Y+0x1f
    subi r18,3
    ZSET 0x8e,r18
    subi r18,lo8(-6)
    ZSET 0x8f,r18
    rjmp .Lsuccess
.Linside:
    ZSET 0x90,r1
    PLAYER_PTR
    ldd r18,Y+0x1e
    ZGET r19,0x8c
    sub r18,r19
    brmi .Linside_right
    ldi r18,1
    ZSET 0x90,r18
.Linside_right:
    ZGET r18,0x8d
    ldd r19,Y+0x1e
    sub r18,r19
    brmi .Linside_top
    ZGET r18,0x90
    ori r18,2
    ZSET 0x90,r18
.Linside_top:
    ldd r18,Y+0x1f
    ZGET r19,0x8e
    sub r18,r19
    brmi .Linside_bottom
    ZGET r18,0x90
    ori r18,4
    ZSET 0x90,r18
.Linside_bottom:
    ZGET r18,0x8f
    ldd r19,Y+0x1f
    sub r18,r19
    SJMI .Lsuccess
    ZGET r18,0x90
    ori r18,8
    ZSET 0x90,r18
    rjmp .Lsuccess
.Lreject:
    PLAYER_PTR
    ldd r18,Y+0x20
    std Y+0x1e,r18
    ldd r18,Y+0x21
    std Y+0x1f,r18
    ldd r18,Y+0x25
    andi r18,0xdf
    std Y+0x25,r18
    ldi r18,1
    ZSET 0xe8,r18
    rjmp .Lsuccess

/* $9BFA: source music initialization only; waveform/NMI audio is separate. */
.Lmusic_idle:
    ZGET r18,0xd3
    andi r18,15
    SJNE .Lsuccess
    movw r24,r14
    clr r20
    jmp spy_music_start_cd33
