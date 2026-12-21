/* GPL-3.0-or-later. Foreground packed-byte compositor, AVR-GCC ABI.
 * This code never disables interrupts. Every transfer independently observes
 * the same raster exclusion window as AudioBusWait. Audio ISR uses SRAM only.
 */
#include <avr/io.h>
#include "assets.h"
#if SAMSHO4_BUILD
#include "samsho4_frontend.h"
#define ROUND_BANNER_HEIGHT 48
#else
#define ROUND_BANNER_HEIGHT 24
#endif
#include "frontend_assets.h"
#include "videoMode.def.h"
#include "stage_scroll.h"
#if (SFA2_ASM_SPAN || SFA2_ASM_ROW) && (!SFA2_PLAYABLE || WALK_HEIGHT != 128)
#error Assembly compositor requires the 128-row playable asset layout
#endif
#if SFA2_ASM_ROW
#if SFA2_ASM_SPAN
#define ROW_SPAN SpanCore
#else
#define ROW_SPAN Span
#endif
/* C ABI is preserved once per foreground batch. SpanCore keeps r5=line and
 * r9:r8=floor shift; everything else may be reused. Only the second interval
 * must survive a first, disjoint span. r7:r6 holds the old floor shift while
 * constructing intervals; r4 selects the displayed-buffer history.
 */
.macro ROW_SAVE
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
.endm
.macro ROW_RESTORE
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
.endm
.section .text.Row,"ax",@progbits
.global Row
.type Row,@function
/* Single-row C entry retained for loading and reference tests. */
Row:
    ROW_SAVE
    call RowCore
    ROW_RESTORE
.size Row,.-Row
.section .text.Rows,"ax",@progbits
.global Rows
.type Rows,@function
/* Keep the C caller's registers on the stack across adjacent rows. The
 * condition is exactly TimeForRow; each SPI transaction still has its own
 * GraphicsBusWait. Return before presentation, gameplay or HUD scheduling. */
Rows:
    ROW_SAVE
#if SAMSHO4_BUILD
    /* Bound each batch so camera redraws cannot starve the audio rings. */
    ldi r24,8
    push r24
#endif
    rjmp .Lbatch_test
.Lbatch_loop:
    call RowCore
#if SAMSHO4_BUILD
    pop r24
    dec r24
    push r24
    breq .Lbatch_return
#endif
.Lbatch_test:
    lds r24,line
    cpi r24,WALK_BOTTOM
    brsh .Lbatch_return
    lds r24,sync_phase
    tst r24
    breq .Lbatch_loop
    lds r24,sync_pulse
    ldi r19,252
    lds r18,first_render_line
    sub r19,r18
    mov r18,r19
    subi r18,lo8(-8)
    cp r24,r18
    brsh .Lbatch_loop
    lds r18,render_lines_count
    sub r19,r18
    cp r19,r24
    brsh .Lbatch_loop
.Lbatch_return:
#if SAMSHO4_BUILD
    pop r24
#endif
    ROW_RESTORE
.size Rows,.-Rows
.section .text.RowCore,"ax",@progbits
.global RowCore
.type RowCore,@function
RowCore:
    lds r24,line
    lds r18,dirty_top
    cp r24,r18
    brsh 1f
    mov r24,r18
    sts line,r24
1:  lds r18,dirty_bottom
    cp r24,r18
    brlo 2f
    ldi r24,WALK_BOTTOM
    sts line,r24
    ret
2:
    mov r5,r24
    lds r18,back
    subi r18,61
    mov r4,r18
    lds r17,camera
    lds r24,base_scroll
    mov r18,r5
    cpi r18,WALK_FLOOR_START+1
    brlo 3f
    mov r24,r17
    mov r22,r5
    call RowCamera
3:  mov r8,r24
    clr r9
    sub r8,r17
    sbc r9,r1
    sts row_shift,r8
    sts row_shift+1,r9

    ldi r30,lo8(history_bg)
    ldi r31,hi8(history_bg)
    add r30,r4
    adc r31,r1
    ld r18,Z
    lds r19,super_bg
    cp r18,r19
    brne .Lrow_repaint
