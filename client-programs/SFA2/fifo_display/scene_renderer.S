/* GPL-3.0-or-later. Hand-written pose preparation and frame publication.
 * All waits remain interruptible. Scanout pointers change only in the existing
 * guarded blanking slot; walk_busy is never set while waiting for that slot. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
#include "select_layout.h"
.section .progmem.RenderPreviewAnchors,"a",@progbits
RenderPreviewAnchors:
    .byte SFA2_SELECT_PREVIEW_ANCHOR_BYTES
/* Pointer to base + index*stride; scratch r18/r0/r1. */
.macro R_PTR lo,hi,index,stride,base
.if \stride == 1
    ldi \lo,lo8(\base)
    ldi \hi,hi8(\base)
    add \lo,\index
    adc \hi,r1
.else
    ldi r18,\stride
    mul \index,r18
    movw \lo,r0
    clr r1
    subi \lo,lo8(-(\base))
    sbci \hi,hi8(-(\base))
.endif
.endm
.macro R_ADD lo,hi,value
    subi \lo,lo8(-(\value))
    sbci \hi,hi8(-(\value))
.endm
/* Each slot's ReactionMotion.phase is fixed by the checked C bridge. */
.section .text.RenderPhase,"ax",@progbits
.type RenderPhase,@function
RenderPhase:
    tst r24
    breq 1f
    lds r24,game+128
    ret
1:  lds r24,game+114
    ret
.size RenderPhase,.-RenderPhase
.section .text.ActorPriority,"ax",@progbits
.global ActorPriority
.type ActorPriority,@function
ActorPriority:
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    tst r24
    breq 1f
    adiw r30,10
1:  ldd r18,Z+6
    tst r18
    brne .Rpriority_air
    ldd r18,Z+2
    cpi r18,15
    breq .Rpriority_low
    cpi r18,7
    brne .Rpriority_standing
    rcall RenderPhase
    cpi r24,5
    breq .Rpriority_low
    ldi r24,2
    ret
.Rpriority_standing:
    cpi r18,16
    breq .Rpriority_crouch
    subi r18,10
    cpi r18,4
    brlo .Rpriority_crouch
    ldi r24,2
    ret
.Rpriority_crouch:
    ldi r24,1
    ret
.Rpriority_low:
    clr r24
    ret
.Rpriority_air:
    ldi r24,3
    ret
.size ActorPriority,.-ActorPriority
.section .text.TakingHit,"ax",@progbits
.global TakingHit
.type TakingHit,@function
TakingHit:
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    tst r24
    breq 1f
    adiw r30,10
1:  ldd r18,Z+2
    cpi r18,5
    breq .Rtaking_yes
    cpi r18,14
    breq .Rtaking_yes
    cpi r18,7
    brne .Rtaking_no
    rcall RenderPhase
    cpi r24,5
    brne .Rtaking_yes
.Rtaking_no:
    clr r24
    ret
.Rtaking_yes:
    ldi r24,1
    ret
.size TakingHit,.-TakingHit
.section .text.DamageRows,"ax",@progbits
.global DamageRows
.type DamageRows,@function
DamageRows:
    tst r22
    brne 1f
    ret
1:  clr r25
    sbrc r24,7
    com r25
    movw r18,r24
    add r18,r22
    adc r19,r1
    ldi r20,L_WALK_TOP
    cp r24,r20
    cpc r25,r1
    brge 1f
    mov r24,r20
    clr r25
1:  ldi r20,L_WALK_BOTTOM
    cp r20,r18
    cpc r1,r19
    brge 1f
    mov r18,r20
    clr r19
1:  cp r24,r18
    cpc r25,r19
    brlt 1f
    ret
1:  lds r20,dirty_top
    cp r24,r20
    brsh 1f
    sts dirty_top,r24
1:  lds r20,dirty_bottom
    cp r20,r18
    brsh 1f
    sts dirty_bottom,r18
1:  ret
.size DamageRows,.-DamageRows

.section .text.ScanRows,"ax",@progbits
.global ScanRows
.type ScanRows,@function
ScanRows:
    push r12
    push r13
    push r16
    push r17
    push r28
    push r29
    ldi r28,lo8(walk_scanrows)
    ldi r29,hi8(walk_scanrows)
    lds r18,game_menu
    tst r18
    breq .Rscan_hud
    lds r24,super_bg
    call BackgroundAddress
    ADDI32 r22,r23,r24,r25,60
    movw r12,r22
    mov r16,r24
    ldi r18,200
    rjmp .Rscan_header
