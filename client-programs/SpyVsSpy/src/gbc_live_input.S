/* Live local input and source locomotion scheduling. Frame services/pads run
 * every field. 00:0FD1/1066 gate the sampled game's actor step to three fields.
 * Initial-room collision runs after source animation movement; room loading,
 * shared-room contact and the source action prefix remain pending. */
#include <avr/io.h>
#include "../data/gbc/live/config.inc"
.section .bss
.global gbc_pending_actions
gbc_pending_actions: .skip 2
.section .text.gbc_live_service,"ax",@progbits
.global gbc_live_service
/* Preserve callee-saved Y; return r24=1 on a source actor step, else zero. */
gbc_live_service:
    lds r24,joypad1_status_lo
    lds r25,joypad1_status_lo+1
    call gbc_pad_to_source
    sts gbc_pad1,r24
    lds r24,joypad2_status_lo
    lds r25,joypad2_status_lo+1
    call gbc_pad_to_source
    sts gbc_pad2,r24
    lds r24,gbc_logic_fields
    lds r25,gbc_logic_fields+1
    adiw r24,1
    sts gbc_logic_fields,r24
    sts gbc_logic_fields+1,r25
    lds r18,gbc_logic_phase
    inc r18
    cpi r18,3
    brsh .Lsource_tick
    sts gbc_logic_phase,r18
    clr r24
    ret
.Lsource_tick:
    sts gbc_logic_phase,r1
    sts gbc_logic_fault,r1
    push r28
    push r29
    lds r24,gbc_pad1
    clr r22
    call gbc_input_update
    lds r24,gbc_pad2
    ldi r22,1
    call gbc_input_update
    ldi r28,lo8(gbc_actors)
    ldi r29,hi8(gbc_actors)
    rcall .Lstep_actor
    ldi r28,lo8(gbc_actors+64)
    ldi r29,hi8(gbc_actors+64)
    rcall .Lstep_actor
    lds r18,gbc_pressed
    andi r18,15
    sts gbc_pending_actions,r18
    lds r18,gbc_pressed+1
    andi r18,15
    sts gbc_pending_actions+1,r18
    lds r24,gbc_logic_ticks
    lds r25,gbc_logic_ticks+1
    adiw r24,1
    sts gbc_logic_ticks,r24
    sts gbc_logic_ticks+1,r25
    pop r29
    pop r28
    ldi r24,1
    ret
.Lstep_actor:
    call gbc_route_input
    ld r18,Y
    sbrs r18,7
    ret
    sbrc r18,4
    ret
    call gbc_walk_tail
    call gbc_animation_update
    call gbc_collision_update
    jmp gbc_graphics_update
.section .text.gbc_live_commands,"ax",@progbits
.global gbc_live_commands
/* 00:3AA6/3AC8/088C coordinate and metasprite path, using ROM-converted
 * source templates. Per-line admission and BG priority stay in compositor. */
gbc_live_commands:
    push r28
    push r29
    ldi r26,lo8(gbc_commands)
    ldi r27,hi8(gbc_commands)
    ldi r24,lo8(320)
    ldi r25,hi8(320)
.Lcommands_clear:
    st X+,r1
    sbiw r24,1
    brne .Lcommands_clear
    ldi r26,lo8(gbc_commands)
    ldi r27,hi8(gbc_commands)
    ldi r28,lo8(gbc_actors)
    ldi r29,hi8(gbc_actors)
    clr r21
    clr r25
    rcall .Lemit_actor
    ldi r28,lo8(gbc_actors+64)
    ldi r29,hi8(gbc_actors+64)
    ldi r21,20
    ldi r25,72
    rcall .Lemit_actor
    ldi r30,lo8(gbc_static_commands)
    ldi r31,hi8(gbc_static_commands)
    ldi r18,GBC_LIVE_STATIC_COUNT*8
.Lstatic_commands:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lstatic_commands
    pop r29
    pop r28
    ret
.Lemit_actor:
    ld r18,Y
    sbrs r18,7
    ret
    sbrc r18,4
    ret
    ldd r18,Y+0x29
    cpi r18,20
    brsh .Lemit_bad_image
    add r18,r21
    lsl r18
    ldi r30,lo8(gbc_live_roots)
    ldi r31,hi8(gbc_live_roots)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    movw r30,r18
    ldd r22,Y+0x12
    subi r22,248
    ldd r23,Y+0x16
    subi r23,240
    add r23,r25
    lpm r20,Z+
.Lemit_cell:
    lpm r19,Z+
    add r19,r23
    lpm r18,Z+
    add r18,r22
    cpi r19,168
    brsh .Lemit_clipped
    cpi r18,176
    brsh .Lemit_clipped
    st X+,r19
    st X+,r18
    .rept 4
    lpm r18,Z+
    st X+,r18
    .endr
    st X+,r1
    st X+,r1
.Lemit_next:
    dec r20
    brne .Lemit_cell
    ret
.Lemit_clipped:
    adiw r30,4
    rjmp .Lemit_next
.Lemit_bad_image:
    ldi r18,8
    sts gbc_logic_fault,r18
    ret