#if SAMSHO4_BUILD
    ldi r30,lo8(history_camera_y)
    ldi r31,hi8(history_camera_y)
    add r30,r4
    adc r31,r1
    ld r18,Z
    lds r20,camera_y
    tst r20
    brne .Lrow_repaint
    cp r18,r20
    brne .Lrow_repaint
#endif
    rjmp .Lrow_damage
.Lrow_repaint:
#if SAMSHO4_BUILD
    lds r18,camera_y
    tst r18
    breq 9f
    lds r24,camera
    add r24,r8
    lsr r24
    mov r22,r24
    subi r22,lo8(-80)
    call ROW_SPAN
    rjmp .Lrow_advance
9:
#endif
    cpi r19,2
    brlo 4f
#if SAMSHO4_BUILD
    cpi r19,5
    breq 4f
#endif
    ldi r24,60
    ldi r22,140
    call ROW_SPAN
    rjmp .Lrow_advance
4:  lds r17,repaint_part
    ldi r18,100
    mul r17,r18
    mov r24,r0
    clr r1
    mov r22,r24
    subi r22,lo8(-100)
    call ROW_SPAN
    lds r17,repaint_part
    inc r17
    cpi r17,2
    brne 5f
    clr r17
    sts repaint_part,r17
    rjmp .Lrow_advance
5:  sts repaint_part,r17
    rjmp .Lrow_return

.Lrow_damage:
    ldi r30,lo8(history_camera)
    ldi r31,hi8(history_camera)
    add r30,r4
    adc r31,r1
    ld r17,Z
    lds r24,old_base_scroll
    mov r18,r5
    cpi r18,WALK_FLOOR_START+1
    brlo 6f
    mov r24,r17
    mov r22,r5
    call RowCamera
6:  mov r6,r24
    clr r7
    sub r6,r17
    sbc r7,r1
    ldi r16,0
.Lrow_slot:
    ldi r18,200
    mov r14,r18
    clr r15
    ldi r30,lo8(dirty_actor)
    ldi r31,hi8(dirty_actor)
    add r30,r16
    adc r31,r1
    ld r18,Z
    tst r18
    breq .Lrow_effects
    ldi r30,lo8(current)
    ldi r31,hi8(current)
    ldi r18,5
    mul r16,r18
    add r30,r0
    adc r31,r1
    clr r1
    ldi r26,lo8(bounds+1024)
    ldi r27,hi8(bounds+1024)
    add r27,r16
    movw r22,r8
    rcall .Lrow_rect

    mov r18,r4
    lsl r18
    add r18,r16
    ldi r26,lo8(bounds)
    ldi r27,hi8(bounds)
    add r27,r18
    ldi r30,lo8(history)
    ldi r31,hi8(history)
    ldi r19,5
    mul r18,r19
    add r30,r0
    adc r31,r1
    clr r1
    ldd r18,Z+3
    tst r18
    breq .Lrow_effects
    movw r22,r6
    rcall .Lrow_rect
.Lrow_effects:
    ldi r30,lo8(dirty_effect)
    ldi r31,hi8(dirty_effect)
    add r30,r16
    adc r31,r1
    ld r18,Z
    tst r18
    breq .Lrow_slot_done
    ldi r30,lo8(effects)
    ldi r31,hi8(effects)
    ldi r18,6
    mul r16,r18
    add r30,r0
    adc r31,r1
    clr r1
    movw r22,r8
    rcall .Lrow_effect
    mov r18,r4
    lsl r18
    add r18,r16
    ldi r30,lo8(effect_history)
    ldi r31,hi8(effect_history)
    ldi r19,6
    mul r18,r19
    add r30,r0
    adc r31,r1
    clr r1
    movw r22,r6
    rcall .Lrow_effect
.Lrow_slot_done:
    tst r16
    brne 7f
    mov r2,r14
    mov r3,r15
    inc r16
    rjmp .Lrow_slot
7:  mov r10,r14
    mov r11,r15
    mov r18,r5
    lds r19,banner_y
    sub r18,r19
    cpi r18,ROUND_BANNER_HEIGHT
    brsh .Lrow_spans
    lds r18,banner_dirty
    tst r18
    breq .Lrow_spans
