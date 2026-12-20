/* Native original room construction $C67E..$CB15 and object preparation.
 * All records/tables are original PRG data read through source_data.S.
 * Explicit waits: spy_gfx_wait kind 3=all pending requests, 4=$84 countdown.
 * The scheduler supplies source work/NMI timing. Cold/test callbacks apply
 * video-only ticks; they do not stand in for the unfinished game clock.
 */
#include "source_abi.h"

SPUBLIC spy_room_wait_cb11,.Lwait_all
SPUBLIC spy_room_outline_c67e,.Loutline
SPUBLIC spy_room_object_c6e4,.Lobject
SPUBLIC spy_room_object_position_c6f7,.Lobject_position
SPUBLIC spy_room_object_args_c750,.Lobject_args
SPUBLIC spy_room_door_command_cb30,.Ldoor_command
SPUBLIC spy_room_stair_command_cb5d,.Lstair_command
SPUBLIC spy_room_exit_draw_cb98,.Lexit_draw
SPUBLIC spy_room_draw_ca96,.Lroom_draw

.section .text.spy_room_draw_ca89,"ax",@progbits
.global spy_room_draw_ca89
spy_room_draw_ca89:
    SENTER
    call .Lroom_draw
    tst r24
    brne .Lroom_publish_return
    movw r24,r14
    ldi r22,2
    call spy_gfx_service_8f37
.Lroom_publish_return:
    SLEAVE

.section .text.spy_room_draw_helpers,"ax",@progbits
.Lwait_all:
    ZGET r18,7
    tst r18
    breq .Lwait_done
    ldi r24,3
    call spy_gfx_wait
    tst r24
    breq .Lwait_all
    ret
.Lwait_done:
    clr r24
    ret
.Loutline:
    movw r24,r14
    ldi r22,10
    call spy_gfx_service_8f37
    tst r24
    SJNE .Loutline_return
    call .Lwait_all
    tst r24
    SJNE .Loutline_return
    ZGET r18,0xbb
    tst r18
    brne .Loutline_lower
    ZSET 0x8d,r1
    ZSET 0x8e,r1
    rjmp .Loutline_rows
.Loutline_lower:
    ldi r18,15
    ZSET 0x8d,r18
    ldi r18,1
    ZSET 0x8e,r18
.Loutline_rows:
    clr r17
.Loutline_row:
    clr r16
    ldi r18,2
    ZSET 0x8c,r18
.Loutline_attribute:
    ZGET r18,0x8e
    ZSET 0x6e,r18
    ZGET r18,0x8d
    ZSET 0x6d,r18
    ZGET r18,0x8c
    ZSET 0x6c,r18
    movw r24,r14
    ldi r22,3
    call spy_gfx_service_8f37
    tst r24
    SJNE .Loutline_return
    subi r16,lo8(-2)
    ZGET r18,0x8c
    subi r18,lo8(-2)
    ZSET 0x8c,r18
    cpi r16,22
    brne .Loutline_attribute
    ZGET r18,0x8d
    subi r18,lo8(-2)
    ZSET 0x8d,r18
    subi r17,lo8(-2)
    cpi r17,14
    brne .Loutline_row
    movw r24,r14
    ldi r22,2
    call spy_gfx_service_8f37
    tst r24
    brne .Loutline_return
    call .Lwait_all
    tst r24
    brne .Loutline_return
    ldi r18,1
    ZSET 7,r18
    call .Lwait_all
    tst r24
    brne .Loutline_return
    /* Original $829A: the video tick decrements $84 even when no request. */
    ldi r18,3
    ZSET 0x84,r18
.Loutline_countdown:
    ZGET r18,0x84
    tst r18
    breq .Loutline_return
    ldi r24,4
    call spy_gfx_wait
    tst r24
    breq .Loutline_countdown
.Loutline_return:
    ret

.Lobject_position:
    DREAD 0x057b
    cpi r24,0x21
    brne .Lobject_not21
    ldi r20,0x0c
    DWRITE 0x057b
    ldi r24,0x0c
    rjmp .Lobject_position_index
.Lobject_not21:
    cpi r24,0x20
    brne .Lobject_position_index
    ldi r24,0x0c
.Lobject_position_index:
    cpi r24,0x10
    brmi .Lobject_position_read
    subi r24,0x10
.Lobject_position_read:
    lsl r24
    ldi r22,lo8(0xc722)
    ldi r23,hi8(0xc722)
    add r22,r24
    adc r23,r1
    call spy_data_read
    mov r12,r22
    mov r13,r23
    mov r20,r24
    DWRITE 0x057c
    movw r22,r12
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    mov r20,r24
    DWRITE 0x057d
    clr r24
    ret