.Rscan_hud:
    ldi r24,lo8(L_WALK_HUD_OFFSET)
    ldi r25,hi8(L_WALK_HUD_OFFSET)
    movw r12,r24
    clr r16
    ldi r18,80
.Rscan_header:
    ldi r25,L_SFA2_HUD_LINES
1:  st Y+,r16
    st Y+,r13
    st Y+,r12
    add r12,r18
    adc r13,r1
    adc r16,r1
    dec r25
    brne 1b
    ldi r24,lo8(L_WALK_TOP*200)
    ldi r25,hi8(L_WALK_TOP*200)
    movw r12,r24
    lds r16,walk_front
    ldi r17,L_WALK_TOP
.Rscan_loop:
    lds r24,base_scroll
    cpi r17,(L_WALK_FLOOR_START+1)
    brlo 1f
    lds r24,camera
    mov r22,r17
    call RowCamera
1:  lsr r24
    clr r25
    add r24,r12
    adc r25,r13
    st Y+,r16
    st Y+,r25
    st Y+,r24
    ldi r18,200
    add r12,r18
    adc r13,r1
    inc r17
    cpi r17,L_WALK_BOTTOM
    brlo .Rscan_loop
    pop r29
    pop r28
    pop r17
    pop r16
    pop r13
    pop r12
    ret
.size ScanRows,.-ScanRows

/* Inline small block copy; X=source,Z=destination,count r24:r25. */
.macro R_COPY
    mov r18,r24
    or r18,r25
    breq .Rcopy_done_\@
.Rcopy_loop_\@:
    ld r18,X+
    st Z+,r18
    sbiw r24,1
    brne .Rcopy_loop_\@
.Rcopy_done_\@:
.endm
.section .text.Present,"ax",@progbits
.global Present,walk_publish_wait,walk_publish_commit,walk_presented
.type Present,@function
Present:
    lds r20,back
    subi r20,61
    R_PTR r30,r31,r20,10,history
    ldi r26,lo8(current)
    ldi r27,hi8(current)
    ldi r24,10
    clr r25
    R_COPY
    R_PTR r30,r31,r20,24,effect_history
    ldi r26,lo8(effects)
    ldi r27,hi8(effects)
    ldi r24,24
    clr r25
    R_COPY
    ldi r30,lo8(history_bg)
    ldi r31,hi8(history_bg)
    add r30,r20
    adc r31,r1
    lds r18,super_bg
    st Z,r18
    ldi r30,lo8(history_banner)
    ldi r31,hi8(history_banner)
    add r30,r20
    adc r31,r1
    lds r18,banner
    st Z,r18
    ldi r30,lo8(history_slide)
    ldi r31,hi8(history_slide)
    add r30,r20
    adc r31,r1
    lds r18,banner_slide
    st Z,r18
    ldi r30,lo8(history_camera)
    ldi r31,hi8(history_camera)
    add r30,r20
    adc r31,r1
    lds r18,camera
    st Z,r18
    clr r21
.Rpresent_bounds:
    R_PTR r30,r31,r20,4,history_graphics
    add r30,r21
    adc r31,r1
    add r30,r21
    adc r31,r1
    ldi r26,lo8(bounds_ids)
    ldi r27,hi8(bounds_ids)
    add r26,r21
    adc r27,r1
    add r26,r21
    adc r27,r1
    ld r24,X+
    ld r25,X
    ld r18,Z
    ldd r19,Z+1
    cp r24,r18
    cpc r25,r19
    breq .Rpresent_id_store
    R_PTR r30,r31,r21,14,frame_cache
    ldd r24,Z+4
    clr r25
    lsl r24
    rol r25
    ldi r26,lo8(bounds+1024)
    ldi r27,hi8(bounds+1024)
    add r27,r21
    ldi r30,lo8(bounds)
    ldi r31,hi8(bounds)
    mov r18,r20
    lsl r18
    add r18,r21
    add r31,r18
    R_COPY
