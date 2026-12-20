/* Original object probes, player initialization and room geometry in AVR.
 * ABI: r25:r24=loaded source zero page, r22=actor offset $00/$20 where
 * applicable. Return r24=0/error; probe r22=$FF hit/$80 miss, adjacency
 * r22=logical $0D ($FF/0). Other register/flag results are not 6502 emulation.
 * r2-r17/Y preserved, r1=0. Source work/NMI phase remains separate work.
 */
#include "source_abi.h"
.macro AENTER
    SENTER
    mov r16,r22
.endm
.macro APUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    AENTER
    call \target
    SLEAVE
.endm
.macro ACTOR_PTR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm

APUBLIC spy_probe_xy_975a,.Lproject
APUBLIC spy_probe_record_96f6,.Lprobe
APUBLIC spy_probe_player_96be,.Ldetect
APUBLIC spy_object_facing_98f5,.Lfacing
APUBLIC spy_player_args_9933,.Largs
APUBLIC spy_player_spawn_99a5,.Lspawn
APUBLIC spy_room_cross_cc84,.Lcross
APUBLIC spy_room_respawn_ccc9,.Lrespawn
APUBLIC spy_room_stair_anim_cce4,.Lstair_animation
APUBLIC spy_enter_room_cc37,.Lenter_room
SPUBLIC spy_players_clear_9990,.Lclear_players
SPUBLIC spy_room_adjacent_8d6e,.Ladjacent

.section .text.spy_probe_players_96b3,"ax",@progbits
.global spy_probe_players_96b3
spy_probe_players_96b3:
    SENTER
    clr r16
    call .Ldetect
    tst r24
    brne .Lboth_detect_return
    ldi r16,32
    call .Ldetect
.Lboth_detect_return:
    SLEAVE

.section .text.spy_players_init_9974,"ax",@progbits
.global spy_players_init_9974
spy_players_init_9974:
    SENTER
    call .Lclear_players
    clr r16
    call .Lspawn
    tst r24
    brne .Linit_return
    ldi r16,32
    call .Lspawn
    tst r24
    brne .Linit_return
    ZSET 0x8b,r1
    ZSET 0xbe,r1
    ZSET 0x9d,r1
    ZSET 0x9e,r1
.Linit_return:
    SLEAVE

.section .text.spy_interaction_helpers,"ax",@progbits
.Lproject:
    ACTOR_PTR
    ldd r18,Y+0x1e
    ZSET 0x8c,r18
    ldd r18,Y+0x1f
    ZSET 0x8d,r18
    ldd r24,Y+0x25
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    mov r17,r24
    ldi r22,lo8(0x9789)
    ldi r23,hi8(0x9789)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZGET r18,0x8c
    add r18,r24
    lsr r18
    lsr r18
    lsr r18
    ZSET 0x8c,r18
    ldi r22,lo8(0x978d)
    ldi r23,hi8(0x978d)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZGET r18,0x8d
    add r18,r24
    lsr r18
    lsr r18
    lsr r18
    ZSET 0x8d,r18
    clr r24
    ret

/* $96F6: source Y is an eight-bit offset into dx/dy pairs terminated by $80.
 * The complete game scan only submits records 0..14. Unsupported records
 * return 2, rather than interpreting data as instructions. */
.Lprobe:
    ZGET r24,0x8e
    cpi r24,15
    brlo .Lprobe_valid
    ldi r24,2
    ret
.Lprobe_valid:
    lsl r24
    ldi r22,lo8(0x9791)
    ldi r23,hi8(0x9791)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x89,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x8a,r24
    clr r17
.Lprobe_pair:
    call .Lprobe_read
    inc r17
    cpi r24,0x80
    breq .Lprobe_miss
    ZGET r18,0x8c
    cp r24,r18
    brne .Lprobe_next
    call .Lprobe_read
    ZGET r18,0x8d
    cp r24,r18
    breq .Lprobe_hit
.Lprobe_next:
    inc r17
    rjmp .Lprobe_pair
.Lprobe_miss:
    ldi r22,0x80
    clr r24
    ret
.Lprobe_read:
    ZGET r22,0x89
    ZGET r23,0x8a
    add r22,r17
    adc r23,r1
    jmp spy_data_read
.Lprobe_hit:
    ACTOR_PTR
    ZGET r18,0x8e
    cpi r18,8
    brlo .Lprobe_low
    subi r18,8
    std Y+0x32,r1
    ldi r17,0x46
    rjmp .Lprobe_mask
.Lprobe_low:
    std Y+0x33,r1
    ldi r17,0x4e