8:  lds r18,camera
    clr r19
    add r18,r8
    adc r19,r9
    lsr r19
    ror r18
    /* Erase the old world-space viewport too. Pixels just outside the new
     * viewport must not retain letters when the camera returns later. */
    mov r20,r17
    clr r21
    add r20,r6
    adc r21,r7
    lsr r21
    ror r20
    mov r19,r18
    cp r18,r20
    brlo 8f
    mov r18,r20
8:  cp r19,r20
    brsh 8f
    mov r19,r20
8:
    cp r2,r18
    brlo 9f
    mov r2,r18
9:  subi r19,lo8(-80)
    cp r19,r3
    brlo .Lrow_spans
    mov r3,r19
.Lrow_spans:
    cp r2,r3
    brsh .Lrow_separate
    cp r10,r11
    brsh .Lrow_separate
    mov r18,r11
    subi r18,lo8(-4)
    cp r18,r2
    brlo .Lrow_separate
    mov r18,r3
    subi r18,lo8(-4)
    cp r18,r10
    brlo .Lrow_separate
    mov r24,r2
    cp r2,r10
    brlo 10f
    mov r24,r10
10: mov r22,r3
    cp r11,r3
    brlo 11f
    mov r22,r11
11: call ROW_SPAN
    rjmp .Lrow_advance
.Lrow_separate:
    cp r2,r3
    brsh 12f
    mov r24,r2
    mov r22,r3
    push r10
    push r11
    call ROW_SPAN
    pop r11
    pop r10
12: cp r10,r11
    brsh .Lrow_advance
    mov r24,r10
    mov r22,r11
    call ROW_SPAN
.Lrow_advance:
    inc r5
    sts line,r5
.Lrow_return:
    ret

/* Internal register ABI: Z=Rect, X=row-bound block, r23:r22=shift;
 * update r14/r15. r5/r4/r8..r11/r16/r17 are kept intact. */
.Lrow_rect:
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ldd r25,Z+1
    mov r24,r5
    sub r24,r20
    cp r24,r25
    brsh .Lrow_piece_return
    lsl r24
    add r26,r24
    adc r27,r1
    ld r24,X+
    ld r25,X
    cp r24,r25
    breq .Lrow_piece_return
    add r18,r22
    adc r19,r23
    lsr r19
    ror r18
    lsr r24
    lsr r25
    add r24,r18
    add r25,r18
    rjmp .Lrow_union
.Lrow_effect:
    ldd r25,Z+2
    tst r25
    breq .Lrow_piece_return
    ldd r20,Z+5
    mov r24,r5
    sub r24,r20
#if SAMSHO4_BUILD
    ldd r19,Z+4
    lds r18,game_menu
    tst r18
    breq 1f
    sbrs r19,7
    rjmp 1f
    cpi r24,SS4_CURSOR_HEIGHT
    rjmp 2f
1:  cp r24,r19
    rjmp 2f
#else
    cpi r24,PROJECTILE_HEIGHT
#endif
2:  brsh .Lrow_piece_return
    ld r18,Z+
    ld r19,Z
    add r18,r22
    adc r19,r23
    lsr r19
    ror r18
    mov r24,r18
    lsr r25
    add r25,r18
.Lrow_union:
    cp r14,r24
    brlo 13f
    mov r14,r24
13: cp r25,r15
    brlo .Lrow_piece_return
    mov r15,r25
.Lrow_piece_return:
    ret
.size RowCore,.-RowCore
#endif
#if SFA2_ASM_SPAN
.section .text.Span,"ax",@progbits
.global Span
.type Span,@function
/* r24=start, r22=end, in packed bytes. Persistent across SPI calls:
 * r2/r3 bounds, r4 count, r5 line, r7:r6 framebuffer offset,
 * r9:r8 floor shift; r10..r17 and Y hold actor/effect work.
 * Raw SPI routines preserve r2..r17/Y; r1 is zero at every call boundary.
 */
Span:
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
    lds r5,line
    lds r8,row_shift
    lds r9,row_shift+1
    call SpanCore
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
.size Span,.-Span