.Rpresent_id_store:
    R_PTR r30,r31,r20,4,history_graphics
    add r30,r21
    adc r31,r1
    add r30,r21
    adc r31,r1
    ldi r26,lo8(bounds_ids)
    ldi r27,hi8(bounds_ids)
    add r26,r21
    adc r27,r1
    add r26,r21
    adc r27,r1
    ld r24,X+
    ld r25,X
    st Z,r24
    std Z+1,r25
    inc r21
    cpi r21,2
    brsh 991f
    rjmp .Rpresent_bounds
991:
walk_publish_wait:
    lds r18,walk_ready
    tst r18
    breq .Rpresent_ready
    lds r18,sync_phase
    tst r18
    breq .Rpresent_ready
    lds r18,sync_pulse
    cpi r18,(252-L_FIRST_RENDER_LINE-L_SFA2_VISIBLE_HEIGHT)
    brlo .Rpresent_ready
    lds r18,sync_pulse
    cpi r18,(252-L_FIRST_RENDER_LINE+9)
    brsh .Rpresent_ready
    rjmp walk_publish_wait
.Rpresent_ready:
    lds r26,walk_front
    lds r27,walk_front+1
    sbiw r26,61
    R_ADD r26,r27,history_bg
    ld r18,X
    lds r24,super_bg
    cp r24,r18
    breq .Rpresent_busy
    cpi r24,2
    brlo .Rpresent_palette0
    cpi r24,253
    breq .Rpresent_palette0
    call BackgroundAddress
    rjmp .Rpresent_palette_read
.Rpresent_palette0:
    ZERO32 r22,r23,r24,r25
.Rpresent_palette_read:
    ldi r20,lo8(walk_palette)
    ldi r21,hi8(walk_palette)
    ldi r18,16
    clr r19
    call AudioRead
.Rpresent_busy:
    ldi r18,1
    sts walk_busy,r18
walk_publish_commit:
    lds r24,walk_front
    lds r18,back
    sts walk_front+1,r1
    sts walk_front,r18
    sts back,r24
    lds r18,x
    sts walk_shown,r18
    lds r18,x+1
    sts walk_shown+1,r18
    lds r18,left
    sts walk_shown+2,r18
    lds r18,left+1
    sts walk_shown+3,r18
    lds r18,frame
    sts walk_shown+4,r18
    lds r18,camera
    sts walk_shown+5,r18
    lds r18,actions
    sts walk_actions,r18
    lds r18,actions+1
    sts walk_actions+1,r18
    call UpdatePalette
.Rpresent_scan:
    call ScanRows
    lds r24,walk_presentations
    lds r25,walk_presentations+1
    adiw r24,1
    sts walk_presentations+1,r25
    sts walk_presentations,r24
    lds r18,walk_ready
    tst r18
    breq 1f
    call FrameWindow
1:  sts walk_busy,r1
walk_presented:
    ldi r18,L_WALK_TOP
    sts line,r18
    ret
.size Present,.-Present

.section .text.TimeForRow,"ax",@progbits
.global TimeForRow
.type TimeForRow,@function
TimeForRow:
    lds r18,sync_phase
    tst r18
    breq .Rtime_yes
    ldi r24,252
    clr r25
    lds r18,first_render_line
    sub r24,r18
    sbc r25,r1
    lds r18,render_lines_count
    sub r24,r18
    sbc r25,r1
    lds r26,sync_pulse
    clr r27
    cp r24,r26
    cpc r25,r27
    brge .Rtime_yes
    ldi r24,lo8(260)
    ldi r25,hi8(260)
    lds r18,first_render_line
    sub r24,r18
    sbc r25,r1
    lds r26,sync_pulse
    cp r26,r24
    cpc r27,r25
    brge .Rtime_yes
    clr r24
    ret
.Rtime_yes:
    ldi r24,1
    ret
.size TimeForRow,.-TimeForRow

/* X/Z blocks, length r18; return0 equal,1 different. No saved registers. */
.section .text.RenderDifferent,"ax",@progbits
.type RenderDifferent,@function
RenderDifferent:
    clr r24
1:  ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne 2f
    dec r18
    brne 1b
    ret
2:  ldi r24,1
    ret
.size RenderDifferent,.-RenderDifferent

.macro R_EFFECT_HISTORY slot
    ldi r18,6
    mul \slot,r18
    mov r19,r0
    R_PTR r30,r31,r14,24,effect_history
    add r30,r19
    adc r31,r1
