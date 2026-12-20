/* Original direct audio commands $D145..$D233, native AVR.
 * r25:r24=loaded ZP; $D145 takes original A in r20; raw X in r22.
 * $D21C returns its byte in r22; all entries return status in r24.
 * Preserve r2-r17/Y/r1=0. No original opcode execution.
 *
 * Required source-device boundaries, supplied by the eventual audio/work
 * driver (not waveform synthesis here):
 * spy_action_io_read:  r23:r22=source I/O address, r24=byte, r25=status.
 * spy_action_io_write: r23:r22=source I/O address, r20=byte, r25=status.
 * Both preserve r2-r17/Y/Z, r20, r22:r23 and r1=0. No default binding.
 */
#include "source_abi.h"
.macro DPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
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
.macro IWRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_action_io_write
    mov r24,r25
    GUARD
.endm
DPUBLIC spy_direct_audio_d145,.Lcommand
DPUBLIC spy_direct_audio_dispatch_d196,.Ldispatch
DPUBLIC spy_direct_noise_d1c1,.Lnoise
DPUBLIC spy_direct_pulse_d1e5,.Lpulse
DPUBLIC spy_direct_guard_d210,.Lstatus_guard
DPUBLIC spy_direct_byte_d21c,.Lbyte_public

.section .text.spy_direct_audio,"ax",@progbits
.Lcommand:
    ZSET 0xe1,r20
    ZGET r18,0xe2
    tst r18
    SJNE .Lok
    ZGET r20,0x00
    andi r20,0x7f
    ZSET 0x00,r20
    IWRITE 0x2000
    ZGET r18,0xe1
    mov r16,r18
    lsl r16
    lsl r16
    add r16,r18
    call .Ltable
    ZSET 0xdf,r24
    ZSET 0x5f,r24
    clr r17
.Lcommand_loop:
    ZGET r18,0x5f
    mov r19,r18
    andi r19,1
    lsr r18
    ZSET 0x5f,r18
    tst r19
    breq .Lcommand_next
    mov r18,r17
    lsl r18
    ZSET 0x60,r18
    ldi r22,lo8(0xd1b1)
    ldi r23,hi8(0xd1b1)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x5e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x5f,r24
    call .Ldispatch
    GUARD
.Lcommand_next:
    inc r17
    cpi r17,8
    brne .Lcommand_loop
    ZGET r20,0x00
    ori r20,0x80
    ZSET 0x00,r20
    IWRITE 0x2000
    rjmp .Lok
/* The original pointer's high byte replaces $5F while dispatching. The
 * next loop iteration shifts that mutated byte, not the initial mask. */
.Ldispatch:
    ZGET r18,0x5f
    cpi r18,0xd2
    brne .Ldispatch_d1
    ZGET r18,0x5e
    cpi r18,0x10
    breq .Lstatus_guard
    cpi r18,0x1b
    JZERO .Lok
    rjmp .Lunsupported
.Ldispatch_d1:
    cpi r18,0xd1
    SJNE .Lunsupported
    ZGET r18,0x5e
    cpi r18,0xc1
    breq .Lnoise
    cpi r18,0xe5
    JZERO .Lpulse
    rjmp .Lunsupported
.Lread_status:
    ldi r22,0x15
    ldi r23,0x40
    call spy_action_io_read
    mov r13,r24
    mov r24,r25
    ret
.Lstatus_guard:
    call .Lread_status
    GUARD
    mov r18,r13
    andi r18,0x0a
    JZERO .Lok
    ldi r18,255
    ZSET 0xe1,r18
    rjmp .Lok
.Lnoise:
    ZGET r18,0xe1
    cpi r18,255
    JZERO .Lok
    call .Lread_status
    GUARD
    mov r20,r13
    ori r20,8
    IWRITE 0x4015
    call .Lbyte
    IWRITE 0x400c
    inc r16
    call .Ltable_value
    IWRITE 0x400e
    inc r16
    call .Ltable_value
    IWRITE 0x400f
    rjmp .Lok
.Lpulse:
    ZGET r18,0xe1
    cpi r18,255
    JZERO .Lok
    call .Lread_status
    GUARD
    mov r20,r13
    ori r20,2
    IWRITE 0x4015
    call .Lbyte
    IWRITE 0x4004
    inc r16
    call .Ltable_value
    IWRITE 0x4005
    inc r16
    call .Ltable_value
    IWRITE 0x4006
    inc r16
    call .Ltable_value
    IWRITE 0x4007
    rjmp .Lok
.Lbyte_public:
    call .Lbyte
    mov r22,r20
    rjmp .Lok
.Lbyte:
    ZGET r18,0xdf
    sbrc r18,1
    rjmp .Lbyte_modulated
    inc r16
    call .Ltable_value
    ret
.Lbyte_modulated:
    ZGET r18,0xe0
    andi r18,15
    ZSET 0xe0,r18
    inc r16
    call .Ltable
    ZGET r18,0xe0
    or r24,r18
    mov r20,r24
    ret
.Ltable_value:
    call .Ltable
    mov r20,r24
    ret
.Ltable:
    ldi r22,lo8(0xd234)
    ldi r23,hi8(0xd234)
    add r22,r16
    adc r23,r1
    call spy_data_read
    ret
.Lunsupported:
    ldi r24,1
    ret
.Lok:
    clr r24
    ret
