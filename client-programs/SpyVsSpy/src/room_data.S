/* Original room indices, layout/door queries, map initialization and player
 * palettes. Native AVR, with source references retained at each entry point.
 * ABI in source_abi.h. Query values use r22, r24 remains 0/error. Index returns
 * the stored $057E index and color returns $0D, not the restored source A.
 * Other queries return the source's logical A result. Original
 * work/NMI phase remains the scheduler's responsibility, as for graphics.
 */
#include "source_abi.h"

SPUBLIC spy_room_index_c9ae,.Lindex
SPUBLIC spy_room_edge_c9cb,.Ledge
SPUBLIC spy_room_layout_cbd3,.Llayout
SPUBLIC spy_room_bit_cbe5,.Lbit
SPUBLIC spy_room_query_cbc9,.Lquery
SPUBLIC spy_room_params_cb16,.Lparams
SPUBLIC spy_room_exit_cbaf,.Lexit
SPUBLIC spy_world_clear_cbff,.Lworld_clear
SPUBLIC spy_room_color_c5ae,.Lcolor
SPUBLIC spy_player_colors_c643,.Lplayer_colors
SPUBLIC spy_player_palettes_c5d3,.Lplayer_palettes

.section .text.spy_room_door_8d3d,"ax",@progbits
.global spy_room_door_8d3d,spy_room_lock_8d44
spy_room_door_8d3d:
    SENTER
    clr r17
    rjmp .Ldoor
spy_room_lock_8d44:
    SENTER
    ldi r17,1
.Ldoor:
    DREAD 0x059f
    mov r16,r24
    dec r24
    lsr r24
    lsr r24
    ldi r22,lo8(0x057f)
    ldi r23,hi8(0x057f)
    add r22,r24
    adc r23,r1
    call spy_data_read
    tst r17
    breq .Ldoor_byte
    lsr r24
.Ldoor_byte:
    mov r12,r24
    mov r18,r16
    andi r18,3
    dec r18
    brpl .Ldoor_slot
    ldi r18,3
.Ldoor_slot:
    ldi r22,lo8(0x8d6a)
    ldi r23,hi8(0x8d6a)
    add r22,r18
    adc r23,r1
    call spy_data_read
    and r24,r12
    mov r22,r24
    clr r24
    SLEAVE

.section .text.spy_room_data_helpers,"ax",@progbits
.Lindex:
    ZGET r20,0x0e
    mov r18,r20
    lsl r20
    lsl r20
    lsl r20
    sub r20,r18
    ZGET r18,0x0d
    add r20,r18
    DWRITE 0x057e
    ZGET r18,0x0f
    tst r18
    breq .Lindex_done
    subi r20,lo8(-35)
    DWRITE 0x057e
.Lindex_done:
    mov r22,r20
    clr r24
    ret

/* $C9CB selects a native branch after reading source table data. Direction
 * $FF doubles to $FE: source $C9F3+$FE reads the operand bytes at $CAF1,
 * which point to $CB16. Preserve that actual parameter-load alias as well
 * as the four intended directions, boundary values and byte wrapping. */
.Ledge:
    ZGET r24,0x11
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    mov r16,r24
    lsl r24
    ZSET 0x60,r24
    ldi r22,lo8(0xc9f3)
    ldi r23,hi8(0xc9f3)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x5e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x5f,r24
    cpi r16,4
    brlo .Ledge_valid
    cpi r16,255
    brne .Ledge_invalid
    call .Lparams
    ZGET r22,0x11
    clr r24
    ret
.Ledge_invalid:
    ldi r24,2
    ret
.Ledge_valid:
    ZGET r18,0x0d
    ZGET r19,0x0e
    cpi r16,0
    breq .Ledge_right
    cpi r16,2
    breq .Ledge_left
    cpi r16,1
    breq .Ledge_up
    cpi r19,4
    breq .Ledge_zero
    ldi r20,31
    rjmp .Ledge_vertical
.Ledge_up:
    tst r19
    breq .Ledge_zero
    ldi r20,30
.Ledge_vertical:
    lsl r18
    lsl r18
    add r20,r18
    add r20,r19
    rjmp .Ledge_offset
.Ledge_right:
    cpi r18,6
    breq .Ledge_right_boundary
    ldi r20,1
    rjmp .Ledge_horizontal
.Ledge_left:
    tst r18
    breq .Ledge_zero
    clr r20
.Ledge_horizontal:
    lsl r19
    mov r21,r19
    lsl r19
    add r20,r19
    add r20,r21
    add r20,r18
.Ledge_offset:
    ZGET r18,0x0f
    tst r18
    breq .Ledge_store
    tst r20
    breq .Ledge_store
    subi r20,lo8(-58)
    rjmp .Ledge_store
.Ledge_right_boundary:
    ldi r20,6
    rjmp .Ledge_store
.Ledge_zero:
    clr r20
.Ledge_store:
    DWRITE 0x059f
    mov r22,r20
    clr r24
    ret

.Llayout:
    DREAD 0x057e
    mov r18,r24
    ZGET r22,0xbc
    ZGET r23,0xbd
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Lpointer_error
    lsl r24                   /* source ASL/Y is eight-bit */
    ldi r22,lo8(0xc013)
    ldi r23,hi8(0xc013)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x11,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x12,r24
    clr r24
    ret
.Lpointer_error:
    ldi r24,1
    ret
.Lbit:
    ZGET r18,0x10
    dec r18
    mov r19,r18
    subi r19,8
    brmi .Lbit_low
    mov r18,r19
    ZGET r16,0x12
    rjmp .Lbit_mask
.Lbit_low:
    ZGET r16,0x11