.endm
.macro R_RECT_HISTORY
    ldi r18,5
    mul r8,r18
    mov r19,r0
    R_PTR r30,r31,r14,10,history
    add r30,r19
    adc r31,r1
.endm
.macro R_GRAPHICS_HISTORY
    R_PTR r30,r31,r14,4,history_graphics
    add r30,r8
    adc r31,r1
    add r30,r8
    adc r31,r1
.endm
.macro R_SIGN high,low
    clr \high
    sbrc \low,7
    com \high
.endm
.section .text.Poses,"ax",@progbits
.global Poses
.type Poses,@function
Poses:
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
    lds r24,super_bg
    call BackgroundAddress
    sts scene_background,r22
    sts scene_background+1,r23
    sts scene_background+2,r24
    sts scene_background+3,r25
    ldi r18,L_WALK_BOTTOM
    sts dirty_top,r18
    ldi r18,L_WALK_TOP
    sts dirty_bottom,r18
    lds r24,camera
    ldi r22,L_WALK_TOP
    call RowCamera
    sts base_scroll,r24
    lds r24,back
    subi r24,61
    mov r14,r24
    ldi r30,lo8(history_camera)
    ldi r31,hi8(history_camera)
    add r30,r14
    adc r31,r1
    ld r24,Z
    ldi r22,L_WALK_TOP
    call RowCamera
    sts old_base_scroll,r24
    clr r24
    call ActorPriority
    mov r15,r24
    ldi r24,1
    call ActorPriority
    clr r16
    cp r24,r15
    brsh 1f
    inc r16
1:  sts walk_first_actor,r16
    clr r24
    call TakingHit
    mov r15,r24
    ldi r24,1
    call TakingHit
    cp r24,r15
    breq 1f
    sts walk_first_actor,r24
1:  clr r8
.Rpose_actor:
    R_PTR r28,r29,r8,14,frame_cache
    R_PTR r30,r31,r8,8,actors
    movw r12,r30
    R_PTR r30,r31,r8,2,frame_ids
    ld r10,Z
    ldd r11,Z+1
    call RenderCachedPointer
    ld r18,Z
    ldd r19,Z+1
    cp r10,r18
    cpc r11,r19
    brne 1f
    rjmp .Rpose_descriptor_ready
1:  lds r18,game_menu
    cpi r18,1
    breq .Rpose_descriptor_read
    tst r18
    breq .Rpose_descriptor_read
    movw r30,r28
    ldi r18,14
1:  st Z+,r1
    dec r18
    brne 1b
    rjmp .Rpose_descriptor_cached
.Rpose_descriptor_read:
    mov r19,r11
    cpi r18,1
    brne 1f
    andi r19,127
1:  ldi r18,14
    mul r10,r18
    movw r22,r0
    clr r24
    clr r25
    mul r19,r18
    add r23,r0
    adc r24,r1
    clr r1
    adc r25,r1
    lds r18,game_menu
    cpi r18,1
    brne 1f
    ADDI32 r22,r23,r24,r25,L_MENU_IDLE_SLOT
    rjmp 2f
1:  ADDI32 r22,r23,r24,r25,L_FRAME_TABLE_OFFSET
2:  movw r20,r28
    ldi r18,14
    clr r19
    call AudioRead
.Rpose_descriptor_cached:
    call RenderCachedPointer
    st Z,r10
    std Z+1,r11
.Rpose_descriptor_ready:
    R_PTR r30,r31,r8,1,left
    ld r9,Z
    call RenderGamePointer
    ldd r19,Z+2
    R_PTR r30,r31,r8,1,actions
    st Z,r19
    ldd r15,Y+3
    ldd r16,Y+4
    movw r30,r12
    std Z+4,r15
    std Z+5,r16
    ldd r22,Y+0
    ldd r23,Y+1
    ldd r24,Y+2
    clr r25
    tst r9
    breq 1f
    mov r18,r15
    lsr r18
    mul r18,r16
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    adc r25,r1
1:  tst r8
    breq 1f
    lds r18,game_menu
    cpi r18,1
    breq 1f
    ADDI32 r22,r23,r24,r25,L_ALTERNATE_GRAPHICS_DELTA
1:  ST32 r22,r23,r24,r25,Z,0
    call RenderGamePointer
    ldd r18,Z+2
    ldd r19,Z+8
    clr r17
    cpi r18,21
    brne 1f
    tst r19
    breq 1f
    inc r17
