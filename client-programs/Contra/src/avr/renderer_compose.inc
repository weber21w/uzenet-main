/* Hand-written dirty-mask compositor. GPL-3.0-or-later.
 * Persistent registers: r2 layered, r3 destination high, r4 actor count,
 * r5 buffer, r6 y, r7 left/cursor, r8 count, r9 initialized/cache limit,
 * r10:r11 bytes, r12 runs, r13 actor index, r14:r15 object pointer,
 * r16:r17 remaining mask, Y current sprite source or history pointer.
 */
.macro RENDER_INTERVAL_POINTER
    ldi r18,6
    mul r6,r18
    movw r30,r0
    clr r1
    mov r18,r16
    lsl r18
    add r30,r18
    adc r31,r1
    subi r30,lo8(-(dirty_left))
    sbci r31,hi8(-(dirty_left))
.endm
.section .text.compose_mobile,"ax",@progbits
.type compose_mobile,@function
compose_mobile:
    rjmp renderer_compose
.size compose_mobile,.-compose_mobile
.section .text.compose_layered,"ax",@progbits
.type compose_layered,@function
compose_layered:
    rjmp renderer_compose
.size compose_layered,.-compose_layered
.section .text.renderer_compose,"ax",@progbits
.type renderer_compose,@function
renderer_compose:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    call renderer_bake
    lds r5,back_buffer
    ldi r30,lo8(previous_baked_count)
    ldi r31,hi8(previous_baked_count)
    add r30,r5
    adc r31,r1
    ld r2,Z
    clr r3
    tst r5
    breq .Lrender_bank
    ldi r18,128
    mov r3,r18
.Lrender_bank:
    lds r4,draw_actor_count
    lds r7,draw_view_byte
    ldi r18,112
    sts dirty_top,r18
    sts dirty_bottom,r1
    clr r10
    clr r11
    clr r12
    sts renderer_runs_high,r1
    lds r9,jungle_object_count
    ldi r30,lo8(previous_count)
    ldi r31,hi8(previous_count)
    add r30,r5
    adc r31,r1
    ld r18,Z
    cp r9,r18
    brlo .Lrender_cache_limit
    mov r9,r18
.Lrender_cache_limit:
    call renderer_history_base
    ldi r30,lo8(previous_count)
    ldi r31,hi8(previous_count)
    add r30,r5
    adc r31,r1
    ld r16,Z
    clr r13
    ldi r18,lo8(objects)
    ldi r19,hi8(objects)
    movw r14,r18
    tst r16
    breq .Lrender_new_marks
.Lrender_old_mark:
    call renderer_cached
    tst r24
    brne .Lrender_old_next
    ldi r30,lo8(previous_opaque)
    ldi r31,hi8(previous_opaque)
    tst r5
    breq .Lrender_alpha_old_buffer
    adiw r30,16
.Lrender_alpha_old_buffer:
    add r30,r13
    adc r31,r1
    ld r23,Z
    cpi r23,OPAQUE_SPRITE_FIRST
    brsh .Lrender_old_rectangle
    ldi r30,lo8(previous_viewport)
    ldi r31,hi8(previous_viewport)
    add r30,r5
    adc r31,r1
    ld r25,Z
    ld r24,Y
    ldd r22,Y+1
    ldd r20,Y+2
    ldd r18,Y+3
    call renderer_mark_alpha
    rjmp .Lrender_old_next
.Lrender_old_rectangle:
    ld r24,Y
    ldd r20,Y+2
    cp r24,r7
    brsh .Lrender_old_left
    mov r19,r7
    sub r19,r24
    cp r19,r20
    brsh .Lrender_old_next
    sub r20,r19
    mov r24,r7
.Lrender_old_left:
    mov r19,r24
    sub r19,r7
    cpi r19,64
    brsh .Lrender_old_next
    ldi r18,64
    sub r18,r19
    cp r18,r20
    brsh .Lrender_old_width
    mov r20,r18
.Lrender_old_width:
    ldd r22,Y+1
    ldd r18,Y+3
    call mark
.Lrender_old_next:
    adiw r28,4
    ldi r18,5
    add r14,r18
    adc r15,r1
    inc r13
    cp r13,r16
    brlo .Lrender_old_mark
.Lrender_new_marks:
    ldi r18,128
    or r2,r18
    call renderer_history_base
    ldi r18,lo8(objects)
    ldi r19,hi8(objects)
    movw r14,r18
    lds r16,jungle_object_count
    clr r13
    tst r16
    breq .Lrender_rows_begin
.Lrender_new_mark:
    call renderer_cached
    tst r24
    brne .Lrender_new_next
    movw r30,r14
    ld r24,Z
    ldd r22,Z+1
    ldd r20,Z+2
    ldd r18,Z+3
    ldd r23,Z+4
    cpi r23,OPAQUE_SPRITE_FIRST
    brsh .Lrender_new_rectangle
    mov r25,r7
    call renderer_mark_alpha
    rjmp .Lrender_new_next
