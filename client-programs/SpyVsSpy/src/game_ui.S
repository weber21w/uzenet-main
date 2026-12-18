/* Original gameplay border/labels, health and document HUD, native AVR.
 * r25:r24=source ZP, r22=source X for $8241 only. Return r24=status.
 * Preserve r2-r17/Y, r1=0; graphics refreshes pads after every service.
 */
#include "source_abi.h"
.macro UGFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
.endm
.macro UGUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro UREAD address,index
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    add r22,\index
    adc r23,r1
    call spy_data_read
.endm
.macro UJEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
SPUBLIC spy_ui_base_818a,.Lbase
SPUBLIC spy_ui_init_8229,.Linit
SPUBLIC spy_hud_clear_lower_82a3,.Lclear_lower
SPUBLIC spy_hud_clear_upper_82aa,.Lclear_upper
SPUBLIC spy_health_bar_882b,.Lhealth
SPUBLIC spy_health_text_886b,.Lhealth_text
SPUBLIC spy_health_init_8890,.Lhealth_init
SPUBLIC spy_documents_upper_88b7,.Ldocs_upper
SPUBLIC spy_documents_lower_88bc,.Ldocs_lower
.section .text.spy_ui_label_8241,"ax",@progbits
.global spy_ui_label_8241
spy_ui_label_8241:
    SENTER
    mov r16,r22
    call .Llabel
    SLEAVE

.section .text.spy_game_ui_helpers,"ax",@progbits
.Lbase:
    clr r16
    ldi r18,255
    ZSET 0x6c,r18
    UGFX 0
    UGUARD
    UGFX 1
    UGUARD
    UGFX 2
    UGUARD
.Lbase_record:
    ZSET 0x14,r1
.Lbase_field:
    UREAD 0x80fa,r16
    cpi r24,128
    UJEQ .Lbase_rectangles
    ZSET 0x17,r24
    ZGET r18,0x14
    movw r26,r14
    subi r26,lo8(-0x0d)
    sbci r27,hi8(-0x0d)
    add r26,r18
    adc r27,r1
    st X,r24
    inc r18
    ZSET 0x14,r18
    inc r16
    cpi r18,7
    brne .Lbase_field
.Lbase_tile:
    ldi r18,2
    ZSET 0x6f,r18
    ZGET r18,0x0d
    ZSET 0x6e,r18
    ZGET r18,0x0f
    ZSET 0x6d,r18
    ZGET r18,0x0e
    ZSET 0x6c,r18
    UGFX 9
    UGUARD
    ZGET r18,0x0e
    ZGET r19,0x0f
    add r18,r19
    ZSET 0x15,r18
    ZGET r19,0x12
    ZGET r20,0x13
    add r19,r20
    cp r19,r18
    UJEQ .Lbase_record
    ZGET r18,0x0e
    ZGET r19,0x10
    add r18,r19
    ZSET 0x0e,r18
    ZGET r18,0x0f
    ZGET r19,0x11
    add r18,r19
    ZSET 0x0f,r18
    rjmp .Lbase_tile
.Lbase_rectangles:
    ldi r18,6
    ZSET 0x0d,r18
    clr r16
.Lbase_rectangle:
    UREAD 0x812c,r16
    cpi r24,128
    UJEQ .Lsuccess
    ZSET 0x6c,r24
    inc r16
    UREAD 0x812c,r16
    ZSET 0x6d,r24
    inc r16
    mov r18,r16
    ldi r19,0x2c
    add r18,r19
    ldi r19,0x81
    adc r19,r1
    ZSET 0x6e,r18
    ZSET 0x6f,r19
    ldi r18,2
    ZSET 0x70,r18
    UGFX 16
    UGUARD
    subi r16,lo8(-5)
    rjmp .Lbase_rectangle

.Linit:
    call .Lbase
    UGUARD
    clr r16
    call .Llabel
    UGUARD
    call .Llabel
    UGUARD
    call .Llabel
    UGUARD
    call .Llabel
    UGUARD
    call .Lclear_lower
    UGUARD
    rjmp .Lclear_upper
