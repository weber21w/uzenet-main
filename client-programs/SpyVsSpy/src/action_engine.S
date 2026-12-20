/* Original action/animation engine $A333..$A5D3, native AVR.
 * Script/record tables are original game data, not CPU opcodes.
 * r25:r24=loaded ZP; entries encode their source actor; $DA5C takes r22.
 * r24=status. Preserve r2-r17/Y/r1=0. Full work/NMI timing is separate.
 */
#include "source_abi.h"
.macro EPUBLIC name,target,actor
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    ldi r16,\actor
    call \target
    SLEAVE
.endm
.macro ACTOR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm
.macro FIELD offset,delta
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    tst r16
    breq .Lfield_done\@
    adiw r26,\delta
.Lfield_done\@:
.endm
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro JZERO target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
SPUBLIC spy_actions_both_a333,.Lboth
EPUBLIC spy_action_upper_a340,.Lrun,0
EPUBLIC spy_action_lower_a425,.Lrun,32
EPUBLIC spy_action_chain_upper_a368,.Lchain,0
EPUBLIC spy_action_chain_lower_a44d,.Lchain,32
EPUBLIC spy_action_finish_upper_a39d,.Lfinish,0
EPUBLIC spy_action_finish_lower_a482,.Lfinish,32
EPUBLIC spy_action_cache_upper_a3aa,.Lcache,0
EPUBLIC spy_action_cache_lower_a48f,.Lcache,32
EPUBLIC spy_action_script_upper_a3c0,.Lscript,0
EPUBLIC spy_action_script_lower_a4a5,.Lscript,32
EPUBLIC spy_action_record_upper_a3d3,.Lrecord,0
EPUBLIC spy_action_record_lower_a4b8,.Lrecord,32
EPUBLIC spy_action_copy_upper_a3e1,.Lcopy,0
EPUBLIC spy_action_copy_lower_a4c6,.Lcopy,32
EPUBLIC spy_action_sound_upper_a3f2,.Lsound,0
EPUBLIC spy_action_sound_lower_a4d7,.Lsound,32
EPUBLIC spy_action_advance_upper_a50a,.Ladvance,0
EPUBLIC spy_action_advance_lower_a57a,.Ladvance,32
EPUBLIC spy_action_move_upper_a536,.Lmove,0
EPUBLIC spy_action_move_lower_a5a6,.Lmove,32
EPUBLIC spy_action_save_upper_a54b,.Lsave,0
EPUBLIC spy_action_save_lower_a5bb,.Lsave,32
EPUBLIC spy_action_dx_upper_a554,.Ldx,0
EPUBLIC spy_action_dx_lower_a5c4,.Ldx,32
EPUBLIC spy_action_dy_upper_a55c,.Ldy,0
EPUBLIC spy_action_dy_lower_a5cc,.Ldy,32
.section .text.spy_boundary_actor_da5c,"ax",@progbits
.global spy_boundary_actor_da5c
spy_boundary_actor_da5c:
    SENTER
    mov r16,r22
    call .Lboundary
    SLEAVE

.section .text.spy_action_engine,"ax",@progbits
.Lboth:
    clr r16
    call .Lrun
    GUARD
    ldi r16,32
    call .Lrun
    GUARD
    clr r16
    call .Ladvance
    GUARD
    ldi r16,32
    rjmp .Ladvance
.Lrun:
    ACTOR
    ldd r18,Y+0x37
    tst r18
    JZERO .Lok
    cpi r18,255
    JZERO .Lok
    cpi r18,254
    JZERO .Lok
    call .Lcache
    call .Lscript
    GUARD
    FIELD 0x9f,2
    ld r22,X+
    ld r23,X
    ACTOR
    ldd r18,Y+0x2e
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Ldata_error
    cpi r24,255
    JZERO .Lchain
    ZSET 0x8c,r24
    call .Lrecord
    GUARD
    call .Lcopy
    GUARD
    ACTOR
    ldd r18,Y+0x2e
    inc r18
    std Y+0x2e,r18
    rjmp .Lsound
.Lchain:
    ACTOR
    ldd r17,Y+0x30
    dec r17
    lsl r17
    ldi r22,lo8(0x9c07)
    ldi r23,hi8(0x9c07)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZSET 0x8c,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x8d,r24
    ZGET r22,0x8c
    ZGET r23,0x8d
    ACTOR
    ldd r18,Y+0x2f
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Ldata_error
    cpi r24,255
    breq .Lchain_end
    std Y+0x37,r24
    ldd r18,Y+0x2f
    inc r18
    std Y+0x2f,r18
    std Y+0x2e,r1
    rjmp .Lrun
.Lchain_end:
    call .Lfinish
    ACTOR
    std Y+0x37,r1
    std Y+0x2e,r1
    std Y+0x2f,r1
    FIELD 0x9d,1
    st X,r1
    rjmp .Lok
.Lfinish:
    FIELD 0x9d,1
    ld r18,X
    cpi r18,25
    SJNE .Lok
    ACTOR
    ldd r18,Y+0x26
    ori r18,0x80
    std Y+0x26,r18
    rjmp .Lok
.Lcache:
    ACTOR
    ldd r18,Y+0x37
    FIELD 0x9d,1
    st X,r18
    ldi r19,255
    std Y+0x37,r19
    ldd r19,Y+0x2e
    tst r19
    SJNE .Lok
    ldd r19,Y+0x2f
    tst r19
    SJNE .Lok
    std Y+0x30,r18
    rjmp .Lok
.Lscript:
    FIELD 0x9d,1
    ld r17,X
    dec r17
    lsl r17
    ldi r22,lo8(0x9d0f)
    ldi r23,hi8(0x9d0f)
    tst r16
    breq .Lscript_base
    subi r22,lo8(-54)
    sbci r23,hi8(-54)
