/* Source object use / item exchange / trap reactions, native AVR.
 * $DCD3..$DDB1 (existing $DD71), $DE2B..$DEB6, $DFF4..$E04F,
 * and complete $9B32..$9B38. r25:r24=loaded ZP, actor r22=$00/$20.
 * Raw A entries take r20; $E041 returns A in r22. r24=status.
 * Preserve r2-r17/Y/r1=0. Work/NMI timing is a separate integration task.
 */
#include "source_abi.h"
.macro IPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    mov r17,r20
    call \target
    SLEAVE
.endm
.macro ACTOR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm
.macro ACALL name
    movw r24,r14
    mov r22,r16
    call \name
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
IPUBLIC spy_item_interact_dcd3,.Linteract
IPUBLIC spy_item_case_dd05,.Lcase
IPUBLIC spy_item_special_dd1a,.Lspecial
IPUBLIC spy_item_held_dd4d,.Lheld
IPUBLIC spy_item_exchange_dd83,.Lexchange
IPUBLIC spy_item_case_merge_dd9c,.Lcase_merge
IPUBLIC spy_item_case_hud_dda2,.Lcase_hud
IPUBLIC spy_item_document_hud_dda6,.Ldocument_hud
IPUBLIC spy_item_trigger_de2b,.Ltrigger
IPUBLIC spy_item_apply_trap_de43,.Lapply_trap
IPUBLIC spy_item_trap_action_de73,.Ltrap_action
IPUBLIC spy_item_disarm_seven_de96,.Ldisarm_seven
IPUBLIC spy_item_disarm_six_dea3,.Ldisarm_six
IPUBLIC spy_item_disarm_deb0,.Ldisarm
SPUBLIC spy_objects_use_dff4,.Lobjects
IPUBLIC spy_object_use_dfff,.Lobject
IPUBLIC spy_object_bit_e041,.Lbit_public
SPUBLIC spy_object_stage_9b32,.Lstage

.section .text.spy_item_interactions,"ax",@progbits
.Linteract:
    ACALL spy_item_read_deed
    GUARD
    mov r18,r22
    andi r18,0xf0
    tst r18
    SJNE .Ltrigger
    ACTOR
    ldd r17,Y+0x2a
    tst r17
    SJNE .Lheld
    ZGET r18,0x8c
    andi r18,15
    JZERO .Lok
    mov r17,r18
    cpi r18,14
    SJPL .Lspecial
    std Y+0x2a,r18
    cpi r18,1
    breq .Lcase
    mov r20,r18
    call .Ldocument
    mov r17,r22
    SCALL spy_item_clear_ddff
    GUARD
    ZSET 0x0d,r17
    call .Ldocument_hud
    GUARD
    ldi r20,13
    rjmp .Leffect
.Lcase:
    ACTOR
    ldi r18,24
    std Y+0x38,r18
    ZSET 0xbb,r16
    SCALL spy_health_bar_882b
    GUARD
    SCALL spy_item_clear_ddff
    GUARD
    call .Lcase_hud
    GUARD
    ldi r20,14
    rjmp .Leffect
.Lspecial:
    ZSET 0x0d,r16
    ZSET 0xbb,r16
    ACTOR
    std Y+0x29,r17
    ldi r18,10
    cpi r17,14
    brne .Lspecial_action
    ldi r18,7
.Lspecial_action:
    ZSET 0x0e,r18
    SCALL spy_item_clear_ddff
    GUARD
    rjmp .Lrequest
.Lheld:
    ZSET 0x8e,r17
    cpi r17,9
    breq .Lset_trap
    cpi r17,10
    breq .Lset_trap
    cpi r17,6
    SJMI .Lheld_small
    rjmp .Lok
.Lset_trap:
    ACTOR
    std Y+0x2a,r1
    ACALL spy_item_trap_ddb2
    ret
.Lheld_small:
    ZGET r18,0x8c
    andi r18,15
    tst r18
    SJNE .Lexchange
    SCALL spy_item_store_twice_ddd2
    GUARD
    ACTOR
    std Y+0x2a,r1
    ACALL spy_item_hud_clear_dd71
    ret
.Lexchange:
    ZGET r18,0x8e
    cpi r18,1
    breq .Lcase_merge
    ZGET r18,0x8c
    andi r18,15
    cpi r18,1
    SJNE .Lok
    ZGET r18,0x8e
    ZSET 0x8c,r18
    ldi r18,1
    ZSET 0x8e,r18
    ACTOR
    std Y+0x2a,r18
.Lcase_merge:
    ACALL spy_inventory_add_deca
    GUARD
    SCALL spy_item_clear_ddff
    GUARD
.Lcase_hud:
    ZGET r18,0xe5
    ZSET 0x0d,r18
.Ldocument_hud:
    tst r16
    brne .Ldocs_lower
    SCALL spy_documents_upper_88b7
    ret