.Llabel:
    ldi r18,24
    ZSET 0x6c,r18
    UREAD 0x8261,r16
    ZSET 0x6d,r24
    mov r18,r16
    inc r18
    UREAD 0x8261,r18
    ZSET 0x6f,r24
    mov r18,r16
    subi r18,lo8(-2)
    UREAD 0x8261,r18
    ZSET 0x70,r24
    ldi r18,2
    ZSET 0x6e,r18
    UGFX 14
    subi r16,lo8(-3)
    mov r22,r16
    ret
.Lclear_lower:
    ldi r18,21
    rjmp .Lclear_start
.Lclear_upper:
    ldi r18,8
.Lclear_start:
    ZSET 0x0e,r18
    clr r17
.Lclear_rectangle:
    mov r18,r17
    subi r18,lo8(-24)
    ZSET 0x6c,r18
    ZGET r18,0x0e
    ZSET 0x6d,r18
    UREAD 0x82e1,r17
    ZSET 0x6e,r24
    mov r18,r17
    inc r18
    UREAD 0x82e1,r18
    ZSET 0x6f,r24
    ldi r18,2
    ZSET 0x70,r18
    UGFX 16
    UGUARD
    subi r17,lo8(-2)
    cpi r17,6
    brne .Lclear_rectangle
.Lsuccess:
    clr r24
    ret

.Lhealth:
    ldi r20,0x29
    ldi r17,6
.Lhealth_blank:
    ldi r22,lo8(0x040b)
    ldi r23,hi8(0x040b)
    add r22,r17
    adc r23,r1
    call spy_data_write
    dec r17
    brne .Lhealth_blank
    ZGET r18,0xbb
    ldi r19,0x38
    tst r18
    breq .Lhealth_actor
    ldi r19,0x58
.Lhealth_actor:
    movw r26,r14
    add r26,r19
    adc r27,r1
    ld r16,X
    mov r17,r16
    lsr r17
    lsr r17
    andi r16,3
    UREAD 0x8867,r16
    mov r20,r24
    ldi r22,lo8(0x040c)
    ldi r23,hi8(0x040c)
    add r22,r17
    adc r23,r1
    call spy_data_write
    ldi r20,0x25
.Lhealth_full:
    tst r17
    breq .Lhealth_terminator
    ldi r22,lo8(0x040b)
    ldi r23,hi8(0x040b)
    add r22,r17
    adc r23,r1
    call spy_data_write
    dec r17
    rjmp .Lhealth_full
.Lhealth_terminator:
    ldi r20,128
    DWRITE 0x0412
.Lhealth_text:
    ldi r18,24
    ZSET 0x6c,r18
    ldi r18,6
    ZGET r19,0xbb
    tst r19
    breq .Lhealth_y
    subi r18,lo8(-13)
.Lhealth_y:
    ZSET 0x6d,r18
    ldi r18,2
    ZSET 0x6e,r18
    ldi r18,0x0c
    ZSET 0x6f,r18
    ldi r18,4
    ZSET 0x70,r18
    UGFX 14
    ret
.Lhealth_init:
    ldi r18,24
    ZSET 0x38,r18
    ZSET 0x58,r18
    ZSET 0xbb,r1
    call .Lhealth
    UGUARD
    ZGET r18,0xbb
    inc r18
    ZSET 0xbb,r18
    rjmp .Lhealth

.Ldocs_upper:
    ldi r18,9
    rjmp .Ldocs_start
.Ldocs_lower:
    ldi r18,22
.Ldocs_start:
    ZSET 0x0e,r18
    clr r17
.Ldocs_next:
    UREAD 0xdbe3,r17
    ZGET r18,0x0d
    and r18,r24
    breq .Ldocs_skip
    UREAD 0x88f8,r17
    ZSET 0x6c,r24
    ZGET r18,0x0e
    ZSET 0x6d,r18
    UREAD 0x88fc,r17
    ZSET 0x6e,r24
    UREAD 0x8900,r17
    ZSET 0x6f,r24
    ldi r18,2
    ZSET 0x70,r18
    UGFX 16
    UGUARD
.Ldocs_skip:
    inc r17
    cpi r17,2
    brne .Ldocs_last
    ZGET r18,0x0e
    subi r18,lo8(-2)
    ZSET 0x0e,r18
.Ldocs_last:
    cpi r17,4
    SJNE .Ldocs_next
    clr r24
    ret
