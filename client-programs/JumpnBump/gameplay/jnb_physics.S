/* Foreground jump and terrain-contact kernels. AVR-GCC ABI; no peripheral
 * access or interrupt masking. Complete C references remain in JumpnBump.c. */
#include "jnb_core_abi.h"

.macro QPIX lo,hi
 .rept 6
    asr \hi
    ror \lo
 .endr
.endm
.macro PROBE dx,dy
    movw r24,r12
 .if \dx
    subi r24,lo8(-(\dx))
    sbci r25,hi8(-(\dx))
 .endif
    movw r22,r14
 .if \dy
    subi r22,lo8(-(\dy))
    sbci r23,hi8(-(\dy))
 .endif
    call JnbBanAtPixel
.endm
.macro BLOCKED target
    cpi r24,1
    breq \target
    cpi r24,3
    breq \target
    cpi r24,4
    breq \target
.endm

.section .text.JnbPlayerJump,"ax",@progbits
.global JnbPlayerJump
.type JnbPlayerJump,@function
JnbPlayerJump:                /* p=r25:24, pixel X=r23:22, pixel Y=r21:20 */
    movw r30,r24
    ldd r18,Z+8
    andi r18,17             /* Up or B; both hold the same buffered jump. */
    brne .Ljump_held
    ldd r18,Z+JNB_CORE_STATE
    ori r18,32
    std Z+JNB_CORE_STATE,r18
    sbrc r18,1              /* Water does not receive jump-abort gravity. */
    rjmp .Ljump_no_event
    sbrs r18,6
    rjmp .Ljump_no_event
    ldd r19,Z+7
    sbrs r19,7
    rjmp .Ljump_no_event
    ldd r18,Z+6
    subi r18,lo8(-32)
    sbci r19,hi8(-32)
    sbrc r19,7
    rjmp .Ljump_cut_store
    clr r18
    clr r19
.Ljump_cut_store:
    std Z+6,r18
    std Z+7,r19
.Ljump_no_event:
    clr r24
    ret
.Ljump_held:
    ldd r18,Z+JNB_CORE_STATE
    sbrs r18,5
    rjmp .Ljump_no_event
 .irp reg,r12,r13,r14,r15,r16,r28,r29
    push \reg
 .endr
    movw r28,r24
    movw r12,r22
    movw r14,r20
    ldi r18,lo8(-16)
    cp r14,r18
    ldi r18,hi8(-16)
    cpc r15,r18
    brge .Ljump_probe_ground
    ldi r18,lo8(-16)
    mov r14,r18
    ldi r18,hi8(-16)
    mov r15,r18
.Ljump_probe_ground:
    clr r16
    PROBE 0,16
    andi r24,253            /* Solid=1 and ice=3 both become 1. */
    cpi r24,1
    breq .Ljump_ground
    PROBE 15,16
    andi r24,253
    cpi r24,1
    brne .Ljump_probe_water
.Ljump_ground:
    ldi r18,lo8(-273)
    ldi r19,hi8(-273)
    std Y+6,r18
    std Y+7,r19
    ldd r18,Y+JNB_CORE_STATE
    andi r18,223
    ori r18,64
    std Y+JNB_CORE_STATE,r18
    ldi r18,2
    std Y+JNB_CORE_ANIM,r18
    std Y+JNB_CORE_TICK,r1
    ori r16,1
.Ljump_probe_water:
    PROBE 0,7
    tst r24
    breq .Ljump_water_body
    PROBE 15,7
    tst r24
    brne .Ljump_done
.Ljump_water_body:
    PROBE 0,8
    cpi r24,2
    breq .Ljump_water
    PROBE 15,8
    cpi r24,2
    brne .Ljump_done
.Ljump_water:
    ldi r18,lo8(-192)
    ldi r19,hi8(-192)
    std Y+6,r18
    std Y+7,r19
    ldd r18,Y+JNB_CORE_STATE
    andi r18,221
    ori r18,64
    std Y+JNB_CORE_STATE,r18
    ldi r18,2
    std Y+JNB_CORE_ANIM,r18
    std Y+JNB_CORE_TICK,r1
    ori r16,2
.Ljump_done:
    mov r24,r16
 .irp reg,r29,r28,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbPlayerJump,.-JnbPlayerJump

.section .text.JnbMoveXCollide,"ax",@progbits
.global JnbMoveXCollide
.type JnbMoveXCollide,@function
JnbMoveXCollide:
 .irp reg,r12,r13,r14,r15,r28,r29
    push \reg
 .endr
    movw r28,r24
    call JnbIntegrateX
    ld r12,Y
    ldd r13,Y+1
    QPIX r12,r13
    ldd r14,Y+2
    ldd r15,Y+3
    sbrs r15,7
    rjmp .Lwall_y_positive
    clr r14
    clr r15