.section .text.SpanCore,"ax",@progbits
.global SpanCore
.type SpanCore,@function
/* Internal entry: r24=start/r22=end, r5=line, r9:r8=floor shift.
 * Keep r5/r8/r9 and zero r1; all other registers are caller-owned scratch.
 * The C-ABI Span wrapper above is linked only for the C Row reference path.
 */
SpanCore:
    mov r2,r24
    mov r3,r22
    mov r4,r22
    sub r4,r24
    ldi r18,200
    mul r5,r18
    movw r6,r0
    clr r1
    add r6,r2
    adc r7,r1
    lds r22,scene_background
    lds r23,scene_background+1
    lds r24,scene_background+2
#if SAMSHO4_BUILD
    mov r20,r5
    lds r18,camera_y
    sub r20,r18
    brcc 1f
#ifdef SS4_STAGE_HEADROOM
    /* Above the resting view: the stage's headroom rows. */
    subi r20,-SS4_STAGE_HEADROOM
    ldi r22,lo8(SS4_HEADROOM_SLOT)
    ldi r23,hi8(SS4_HEADROOM_SLOT)
    ldi r24,hlo8(SS4_HEADROOM_SLOT)
#else
    clr r20
#endif
1:  ldi r18,200
    mul r20,r18
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    add r22,r2
    adc r23,r1
    adc r24,r1
#else
    add r22,r6
    adc r23,r7
    adc r24,r1
#endif
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    mov r18,r4
#if SAMSHO4_BUILD
    lds r19,camera_y
#ifdef SS4_STAGE_HEADROOM
    /* Black only above the headroom rows, on the highest leaps. */
    subi r19,SS4_STAGE_HEADROOM
    brcs .Lstage_background
#endif
    cp r5,r19
    brsh .Lstage_background
    /* Above the captured stage is black sky, not a stretched first row. */
    ldi r30,lo8(walk_cache)
    ldi r31,hi8(walk_cache)
    ldi r19,0x11
1:  st Z+,r19
    dec r18
    brne 1b
    rjmp .Lbackground_ready
.Lstage_background:
#endif
#if SFA2_PIPELINED_BG
    cpi r18,9
    brlo .Lplain_background
    call SpanReadPrepared
    tst r13
    breq .Lprepared_empty
#if SAMSHO4_BUILD
    ldd r18,Y+3
    /* A mirrored first actor: recompute its row start, then mirror. */
    sbrs r18,6
    rjmp .Lprepared_unmirrored
    ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
    sbrs r18,7
    rjmp .Lprepared_mirror_flat
    rcall .Lindexed_row
    rjmp .Lactor_mirror
.Lprepared_mirror_flat:
    mul r10,r15
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    rjmp .Lactor_mirror
.Lprepared_unmirrored:
    sbrs r18,7
    rjmp .Lprepared_flat
    ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
    rcall .Lindexed_row
    mov r18,r12
    sub r18,r11
    add r22,r18
    adc r23,r1
    adc r24,r1
.Lprepared_flat:
#endif
    rcall .Ldraw_piece
.Lprepared_empty:
    rjmp .Lactor_next
.Lplain_background:
#endif
    call GraphicsRead
.Lbackground_ready:

    ldi r16,0
.Lactor:
    lds r17,walk_first_actor
    eor r17,r16
    ldi r30,lo8(current)
    ldi r31,hi8(current)
    ldi r18,5
    mul r17,r18
    add r30,r0
    adc r31,r1
    clr r1
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ldd r22,Z+1
    mov r10,r5
    sub r10,r20
    cp r10,r22
    brlo 1f
    rjmp .Lactor_next
1:  add r18,r8
    adc r19,r9
    lsr r19
    ror r18
    mov r11,r18
    ldi r30,lo8(bounds+1024)
    ldi r31,hi8(bounds+1024)
    add r31,r17
    mov r18,r10
    lsl r18
    add r30,r18
    adc r31,r1
    ld r18,Z+
    ld r19,Z
    cp r18,r19
    brne 2f
    rjmp .Lactor_next
2:  lsr r18
    lsr r19
    add r18,r11
    add r19,r11
    mov r12,r18
    cp r12,r2
    brsh 3f
    mov r12,r2
3:  cp r19,r3
    brlo 4f
    mov r19,r3