.Ldocs_lower:
    SCALL spy_documents_lower_88bc
    ret
/* $DEDE logical result only; source Y is not part of the native ABI. */
.Ldocument:
    mov r18,r20
    andi r18,15
    cpi r18,2
    brlo .Ldocument_zero
    cpi r18,6
    brsh .Ldocument_zero
    ldi r22,lo8(0xded8)
    ldi r23,hi8(0xded8)
    add r22,r18
    adc r23,r1
    call spy_data_read
    mov r22,r24
    ret
.Ldocument_zero:
    clr r22
    ret
.Ltrigger:
    ACTOR
    ldd r18,Y+0x2a
    tst r18
    JZERO .Lapply_trap
    cpi r18,7
    JZERO .Ldisarm_seven
    cpi r18,6
    JZERO .Ldisarm_six
    SJPL .Lapply_trap
    ZSET 0x0d,r18
    DREAD 0x057e
    ZSET 0x0e,r24
    SCALL spy_item_drop_85ea
    GUARD
.Lapply_trap:
    ACTOR
    std Y+0x2a,r1
    ZSET 0x0d,r16
    ZGET r18,0x8c
    andi r18,0xf0
    cpi r18,0x90
    breq .Ltrap_ninety
    cpi r18,0xa0
    breq .Ltrap_a0
    rjmp .Lok
.Ltrap_ninety:
    ZSET 0xbb,r16
    SCALL spy_view_toggle_cc77
    GUARD
    ACALL spy_item_erase_dfa0
    GUARD
    ldi r22,lo8(0xdec4)
    ldi r23,hi8(0xdec4)
    rjmp .Ltrap_lookup
.Ltrap_a0:
    ZSET 0xbb,r16
    SCALL spy_view_toggle_cc77
    GUARD
    ACALL spy_item_erase_dfa0
    GUARD
    ldi r22,lo8(0xdebe)
    ldi r23,hi8(0xdebe)
.Ltrap_lookup:
    ZGET r18,0x8d
    add r22,r18
    adc r23,r1
    call spy_data_read
    mov r17,r24
.Ltrap_action:
    ZSET 0x0e,r17
    SCALL spy_item_untrap_de14
    GUARD
.Lrequest:
    ZGET r18,0x0e
    cpi r18,28
    SJPL .Lok
    ZGET r19,0x0d
    tst r19
    brne .Lrequest_lower
    ZGET r19,0x37
    tst r19
    SJNE .Lok
    ZSET 0x37,r18
    rjmp .Lok
.Lrequest_lower:
    ZGET r19,0x57
    tst r19
    SJNE .Lok
    ZSET 0x57,r18
    rjmp .Lok
.Ldisarm_seven:
    ZSET 0xbb,r16
    ZGET r18,0x8c
    andi r18,0xf0
    cpi r18,0xa0
    breq .Ldisarm
    rjmp .Lapply_trap
.Ldisarm_six:
    ZSET 0xbb,r16
    ZGET r18,0x8c
    andi r18,0xf0
    cpi r18,0x90
    SJNE .Lapply_trap
.Ldisarm:
    ACTOR
    std Y+0x2a,r1
    SCALL spy_item_untrap_de14
    GUARD
    ACALL spy_item_dirty_deb7
    ret
.Lobjects:
    ZGET r18,0x8b
    tst r18
    SJNE .Lok
    clr r16
    call .Lobject
    GUARD
    ldi r16,32
.Lobject:
    ACTOR
    ldd r18,Y+0x1d
    andi r18,0x86
    cpi r18,0x80
    SJNE .Lok
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    ldd r18,Y+0x2b
    tst r18
    SJNE .Lok
    ldd r20,Y+0x32
    tst r20
    breq .Lobject_special
    call .Lbit
    inc r22
    mov r18,r22
    rjmp .Lobject_select
.Lobject_special:
    ldd r18,Y+0x33
    sbrs r18,0
    rjmp .Lok
    ldi r18,9
.Lobject_select:
    std Y+0x2b,r18
    subi r18,lo8(-16)
    mov r20,r18
    DWRITE 0x057b
    ZSET 0xbb,r16
    SCALL spy_room_object_c6e4
    GUARD
    call .Linteract
    GUARD
    ACTOR
    ldd r18,Y+0x26
    andi r18,0xfc
    std Y+0x26,r18
    rjmp .Lok
.Lbit_public:
    mov r20,r17
    call .Lbit
    rjmp .Lok
.Lbit:
    clr r22
.Lbit_loop:
    cpi r22,8
    breq .Lbit_done
    lsr r20
    brcs .Lbit_done
    inc r22
    rjmp .Lbit_loop
.Lbit_done:
    ret
.Leffect:
    movw r24,r14
    call spy_effect_start_cd3d
    ret
.Lstage:
    call .Lobjects
    GUARD
    SCALL spy_items_release_dfb2
    ret
.Lok:
    clr r24
    ret