1:  R_PTR r30,r31,r8,1,walk_vertical_flip
    st Z,r17
    lsl r10
    rol r11
    or r10,r9
    lds r18,walk_first_actor
    tst r18
    breq 1f
    ldi r18,64
    or r11,r18
1:  tst r17
    breq 1f
    ldi r18,128
    or r11,r18
1:  call RenderBoundsPointer
    ld r18,Z
    ldd r19,Z+1
    cp r18,r10
    cpc r19,r11
    brne 1f
    rjmp .Rpose_bounds_ready
1:  tst r16
    breq .Rpose_flip_bounds
    ldd r20,Y+12
    ldd r21,Y+13
    tst r9
    breq 1f
    mov r18,r16
    clr r19
    subi r18,249
    sbci r19,255
    lsr r19
    ror r18
    lsr r19
    ror r18
    lsr r19
    ror r18
    add r20,r18
    adc r21,r19
1:  movw r22,r20
    clr r24
    clr r25
    ldi r18,4
1:  lsl r22
    rol r23
    rol r24
    rol r25
    dec r18
    brne 1b
    lds r18,game_menu
    cpi r18,1
    brne 1f
    ADDI32 r22,r23,r24,r25,L_MENU_IDLE_BOUNDS
    rjmp 2f
1:  ADDI32 r22,r23,r24,r25,L_WALK_BOUNDS_OFFSET
2:  ldi r20,lo8(bounds+1024)
    ldi r21,hi8(bounds+1024)
    add r21,r8
    mov r18,r16
    clr r19
    lsl r18
    rol r19
    call AudioRead
.Rpose_flip_bounds:
    tst r17
    breq .Rpose_bounds_store
    mov r20,r16
    lsr r20
    breq .Rpose_bounds_store
    ldi r26,lo8(bounds+1024)
    ldi r27,hi8(bounds+1024)
    add r27,r8
    movw r30,r26
    mov r18,r16
    clr r19
    subi r18,1
    lsl r18
    rol r19
    add r30,r18
    adc r31,r19
1:  ld r18,X
    ld r19,Z
    st X+,r19
    st Z,r18
    ld r18,X
    ldd r19,Z+1
    st X+,r19
    std Z+1,r18
    sbiw r30,2
    dec r20
    brne 1b
.Rpose_bounds_store:
    call RenderBoundsPointer
    st Z,r10
    std Z+1,r11
.Rpose_bounds_ready:
    lds r18,game_menu
    cpi r18,1
    brne .Rpose_position
    tst r8
    brne .Rpose_position
    lds r30,game_player
    clr r31
    subi r30,lo8(-(RenderPreviewAnchors))
    sbci r31,hi8(-(RenderPreviewAnchors))
    lpm r24,Z
    clr r25
    rjmp .Rpose_anchor
.Rpose_position:
    R_PTR r30,r31,r8,1,x
    ld r24,Z
    clr r25
    adiw r24,16
.Rpose_anchor:
    mov r18,r15
    lsr r18
    sub r24,r18
    sbc r25,r1
    ldd r18,Y+5
    R_SIGN r19,r18
    tst r9
    breq 1f
    com r18
    com r19
    subi r18,255
    sbci r19,255
1:  add r24,r18
    adc r25,r19
    lds r18,game_menu
    cpi r18,1
    brne .Rpose_clamp
    tst r8
    breq .Rpose_position_store
.Rpose_clamp:
    sbrs r25,7
    rjmp 1f
    clr r24
    clr r25
1:  ldi r22,160
    clr r23
    sub r22,r15
    sbc r23,r1
    cp r22,r24
    cpc r23,r25
    brge .Rpose_position_store
    movw r24,r22
.Rpose_position_store:
    andi r24,254
    movw r30,r12
    std Z+6,r24
    ldd r18,Y+6
    tst r17
    breq 1f
    ldi r24,(L_WALK_FEET-8-L_WALK_HEIGHT*5/7)
    sub r24,r18
    rjmp 2f
1:  ldi r24,L_WALK_FEET
    sub r24,r16
    add r24,r18
2:  call RenderGamePointer
    ldd r18,Z+6
    sub r24,r18
    ldd r9,Z+2
    ldi r18,21
    cp r9,r18
    brne 1f
    ldd r18,Z+7
    add r24,r18
