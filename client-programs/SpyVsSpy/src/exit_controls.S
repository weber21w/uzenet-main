/* Source exit use $E74B..$E7F0 and complete $9B25..$9B31, native AVR.
 * r25:r24=loaded ZP, actor r22=$00/$20. r24=status; rectangle result r22.
 * Preserve r2-r17/Y/r1=0. Source NMI/work/audio scheduling remains separate.
 */
#include "source_abi.h"
.macro EPUBLIC name,target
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
EPUBLIC spy_exit_rectangle_e74b,.Lrectangle
SPUBLIC spy_exits_use_e76b,.Lboth
EPUBLIC spy_exit_use_e772,.Luse
EPUBLIC spy_exit_denied_e7aa,.Ldenied
EPUBLIC spy_exit_case_e7d6,.Lcase
SPUBLIC spy_mechanism_stage_9b25,.Lstage

.section .text.spy_exit_controls,"ax",@progbits
.Lrectangle:
    ACTOR
    ldd r18,Y+0x1e
    lsr r18
    lsr r18
    lsr r18
    cpi r18,12
    brlo .Lrectangle_false
    cpi r18,16
    brsh .Lrectangle_false
    ldd r18,Y+0x1f
    lsr r18
    lsr r18
    lsr r18
    cpi r18,7
    brlo .Lrectangle_false
    cpi r18,9
    brsh .Lrectangle_false
    ldi r22,255
    rjmp .Lok
.Lrectangle_false:
    clr r22
    rjmp .Lok
.Lboth:
    clr r16
    call .Luse
    GUARD
    ldi r16,32
.Luse:
    ZGET r18,0x8b
    tst r18
    SJNE .Lok
    ZSET 0xbb,r16
    ACTOR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    SCALL spy_room_exit_cbaf
    GUARD
    tst r22
    SJNE .Lok
    call .Lrectangle
    tst r22
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lok
    andi r18,0xfe
    std Y+0x26,r18
    ldi r20,33
    DWRITE 0x057b
    SCALL spy_room_object_c6e4
    GUARD
    ACTOR
    ldd r18,Y+0x2a
    cpi r18,1
    breq .Lcase
.Ldenied:
    ldi r22,lo8(0x07b1)
    ldi r23,hi8(0x07b1)
    tst r16
    breq .Ldenied_address
    inc r22
.Ldenied_address:
    ldi r20,1
    call spy_data_write
    ZSET 0x0d,r16
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    ldi r18,15
    std Y+0x37,r18
    rjmp .Lok
.Lcase:
    DREAD 0x07af
    tst r24
    brne .Lcase_documents
    ZGET r18,0xe5
    tst r18
    JZERO .Ldenied
    rjmp .Lsuccess
.Lcase_documents:
    ZGET r18,0xe5
    cpi r18,15
    SJNE .Ldenied
.Lsuccess:
    ACTOR
    ldd r18,Y+0x1d
    ori r18,8
    std Y+0x1d,r18
    rjmp .Lok
.Lstage:
    call .Lboth
    GUARD
    SCALL spy_locks_place_ef66
    GUARD
    SCALL spy_doors_use_8be2
    GUARD
    SCALL spy_stairs_use_be1b
    ret
.Lok:
    clr r24
    ret