.Lprobe_mask:
    ldi r22,lo8(0xdbe3)
    ldi r23,hi8(0xdbe3)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZGET r18,0x8e
    cpi r18,8
    brlo .Lprobe_store_low
    std Y+0x33,r24
    rjmp .Lprobe_snap
.Lprobe_store_low:
    std Y+0x32,r24
.Lprobe_snap:
    cpi r24,1
    brne .Lprobe_hit_return
    ldd r18,Y+0x37
    tst r18
    brne .Lprobe_hit_return
    std Y+0x1f,r17
    std Y+0x21,r17
.Lprobe_hit_return:
    ldi r22,255
    clr r24
    ret

.Ldetect:
    call .Lproject
    ACTOR_PTR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    SCALL spy_room_index_c9ae
    ldi r18,15
    ZSET 0x8e,r18
.Ldetect_object:
    ZGET r18,0x8e
    ZSET 0x10,r18
    tst r18
    breq .Ldetect_none
    dec r18
    ZSET 0x8e,r18
    SCALL spy_room_layout_cbd3
    tst r24
    brne .Ldetect_return
    SCALL spy_room_bit_cbe5
    tst r24
    brne .Ldetect_return
    tst r22
    breq .Ldetect_object
    call .Lprobe
    tst r24
    brne .Ldetect_return
    cpi r22,255                 /* source BNE follows CMP #$80, not TST A */
    brne .Ldetect_object
    ret
.Ldetect_none:
    ACTOR_PTR
    std Y+0x32,r1
    std Y+0x33,r1
    clr r22
    clr r24
.Ldetect_return:
    ret

.Lfacing:
    ZGET r18,0x0d
    lsr r18
    andi r18,15
    ZSET 0x0d,r18
    cpi r18,1
    breq .Lfacing_right
    cpi r18,4
    breq .Lfacing_up
    cpi r18,2
    breq .Lfacing_left
    cpi r18,8
    breq .Lfacing_down
    clr r24
    ret
.Lfacing_right:
    ldi r19,1
    rjmp .Lfacing_store
.Lfacing_up:
    ldi r19,8
    rjmp .Lfacing_store
.Lfacing_left:
    ldi r19,2
    rjmp .Lfacing_store
.Lfacing_down:
    ldi r19,4
.Lfacing_store:
    ACTOR_PTR
    ldd r18,Y+0x25
    andi r18,0xf0
    or r18,r19
    std Y+0x25,r18
    clr r24
    ret
.Largs:
    call .Lcoords
    ldd r18,Y+0x25
    ZSET 0x11,r18
    clr r24
    ret
.Lcoords:
    ACTOR_PTR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    clr r24
    ret

.Lclear_players:
    clr r16
    clr r20
.Lclear_player_byte:
    ldi r22,0x1d
    clr r23
    add r22,r16
    call spy_data_write
    ldi r22,0x3d
    add r22,r16
    call spy_data_write
    ldi r22,0x13
    ldi r23,4
    add r22,r16
    call spy_data_write
    ldi r22,0x33
    add r22,r16
    call spy_data_write
    inc r16
    cpi r16,32
    brne .Lclear_player_byte
    clr r24
    ret
.Lspawn:
    ACTOR_PTR
    ldi r18,0x80
    std Y+0x1d,r18
    ldi r18,0x5a
    std Y+0x1f,r18
    std Y+0x21,r18
    ldi r18,0x68
    std Y+0x1e,r18
    std Y+0x20,r18
    ldi r18,4
    std Y+0x25,r18
    ZGET r18,0x5d
    lsl r18
    ldi r22,lo8(0x9944)
    ldi r23,hi8(0x9944)
    add r22,r18
    adc r23,r1
    call spy_data_read
    ZSET 0x0d,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x0e,r24
    mov r17,r16
    swap r17
    andi r17,15
    ZGET r22,0x0d
    ZGET r23,0x0e
    add r22,r17
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Ldata_error
    std Y+0x22,r24
    mov r20,r24
    ldi r22,0x31
    ldi r23,4
    add r22,r16
    call spy_data_write
    inc r17
    ZGET r22,0x0d
    ZGET r23,0x0e
    add r22,r17
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Ldata_error
    std Y+0x23,r24
    mov r20,r24
    ldi r22,0x32
    ldi r23,4
    add r22,r16
    call spy_data_write
    ldi r20,1
    ldi r22,0x25
    add r22,r16
    call spy_data_write
    clr r24
    ret
.Ldata_error:
    ldi r24,1
    ret

.Ladjacent:
    ZGET r18,0x24
    ZGET r19,0x44
    cp r18,r19
    breq .Ladjacent_same_floor
    rjmp .Ladjacent_fail
.Ladjacent_same_floor:
    ZGET r17,0x0d
    clr r16
