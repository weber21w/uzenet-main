/* Read-only prediction probe derived from the confirmed platform detector.
 * All collision scratch is caller-owned. Save only the output Y pointer;
 * r18/r19 = original X/Y, r20/r21 = probe X/Y, r22 = mask, r23 = platform,
 * r25 = local overlap, r26 = threshold. Preserve the uncertain fallback. */
#include "joust_asm_offsets.h"
#include "joust_prediction_fields.h"
.macro QTABLE reg,table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,r23
    adc r31,r1
    lpm \reg,Z
.endm
.macro QUNLESS opposite,target
    \opposite 99f
    rjmp \target
99:
.endm
.section .text.JoustPreview_Probe,"ax",@progbits
.global JoustPreview_Probe
.type JoustPreview_Probe,@function
JoustPreview_Probe:
    push r28
    push r29
    movw r28,r20
    movw r30,r24
    ldd r18,Z+PM_x
    ldd r19,Z+PM_y
    std Y+PC_flags,r1
    std Y+PC_x,r18
    std Y+PC_y,r19
    std Y+PC_overlap,r1
    ldi r24,1
    std Y+PC_uncertain,r24
    mov r23,r22
    QTABLE r20,PlatformCollisionCheckPointXLUT
    add r20,r18
    QTABLE r21,PlatformCollisionCheckPointYLUT
    add r21,r19
    std Y+PC_px,r20
    std Y+PC_py,r21
    lds r22,ram+JO_PlatformPresentBitmask
    ldi r23,6
.Qplatform_loop:
    lsr r22
    QUNLESS brcs,.Qnext_platform
    QTABLE r24,PlatformYTop
    cp r21,r24
    QUNLESS brsh,.Qno_hit
    QTABLE r24,PlatformYBottom
    cp r19,r24
    QUNLESS brlo,.Qnext_platform
    QTABLE r24,PlatformXLeftEdge
    cp r24,r20
    QUNLESS brlo,.Qnext_platform
    QTABLE r24,PlatformXRightEdge
    cp r18,r24
    QUNLESS brlo,.Qnext_platform
    mov r26,r21
    subi r26,-4
    lsr r26
    lsr r26
    lsr r26
    QTABLE r24,PlatformXLeftBounce
    mov r27,r20
    sub r27,r24
    ldi r25,100
    sbrc r27,7
    rjmp .Qright_overlap
    cp r27,r26
    QUNLESS brsh,.Qnext_platform
    sub r27,r26
    inc r27
    mov r25,r27
    std Y+PC_overlap,r25
    ldi r24,1
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
    mov r24,r18
    sub r24,r25
    std Y+PC_x,r24
    std Y+PC_y,r19
.Qright_overlap:
    QTABLE r24,PlatformXRightBounce
    sub r24,r18
    sbrc r24,7
    rjmp .Qstore_overlap
    cp r24,r26
    QUNLESS brsh,.Qnext_platform
    sub r24,r26
    inc r24
    cp r24,r25
    brsh .Qstore_overlap
    mov r25,r24
    mov r24,r18
    add r24,r25
    std Y+PC_x,r24
    std Y+PC_y,r19
    ldi r24,8
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
.Qstore_overlap:
    std Y+PC_overlap,r25
    QTABLE r24,PlatformYBottomForBounceCheckLUT
    mov r27,r19
    sub r27,r24
    sbrc r27,7
    rjmp .Qupper_slope
    mov r24,r20
    subi r24,-2
    lsr r24
    lsr r24
    cp r24,r27
    QUNLESS brsh,.Qnext_platform
    sub r24,r27
    inc r24
    cp r24,r25
    brsh .Qupper_slope
    mov r25,r24
    std Y+PC_overlap,r25
    add r24,r19
    std Y+PC_y,r24
    std Y+PC_x,r18
    ldi r24,2
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
.Qupper_slope:
    mov r26,r18
    subi r26,-2
    lsr r26
    lsr r26
    QTABLE r24,PlatformYTopForBounceCheckLUT
    sub r24,r19
    sbrc r24,7
    rjmp .Qlanding_overlap
    cp r24,r26
    QUNLESS brsh,.Qnext_platform
    sub r24,r26
    inc r24
    cp r24,r25
    brsh .Qlanding_overlap
    mov r25,r24
    std Y+PC_overlap,r25
    add r24,r19
    std Y+PC_y,r24
    std Y+PC_x,r18
    ldi r24,4
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
.Qlanding_overlap:
    QTABLE r24,PlatformYTop
    mov r27,r21
    sub r27,r24
    subi r27,-2
    cp r25,r27
    brlo .Qreturn_hit
    mov r26,r20
    subi r26,3
    QTABLE r24,PlatformXLeftEdge
    cp r26,r24
    QUNLESS brsh,.Qnext_platform
    QTABLE r24,PlatformXRightEdge
    subi r24,3
    cp r24,r18
    QUNLESS brsh,.Qnext_platform
    ldi r24,255
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
    std Y+PC_x,r18
    mov r24,r19
    sub r24,r27
    inc r24
    std Y+PC_y,r24
.Qreturn_hit:
    ldd r24,Y+PC_flags
    rjmp .Qreturn