.Lobject_args:
    DREAD 0x057c
    ZSET 0x6c,r24
    DREAD 0x057d
    ZSET 0x6d,r24
    DREAD 0x057b
    lsl r24
    ldi r22,lo8(0xc774)
    ldi r23,hi8(0xc774)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x6e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x6f,r24
    ZSET 0x70,r1
    ZGET r18,0xbb
    tst r18
    breq .Lobject_args_done
    ldi r18,1
    ZSET 0x70,r18
.Lobject_args_done:
    clr r24
    ret
.Lobject:
    call .Lobject_position
    ZGET r18,0xbb
    tst r18
    breq .Lobject_viewport
    DREAD 0x057d
    mov r20,r24
    subi r20,lo8(-13)
    DWRITE 0x057d
.Lobject_viewport:
    call .Lobject_args
    movw r24,r14
    ldi r22,16
    jmp spy_gfx_service_8f37

.Ldoor_command:
    DREAD 0x057b
    cpi r24,10
    SJMI .Lcommand_done
    cpi r24,14
    SJPL .Lcommand_done
    subi r24,10
    ldi r22,lo8(0xcb59)
    ldi r23,hi8(0xcb59)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x11,r24
    SCALL spy_room_edge_c9cb
    tst r24
    brne .Lcommand_return
    SCALL spy_room_door_8d3d
    tst r24
    brne .Lcommand_return
    tst r22
    brne .Lcommand_done
    rjmp .Lcommand_alternate
.Lstair_command:
    DREAD 0x057b
    mov r18,r24
    andi r18,0xf0
    brne .Lcommand_done
    cpi r24,14
    brmi .Lcommand_done
    SCALL spy_room_index_c9ae
    mov r24,r22
    cpi r24,35
    brmi .Lstair_index
    subi r24,35
.Lstair_index:
    mov r16,r24
    lsr r24
    lsr r24
    lsr r24
    ldi r22,lo8(0x05a0)
    ldi r23,hi8(0x05a0)
    add r22,r24
    adc r23,r1
    call spy_data_read
    mov r12,r24
    andi r16,7
    ldi r22,lo8(0xcb90)
    ldi r23,hi8(0xcb90)
    add r22,r16
    adc r23,r1
    call spy_data_read
    and r24,r12
    brne .Lcommand_done
.Lcommand_alternate:
    DREAD 0x057b
    mov r20,r24
    subi r20,lo8(-16)
    DWRITE 0x057b
.Lcommand_done:
    clr r24
.Lcommand_return:
    ret
.Lexit_draw:
    SCALL spy_room_exit_cbaf
    tst r24
    brne .Lcommand_return
    tst r22
    brne .Lcommand_done
    ldi r20,0x20
    DWRITE 0x057b
    rjmp .Lobject

.Lroom_draw:
    ZGET r18,0xbb
    movw r28,r14
    tst r18
    breq .Lroom_player_selected
    adiw r28,32
.Lroom_player_selected:
    ldd r20,Y+0x22
    DWRITE 0x05a5
    ldd r20,Y+0x23
    DWRITE 0x05a6
    ldd r20,Y+0x24
    DWRITE 0x05a7
    ldd r20,Y+0x25
    DWRITE 0x05a9
    SCALL spy_room_wait_cb11
    tst r24
    SJNE .Lroom_return
    SCALL spy_room_outline_c67e
    tst r24
    SJNE .Lroom_return
    SCALL spy_room_wait_cb11
    tst r24
    SJNE .Lroom_return
    ldi r16,1
.Lroom_object:
    mov r20,r16
    DWRITE 0x05a8
    cpi r16,16
    breq .Lroom_exit
    SCALL spy_room_params_cb16
    SCALL spy_room_query_cbc9
    tst r24
    SJNE .Lroom_return
    tst r22
    breq .Lroom_next
    DREAD 0x05a8
    mov r20,r24
    DWRITE 0x057b
    SCALL spy_room_params_cb16
    SCALL spy_room_door_command_cb30
    tst r24
    brne .Lroom_return
    SCALL spy_room_params_cb16
    SCALL spy_room_stair_command_cb5d
    tst r24
    brne .Lroom_return
    SCALL spy_room_params_cb16
    SCALL spy_room_object_c6e4
    tst r24
    brne .Lroom_return
.Lroom_next:
    inc r16
    rjmp .Lroom_object
.Lroom_exit:
    SCALL spy_room_params_cb16
    SCALL spy_room_exit_draw_cb98
    tst r24
    brne .Lroom_return
    movw r24,r14
    ldi r22,10
    call spy_gfx_service_8f37
    tst r24
    brne .Lroom_return
    SCALL spy_room_wait_cb11
.Lroom_return:
    ret