.Lwall_y_positive:
    QPIX r14,r15
    PROBE 0,0
    BLOCKED .Lwall_left
    PROBE 0,15
    BLOCKED .Lwall_left
    rjmp .Lwall_right_probe
.Lwall_left:
    ldi r18,16
    add r12,r18
    adc r13,r1
    rcall .Lwall_align_store
.Lwall_right_probe:
    PROBE 15,0
    BLOCKED .Lwall_right
    PROBE 15,15
    BLOCKED .Lwall_right
    rjmp .Lwall_done
.Lwall_right:
    rcall .Lwall_align_store
.Lwall_done:
 .irp reg,r29,r28,r15,r14,r13,r12
    pop \reg
 .endr
    ret
/* Align pixel X down to a tile, then store Q10.6 without changing pixel Y.
 * Left collision adds 16 before this helper; right collision floors X. */
.Lwall_align_store:
    mov r18,r12
    andi r18,240
    mov r12,r18
    mov r19,r13
 .rept 6
    lsl r18
    rol r19
 .endr
    st Y,r18
    std Y+1,r19
    std Y+4,r1
    std Y+5,r1
    ret
.size JnbMoveXCollide,.-JnbMoveXCollide

.section .text.JnbPlayerContacts,"ax",@progbits
.global JnbPlayerContacts
.type JnbPlayerContacts,@function
JnbPlayerContacts:
 .irp reg,r12,r13,r14,r15,r16,r28,r29
    push \reg
 .endr
    movw r28,r24
    ld r12,Y
    ldd r13,Y+1
    ldd r14,Y+2
    ldd r15,Y+3
    QPIX r12,r13
    QPIX r14,r15
    ldd r16,Y+JNB_CORE_STATE
    andi r16,231            /* Clear only grounded and ice. */
    PROBE 0,16
    rcall .Lcontact_tile
    PROBE 15,16
    rcall .Lcontact_tile
    std Y+JNB_CORE_STATE,r16
 .irp reg,r29,r28,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.Lcontact_tile:
    cpi r24,3
    brne .Lcontact_not_ice
    ori r16,24
    ret
.Lcontact_not_ice:
    cpi r24,1
    breq .Lcontact_grounded
    cpi r24,4
    brne .Lcontact_return
.Lcontact_grounded:
    ori r16,8
.Lcontact_return:
    ret
.size JnbPlayerContacts,.-JnbPlayerContacts

.section .text.JnbMoveYCollide,"ax",@progbits
.global JnbMoveYCollide
.type JnbMoveYCollide,@function
JnbMoveYCollide:               /* p=r25:24; returns spring/splash event bits. */
 .irp reg,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    movw r28,r24
    clr r11
    ldd r10,Y+JNB_CORE_STATE
    ldd r16,Y+6              /* Keep signed vertical speed across map calls. */
    ldd r17,Y+7
    ldd r18,Y+2
    ldd r19,Y+3
    add r18,r16
    adc r19,r17
    std Y+2,r18
    std Y+3,r19
    ld r12,Y
    ldd r13,Y+1
    QPIX r12,r13
    rcall .Lvert_y_pixels
    PROBE 8,15
    mov r8,r24
    PROBE 0,15
    mov r9,r24
    PROBE 15,15
    ldi r18,4
    cp r8,r18
    breq .Lvert_spring
    cp r9,r18
    brne .Lvert_spring_right
    cpi r24,1
    brne .Lvert_spring
.Lvert_spring_right:
    ldi r18,1
    cp r9,r18
    breq .Lvert_no_spring
    cpi r24,4
    brne .Lvert_no_spring
.Lvert_spring:
    /* Signed Q10.6 floor-to-tile is a ten-bit clear, including negative Y. */
    std Y+2,r1
    ldd r18,Y+3
    andi r18,252
    std Y+3,r18
    ldi r16,lo8(-391)
    ldi r17,hi8(-391)
    ldi r18,2
    rcall .Lvert_animation
    mov r18,r10
    andi r18,159
    mov r10,r18
    ldi r18,129             /* Spring event plus invalidated foot-cache bit. */
    mov r11,r18
    rcall .Lvert_y_pixels
    rjmp .Lvert_head_probe
.Lvert_no_spring:
    mov r8,r24              /* Cache right foot; r9 already holds left foot. */
.Lvert_head_probe:
    PROBE 0,0
    BLOCKED .Lvert_head_hit
    PROBE 15,0
    BLOCKED .Lvert_head_hit
    rjmp .Lvert_center_probe
.Lvert_head_hit:
    ldi r18,16
    add r14,r18
    adc r15,r1
    rcall .Lvert_align_y
    clr r16
    clr r17
    clr r18
    rcall .Lvert_animation
    rcall .Lvert_y_pixels
    mov r18,r11
    ori r18,128
    mov r11,r18
