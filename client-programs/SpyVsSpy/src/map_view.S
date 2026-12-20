/* Original map-background/view transitions, native AVR. r25:r24=source ZP,
 * r22=original actor X; raw DB28/DB62/DB92 also take original Y in r20.
 * Raw DB92 returns the next original Y in r22. r24=status. Preserve r2-r17/Y.
 * Explicit video waits use the existing source scheduler callback contract.
 */
#include "source_abi.h"
.macro MPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    mov r17,r20
    call \target
    SLEAVE
.endm
.macro MGFX selector
    movw r24,r14
    ldi r22,\selector
    call spy_gfx_service_8f37
.endm
.macro MGUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro MGET reg,address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    add r22,r17
    adc r23,r1
    call spy_data_read
    or \reg,r24
.endm
SPUBLIC spy_view_clear_upper_826d,.Lclear_upper
SPUBLIC spy_view_clear_lower_8274,.Lclear_lower
SPUBLIC spy_view_delay_829a,.Ldelay
MPUBLIC spy_map_view_dad1,.Lmap
MPUBLIC spy_map_background_db28,.Lbackground
MPUBLIC spy_map_caption_db62,.Lcaption
MPUBLIC spy_map_cell_db92,.Lcell
MPUBLIC spy_map_enter_87d9,.Lenter
MPUBLIC spy_map_leave_87ef,.Lleave

.section .text.spy_map_view_helpers,"ax",@progbits
.Lclear_upper:
    ZSET 0x0d,r1
    rjmp .Lclear
.Lclear_lower:
    ldi r18,15
    ZSET 0x0d,r18
.Lclear:
    ldi r18,2
    ZSET 0x62,r18
    ZGET r18,7
    ori r18,64
    ZSET 7,r18
    call .Lwait
    MGUARD
    ldi r18,32
    ZSET 7,r18
    call .Lwait
    MGUARD
    ldi r18,2
    ZSET 0x62,r18
    ZGET r18,7
    ori r18,128
    ZSET 7,r18
.Ldelay:
    ldi r18,3
    ZSET 0x84,r18
.Ldelay_wait:
    ZGET r18,0x84
    tst r18
    breq .Lsuccess
    ldi r24,4
    call spy_gfx_wait
    tst r24
    breq .Ldelay_wait
    ret
.Lwait:
    ZGET r18,7
    tst r18
    breq .Lsuccess
    ldi r24,3
    call spy_gfx_wait
    tst r24
    breq .Lwait
    ret
.Lsuccess:
    clr r24
    ret

.Lmap:
    tst r16
    brne .Lmap_lower
    call .Lclear_upper
    rjmp .Lmap_floor
.Lmap_lower:
    call .Lclear_lower
.Lmap_floor:
    MGUARD
    movw r26,r14
    add r26,r16
    adc r27,r1
    subi r26,lo8(-0x24)
    sbci r27,hi8(-0x24)
    ld r18,X
    clr r17
    tst r18
    breq .Lmap_draw
    ldi r17,35
.Lmap_draw:
    call .Lbackground
    MGUARD
    call .Lsnapshot
    MGUARD
    SCALL spy_player_palettes_c5d3
    ret

.Lbackground:
    push r17                  /* source $DB28 preserves original Y */
    ZSET 0x8d,r1
.Lbackground_row:
    ZSET 0x8c,r1
.Lbackground_cell:
    call .Lcell
    tst r24
    brne .Lbackground_return
    ZGET r18,0x8c
    inc r18
    ZSET 0x8c,r18
    cpi r18,7
    brne .Lbackground_cell
    MGFX 10
    tst r24
    brne .Lbackground_return
    ZGET r18,0x8d
    inc r18
    ZSET 0x8d,r18
    cpi r18,5
    brne .Lbackground_row
    pop r17
    ZGET r18,0xea
    tst r18
    brne .Lbackground_delay
    call .Lcaption
    MGUARD
    MGFX 10
    MGUARD
.Lbackground_delay:
    rjmp .Ldelay
.Lbackground_return:
    pop r17
    ret

.Lcaption:
    ldi r18,3
    ZSET 0x6c,r18
    ldi r18,4
    tst r16
    breq .Lcaption_y
    ldi r18,17
.Lcaption_y:
    ZSET 0x6d,r18
    ldi r18,2
    ZSET 0x6e,r18
    ldi r18,0x8c
    mov r19,r17
    subi r19,35
    brmi .Lcaption_floor
    ldi r18,0x8f
.Lcaption_floor:
    ZSET 0x6f,r18
    ldi r18,0xdb
    ZSET 0x70,r18
    MGFX 14
    ret

.Lcell:
    ZGET r22,0xbc
    ZGET r23,0xbd
    add r22,r17
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Lcell_error
    tst r24
    breq .Lcell_next
    ZGET r18,0x8c
    ldi r22,lo8(0xdbc6)
    ldi r23,hi8(0xdbc6)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x6c,r24
    ZGET r18,0x8d
    ldi r22,lo8(0xdbcd)
    ldi r23,hi8(0xdbcd)
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r16
    breq .Lcell_y
    subi r24,lo8(-13)
.Lcell_y:
    ZSET 0x6d,r24
    ldi r18,0xde
    ZSET 0x6e,r18
    ldi r18,0xdb
    ZSET 0x6f,r18
    mov r18,r16
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    ZSET 0x70,r18
    MGFX 16
    MGUARD
.Lcell_next:
    inc r17
    mov r22,r17
    clr r24
    ret
.Lcell_error:
    ldi r24,1
    ret

.Lsnapshot:
    clr r28
    tst r16
    breq .Lsnapshot_start
    ldi r28,35
.Lsnapshot_start:
    ZSET 0x8c,r1
.Lsnapshot_cell:
    clr r12
    MGET r12,0x06cd
    MGET r12,0x063d
    MGET r12,0x0685
    MGET r12,0x05f5
    MGET r12,0x05ad
    MGET r12,0x0715
    ldi r22,lo8(0x0513)
    ldi r23,hi8(0x0513)
    add r22,r28
    adc r23,r1
    mov r20,r12
    call spy_data_write
    inc r17
    inc r28
    ZGET r18,0x8c
    inc r18
    ZSET 0x8c,r18
    cpi r18,35
    brne .Lsnapshot_cell
    clr r24
    ret

.Lenter:
    tst r16
    brne .Lenter_lower
    call .Lclear_upper
    MGUARD
    ZSET 0xbb,r1
    ZSET 0x2b,r1
    rjmp .Lenter_draw
.Lenter_lower:
    call .Lclear_lower
    MGUARD
    ldi r18,1
    ZSET 0xbb,r18
    ZSET 0x4b,r1
.Lenter_draw:
    call .Lmap
    MGUARD
    MGFX 2
    ret
.Lleave:
    movw r26,r14
    add r26,r16
    adc r27,r1
    subi r26,lo8(-0x2a)
    sbci r27,hi8(-0x2a)
    st X,r1
    MGFX 7
    MGUARD
    tst r16
    brne .Lleave_lower
    call .Lclear_upper
    MGUARD
    ZSET 0xbb,r1
    rjmp .Lleave_draw
.Lleave_lower:
    call .Lclear_lower
    MGUARD
    ldi r18,1
    ZSET 0xbb,r18
.Lleave_draw:
    SCALL spy_room_draw_ca89
    MGUARD
    movw r24,r14
    ldi r22,1
    call spy_palette_select_c539
    MGUARD
    SCALL spy_player_palettes_c5d3
    ret