4:  cp r12,r19
    brlo 5f
    rjmp .Lactor_next
5:  mov r13,r19
    sub r13,r12
    mov r18,r17
    lsl r18
    lsl r18
    lsl r18
    ldi r28,lo8(actors)
    ldi r29,hi8(actors)
    add r28,r18
    adc r29,r1
    ldd r15,Y+4
    lsr r15
    ldi r30,lo8(walk_vertical_flip)
    ldi r31,hi8(walk_vertical_flip)
    add r30,r17
    adc r31,r1
    ld r18,Z
    tst r18
    breq 6f
    ldd r18,Y+5
    dec r18
    sub r18,r10
    mov r10,r18
6:  ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
#if SAMSHO4_BUILD
    ldd r18,Y+3
    sbrs r18,7
    rjmp .Lactor_flat
    rcall .Lindexed_row
    rjmp .Lactor_column
.Lactor_flat:
#endif
    mul r10,r15
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
#if SAMSHO4_BUILD
.Lactor_column:
    /* Bit 30: the stored facing is the mirror of this one. Read the row
     * from W/2-(right-origin) forward and write the span right to left. */
    ldd r18,Y+3
    sbrs r18,6
    rjmp .Lactor_plain
.Lactor_mirror:
    ldd r18,Y+4
    lsr r18
    sub r18,r12
    add r18,r11
    sub r18,r13
    add r22,r18
    adc r23,r1
    adc r24,r1
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    mov r18,r12
    sub r18,r2
    add r18,r13
    add r20,r18
    adc r21,r1
    mov r18,r13
    call GraphicsBlitMirror
    rjmp .Lactor_next
.Lactor_plain:
#endif
    mov r18,r12
    sub r18,r11
    add r22,r18
    adc r23,r1
    adc r24,r1
    rcall .Ldraw_piece
.Lactor_next:
    inc r16
    cpi r16,2
    breq .Leffects_begin
    rjmp .Lactor

.Leffects_begin:
    ldi r16,0
.Leffect:
    ldi r28,lo8(effects)
    ldi r29,hi8(effects)
    ldi r18,6
    mul r16,r18
    add r28,r0
    adc r29,r1
    clr r1
    ldd r18,Y+2
    tst r18
    brne 1f
    rjmp .Leffect_next
1:  ldd r19,Y+5
    mov r10,r5
    sub r10,r19
    mov r20,r10
#if SAMSHO4_BUILD
    ldd r19,Y+4
    lds r18,game_menu
    tst r18
    breq 1f
    sbrs r19,7
    rjmp 1f
    cpi r20,SS4_CURSOR_HEIGHT
    ldd r18,Y+2
    rjmp 3f
1:  cp r20,r19
    ldd r18,Y+2
    rjmp 3f
#else
    cpi r20,PROJECTILE_HEIGHT
#endif
3:  brlo 2f
    rjmp .Leffect_next
2:  lsr r18
    ld r26,Y
    ldd r27,Y+1
    add r26,r8
    adc r27,r9
    lsr r27
    ror r26
    mov r11,r26
    mov r19,r26
    add r19,r18
    mov r12,r26
    cp r12,r2
    brsh 3f
    mov r12,r2
3:  cp r19,r3
    brlo 4f
    mov r19,r3
4:  cp r12,r19
    brlo 5f
    rjmp .Leffect_next
5:  mov r13,r19
    sub r13,r12
#if SAMSHO4_BUILD
    ldd r17,Y+4
    lds r18,game_menu
    tst r18
    breq .Lprojectile_address
    sbrs r17,7
    rjmp .Lprojectile_address
    ldi r22,lo8(SS4_CURSOR_SLOT)
    ldi r23,hi8(SS4_CURSOR_SLOT)
    ldi r24,hh8(SS4_CURSOR_SLOT)
    andi r17,3
    ldi r19,(SS4_CURSOR_WIDTH/2)*SS4_CURSOR_HEIGHT
    mul r17,r19
    movw r26,r0
    clr r1
    ldi r19,SS4_CURSOR_WIDTH/2
    rjmp .Leffect_row