.Lrender_new_rectangle:
    call mark
.Lrender_new_next:
    adiw r28,4
    ldi r18,5
    add r14,r18
    adc r15,r1
    inc r13
    cp r13,r16
    brlo .Lrender_new_mark
.Lrender_rows_begin:
    lds r6,dirty_top
.Lrender_row:
    lds r18,dirty_bottom
    cp r6,r18
    brlo .Lrender_row_present
    rjmp .Lrender_finish
.Lrender_row_present:
    lds r4,draw_actor_count
    clr r16
.Lrender_next_run:
    cpi r16,3
    brlo .Lrender_interval
    /* Empty rows need no producer service; every written row does. */
    sbrc r4,7
    call renderer_service
    inc r6
    rjmp .Lrender_row
.Lrender_interval:
    RENDER_INTERVAL_POINTER
    ld r18,Z
    ldd r19,Z+1
    ldi r20,255
    st Z,r20
    inc r16
    cpi r18,255
    breq .Lrender_next_run
    lds r7,draw_view_byte
    add r7,r18
    mov r17,r19
    mov r8,r19
    sub r8,r18
    inc r8
.Lrender_join:
    cpi r16,3
    brsh .Lrender_span
    RENDER_INTERVAL_POINTER
    ld r18,Z
    cpi r18,255
    brne .Lrender_join_gap
    inc r16
    rjmp .Lrender_join
.Lrender_join_gap:
    mov r20,r18
    sub r20,r17
    cpi r20,16
    brsh .Lrender_span
    ldd r17,Z+1
    ldi r20,255
    st Z,r20
    inc r16
    lds r18,draw_view_byte
    add r18,r17
    inc r18
    sub r18,r7
    mov r8,r18
    rjmp .Lrender_join
.Lrender_span:
    ldi r18,128
    or r4,r18
    call renderer_background
.Lrender_objects_begin:
    lds r13,renderer_baked_count
    ldi r18,5
    mul r13,r18
    ldi r18,lo8(objects)
    ldi r19,hi8(objects)
    add r18,r0
    adc r19,r1
    clr r1
    movw r14,r18
    lds r18,draw_actor_count
    cp r13,r18
    brlo .Lrender_object
    rjmp .Lrender_objects_done
.Lrender_object:
    movw r30,r14
    ldd r18,Z+1
    mov r23,r6
    sub r23,r18
    ldd r18,Z+3
    cp r23,r18
    brlo .Lrender_object_row
    rjmp .Lrender_object_next
.Lrender_object_row:
    ld r24,Z
    ldd r20,Z+2
    clr r22
    cp r24,r7
    brsh .Lrender_object_left
    mov r22,r7
    sub r22,r24
    cp r22,r20
    brlo .Lrender_object_trim
    rjmp .Lrender_object_next
.Lrender_object_trim:
    sub r20,r22
    mov r24,r7
.Lrender_object_left:
    sub r24,r7
    cp r24,r8
    brlo .Lrender_object_visible
    rjmp .Lrender_object_next
.Lrender_object_visible:
    mov r18,r8
    sub r18,r24
    cp r18,r20
    brsh .Lrender_object_width
    mov r20,r18
.Lrender_object_width:
    sts renderer_dst,r24
    sts renderer_count,r20
    /* Compute a source row only for an intersecting actor/run pair. */
    mov r30,r13
    clr r31
    subi r30,lo8(-(object_stride))
    sbci r31,hi8(-(object_stride))
    ld r18,Z
    mul r23,r18
    movw r28,r0
    clr r1
    mov r30,r13
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(object_offsets))
    sbci r31,hi8(-(object_offsets))
    ld r18,Z+
    ld r19,Z
    add r28,r18
    adc r29,r19
    subi r28,lo8(-(sprite_pixels))
    sbci r29,hi8(-(sprite_pixels))
    add r28,r22
    adc r29,r1
.Lrender_blit:
    call renderer_arguments
    call JungleBlit
.Lrender_object_next:
    ldi r18,5
    add r14,r18
    adc r15,r1
    inc r13
    lds r18,draw_actor_count
    cp r13,r18
    brsh .Lrender_objects_done
    rjmp .Lrender_object
.Lrender_objects_done:
.Lrender_write:
    mov r24,r7
    mov r25,r6
    add r25,r3
    mov r22,r8
    clr r23
    call write_stage_row.constprop.6
    add r10,r8
    adc r11,r1
    inc r12
    brne .Lrender_run_counted
    lds r18,renderer_runs_high
    inc r18
    sts renderer_runs_high,r18
.Lrender_run_counted:
    rjmp .Lrender_next_run
.Lrender_finish:
    call renderer_history_base
    ldi r30,lo8(objects)
    ldi r31,hi8(objects)
    ldi r26,lo8(previous_opaque)
    ldi r27,hi8(previous_opaque)
    tst r5
    breq .Lrender_tags_base
    adiw r26,16
