/* Room routines use the same source-state/video-only adapter contract as the
 * graphics oracle, with a separate driver so extending room work does not
 * change the already-verified graphics fixture. */
#include <avr/io.h>
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.section .bss
.global room_kind,room_status,room_value,room_pads,room_waits,room_samples
room_kind: .skip 1
room_status: .skip 1
room_value: .skip 1
room_pads: .skip 3
room_waits: .skip 2
room_samples: .skip 2
.section .progmem.room_fixture,"a",@progbits
room_filename: .ascii "FIXTURE UZE"
room_functions:
    .word pm(spy_room_index_c9ae),pm(spy_room_edge_c9cb),pm(spy_room_layout_cbd3)
    .word pm(spy_room_bit_cbe5),pm(spy_room_query_cbc9),pm(spy_room_params_cb16)
    .word pm(spy_room_exit_cbaf),pm(spy_world_clear_cbff),pm(spy_room_color_c5ae)
    .word pm(spy_player_colors_c643),pm(spy_player_palettes_c5d3)
    .word pm(spy_room_door_8d3d),pm(spy_room_lock_8d44),pm(spy_room_wait_cb11)
    .word pm(spy_room_outline_c67e),pm(spy_room_object_c6e4)
    .word pm(spy_room_object_position_c6f7),pm(spy_room_object_args_c750)
    .word pm(spy_room_door_command_cb30),pm(spy_room_stair_command_cb5d)
    .word pm(spy_room_exit_draw_cb98),pm(spy_room_draw_ca96),pm(spy_room_draw_ca89)
.section .text.main,"ax",@progbits
.global main,room_ready,room_run,room_returned,room_done,room_failed
main:
    cli
    ldi r24,lo8(room_filename)
    ldi r25,hi8(room_filename)
    call spy_storage_start
    tst r24
    breq room_ready
    rjmp room_failed
room_ready:
room_run:
    sts room_waits,r1
    sts room_waits+1,r1
    sts room_samples,r1
    sts room_samples+1,r1
    call spy_state_load
    lds r18,room_kind
    lsl r18
    ldi r30,lo8(room_functions)
    ldi r31,hi8(room_functions)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r31,Z
    mov r30,r18
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    icall
room_returned:
    sts room_status,r24
    sts room_value,r22
    call spy_state_commit
room_done:
    rjmp room_run
room_failed:
    ldi r24,255
    sts room_status,r24
    rjmp room_failed
.section .text.spy_gfx_wait,"ax",@progbits
.global spy_gfx_wait
spy_gfx_wait:
    lds r24,room_waits
    lds r25,room_waits+1
    adiw r24,1
    sts room_waits,r24
    sts room_waits+1,r25
    call spy_state_commit
    movw r24,r14
    call spy_ppu_tick_930c
    clr r24
    ret
.section .text.spy_gfx_sample,"ax",@progbits
.global spy_gfx_sample
spy_gfx_sample:
    lds r24,room_samples
    lds r25,room_samples+1
    adiw r24,1
    sts room_samples,r24
    sts room_samples+1,r25
    lds r24,room_pads
    lds r22,room_pads+1
    lds r20,room_pads+2
    or r22,r20
    ret
.section .text.spy_palette_delay,"ax",@progbits
.global spy_palette_delay
spy_palette_delay:
    ldi r24,4                   /* these room entry points do not fade */
    ret
