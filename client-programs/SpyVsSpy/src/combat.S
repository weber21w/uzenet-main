/* Original combat $A606..$A864, native AVR assembly.
 * r25:r24=loaded source ZP; actor r22=$00/$20; r24=status.
 * Preserve r2-r17/Y/r1=0. Source subtraction-N tests and actor order matter.
 * Source work/NMI scheduling and complete gameplay integration are separate.
 */
#include "source_abi.h"
.macro CPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
.endm
.macro ACTOR
    movw r28,r14
    add r28,r16
    adc r29,r1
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
SPUBLIC spy_combat_both_a606,.Lboth
CPUBLIC spy_combat_actor_a60d,.Lactor
CPUBLIC spy_combat_start_a621,.Lstart
CPUBLIC spy_combat_side_a649,.Lside
CPUBLIC spy_combat_bare_a66f,.Lbare
CPUBLIC spy_combat_weapon15_a685,.Lweapon15
CPUBLIC spy_combat_weapon14_a69b,.Lweapon14
CPUBLIC spy_combat_request_a6b1,.Lrequest
CPUBLIC spy_combat_hit_a6b7,.Lhit
SPUBLIC spy_combat_vertical_a6eb,.Lvertical
SPUBLIC spy_combat_reach_a709,.Lreach
SPUBLIC spy_combat_horizontal_a730,.Lhorizontal
CPUBLIC spy_combat_hurt_a749,.Lhurt
CPUBLIC spy_combat_recoil_a785,.Lrecoil
CPUBLIC spy_combat_reset_a793,.Lreset
CPUBLIC spy_combat_damage_a7a2,.Ldamage
CPUBLIC spy_combat_amount_a7e0,.Lamount
CPUBLIC spy_combat_phase_a803,.Lphase
CPUBLIC spy_combat_arm_a80d,.Larm
CPUBLIC spy_combat_strike_a828,.Lstrike
CPUBLIC spy_combat_release_a841,.Lrelease
CPUBLIC spy_combat_knockout_a858,.Lknockout

.section .text.spy_combat,"ax",@progbits
.Lboth:
    clr r16
    call .Lactor
    GUARD
    ldi r16,32
.Lactor:
    ldi r22,lo8(0x0422)
    ldi r23,hi8(0x0422)
    add r22,r16
    adc r23,r1
    call spy_data_read
    sbrc r24,7
    rjmp .Lok
    call .Lstart
    GUARD
    call .Lhit
    call .Lhurt
    GUARD
    rjmp .Lphase
.Lstart:
    ACTOR
    ldd r18,Y+0x34
    sbrs r18,0
    rjmp .Lok
    andi r18,0xfe
    std Y+0x34,r18
    ldd r18,Y+0x29
    cpi r18,15
    breq .Lweapon15
    cpi r18,14
    breq .Lweapon14
    rjmp .Lbare
.Lside:
    ZGET r18,0x1e
    ZGET r19,0x3e
    tst r16
    breq .Lside_upper
    sub r19,r18
    mov r18,r19
    rjmp .Lside_sign
.Lside_upper:
    sub r18,r19
.Lside_sign:
    ldi r22,0
    brmi .Lside_store
    ldi r22,1
.Lside_store:
    ZSET 0x8c,r22
    rjmp .Lok
.Lbare:
    call .Lside
    ldi r18,5
    ldi r17,4
    rjmp .Lattack
.Lweapon15:
    call .Lside
    ldi r18,9
    ldi r17,16
    rjmp .Lattack
.Lweapon14:
    call .Lside
    ldi r18,7
    ldi r17,8
.Lattack:
    ZGET r19,0x8c
    add r18,r19
    ZSET 0x8d,r18
    call .Lrequest
    GUARD
    ACTOR
    ldd r18,Y+0x26
    andi r18,0xe3
    or r18,r17
    std Y+0x26,r18
    rjmp .Lok
.Lrequest:
    ZSET 0x8c,r16
    SCALL spy_action_request_fa47
    ret
.Lhit:
    ACTOR
    ldd r18,Y+0x34
    sbrs r18,1
    rjmp .Lok
    andi r18,0xfd
    std Y+0x34,r18
    ldd r18,Y+0x26
    andi r18,0x1c
    ZSET 0x8c,r18
    ZSET 0x8d,r1
    call .Lvertical
    call .Lreach
    ACTOR
    ldd r18,Y+0x26
    ZGET r19,0x8d
    andi r19,3
    cpi r19,3
    breq .Lhit_set
    andi r18,0xdf
    rjmp .Lhit_store
.Lhit_set:
    ori r18,0x20
.Lhit_store:
    std Y+0x26,r18
    rjmp .Lok