.Lrender_tags_base:
    clr r13
    lds r17,jungle_object_count
    lds r9,renderer_baked_count
    tst r17
    breq .Lrender_counts
.Lrender_save_history:
    ld r18,Z+
    st Y+,r18
    ld r18,Z+
    st Y+,r18
    ld r18,Z+
    st Y+,r18
    ld r18,Z+
    st Y+,r18
    ld r18,Z+
    st X+,r18
.Lrender_tag_skipped:
    inc r13
    cp r13,r17
    brlo .Lrender_save_history
.Lrender_counts:
    ldi r30,lo8(previous_viewport)
    ldi r31,hi8(previous_viewport)
    add r30,r5
    adc r31,r1
    lds r18,draw_view_byte
    st Z,r18
    ldi r30,lo8(previous_count)
    ldi r31,hi8(previous_count)
    add r30,r5
    adc r31,r1
    st Z,r17
    ldi r30,lo8(previous_baked_count)
    ldi r31,hi8(previous_baked_count)
    add r30,r5
    adc r31,r1
    st Z,r9
    sts jungle_last_restore_bytes,r10
    sts jungle_last_restore_bytes+1,r11
    sts jungle_last_restore_runs,r12
    lds r18,renderer_runs_high
    sts jungle_last_restore_runs+1,r18
    call renderer_unbake
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.size renderer_compose,.-renderer_compose

/* Private helpers preserve r2..r17 and Y unless documented. */
.type renderer_history_base,@function
renderer_history_base:
    ldi r28,lo8(history)
    ldi r29,hi8(history)
    tst r5
    breq .Lrender_history_ready
    subi r28,-64
    sbci r29,-1
.Lrender_history_ready:
    ret
.size renderer_history_base,.-renderer_history_base
.type renderer_cached,@function
renderer_cached:
    /* Folded tiles are independent of object-list insertion/removal. */
    sbrc r2,7
    rjmp .Lrender_cache_new_prefix
    mov r24,r2
    rjmp .Lrender_cache_prefix_ready
.Lrender_cache_new_prefix:
    lds r24,renderer_baked_count
.Lrender_cache_prefix_ready:
    cp r13,r24
    brsh .Lrender_indexed_cache
    rjmp renderer_tile_cached
.Lrender_indexed_cache:
    cp r13,r9
    brsh .Lrender_not_cached
    ldi r30,lo8(previous_opaque)
    ldi r31,hi8(previous_opaque)
    tst r5
    breq .Lrender_cached_buffer
    adiw r30,16
.Lrender_cached_buffer:
    add r30,r13
    adc r31,r1
    ld r18,Z
    movw r30,r14
    ldd r19,Z+4
    cp r18,r19
    brne .Lrender_not_cached
    ld r18,Y
    ld r19,Z
    cp r19,r18
    brlo .Lrender_not_cached
    breq .Lrender_cached_left
    lds r24,draw_view_byte
    cp r19,r24
    brne .Lrender_not_cached
.Lrender_cached_left:
    ldd r24,Y+2
    add r18,r24
    ldd r24,Z+2
    add r19,r24
    cp r18,r19
    brne .Lrender_not_cached
    ldd r18,Y+1
    ldd r19,Z+1
    cp r18,r19
    brne .Lrender_not_cached
    ldd r18,Y+3
    ldd r19,Z+3
    cp r18,r19
    brne .Lrender_not_cached
.Lrender_is_cached:
    ldi r24,1
    ret
.Lrender_not_cached:
    clr r24
    ret
.size renderer_cached,.-renderer_cached
.type renderer_background,@function
renderer_background:
    mov r24,r6
    mov r22,r7
    mov r20,r8
    clr r21
    jmp background_restore
.size renderer_background,.-renderer_background
.type renderer_arguments,@function
renderer_arguments:
    lds r24,renderer_dst
    clr r25
    subi r24,lo8(-(work))
    sbci r25,hi8(-(work))
    movw r22,r28
    lds r20,renderer_count
    clr r21
    ret
.size renderer_arguments,.-renderer_arguments
.type renderer_service,@function
renderer_service:
    lds r24,audio_due
    tst r24
    breq .Lrender_service_net
    call refill_audio
.Lrender_service_net:
    call NetworkPoll
    lds r24,projectile_due
    tst r24
    breq .Lrender_service_done
    jmp service_projectiles
.Lrender_service_done:
    ret
.size renderer_service,.-renderer_service
.section .bss.renderer_scratch,"aw",@nobits
renderer_dst: .space 1
renderer_count: .space 1
renderer_runs_high: .space 1
back_overlay_ready: .space 1

#include "renderer_tile_cache.inc"
#include "renderer_bake.inc"
#include "renderer_alpha.inc"
#include "renderer_bounds.inc"