.Qnext_platform:
    dec r23
    QUNLESS brmi,.Qplatform_loop
    mov r26,r21
    subi r26,0xaf
    sbrc r26,7
    rjmp .Qno_hit
    lds r22,ram+JO_BridgeBurningWidth
    mov r25,r20
    sub r25,r22
    inc r25
    std Y+PC_overlap,r25
    ldi r24,1
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
    mov r24,r18
    sub r24,r25
    std Y+PC_x,r24
    std Y+PC_y,r19
    ldi r24,0xe0
    sub r24,r22
    sub r24,r18
    cp r24,r25
    brsh .Qbridge_landing
    inc r24
    mov r25,r24
    std Y+PC_overlap,r25
    add r24,r18
    std Y+PC_x,r24
    std Y+PC_y,r19
    ldi r24,8
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
.Qbridge_landing:
    cp r26,r25
    brsh .Qreturn_hit
    mov r24,r20
    subi r24,3
    cp r24,r22
    brlo .Qno_hit
    ldi r24,0xdd
    sub r24,r22
    cp r24,r18
    brlo .Qno_hit
    ldi r24,255
    std Y+PC_flags,r24
    std Y+PC_uncertain,r1
    std Y+PC_x,r18
    mov r24,r19
    sub r24,r26
    std Y+PC_y,r24
    rjmp .Qreturn_hit
.Qno_hit:
    std Y+PC_flags,r1
    std Y+PC_uncertain,r1
    clr r24
    rjmp .Qreturn
.Qreturn:
    pop r29
    pop r28
    ret
.size JoustPreview_Probe,.-JoustPreview_Probe

/* Read-only support check. Match strict lava edges and inclusive platform
 * inset edges; choose the normal/skidding probe before scanning the mask. */
.section .text.JoustPreview_Supported,"ax",@progbits
.global JoustPreview_Supported
.type JoustPreview_Supported,@function
JoustPreview_Supported:
    movw r30,r24
    ldd r18,Z+PM_x
    ldd r19,Z+PM_y
    ldd r24,Z+PM_skid
    ldi r23,0
    cpse r24,r1
    ldi r23,10
    QTABLE r21,PlatformCollisionCheckPointYLUT
    add r21,r19
    inc r21
    QTABLE r20,PlatformCollisionCheckPointXLUT
    add r20,r18
    lds r22,ram+JO_PlatformPresentBitmask
    ldi r23,6
.Sloop:
    lsr r22
    brcc .Snext
    QTABLE r27,PlatformYTop
    cp r21,r27
    breq .Sx
    brlo .Sfalse
    rjmp .Snext
.Sx:
    mov r25,r20
    subi r25,3
    QTABLE r27,PlatformXLeftEdge
    cp r25,r27
    brlo .Snext
    QTABLE r27,PlatformXRightEdge
    subi r27,3
    cp r27,r18
    brsh .Strue
.Snext:
    dec r23
    brpl .Sloop
    cpi r21,0xb0
    brne .Sfalse
    lds r25,ram+JO_BridgeBurningWidth
    ldi r27,0xe0
    sub r27,r25
    cp r18,r27
    brsh .Sfalse
    cp r25,r20
    brsh .Sfalse
.Strue:
    ldi r24,1
    ret
.Sfalse:
    clr r24
    ret
.size JoustPreview_Supported,.-JoustPreview_Supported

/* Special shallow lip adjusts only uncertainty/X/Y; retain all other scratch
 * bytes. Fallback tail-calls the pure point probe, preserving its ABI. */
.section .text.JoustPreview_Shallow,"ax",@progbits
.global JoustPreview_Shallow
.type JoustPreview_Shallow,@function
JoustPreview_Shallow:
    movw r30,r24
    ldd r18,Z+PM_x
    subi r18,0xab
    cpi r18,5
    brsh .Hfallback
    ldd r19,Z+PM_y
    subi r19,0x62
    cpi r19,4
    brsh .Hfallback
    ldd r23,Z+PM_xv
    sbrs r23,7
    rjmp .Hfallback
    movw r30,r20
    std Z+PC_uncertain,r1
    ldi r18,0xaa
    std Z+PC_x,r18
    ldi r18,0x73
    std Z+PC_y,r18
    ldi r24,2
    ret
.Hfallback:
    tst r22
    ldi r22,2
    breq .Hprobe
    ldi r22,8
.Hprobe:
    jmp JoustPreview_Probe
.size JoustPreview_Shallow,.-JoustPreview_Shallow

/* Collision response changes temporary motion only. Keep hit-bit priority,
 * asymmetric correction rules and unsigned negate/shift byte arithmetic. */
.section .text.JoustPreview_Bounce,"ax",@progbits
.global JoustPreview_Bounce
.type JoustPreview_Bounce,@function
JoustPreview_Bounce:
    movw r26,r24
    movw r30,r20
    ldd r18,Z+PC_x
    ldd r19,Z+PC_y
    movw r30,r26
    sbrc r22,7
    rjmp .Rlanding
    sbrc r22,0
    rjmp .Rleft
    mov r23,r22
    andi r23,6
    brne .Rvertical
    ldd r20,Z+PM_xv
    sbrs r20,7
    rjmp .Rcorrect
    neg r20
    lsr r20
    std Z+PM_xv,r20
    ret
.Rleft:
    ldd r20,Z+PM_xv
    tst r20
    breq .Rcorrect
    sbrc r20,7
    rjmp .Rcorrect
    neg r20
    lsr r20
    ori r20,128
    std Z+PM_xv,r20
    ret
.Rvertical:
    ldi r20,0x50
    std Z+PM_yvlo,r20
    std Z+PM_yvhi,r1
    rjmp .Rcorrect
.Rlanding:
    ldi r20,0x80
    std Z+PM_yvlo,r20
    ldi r20,255
    std Z+PM_yvhi,r20
.Rcorrect:
    std Z+PM_x,r18
    std Z+PM_y,r19
    ret
.size JoustPreview_Bounce,.-JoustPreview_Bounce
