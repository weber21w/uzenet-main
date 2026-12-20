#include "rcp_physics_layout.h"
#if RCP_PHYSICS_ASM && !defined(RCP_HOST_FLAT_ROAD)
.section .text.RcpTrackSurface,"ax",@progbits
.global RcpTrackSurface
.type RcpTrackSurface,@function
/* x=r25:r24, y=r23:r22. Most tire/wall probes hit the current car's
 * column-major 4x4 map window. No stack or saved registers on that path.
 * A miss calls the unchanged gated SPI reader, preserving quadrant bits
 * across its call. Out-of-map coordinates return wall without any read. */
RcpTrackSurface:
    cpi r25,4
    brsh .Lsurface_wall
    cpi r23,4
    brsh .Lsurface_wall
    mov r20,r24
    mov r21,r22
    .rept 3
    lsr r25
    ror r24
    lsr r23
    ror r22
    .endr
    lds r30,rcp_surface_car
    lds r31,rcp_surface_car+1
    ldd r18,Z+RCP_CAR_MAP_OX
    mov r19,r24
    sub r19,r18
    cpi r19,4
    brsh .Lsurface_miss
    ldd r18,Z+RCP_CAR_MAP_OY
    mov r23,r22
    sub r23,r18
    cpi r23,4
    brsh .Lsurface_miss
    lsl r19
    lsl r19
    add r19,r23
    add r30,r19
    adc r31,r1
    ldd r24,Z+RCP_CAR_MAP_CACHE
.Lsurface_decode:
    ldi r30,lo8(rcp_surface_codes)
    ldi r31,hi8(rcp_surface_codes)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    sbrc r21,2
    swap r24
    andi r24,15
    ldi r30,lo8(rcp_surface_pairs)
    ldi r31,hi8(rcp_surface_pairs)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    sbrc r20,2
    swap r24
    andi r24,15
    ret
.Lsurface_wall:
    ldi r24,4
    ret
.Lsurface_miss:
    push r20
    push r21
    call RcpMapReadU8
    pop r21
    pop r20
    rjmp .Lsurface_decode
.size RcpTrackSurface,.-RcpTrackSurface
#endif

#if RCP_PHYSICS_ASM
.section .text.RcpAtan2,"ax",@progbits
.global RcpAtan2
.type RcpAtan2,@function
/* dx=r24, dy=r22. Exact floor(32*min/max) using five fractional
 * division rounds after the same paired normalization as the C reference. */
RcpAtan2:
    mov r18,r25
    mov r19,r23
    sbrs r25,7
    rjmp 30f
    com r25
    neg r24
    sbci r25,255
30: sbrs r23,7
    rjmp .Latan_normalize
    com r23
    neg r22
    sbci r23,255
.Latan_normalize:
    mov r20,r25
    or r20,r23
    cpi r20,4
    brlo .Latan_normalized
    lsr r25
    ror r24
    lsr r23
    ror r22
    rjmp .Latan_normalize
.Latan_normalized:
    mov r20,r24
    or r20,r25
    or r20,r22
    or r20,r23
    breq .Latan_zero
    clr r20
    cp r24,r22
    cpc r25,r23
    brlo 31f
    movw r26,r24
    movw r24,r22
    movw r22,r26
    ldi r20,64
31: ldi r21,32
    cp r24,r22
    cpc r25,r23
    breq .Latan_lookup
    clr r21
    ldi r26,5
.Latan_divide:
    lsl r24
    rol r25
    lsl r21
    cp r24,r22
    cpc r25,r23
    brlo 32f
    sub r24,r22
    sbc r25,r23
    inc r21
32: dec r26
    brne .Latan_divide
.Latan_lookup:
    ldi r30,lo8(atan_tab)
    ldi r31,hi8(atan_tab)
    add r30,r21
    adc r31,r1
    lpm r24,Z
    tst r20
    breq 33f
    sub r20,r24
    mov r24,r20
33: sbrs r18,7
    neg r24
    sbrs r19,7
    ret
    ldi r25,128
    sub r25,r24
    mov r24,r25
    ret
.Latan_zero:
    clr r24
    ret
.size RcpAtan2,.-RcpAtan2

.section .text.RcpUpdateSlip,"ax",@progbits
.global RcpUpdateSlip
.type RcpUpdateSlip,@function
/* c=r24, setup=r22, impulse=r20, grip=r18 (0..16).
 * Decay is <=510, hence decay*grip fits 16 bits. All NES byte carry/borrow
 * quirks are retained; only Y is saved, with no temporary SRAM. */