.Lscript_base:
    add r22,r17
    adc r23,r1
    call spy_data_read
    FIELD 0x9f,2
    st X,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    FIELD 0x9f,2
    adiw r26,1
    st X,r24
    rjmp .Lok
.Lrecord_base:
    ldi r22,lo8(0x9f0b)
    ldi r23,hi8(0x9f0b)
    tst r16
    breq .Lrecord_base_done
    subi r22,lo8(-152)
    sbci r23,hi8(-152)
.Lrecord_base_done:
    add r22,r17
    adc r23,r1
    ret
.Lrecord:
    ZGET r17,0x8c
    call .Lrecord_base
    call spy_data_read
    FIELD 0xa3,2
    st X,r24
    inc r17                 /* Source INX wraps independently of base. */
    call .Lrecord_base
    call spy_data_read
    FIELD 0xa3,2
    adiw r26,1
    st X,r24
    rjmp .Lok
.Lcopy:
    clr r17
.Lcopy_loop:
    FIELD 0xa3,2
    ld r22,X+
    ld r23,X
    add r22,r17
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Ldata_error
    FIELD 0xa7,5
    add r26,r17
    adc r27,r1
    st X,r24
    FIELD 0xb1,5
    add r26,r17
    adc r27,r1
    st X,r24
    inc r17
    cpi r17,5
    brne .Lcopy_loop
    rjmp .Lok
.Lsound:
    ACTOR
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lok
    FIELD 0x9d,1
    ld r18,X
    dec r18
    ldi r22,lo8(0x9cf4)
    ldi r23,hi8(0x9cf4)
    add r22,r18
    adc r23,r1
    call spy_data_read
    cpi r24,255
    JZERO .Lok
    ZSET 0x8c,r24
    sbrs r24,4
    rjmp .Ldirect_sound
    mov r18,r24
    andi r18,15
    ZSET 0x8c,r18
    mov r20,r18
    movw r24,r14
    call spy_effect_start_cd3d
    GUARD
    ZGET r18,0x8c
    cpi r18,7
    SJNE .Lok
    ldi r20,3
    rjmp .Ldirect_call
.Ldirect_sound:
    ZGET r20,0x8c
.Ldirect_call:
    movw r24,r14
    call spy_direct_audio_d145
    ret
.Ladvance:
    ACTOR
    ldd r18,Y+0x37
    cpi r18,254
    breq .Lframe
    cpi r18,255
    SJNE .Lok
    FIELD 0xaa,5
    ld r18,X
    tst r18
    breq .Ladvance_move
    dec r18
    st X,r18
    rjmp .Lframe
.Ladvance_move:
    call .Lmove
    GUARD
    FIELD 0xab,5
    ld r18,X
    tst r18
    breq .Ladvance_resume
    dec r18
    st X,r18
    FIELD 0xb4,5
    ld r18,X
    FIELD 0xaa,5
    st X,r18
    rjmp .Lframe
.Ladvance_resume:
    FIELD 0x9d,1
    ld r18,X
    ACTOR
    std Y+0x37,r18
.Lframe:
    FIELD 0xa7,5
    ld r18,X
    ACTOR
    std Y+0x31,r18
    rjmp .Lok
.Lmove:
    call .Lsave
    call .Ldx
    call .Ldy
    FIELD 0x9d,1
    ld r18,X
    cpi r18,26
    SJMI .Lok
    rjmp .Lboundary
.Lsave:
    ACTOR
    ldd r18,Y+0x1e
    std Y+0x20,r18
    ldd r18,Y+0x1f
    std Y+0x21,r18
    rjmp .Lok
.Ldx:
    FIELD 0xa8,5
    ld r18,X
    ACTOR
    ldd r19,Y+0x1e
    add r18,r19
    std Y+0x1e,r18
    rjmp .Lok
.Ldy:
    FIELD 0xa9,5
    ld r18,X
    ACTOR
    ldd r19,Y+0x1f
    add r18,r19
    std Y+0x1f,r18
    rjmp .Lok
/* $DA5C uses two subtraction-N comparisons, not signed-overflow ordering. */
.Lboundary:
    ACTOR
    ldd r18,Y+0x1e
    clr r17
    cpi r18,0x40
    brmi .Lboundary_region
    inc r17
    cpi r18,0x90
    brmi .Lboundary_region
    inc r17
.Lboundary_region:
    ldi r22,lo8(0xdaa6)
    ldi r23,hi8(0xdaa6)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ACTOR
    ldd r18,Y+0x1e
    add r18,r24
    ZSET 0x0d,r18
    subi r22,lo8(-3)
    sbci r23,hi8(-3)
    call spy_data_read
    ACTOR
    ldd r18,Y+0x1f
    add r18,r24
    ZSET 0x11,r18
    mov r20,r18
    tst r17
    breq .Lboundary_left
    cpi r17,1
    breq .Lboundary_middle
    ZGET r18,0x0d
    subi r18,0x50
    rjmp .Lboundary_compare
.Lboundary_left:
    ZGET r19,0x0d
    ldi r18,0x80
    sub r18,r19
    rjmp .Lboundary_compare
.Lboundary_middle:
    ldi r18,0x40
.Lboundary_compare:
    sub r18,r20
    brpl .Lboundary_blocked
    ldd r18,Y+0x1f
    subi r18,lo8(-4)
    cpi r18,0x70
    SJMI .Lok
.Lboundary_blocked:
    ldd r18,Y+0x1d
    ori r18,0x10
    std Y+0x1d,r18
    rjmp .Lok
.Ldata_error:
    ldi r24,1
    ret
.Lok:
    clr r24
    ret