.Lprojectile_address:
    ldi r30,lo8(walk_cache+212)
    ldi r31,hi8(walk_cache+212)
    ldi r18,18
    mul r16,r18
    add r30,r0
    adc r31,r1
    clr r1
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r18,Z+
    ld r19,Z
    sbrs r18,7
    rjmp .Leffect_flat
    rcall .Lindexed_row
    clr r26
    clr r27
    rjmp .Leffect_column
.Leffect_flat:
    clr r26
    clr r27
.Leffect_row:
#else
    /* SelectedFighter.projectile: scratch+200, 18-byte records, offset 12. */
    ldi r30,lo8(walk_cache+212)
    ldi r31,hi8(walk_cache+212)
    ldi r18,18
    mul r16,r18
    add r30,r0
    adc r31,r1
    clr r1
    ld r22,Z+
    ld r23,Z+
    ld r24,Z
    ldd r17,Y+4
    andi r17,7
    ldi r19,192
    mul r17,r19
    movw r26,r0
    clr r1
    ldi r19,12
#endif
    mul r10,r19
    add r26,r0
    adc r27,r1
    clr r1
#if SAMSHO4_BUILD
.Leffect_column:
#endif
    ldd r18,Y+3
    lsr r18
    add r26,r18
    adc r27,r1
    mov r18,r12
    sub r18,r11
    add r26,r18
    adc r27,r1
    add r22,r26
    adc r23,r27
    adc r24,r1
    rcall .Ldraw_piece
.Leffect_next:
    inc r16
    cpi r16,2
    breq .Lbanner
    rjmp .Leffect

.Lbanner:
    lds r16,banner
    tst r16
    brne 1f
    rjmp .Lwrite
1:  mov r18,r5
    lds r19,banner_y
    sub r18,r19
    cpi r18,ROUND_BANNER_HEIGHT
    brlo 2f
    rjmp .Lwrite
2:  mov r10,r18
    /* Signed byte-coordinate X: the entering/exiting banner can be offscreen. */
    lds r26,camera
    clr r27
    add r26,r8
    adc r27,r9
    lsr r27
    ror r26
    mov r24,r26
    mov r25,r26
    subi r25,lo8(-80)
    cp r24,r2
    brsh 2f
    mov r24,r2
2:  cp r25,r3
    brlo 2f
    mov r25,r3
2:  adiw r26,16
#if SAMSHO4_BUILD
    clr r18
#else
    lds r18,banner_slide
    lsr r18
#endif
    sbrs r5,0
    rjmp 3f
    add r26,r18
    adc r27,r1
    rjmp 4f
3:  sub r26,r18
    sbc r27,r1
4:  movw r20,r26
    cp r20,r24
    cpc r21,r1
    brge 5f
    mov r20,r24
    clr r21
5:  movw r22,r26
    subi r22,lo8(-48)
    sbci r23,hi8(-48)
    cp r22,r25
    cpc r23,r1
    brlt 6f
    mov r22,r25
    clr r23
6:  cp r20,r22
    cpc r21,r23
    brlt 7f
    rjmp .Lwrite
7:  mov r12,r20
    mov r13,r22
    sub r13,r20
    sub r20,r26
    mov r14,r20
    dec r16
#if SAMSHO4_BUILD
    ldi r19,9
    mul r16,r19
    clr r26
    mov r27,r0
    clr r1
#else
    ldi r19,128
    mul r16,r19
    movw r26,r0
    clr r1
    mov r18,r16
    lsl r18
    lsl r18
    add r27,r18
#endif
    ldi r19,48
    mul r10,r19
    add r26,r0
    adc r27,r1
    clr r1
    add r26,r14
    adc r27,r1
    ldi r22,lo8(SPAN_BANNER_OFFSET)
    ldi r23,hi8(SPAN_BANNER_OFFSET)
    ldi r24,hh8(SPAN_BANNER_OFFSET)
    add r22,r26
    adc r23,r27
    adc r24,r1
    rcall .Ldraw_piece
.Lwrite:
    lds r24,back
    movw r22,r6
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    mov r18,r4
    jmp GraphicsWrite
#if SAMSHO4_BUILD
/* Read one relative row pointer after the guarded background transaction.
 * Flat frames keep the original pipelined path and preflipped pixel layout.
 * r22:r24=orientation table base, r10=row; r14/r15/r17 are span scratch. */
