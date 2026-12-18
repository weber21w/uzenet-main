/* Original $9085..$90A7 with source work at EVERY completed instruction.
 * r25:r24=loaded ZP, r20=source A on entry, r24=status; normal saved ABI.
 * Publication is interleavable at the original copy/read/store boundaries.
 * Does not include $8F37 dispatch, $80A6 pad refresh or its caller's work.
 * Required spy_work_instruction has time_expiry.S's post-instruction ABI.
 */
#include "source_abi.h"
.macro WORK pc,cycles
    ldi r22,lo8(\pc)
    ldi r23,hi8(\pc)
    ldi r20,\cycles
    mov r24,r17
    call spy_work_instruction
    tst r24
    breq .Ltimed_ok\@
    ret
.Ltimed_ok\@:
.endm
.macro TIMED_PUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r17,r20
    call \target
    SLEAVE
.endm
TIMED_PUBLIC spy_timed_oam_publish_9085,.Lpublish
TIMED_PUBLIC spy_timed_oam_copy_909a,.Lcopy
.section .text.spy_timed_oam,"ax",@progbits
.Lpublish:
    /* $9085 JSR: its source six clocks precede the callee's first opcode. */
    WORK 0x9085,6
    call .Lcopy
    tst r24
    breq .Lcopied
    ret
.Lcopied:
    clr r16
    WORK 0x9088,2
    ZSET 0x7b,r16
    WORK 0x908a,3
.Lhide:
    ldi r17,0xf0
    WORK 0x908c,2
    mov r22,r16
    ldi r23,3
    mov r20,r17
    call spy_data_write
    WORK 0x908e,5
    inc r16
    WORK 0x9091,2
    inc r16
    WORK 0x9092,2
    inc r16
    WORK 0x9093,2
    inc r16
    WORK 0x9094,2
    WORK 0x9095,2
    tst r16
    breq .Lhide_done
    WORK 0x9097,3
    rjmp .Lhide
.Lhide_done:
    WORK 0x9097,2
    WORK 0x9099,6
    clr r24
    ret
.Lcopy:
    clr r16
    WORK 0x909a,2
.Lcopy_byte:
    mov r22,r16
    ldi r23,3
    call spy_data_read
    mov r17,r24
    WORK 0x909c,4
    mov r22,r16
    ldi r23,2
    mov r20,r17
    call spy_data_write
    WORK 0x909f,5
    inc r16
    WORK 0x90a2,2
    WORK 0x90a3,2
    tst r16
    breq .Lcopy_done
    WORK 0x90a5,3
    rjmp .Lcopy_byte
.Lcopy_done:
    WORK 0x90a5,2
    WORK 0x90a7,6
    clr r24
    ret