1:  movw r30,r12
    std Z+7,r24
    ldi r18,21
    cp r9,r18
    breq 1f
    rjmp .Rpose_resting
1:  R_SIGN r25,r24
    movw r18,r24
    add r18,r16
    adc r19,r1
    ldi r20,(L_WALK_FEET+5)
    cp r18,r20
    cpc r19,r1
    brge 1f
    rjmp .Rpose_resting
1:  ldi r18,(L_WALK_FEET+4)
    cp r24,r18
    cpc r25,r1
    brlt 1f
    clr r18
    rjmp 2f
1:  sub r18,r24
2:  tst r17
    breq .Rpose_clip_height
    mov r21,r18
    mov r19,r16
    sub r19,r18
    mov r20,r15
    lsr r20
    mul r19,r20
    movw r30,r12
    LD32 r22,r23,r24,r25,Z,0
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    adc r25,r1
    ST32 r22,r23,r24,r25,Z,0
    mov r18,r21
.Rpose_clip_height:
    mov r16,r18
    movw r30,r12
    std Z+5,r16
.Rpose_resting:
    mov r24,r8
    call FighterIdentity
    cpi r24,2
    breq .Rpose_menu
    ldi r18,7
    cp r9,r18
    breq .Rpose_rest_ko
    ldi r18,15
    cp r9,r18
    brne .Rpose_menu
    mov r24,r8
    rcall RenderPhase
    cpi r24,1
    breq .Rpose_rest_check
    rjmp .Rpose_menu
.Rpose_rest_ko:
    mov r24,r8
    rcall RenderPhase
    cpi r24,5
    brne .Rpose_menu
.Rpose_rest_check:
    movw r30,r12
    ldd r24,Z+7
    R_SIGN r25,r24
    add r24,r16
    adc r25,r1
    ldi r18,(L_WALK_FEET+1)
    cp r24,r18
    cpc r25,r1
    brlt .Rpose_menu
    ldi r24,L_WALK_FEET
    sub r24,r16
    std Z+7,r24
.Rpose_menu:
    lds r18,game_menu
    tst r18
    breq .Rpose_current
    cpi r18,2
    brlo 1f
    clr r15
    clr r16
    movw r30,r12
    std Z+4,r15
    std Z+5,r16
    rjmp .Rpose_current
1:  tst r8
    brne .Rpose_cursor
    movw r30,r12
    ldd r24,Z+7
    subi r24,-(116-L_WALK_FEET)
    std Z+7,r24
    rjmp .Rpose_current
.Rpose_cursor:
    lds r24,game_player
    mov r18,r24
    cpi r18,6
    brlo 1f
    subi r24,1
1:  cpi r18,15
    brlo 1f
    subi r24,1
1:  clr r25
    ldi r22,7
    clr r23
    call __udivmodhi4
    ldi r18,14
    mul r24,r18
    mov r24,r0
    clr r1
    subi r24,-2
    movw r30,r12
    std Z+6,r24
    ldi r18,13
    mul r22,r18
    mov r24,r0
    clr r1
    subi r24,-88
    std Z+7,r24
.Rpose_current:
    movw r30,r12
    ldd r24,Z+6
    clr r25
    lds r18,camera
    add r24,r18
    adc r25,r1
    ldd r22,Z+7
    call RenderCurrentPointer
    st X+,r24
    st X+,r25
    st X+,r22
    st X+,r15
    st X,r16
    ldi r30,lo8(history_camera)
    ldi r31,hi8(history_camera)
    add r30,r14
    adc r31,r1
    ld r18,Z
    lds r19,camera
    cp r18,r19
    brne .Rpose_actor_dirty
    R_GRAPHICS_HISTORY
    ld r18,Z
    ldd r19,Z+1
    cp r18,r10
    cpc r19,r11
    brne .Rpose_actor_dirty
    call RenderCurrentPointer
    R_RECT_HISTORY
    ldi r18,5
    rcall RenderDifferent
    rjmp .Rpose_actor_dirty_store
.Rpose_actor_dirty:
    ldi r24,1