RcpUpdateSlip:
    push r28
    push r29
    movw r28,r24
    movw r26,r22
    ld r21,X
    mov r19,r21
    andi r19,3
    lsr r21
    lsr r21
    andi r21,7
#if !RCP_NES_HANDLING
    mov r24,r21
    subi r24,-12
    mul r18,r24
    movw r24,r0
    clr r1
    .rept 4
    lsr r25
    ror r24
    .endr
    mov r18,r24
#endif
    ldi r30,lo8(tire_coef)
    ldi r31,hi8(tire_coef)
    add r30,r21
    adc r31,r1
    lpm r21,Z
    ldd r24,Y+8
    lsl r24
    mul r24,r21
    mov r24,r1
    com r24
    clr r25
    clr r1
    tst r19
    brne 20f
    lsr r24
    rjmp 21f
20: cpi r19,2
    brne 21f
    lsl r24
    rol r25
21: mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    .rept 4
    lsr r23
    ror r22
    .endr
    ldd r24,Y+8
    lsr r24
    ldd r25,Y+10
    add r25,r20
    sbrc r25,7
    rjmp .Lslip_negative
    cp r25,r24
    brlo 22f
    mov r25,r24
22: ldd r20,Y+9
    sub r20,r22
    sbc r25,r23
    brcc .Lslip_store
    rjmp .Lslip_zero
.Lslip_negative:
    mov r0,r25
    neg r0
    cp r0,r24
    brlo 23f
    mov r25,r24
    neg r25
23: ldd r20,Y+9
    add r20,r22
    adc r25,r23
    brcc .Lslip_store
.Lslip_zero:
    clr r20
    clr r25
.Lslip_store:
    std Y+9,r20
    std Y+10,r25
    sbrc r25,7
    neg r25
    ldd r20,Y+18
    andi r20,253
    cpi r25,24
    brlo 24f
    ori r20,2
24: std Y+18,r20
    pop r29
    pop r28
    ret
.size RcpUpdateSlip,.-RcpUpdateSlip

.section .text.RcpUpdateSpeed,"ax",@progbits
.global RcpUpdateSpeed
.type RcpUpdateSpeed,@function
/* c=r24, setup=r22, throttle=r20, cut=r18, drag=r16 (preserved).
 * The four shift/add rounds starting at 0xf000 equal 15*k for every
 * supported top-speed constant (0x511..0x6ee). */
RcpUpdateSpeed:
    push r28
    push r29
    movw r28,r24
    tst r20
    brne .Lspeed_throttle
    mov r18,r16
    swap r18
    andi r18,15
    subi r18,-2
    ldd r24,Y+8
    sub r24,r18
    brcc 25f
    clr r24
25: std Y+8,r24
    std Y+7,r24
    rjmp .Lspeed_done
.Lspeed_throttle:
    movw r26,r22
    ld r20,X+
    ld r21,X
    andi r21,7
    mov r24,r20
    andi r24,3
    ldi r25,5
    mul r24,r25
    add r21,r0
    clr r1
    lsl r21
    ldi r30,lo8(top_speed)
    ldi r31,hi8(top_speed)
    add r30,r21
    adc r31,r1
    lpm r24,Z+
    lpm r25,Z
    ldi r21,15
    mul r24,r21
    mov r24,r1
    mul r25,r21
    add r24,r0
    clr r1
    ldd r25,Y+10
    sbrc r25,7
    neg r25
    lsr r25
    lsr r25
    sub r24,r25
    brcc 26f
    clr r24
26: mul r24,r18
    sub r24,r1
    clr r1
    std Y+16,r24
    ldd r25,Y+8
    sub r24,r25
    sbrc r24,7
    rjmp .Lspeed_slow
    swap r20
    lsr r20
    andi r20,7
    ldi r30,lo8(accel_coef)
    ldi r31,hi8(accel_coef)
    add r30,r20
    adc r31,r1
    lpm r20,Z
    mul r24,r20
    movw r22,r0
    clr r1
    .rept 4
    lsr r23
    ror r22
    .endr
    rjmp .Lspeed_add
.Lspeed_slow:
    mov r22,r24
    ldi r23,255
    lsl r22
    rol r23
    lsl r22
    rol r23
    sub r22,r16
    sbc r23,r1
.Lspeed_add:
    ldd r24,Y+7
    ldd r25,Y+8
    add r24,r22
    adc r25,r23
    brcs .Lspeed_store
    sbrs r23,7
    rjmp .Lspeed_store
    clr r24
    clr r25
.Lspeed_store:
    std Y+7,r24
    std Y+8,r25
.Lspeed_done:
    pop r29
    pop r28
    ret
.size RcpUpdateSpeed,.-RcpUpdateSpeed
#endif