.Lvertical:
    ZGET r18,0x1f
    ZGET r19,0x3f
    subi r18,5
    sub r18,r19
    brpl .Lvertical_false
    ZGET r18,0x1f
    subi r18,lo8(-4)
    sub r18,r19
    brmi .Lvertical_false
    ldi r18,1
    rjmp .Lvertical_store
.Lvertical_false:
    clr r18
.Lvertical_store:
    ZSET 0x8d,r18
    rjmp .Lok
.Lreach:
    ZGET r18,0x8c
    cpi r18,4
    breq .Lreach_short
    cpi r18,8
    breq .Lreach_long
    cpi r18,16
    SJNE .Lok
    ldi r18,24
    rjmp .Lreach_store
.Lreach_short:
    ldi r18,16
    rjmp .Lreach_store
.Lreach_long:
    ldi r18,32
.Lreach_store:
    ZSET 0x8e,r18
.Lhorizontal:
    ZGET r18,0x1e
    ZGET r19,0x3e
    ZGET r20,0x8e
    sub r18,r20
    sub r18,r19
    SJPL .Lok
    ZGET r18,0x1e
    add r18,r20
    sub r18,r19
    SJMI .Lok
    ZGET r18,0x8d
    ori r18,2
    ZSET 0x8d,r18
    rjmp .Lok
.Lhurt:
    call .Lother
    ldd r18,Y+0x26
    sbrs r18,5
    rjmp .Lok
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    call .Lrecoil
    call .Ldamage
    GUARD
    ZSET 0xbb,r16
    SCALL spy_health_bar_882b
    GUARD
    call .Lother
    ldd r18,Y+0x26
    andi r18,0xdf
    std Y+0x26,r18
    ACTOR
    ldd r18,Y+0x34
    andi r18,0x3c
    std Y+0x34,r18
    rjmp .Lok
.Lrecoil:
    call .Lreset
    call .Lside
    ZGET r18,0x8c
    subi r18,lo8(-11)
    ACTOR
    std Y+0x37,r18
    rjmp .Lok
.Lreset:
    ACTOR
    std Y+0x2e,r1
    std Y+0x2f,r1
    std Y+0x30,r1
    ldd r18,Y+0x34
    andi r18,0x3c
    std Y+0x34,r18
    rjmp .Lok
.Ldamage:
    call .Lamount
    ACTOR
    ZGET r18,0x8c
    ldd r19,Y+0x38
    mov r20,r18
    sub r20,r19
    brpl .Llethal
    sub r19,r18
    std Y+0x38,r19
    rjmp .Lok
.Llethal:
    std Y+0x38,r1
    call .Lknockout
    ZGET r18,0x2a
    ZGET r19,0x4a
    or r18,r19
    sbrs r18,0
    rjmp .Lok
    ACTOR
    std Y+0x2a,r1
    call .Lother
    ldi r18,1
    std Y+0x2a,r18
    ZGET r18,0xe5
    ZSET 0x0d,r18
    tst r16
    breq .Ltransfer_lower
    SCALL spy_documents_upper_88b7
    ret
.Ltransfer_lower:
    SCALL spy_documents_lower_88bc
    ret
.Lamount:
    call .Lother
    ldd r18,Y+0x29
    tst r18
    breq .Lamount_bare
    cpi r18,14
    breq .Lamount_weapon14
    DREAD 0xa605
    rjmp .Lamount_store
.Lamount_bare:
    DREAD 0xa603
    rjmp .Lamount_store
.Lamount_weapon14:
    DREAD 0xa604
.Lamount_store:
    ZSET 0x8c,r24
    rjmp .Lok
.Lother:
    movw r28,r14
    tst r16
    brne .Lother_done
    adiw r28,32
.Lother_done:
    ret
.Lphase:
    call .Lrelease
    call .Lstrike
    rjmp .Larm
.Larm:
    ZGET r18,0x8b
    tst r18
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    ldd r18,Y+0x34
    sbrc r18,7
    rjmp .Lok
    ori r18,0x81
    std Y+0x34,r18
    rjmp .Lok
.Lstrike:
    ACTOR
    ldd r18,Y+0x2e
    cpi r18,2
    SJNE .Lok
    ldd r18,Y+0x34
    sbrs r18,7
    rjmp .Lok
    sbrc r18,6
    rjmp .Lok
    ori r18,0x42
    std Y+0x34,r18
    rjmp .Lok
.Lrelease:
    ACTOR
    ldd r18,Y+0x34
    sbrs r18,6
    rjmp .Lok
    ldd r19,Y+0x37
    tst r19
    SJNE .Lok
    andi r18,0x38
    std Y+0x34,r18
    ldd r18,Y+0x26
    andi r18,0xfe
    std Y+0x26,r18
    rjmp .Lok
.Lknockout:
    ACTOR
    ldi r18,25
    std Y+0x37,r18
    std Y+0x2e,r1
    std Y+0x2f,r1
    std Y+0x30,r1
.Lok:
    clr r24
    ret