.Lindexed_row:
    mov r14,r22
    mov r15,r23
    mov r17,r24
    ldi r18,3
    mul r10,r18
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    ldi r20,lo8(walk_cache+236)
    ldi r21,hi8(walk_cache+236)
    ldi r18,3
    call GraphicsRead
    lds r22,walk_cache+236
    lds r23,walk_cache+237
    lds r24,walk_cache+238
    add r22,r14
    adc r23,r15
    adc r24,r17
    ret
#endif
.Ldraw_piece:
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    mov r18,r12
    sub r18,r2
    add r20,r18
    adc r21,r1
    mov r18,r13
    jmp GraphicsBlit
.size SpanCore,.-SpanCore

#if SFA2_PIPELINED_BG
/* Delay instructions neither borrow a register nor change SREG. */
.macro BG_WAIT cycles
    .rept (\cycles)/2
    rjmp .
    .endr
    .if (\cycles)&1
    nop
    .endif
.endm
.macro BG_PUMP
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r25
    st X+,r0
    dec r14
.endm

.section .text.SpanReadPrepared,"ax",@progbits
.global SpanReadPrepared
.type SpanReadPrepared,@function
/* Read >=9 background bytes while preparing the first actor. Eight reads
 * overlap fixed 13-cycle calculation blocks; each pump starts the next byte.
 * Empty/clipped actors branch to the ordinary remaining-byte loop. No extra
 * SPI traffic, no global scratch, and no transaction crosses the bus guard.
 * Input: SpanCore registers and r24:r23:r22 background address.
 * Output: first actor's address, r12=left/r13=count (zero if absent), r16=0.
 */
SpanReadPrepared:
    call GraphicsBusWait
    ldi r19,1
    sts walk_busy,r19
    mov r14,r4
    ldi r26,lo8(walk_cache)
    ldi r27,hi8(walk_cache)
    call SpiRamSeqReadStart
    /* Return is five cycles after the dummy OUT; 12 cycles reach IN at 17. */
    lds r17,walk_first_actor
    ldi r30,lo8(current)
    ldi r31,hi8(current)
    ldi r18,5
    mul r17,r18
    add r30,r0
    adc r31,r1
    clr r1
    ldi r16,0
    nop
    BG_PUMP
    /* Each following block is 13 cycles: four pump cycles + 13 to next IN. */
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ldd r22,Z+1
    mov r10,r5
    sub r10,r20
    cp r10,r22
    brlo 1f
    rjmp .Lbg_empty
1:  BG_PUMP
    add r18,r8
    adc r19,r9
    lsr r19
    ror r18
    mov r11,r18
    ldi r30,lo8(bounds+1024)
    ldi r31,hi8(bounds+1024)
    add r31,r17
    mov r18,r10
    lsl r18
    add r30,r18
    adc r31,r1
    nop
    BG_PUMP
    ld r18,Z+
    ld r19,Z
    cp r18,r19
    brne 2f
    rjmp .Lbg_empty
2:  lsr r18
    lsr r19
    add r18,r11
    add r19,r11
    mov r12,r18
    nop
    BG_PUMP
    cp r12,r2
    brsh 3f
    mov r12,r2
3:  cp r19,r3
    brlo 4f
    mov r19,r3
4:  cp r12,r19
    brlo 5f
    rjmp .Lbg_empty
5:  mov r13,r19
    sub r13,r12
    nop
    nop
    BG_PUMP
    mov r18,r17
    lsl r18
    lsl r18
    lsl r18
    ldi r28,lo8(actors)
    ldi r29,hi8(actors)
    add r28,r18
    adc r29,r1
    ldd r15,Y+4
    lsr r15
    ldi r30,lo8(walk_vertical_flip)
    ldi r31,hi8(walk_vertical_flip)
    BG_PUMP
    add r30,r17
    adc r31,r1
    ld r18,Z
    tst r18
    breq 6f
    ldd r18,Y+5
    dec r18
    sub r18,r10
    mov r10,r18
    rjmp 7f