.Lbit_mask:
    ldi r22,lo8(0xdbe3)
    ldi r23,hi8(0xdbe3)
    add r22,r18
    adc r23,r1
    call spy_data_read
    and r24,r16
    mov r22,r24
    clr r24
    ret
.Lquery:
    call .Lindex
    call .Llayout
    tst r24
    brne .Lquery_return
    call .Lbit
.Lquery_return:
    ret
.Lparams:
    clr r16
.Lparams_byte:
    ldi r22,lo8(0x05a5)
    ldi r23,hi8(0x05a5)
    add r22,r16
    adc r23,r1
    call spy_data_read
    movw r26,r14
    subi r26,lo8(-0x0d)
    sbci r27,hi8(-0x0d)
    add r26,r16
    adc r27,r1
    st X,r24
    inc r16
    cpi r16,5
    brne .Lparams_byte
    clr r24
    ret
.Lexit:
    call .Lindex
    mov r16,r22
    ZGET r18,0x5d
    ldi r22,lo8(0xcba7)
    ldi r23,hi8(0xcba7)
    add r22,r18
    adc r23,r1
    call spy_data_read
    clr r22
    cp r16,r24
    breq .Lexit_done
    inc r22
.Lexit_done:
    clr r24
    ret

.Lworld_clear:
    clr r16
    clr r20
.Lclear_plane_byte:
    ldi r22,lo8(0x06cd)
    ldi r23,hi8(0x06cd)
    add r22,r16
    adc r23,r1
    call spy_data_write
    ldi r22,lo8(0x063d)
    ldi r23,hi8(0x063d)
    add r22,r16
    adc r23,r1
    call spy_data_write
    ldi r22,lo8(0x05f5)
    ldi r23,hi8(0x05f5)
    add r22,r16
    adc r23,r1
    call spy_data_write
    ldi r22,lo8(0x0685)
    ldi r23,hi8(0x0685)
    add r22,r16
    adc r23,r1
    call spy_data_write
    ldi r22,lo8(0x05ad)
    ldi r23,hi8(0x05ad)
    add r22,r16
    adc r23,r1
    call spy_data_write
    ldi r22,lo8(0x0715)
    ldi r23,hi8(0x0715)
    add r22,r16
    adc r23,r1
    call spy_data_write
    inc r16
    cpi r16,72
    breq .Lclear_door_bits
    rjmp .Lclear_plane_byte
.Lclear_door_bits:
    ldi r22,lo8(0x05a0)
    ldi r23,hi8(0x05a0)
.Lclear_exit_byte:
    call spy_data_write
    inc r22
    cpi r22,0xa5
    brne .Lclear_exit_byte
    ldi r22,0x7f
.Lclear_door_byte:
    call spy_data_write
    inc r22
    cpi r22,0x9f
    brne .Lclear_door_byte
    clr r24
    ret

.Lcolor:
    ZGET r18,0x5d
    lsl r18
    ldi r22,lo8(0xc3a1)
    ldi r23,hi8(0xc3a1)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x1b,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x1c,r24
    call .Lindex
    mov r18,r22
    ZGET r22,0x1b
    ZGET r23,0x1c
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Lpointer_error
    ZSET 0x0d,r24
    mov r22,r24
    clr r24
    ret
.Lplayer_colors:
    clr r17
.Lplayer_color:
    movw r28,r14
    add r28,r17
    adc r29,r1
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    cpi r18,255
    breq .Lplayer_no_floor
    call .Lcolor
    tst r24
    brne .Lplayer_color_return
    mov r20,r22
    rjmp .Lplayer_color_write
.Lplayer_no_floor:
    clr r20
.Lplayer_color_write:
    ldi r22,0x6b
    add r22,r17
    /* r17 selects source actor offset $00/$20; palette slots differ by 4. */
    tst r17
    breq .Lplayer_color_destination
    ldi r22,0x6f
.Lplayer_color_destination:
    ldi r23,5
    call spy_data_write
    tst r17
    brne .Lplayer_color_done
    ldi r17,0x20
    rjmp .Lplayer_color
.Lplayer_color_done:
    clr r24
.Lplayer_color_return:
    ret

.Lplayer_palettes:
    ZGET r18,0x1d
    sbrc r18,3
    rjmp .Lplayer_first_special
    ZGET r18,0x3d
    sbrc r18,3
    rjmp .Lplayer_second_special
    clr r16
.Lplayer_background:
    ldi r22,lo8(0xc361)
    ldi r23,hi8(0xc361)
    add r22,r16
    adc r23,r1
    call spy_data_read
    mov r20,r24
    ldi r22,0x6a
    add r22,r16
    ldi r23,5
    call spy_data_write
    inc r16
    cpi r16,16
    brne .Lplayer_background
    call .Lplayer_colors
    tst r24
    SJNE .Lplayer_palette_return
    ZGET r18,0x2a
    cpi r18,13
    brne .Lplayer_second_map
    ldi r20,0x19
    DWRITE 0x056d
    ldi r20,0x21
    DWRITE 0x055d
.Lplayer_second_map:
    ZGET r18,0x4a
    cpi r18,13
    brne .Lplayer_palette_submit
    ldi r20,0x19
    DWRITE 0x0571
    ldi r20,0x21
    DWRITE 0x0561
    rjmp .Lplayer_palette_submit
.Lplayer_first_special:
    ldi r20,0x2a
    DWRITE 0x056b
    ldi r20,0x30
    rjmp .Lplayer_special_common
.Lplayer_second_special:
    ldi r20,0x2a
    DWRITE 0x056f
    ldi r20,0x10
.Lplayer_special_common:
    DWRITE 0x0567
.Lplayer_palette_submit:
    SCALL spy_palette_submit_c58e
.Lplayer_palette_return:
    ret