.Lvert_center_probe:
    sbrc r11,7
    rcall .Lvert_refresh_feet
    PROBE 8,8
    cpi r24,2
    breq .Lvert_water
    rjmp .Lvert_air
.Lvert_water:
    sbrc r10,1
    rjmp .Lvert_buoyancy
    mov r18,r10
    ori r18,2
    mov r10,r18
    ldi r18,4
    rcall .Lvert_animation
    cpi r16,32
    cpc r17,r1
    brlt .Lvert_buoyancy
    mov r18,r11
    ori r18,2
    mov r11,r18
.Lvert_buoyancy:
    lds r18,jnb_frame_counter
    andi r18,1
    inc r18                 /* Subtract one/even, two/odd, with s16 wrapping. */
    sub r16,r18
    sbc r17,r1
    sbrs r17,7
    rjmp .Lvert_water_clamp
    ldd r18,Y+JNB_CORE_ANIM
    andi r18,7
    cpi r18,5
    breq .Lvert_water_clamp
    ldi r18,5
    rcall .Lvert_animation
.Lvert_water_clamp:
    cpi r16,lo8(-64)
    ldi r18,hi8(-64)
    cpc r17,r18
    brge .Lvert_water_upper
    ldi r16,lo8(-64)
    ldi r17,hi8(-64)
.Lvert_water_upper:
    cpi r16,64
    cpc r17,r1
    brlt .Lvert_water_floor
    ldi r16,63
    clr r17
.Lvert_water_floor:
    mov r24,r9
    andi r24,253
    cpi r24,1
    breq .Lvert_water_land
    mov r24,r8
    andi r24,253
    cpi r24,1
    breq .Lvert_water_land
    rjmp .Lvert_fall_check
.Lvert_water_land:
    rcall .Lvert_align_y
    clr r16
    clr r17
    rjmp .Lvert_fall_check
.Lvert_air:
    mov r24,r9
    BLOCKED .Lvert_land
    mov r24,r8
    BLOCKED .Lvert_land
    sbrc r10,1
    rjmp .Lvert_leave_surface
    subi r16,lo8(-12)
    sbci r17,hi8(-12)
    cpi r16,lo8(321)
    ldi r18,hi8(321)
    cpc r17,r18
    brlt .Lvert_air_clear
    ldi r16,lo8(320)
    ldi r17,hi8(320)
    rjmp .Lvert_air_clear
.Lvert_leave_surface:
    ldd r18,Y+2
    ldd r19,Y+3
    andi r18,192
    subi r18,lo8(-64)
    sbci r19,hi8(-64)
    std Y+2,r18
    std Y+3,r19
    clr r16
    clr r17
    rjmp .Lvert_air_clear
.Lvert_land:
    rcall .Lvert_align_y
    clr r16
    clr r17
    ldd r18,Y+JNB_CORE_ANIM
    andi r18,7
    cpi r18,2               /* Keep idle/run's existing frame and tick. */
    brlo .Lvert_air_clear
    clr r18
    rcall .Lvert_animation
.Lvert_air_clear:
    mov r18,r10
    andi r18,253
    mov r10,r18
.Lvert_fall_check:
    cpi r16,37
    cpc r17,r1
    brlt .Lvert_done
    sbrc r10,1
    rjmp .Lvert_done
    ldd r18,Y+JNB_CORE_ANIM
    andi r18,7
    cpi r18,3
    breq .Lvert_done
    ldi r18,3
    rcall .Lvert_animation
.Lvert_done:
    std Y+6,r16
    std Y+7,r17
    std Y+JNB_CORE_STATE,r10
    mov r24,r11
    andi r24,3              /* Return events, never the internal cache marker. */
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8
    pop \reg
 .endr
    ret
/* Immutable terrain can be reused until a spring/head correction changes Y.
 * Speed, animation and water-flag updates alone do not invalidate these tiles. */
.Lvert_refresh_feet:
    PROBE 0,15
    mov r9,r24
    PROBE 15,15
    mov r8,r24
    ret
/* Reload the C collision probe's max(whole Y,0), rather than clamping Y. */
.Lvert_y_pixels:
    ldd r14,Y+2
    ldd r15,Y+3
    sbrs r15,7
    rjmp .Lvert_y_shift
    clr r14
    clr r15
.Lvert_y_shift:
    QPIX r14,r15
    ret
.Lvert_align_y:
    mov r18,r14
    andi r18,240
    mov r19,r15
 .rept 6
    lsl r18
    rol r19
 .endr
    std Y+2,r18
    std Y+3,r19
    ret
.Lvert_animation:
    std Y+JNB_CORE_ANIM,r18
    std Y+JNB_CORE_TICK,r1
    ret
.size JnbMoveYCollide,.-JnbMoveYCollide
