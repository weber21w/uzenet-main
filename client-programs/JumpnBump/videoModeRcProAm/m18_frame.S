/* Full display-list frame coordinator. ABI: sprites24:25, count22.
 * One 63-byte scratch frame replaces the C coordinator's spills/arrays.
 * Slots 1..31 map, 32..43 columns, 44..47 active indices; remaining slots:
 * 48 count,49 view,50 section start,51 end,52..55 requested camera,
 * 56..57 flash list cursor,58 splits,59 output,60 runs,61 touched,63 tile Y.
 * All parser behavior, bounds, sticky overflow, draw order and final publish
 * match the C reference. Audio may borrow the dead map between runs.
 */
#include <avr/io.h>
#include "m18_frame.h"
#define m18_raster_run_starts rcproam_vm_row_start
#if M18_USE_ASM_FRAME
.macro FRAME_JE target
    brne 1f
    rjmp \target
1:
.endm
.macro FRAME_JNE target
    breq 1f
    rjmp \target
1:
.endm
.macro FRAME_JLO target
    brsh 1f
    rjmp \target
1:
.endm
.macro FRAME_JHS target
    brlo 1f
    rjmp \target
1:
.endm
.section .text.M18ProcessSprites,"ax",@progbits
.global M18ProcessSprites,M18AssemblyFrame
.set M18AssemblyFrame,1
.type M18ProcessSprites,@function
M18ProcessSprites:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    sbiw r28,63
    /* Use the compiler's classic-AVR bounded atomic SP update. */
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
    movw r4,r24
    sts m18_sprite_overflow,r1
    mov r18,r24
    or r18,r25
    brne .Lframe_count
    tst r22
    breq .Lframe_count
    clr r22
    ldi r18,1
    sts m18_sprite_overflow,r18
.Lframe_count:
    cpi r22,5
    brlo .Lframe_count_ok
    ldi r22,4
    ldi r18,1
    sts m18_sprite_overflow,r18
.Lframe_count_ok:
    std Y+48,r22
    ldi r18,255
    std Y+49,r18
    std Y+50,r1
    std Y+58,r1
    std Y+59,r1
    std Y+60,r1
    sts rcproam_vm_ram_tile_used,r1
    lds r18,rcproam_vm+8
    std Y+52,r18
    lds r18,rcproam_vm+9
    std Y+53,r18
    lds r18,rcproam_vm+10
    std Y+54,r18
    lds r18,rcproam_vm+11
    std Y+55,r18
    call M18GetDisplayList
    std Y+56,r24
    std Y+57,r25
.Lframe_initial:
    ldd r30,Y+56
    ldd r31,Y+57
    mov r18,r30
    or r18,r31
    breq .Lframe_section
    lpm r18,Z
    tst r18
    brne .Lframe_section
    rcall .Lframe_command
    rjmp .Lframe_initial
.Lframe_section:
    ldi r18,168
    std Y+51,r18
    ldd r30,Y+56
    ldd r31,Y+57
    mov r18,r30
    or r18,r31
    breq .Lframe_section_ready
.Lframe_find_event:
    lpm r18,Z
    cpi r18,255
    breq .Lframe_section_ready
    ldd r19,Y+50
    cp r18,r19
    brsh .Lframe_event
    ldi r18,1
    sts m18_sprite_overflow,r18
    adiw r30,7
    std Y+56,r30
    std Y+57,r31
    rjmp .Lframe_find_event
.Lframe_event:
    cpi r18,168
    brsh .Lframe_section_ready
    std Y+51,r18
.Lframe_section_ready:
    ldd r8,Y+50
    ldd r18,Y+51
    cp r8,r18
    FRAME_JHS .Lframe_transition
    sub r18,r8             /* section height */
    /* Clamp the requested X to uint16_t(width*8-240), or zero on small maps. */
    lds r20,rcproam_vm+4
    lds r21,rcproam_vm+5
    cpi r20,31
    cpc r21,r1
    brsh .Lframe_x_large
    clr r20
    clr r21
    rjmp .Lframe_x_max