6:  BG_WAIT 6
7:  BG_PUMP
    ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
    mul r10,r15
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    nop
    BG_PUMP
    mov r18,r12
    sub r18,r11
    add r22,r18
    adc r23,r1
    adc r24,r1
    rjmp .Lbg_drain
.Lbg_empty:
    clr r13
.Lbg_drain:
    dec r14
    breq .Lbg_last
    BG_WAIT 10
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r25
    st X+,r0
    rjmp .Lbg_drain
.Lbg_last:
    BG_WAIT 9
    in r0,_SFR_IO_ADDR(SPDR)
    st X+,r0
    sbi _SFR_IO_ADDR(PORTA),4
    sts walk_busy,r1
    ret
.size SpanReadPrepared,.-SpanReadPrepared
#endif

/* Graphics-only ABI: r24 bank, r23:r22 address, r21:r20 SRAM, r18 count.
 * Counts are nonzero and <=200. The guard preserves all five arguments;
 * these helpers preserve the GCC callee-saved registers without stack frames.
 * General-purpose Audio* wrappers remain available for loading/game tables.
 */
.section .text.GraphicsRead,"ax",@progbits
.global GraphicsRead
.type GraphicsRead,@function
GraphicsRead:
    call GraphicsBusWait
    ldi r19,1
    sts walk_busy,r19
    clr r19
    call SpiRamReadInto
    sts walk_busy,r1
    ret
.size GraphicsRead,.-GraphicsRead
.section .text.GraphicsWrite,"ax",@progbits
.global GraphicsWrite
.type GraphicsWrite,@function
GraphicsWrite:
    call GraphicsBusWait
    ldi r19,1
    sts walk_busy,r19
    clr r19
    call SpiRamWriteFrom
    sts walk_busy,r1
    ret
.size GraphicsWrite,.-GraphicsWrite
.section .text.GraphicsBlit,"ax",@progbits
.global GraphicsBlit
.type GraphicsBlit,@function
GraphicsBlit:
    call GraphicsBusWait
    ldi r19,1
    sts walk_busy,r19
    call WalkSpiBlit
    sts walk_busy,r1
    ret
.size GraphicsBlit,.-GraphicsBlit
#if SAMSHO4_BUILD
.section .text.GraphicsBlitMirror,"ax",@progbits
.global GraphicsBlitMirror
.type GraphicsBlitMirror,@function
GraphicsBlitMirror:
    call GraphicsBusWait
    ldi r19,1
    sts walk_busy,r19
    call WalkSpiBlitMirror
    sts walk_busy,r1
    ret
.size GraphicsBlitMirror,.-GraphicsBlitMirror
#endif

.section .text.GraphicsBusWait,"ax",@progbits
.global GraphicsBusWait
.type GraphicsBusWait,@function
/* Byte-specialized AudioBusWait. r19/r25/X are scratch. Keep the exact
 * inclusive exclusion window; do not batch a whole span under one check.
 */
GraphicsBusWait:
    lds r19,walk_ready
    tst r19
    breq .Lguard_return
    lds r19,sync_phase
    tst r19
    breq .Lguard_return
    ldi r25,252
    lds r26,first_render_line
    sub r25,r26
    lds r26,render_lines_count
    sub r25,r26
    lds r19,sync_pulse
    cp r19,r25
    brlo .Lguard_return
    mov r25,r18
    swap r25
    lsr r25
    lsr r25
    andi r25,3
    subi r25,lo8(-(252+2))
    lds r26,first_render_line
    sub r25,r26
    lds r19,sync_pulse
    cp r25,r19
    brlo .Lguard_return
    lds r26,audio_bus_waits
    lds r27,audio_bus_waits+1
    adiw r26,1
    sts audio_bus_waits,r26
    sts audio_bus_waits+1,r27
.Lguard_wait:
    lds r19,sync_phase
    tst r19
    breq .Lguard_return
    ldi r19,252
    lds r26,first_render_line
    sub r19,r26
    lds r26,render_lines_count
    sub r19,r26
    lds r26,sync_pulse
    cp r26,r19
    brlo .Lguard_return
    lds r26,sync_pulse
    cp r25,r26
    brsh .Lguard_wait
.Lguard_return:
    ret
.size GraphicsBusWait,.-GraphicsBusWait
#endif
