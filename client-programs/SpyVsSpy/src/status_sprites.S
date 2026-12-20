/* Source status sprites: $C914..$C95A, $EF23..$EF65, $FA76..$FAC6.
 * Native AVR, original PRG records and source-order scratch/OAM writes.
 * r25:r24=loaded ZP; actor r22=$00/$20. Raw $C951 takes A in r20,
 * returns A in r22. All entries return status r24, preserve r2-r17/Y/r1=0.
 * Source-work/NMI scheduling and full gameplay integration remain separate.
 */
#include "source_abi.h"
.macro HPUBLIC name,target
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
SPUBLIC spy_status_held_both_c914,.Lheld_both
HPUBLIC spy_status_held_c91b,.Lheld
HPUBLIC spy_status_y_c951,.Lviewport_y
SPUBLIC spy_status_overlay_both_ef23,.Loverlay_both
HPUBLIC spy_status_overlay_ef2a,.Loverlay
SPUBLIC spy_status_exit_both_fa76,.Lexit_both
HPUBLIC spy_status_exit_fa7d,.Lexit

.section .text.spy_status_sprites,"ax",@progbits
.Lheld_both:
    clr r16
    call .Lheld
    GUARD
    ldi r16,32
.Lheld:
    ACTOR
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lok
    sbrc r18,1
    rjmp .Lok
    ldd r18,Y+0x2b
    cpi r18,2
    SJMI .Lok
    cpi r18,7
    SJPL .Lok
    subi r18,2
    lsl r18
    mov r17,r18
    ldi r22,lo8(0xc965)
    ldi r23,hi8(0xc965)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZSET 0x6c,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    mov r20,r24
    call .Ly_value
    ZSET 0x6d,r22
    ldi r22,lo8(0xc96f)
    ldi r23,hi8(0xc96f)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZSET 0x6e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x6f,r24
    rjmp .Lsubmit
.Lviewport_y:
    mov r20,r17
    call .Ly_value
    ZSET 0x6d,r22
    rjmp .Lok
.Ly_value:
    mov r22,r20
    tst r16
    breq .Ly_done
    subi r22,lo8(-104)
.Ly_done:
    ret
.Loverlay_both:
    clr r16
    call .Loverlay
    GUARD
    ldi r16,32
.Loverlay:
    ACTOR
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lok
    ldi r18,1
    ZSET 0x8d,r18
    ldi r18,0xef
    ZSET 0x8e,r18
    ldi r18,16
    ZSET 0x8c,r18
    tst r16
    breq .Loverlay_args
    ldi r18,0x12
    ZSET 0x8d,r18
    ldi r18,0xef
    ZSET 0x8e,r18
    ldi r18,0x78
    ZSET 0x8c,r18
.Loverlay_args:
    ZGET r18,0x8e
    ZSET 0x6f,r18
    ZGET r18,0x8d
    ZSET 0x6e,r18
    ZGET r18,0x8c
    ZSET 0x6d,r18
    ldi r18,24
    ZSET 0x6c,r18
    rjmp .Lsubmit
.Lexit_both:
    clr r16
    call .Lexit
    GUARD
    ldi r16,32
.Lexit:
    ZGET r18,0x8b
    tst r18
    JZERO .Lexit_separate
    rjmp .Lok
.Lexit_separate:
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
    breq .Lexit_read
    clr r20
    call .Lexit_address
    call spy_data_write
.Lexit_read:
    call .Lexit_address
    call spy_data_read
    tst r24
    JZERO .Lok
    ZGET r18,0xbb
    tst r18
    ldi r18,0x30
    breq .Lexit_y
    ldi r18,0x98
.Lexit_y:
    ZSET 0x6d,r18
    ldi r18,0x64
    ZSET 0x6c,r18
    ldi r18,0xc7
    ZSET 0x6e,r18
    ldi r18,0xfa
    ZSET 0x6f,r18
.Lsubmit:
    movw r24,r14
    ldi r22,15
    call spy_gfx_service_8f37
    ret
.Lexit_address:
    ldi r22,lo8(0x07b1)
    ldi r23,hi8(0x07b1)
    tst r16
    breq .Lexit_address_done
    inc r22
.Lexit_address_done:
    ret
.Lok:
    clr r24
    ret