.Lframe_x_large:
 .rept 3
    lsl r20
    rol r21
 .endr
    subi r20,240
    sbci r21,0
.Lframe_x_max:
    ldd r10,Y+52
    ldd r11,Y+53
    cp r10,r20
    cpc r11,r21
    brlo .Lframe_x_clamped
    movw r10,r20
.Lframe_x_clamped:
    mov r16,r10
    andi r16,7
 .rept 3
    lsr r11
    ror r10
 .endr
    /* Height comparison is before truncating the 32-bit product. */
    lds r20,rcproam_vm+6
    lds r21,rcproam_vm+7
    cpi r20,32
    cpc r21,r1
    brsh .Lframe_y_large
 .rept 3
    lsl r20
    rol r21
 .endr
    sub r20,r18
    sbc r21,r1
    brcc .Lframe_y_max
    clr r20
    clr r21
    rjmp .Lframe_y_max
.Lframe_y_large:
 .rept 3
    lsl r20
    rol r21
 .endr
    sub r20,r18
    sbc r21,r1
.Lframe_y_max:
    ldd r2,Y+54
    ldd r3,Y+55
    cp r2,r20
    cpc r3,r21
    brlo .Lframe_run
    movw r2,r20
.Lframe_run:
    /* Feed audio before overwriting any row map, exactly as the C loop. */
    in r18,_SFR_IO_ADDR(GPIOR2)
    cpi r18,5 /* JNB_RX_NET: live music arrives by interrupt */
    brsh .Lframe_audio_ready
    lds r18,jnb_audio_write
    in r19,_SFR_IO_ADDR(GPIOR0)
    sub r18,r19
    cpi r18,192
    brsh .Lframe_audio_ready
    movw r24,r28
    adiw r24,1
    call JnbAudioFillBorrow
.Lframe_audio_ready:
    rcall .Lframe_world_y
    mov r18,r12
    andi r18,7
    std Y+63,r18
    ldi r17,8
    sub r17,r18
    ldd r18,Y+51
    sub r18,r8
    cp r17,r18
    brlo .Lframe_run_length
    mov r17,r18
.Lframe_run_length:
    ldd r18,Y+60
    cpi r18,23
    FRAME_JHS .Lframe_exhausted
    ldi r30,lo8(m18_raster_run_starts)
    ldi r31,hi8(m18_raster_run_starts)
    add r30,r18
    adc r31,r1
    st Z,r8
    ldd r9,Y+59
    /* Collector's low-register argument slots temporarily hold pointers. */
    push r10
    push r11
    push r16
    movw r24,r4
    ldd r22,Y+48
    ldd r20,Y+49
    mov r18,r8
    mov r14,r16
    mov r16,r17
    movw r24,r28
    adiw r24,44
    movw r12,r24
    sbiw r24,12
    movw r10,r24
    movw r24,r4
    call M18CollectSpriteColumns
    pop r16
    pop r11
    pop r10
    mov r6,r25
    std Y+61,r24
    mov r22,r24
    movw r24,r28
    adiw r24,1
    movw r14,r24
    rcall .Lframe_world_y
 .rept 3
    lsr r13
    ror r12
 .endr
    tst r22
    breq .Lframe_empty
    /* Allocate/restore sorted columns, then composite active sprites in order. */
    movw r24,r28
    adiw r24,32
    movw r20,r14
    ldd r18,Y+59
    call M18AllocateSpriteColumns
    std Y+59,r24
    push r12
    push r14
    push r16
    push r17
    movw r24,r12
    movw r22,r10
    movw r20,r28
    subi r20,lo8(-32)
    sbci r21,hi8(-32)
    mov r12,r17
    movw r16,r14
    ldd r14,Y+63
    ldd r18,Y+61
    call M18RestoreSpriteColumns
    pop r17
    pop r16
    pop r14
    pop r12
    clr r7
