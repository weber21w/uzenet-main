/* Original $F9DE..$FA46 and $FA65..$FA75, native AVR.
 * Both-player action inhibition, wrapped timeout and directional request.
 * r25:r24=loaded source ZP; actor r22=$00/$20; r24=status.
 * Preserve r2-r17/Y/r1=0. Full source-work/NMI timing remains separate.
 */
#include "source_abi.h"
.macro APUBLIC name,target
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
SPUBLIC spy_inhibit_both_f9de,.Lboth
APUBLIC spy_inhibit_step_f9ef,.Lstep
APUBLIC spy_inhibit_tick_fa08,.Ltick
APUBLIC spy_inhibit_trigger_fa18,.Ltrigger
APUBLIC spy_inhibit_mark_fa24,.Lmark
APUBLIC spy_inhibit_direction_fa2a,.Ldirection
APUBLIC spy_inhibit_clear_fa65,.Lclear

.section .text.spy_action_inhibit,"ax",@progbits
.Lboth:
    clr r16
    call .Lactor_step
    GUARD
    ldi r16,32
.Lactor_step:
    call .Lstep
    GUARD
    rjmp .Lclear
.Lstep:
    ACTOR
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lok
    call .Lread
    tst r24
    JZERO .Lok
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    ldd r18,Y+0x26
    sbrc r18,0
    rjmp .Ltrigger
.Ltick:
    call .Lread
    mov r20,r24
    inc r20
    cpi r20,48
    brmi .Ltick_write
    clr r20
.Ltick_write:
    call .Lwrite
    rjmp .Lok
.Ltrigger:
    call .Lmark
    call .Ldirection
    ZSET 0x8c,r16
    SCALL spy_action_request_fa47
    ret
.Lmark:
    ldi r20,128
    call .Lwrite
    rjmp .Lok
.Ldirection:
    ACTOR
    ldd r24,Y+0x25
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    ldi r18,26
    sbrc r24,1
    inc r18
    ZSET 0x8d,r18
    rjmp .Lok
.Lclear:
    call .Lread
    sbrs r24,7
    rjmp .Lok
    ACTOR
    ldd r18,Y+0x37
    tst r18
    SJNE .Lok
    clr r20
    call .Lwrite
    rjmp .Lok
.Laddress:
    ldi r22,lo8(0x0422)
    ldi r23,hi8(0x0422)
    add r22,r16
    adc r23,r1
    ret
.Lread:
    call .Laddress
    call spy_data_read
    ret
.Lwrite:
    call .Laddress
    call spy_data_write
    ret
.Lok:
    clr r24
    ret