.Rpose_actor_dirty_store:
    R_PTR r30,r31,r8,1,dirty_actor
    st Z,r24
    tst r24
    breq .Rpose_effects
    R_PTR r30,r31,r8,5,current
    ldd r24,Z+2
    ldd r22,Z+4
    call DamageRows
    R_RECT_HISTORY
    ldd r24,Z+2
    ldd r22,Z+4
    call DamageRows
.Rpose_effects:
    ldi r30,lo8(history_camera)
    ldi r31,hi8(history_camera)
    add r30,r14
    adc r31,r1
    ld r18,Z
    lds r19,camera
    cp r18,r19
    brne .Rpose_effect_dirty
    R_PTR r26,r27,r8,6,effects
    R_EFFECT_HISTORY r8
    ldi r18,6
    rcall RenderDifferent
    tst r24
    brne .Rpose_effect_dirty
    mov r9,r8
    ldi r18,2
    add r9,r18
    R_PTR r26,r27,r9,6,effects
    R_EFFECT_HISTORY r9
    ldi r18,6
    rcall RenderDifferent
    rjmp .Rpose_effect_store
.Rpose_effect_dirty:
    ldi r24,1
.Rpose_effect_store:
    R_PTR r30,r31,r8,1,dirty_effect
    st Z,r24
    tst r24
    breq .Rpose_next
    mov r9,r8
.Rpose_effect_rows:
    R_PTR r30,r31,r9,6,effects
    ldd r18,Z+2
    tst r18
    breq 1f
    ldd r24,Z+5
    ldi r22,L_PROJECTILE_HEIGHT
    call DamageRows
1:  R_EFFECT_HISTORY r9
    ldd r18,Z+2
    tst r18
    breq 1f
    ldd r24,Z+5
    ldi r22,L_PROJECTILE_HEIGHT
    call DamageRows
1:  ldi r18,2
    add r9,r18
    ldi r18,4
    cp r9,r18
    brlo .Rpose_effect_rows
.Rpose_next:
    inc r8
    ldi r18,2
    cp r8,r18
    brsh 1f
    rjmp .Rpose_actor
1:  ldi r30,lo8(history_banner)
    ldi r31,hi8(history_banner)
    add r30,r14
    adc r31,r1
    ld r19,Z
    lds r18,banner
    cp r18,r19
    brne .Rpose_banner_dirty
    ldi r30,lo8(history_slide)
    ldi r31,hi8(history_slide)
    add r30,r14
    adc r31,r1
    ld r20,Z
    lds r18,banner_slide
    cp r18,r20
    brne .Rpose_banner_dirty
    clr r24
    tst r19
    breq .Rpose_banner_store
    ldi r30,lo8(history_camera)
    ldi r31,hi8(history_camera)
    add r30,r14
    adc r31,r1
    ld r19,Z
    lds r18,camera
    cp r18,r19
    breq .Rpose_banner_store
.Rpose_banner_dirty:
    ldi r24,1
.Rpose_banner_store:
    sts banner_dirty,r24
    tst r24
    breq 1f
    lds r24,banner_y
    ldi r22,24
    call DamageRows
1:  lds r18,game_menu
    tst r18
    brne 1f
    ldi r24,20
    ldi r22,5
    call DamageRows
1:  ldi r30,lo8(history_bg)
    ldi r31,hi8(history_bg)
    add r30,r14
    adc r31,r1
    ld r19,Z
    lds r18,super_bg
    cp r18,r19
    breq 1f
    ldi r18,L_WALK_TOP
    sts dirty_top,r18
    ldi r18,L_WALK_BOTTOM
    sts dirty_bottom,r18
1:  pop r29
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
    ret
.size Poses,.-Poses

.section .text.RenderGamePointer,"ax",@progbits
.type RenderGamePointer,@function
RenderGamePointer:
    R_PTR r30,r31,r8,10,game
    ret

.section .text.RenderCachedPointer,"ax",@progbits
.type RenderCachedPointer,@function
RenderCachedPointer:
    R_PTR r30,r31,r8,2,cached_ids
    ret

.section .text.RenderBoundsPointer,"ax",@progbits
.type RenderBoundsPointer,@function
RenderBoundsPointer:
    R_PTR r30,r31,r8,2,bounds_ids
    ret

.section .text.RenderCurrentPointer,"ax",@progbits
.type RenderCurrentPointer,@function
RenderCurrentPointer:
    R_PTR r26,r27,r8,5,current
    ret