.Lframe_sprite:
    cp r7,r6
    brsh .Lframe_hot
    movw r30,r28
    adiw r30,44
    add r30,r7
    adc r31,r1
    ld r24,Z
    swap r24              /* collector emits indices 0..3 */
    clr r25
    add r24,r4
    adc r25,r5
    mov r22,r8
    mov r20,r17
    ldd r18,Y+63
    call M18CompositeSpriteRun
    inc r7
    rjmp .Lframe_sprite
.Lframe_empty:
    ldi r30,lo8(rcproam_vm_row_stream)
    ldi r31,hi8(rcproam_vm_row_stream)
    add r30,r9
    adc r31,r1
    ldi r18,255
    st Z+,r18
    st Z,r1
    mov r18,r9
    subi r18,lo8(-2)
    std Y+59,r18
.Lframe_hot:
    push r10
    push r12
    push r14
    ldd r24,Y+60
    mov r22,r9
    movw r20,r12
    movw r18,r10
    ldd r14,Y+63
    mov r12,r8
    mov r10,r17
    call M18BuildHotRun
    pop r14
    pop r12
    pop r10
    ldd r18,Y+60
    inc r18
    std Y+60,r18
    add r8,r17
    ldd r18,Y+51
    cp r8,r18
    FRAME_JLO .Lframe_run
.Lframe_transition:
    ldd r18,Y+51
    std Y+50,r18
    cpi r18,168
    FRAME_JHS .Lframe_finish
    ldd r18,Y+58
    cpi r18,1
    FRAME_JHS .Lframe_exhausted
    inc r18
    std Y+58,r18
.Lframe_same_line:
    ldd r30,Y+56
    ldd r31,Y+57
    rcall .Lframe_command
    lpm r18,Z
    ldd r19,Y+50
    cp r18,r19
    breq .Lframe_same_line
    rjmp .Lframe_section
.Lframe_exhausted:
    ldi r18,1
    sts m18_sprite_overflow,r18
.Lframe_finish:
    ldd r18,Y+60
    tst r18
    brne .Lframe_nonempty
    sts m18_raster_run_starts,r1
    ldi r18,1
    sts m18_sprite_overflow,r18
.Lframe_nonempty:
    sts m18_raster_run_count,r18
    ldi r30,lo8(m18_raster_run_starts)
    ldi r31,hi8(m18_raster_run_starts)
    add r30,r18
    adc r31,r1
    ldi r19,255
    st Z,r19
    sts m18_raster_run_index,r1
#if JNB_BUTTERFLIES
    ldd r24,Y+59
    call JnbButterflies
#endif
    call RcProAmVmFinalizeHotTargets
    call RcProAmVmPublishFrame
    ldi r24,1
    lds r18,m18_sprite_overflow
    tst r18
    breq .Lframe_return
    clr r24
.Lframe_return:
    adiw r28,63
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
/* Requested world Y, with the C uint16_t wrap, into r13:12. */
.Lframe_world_y:
    ldd r18,Y+50
    mov r19,r8
    sub r19,r18
    movw r12,r2
    add r12,r19
    adc r13,r1
    ret
/* Apply a seven-byte flash command at Z, then advance/publish the cursor.
 * Only call-clobbered registers and the context change. Z returns next. */
.Lframe_command:
    adiw r30,1
    lpm r18,Z+
    cpi r18,1
    breq .Lframe_camera_command
    cpi r18,2
    breq .Lframe_view_command
    adiw r30,5
    rjmp .Lframe_command_done
.Lframe_camera_command:
    lpm r18,Z+
    std Y+52,r18
    lpm r18,Z+
    std Y+53,r18
    lpm r18,Z+
    std Y+54,r18
    lpm r18,Z+
    std Y+55,r18
    adiw r30,1
    rjmp .Lframe_command_done
.Lframe_view_command:
    adiw r30,4
    lpm r18,Z+
    std Y+49,r18
.Lframe_command_done:
    std Y+56,r30
    std Y+57,r31
    ret
.size M18ProcessSprites,.-M18ProcessSprites
#endif