.Ladjacent_player:
    call .Lcoords
    SCALL spy_room_index_c9ae
    mov r18,r16
    tst r17
    breq .Ladjacent_destination
    ldi r19,32
    eor r18,r19
.Ladjacent_destination:
    tst r18
    brne .Ladjacent_second_index
    ZSET 0x10,r22
    rjmp .Ladjacent_next
.Ladjacent_second_index:
    ZSET 0x11,r22
.Ladjacent_next:
    tst r16
    brne .Ladjacent_direction
    ldi r16,32
    rjmp .Ladjacent_player
.Ladjacent_direction:
    ZGET r24,0x25
    tst r17
    breq .Ladjacent_have_direction
    ZGET r24,0x45
.Ladjacent_have_direction:
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    mov r16,r24
    ldi r18,255
    ZSET 0x0d,r18
    lsl r24
    ZSET 0x60,r24
    ldi r22,lo8(0x8dae)
    ldi r23,hi8(0x8dae)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x5e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x5f,r24
    cpi r16,4
    brlo .Ladjacent_defined
    ldi r24,2                   /* original $FF dispatch points into PPU I/O */
    ret
.Ladjacent_defined:
    ZGET r18,0x10
    ldi r20,10
    cpi r16,0
    breq .Ladjacent_right
    cpi r16,2
    breq .Ladjacent_left
    cpi r16,1
    breq .Ladjacent_up
    subi r18,lo8(-7)
    ldi r20,13
    rjmp .Ladjacent_compare
.Ladjacent_right:
    inc r18
    rjmp .Ladjacent_compare
.Ladjacent_left:
    dec r18
    ldi r20,11
    rjmp .Ladjacent_compare
.Ladjacent_up:
    subi r18,7
    ldi r20,12
.Ladjacent_compare:
    ZGET r19,0x11
    cp r18,r19
    brne .Ladjacent_fail
    ZSET 0x0e,r20
    ldi r22,255
    clr r24
    ret
.Ladjacent_fail:
    ZSET 0x0d,r1
    clr r22
    clr r24
    ret

.Lcross:
    ACTOR_PTR
    ldd r18,Y+0x1d
    andi r18,0xef
    std Y+0x1d,r18
    ldd r24,Y+0x25
    andi r24,15
    ZSET 0x1b,r24
    call spy_direction_8990
    ZSET 0x1c,r24
    mov r17,r24
    lsl r24
    ZSET 0x60,r24
    ldi r22,lo8(0xccb5)
    ldi r23,hi8(0xccb5)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x5e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x5f,r24
    cpi r17,4
    brlo .Lcross_defined
    ldi r24,2                   /* unsupported non-function source dispatch */
    ret
.Lcross_defined:
    cpi r17,0
    breq .Lcross_right
    cpi r17,2
    breq .Lcross_left
    ldd r18,Y+0x23
    cpi r17,1
    breq .Lcross_up
    inc r18
    rjmp .Lcross_vertical
.Lcross_up:
    dec r18
.Lcross_vertical:
    std Y+0x23,r18
    rjmp .Lrespawn
.Lcross_right:
    ldd r18,Y+0x22
    inc r18
    rjmp .Lcross_horizontal
.Lcross_left:
    ldd r18,Y+0x22
    dec r18
.Lcross_horizontal:
    std Y+0x22,r18
.Lrespawn:
    ACTOR_PTR
    ZGET r18,0x1c
    lsl r18
    ZSET 0x1c,r18
    ldi r22,lo8(0xccdc)
    ldi r23,hi8(0xccdc)
    add r22,r18
    adc r23,r1
    call spy_data_read
    std Y+0x1e,r24
    std Y+0x20,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    std Y+0x1f,r24
    std Y+0x21,r24
    clr r24
    ret
.Lstair_animation:
    ZGET r18,0x9d
    tst r16
    breq .Lstair_value
    ZGET r18,0x9e
.Lstair_value:
    cpi r18,13
    brmi .Lstair_done
    cpi r18,16
    brpl .Lstair_done
    ACTOR_PTR
    std Y+0x37,r18
    std Y+0x2f,r1
    ldi r18,15
    std Y+0x30,r18
    ldi r18,1
    std Y+0x2e,r18
.Lstair_done:
    clr r24
    ret
.Lenter_room:
    call .Lcross
    tst r24
    brne .Lenter_return
    SCALL spy_player_palettes_c5d3
    tst r24
    brne .Lenter_return
    ZSET 0xbb,r16
    SCALL spy_room_draw_ca89
    tst r24
    brne .Lenter_return
    call .Lstair_animation
.Lenter_return:
    ret
