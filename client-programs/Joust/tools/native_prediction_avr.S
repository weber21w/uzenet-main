/* Disposable local prediction only. Leaf routines touch no shared state.
 * All caller-saved registers; r1 and the software game carry are preserved. */
#include "joust_asm_offsets.h"
#include "joust_prediction_fields.h"
#include "native_packed_flags_avr.inc"
/* Move from ram[slot+source] to the next byte of the temporary motion.
 * Relative pointer adjustments share the high-byte work across all fields. */
.macro PCOPY source
    JP_OFFSET \source
    subi r30,lo8(-(.JPoffset-.Pprevious))
    sbci r31,hi8(-(.JPoffset-.Pprevious))
#if JOUST_PACKED_BIRD_FLAGS
    .if (\source)==0x4003 || (\source)==0x4004
    /* The C reader also preserves the otherwise unused raw direction code 2. */
    ld r18,Z
    .if (\source)==0x4003
    lsr r18
    lsr r18
    lsr r18
    .else
    swap r18
    lsr r18
    .endif
    andi r18,3
    cpi r18,3
    brne .PCdecoded\@
    ser r18
.PCdecoded\@:
    .else
    JP_LOAD r18,\source
    .endif
#else
    JP_LOAD r18,\source
#endif
    st X+,r18
    .set .Pprevious,.JPoffset
.endm
.section .text.JoustPreview_Load,"ax",@progbits
.global JoustPreview_Load
.type JoustPreview_Load,@function
JoustPreview_Load:
    movw r26,r24
    ldi r30,lo8(ram)
    ldi r31,hi8(ram)
    add r30,r22
    adc r31,r1
    .set .Pprevious,0
    PCOPY JO_GameObjectXCoordLo
    PCOPY JO_GameObjectXCoordHi
    PCOPY JO_GameObjectYCoordLo
    PCOPY JO_GameObjectYCoordHi
    PCOPY JO_GameObjectXVelocity
    PCOPY JO_GameObjectYVelocityLo
    PCOPY JO_GameObjectYVelocityHi
    PCOPY JO_GameObjectDirection
    PCOPY JO_GameObjectInAir
    PCOPY JO_P0FireDebounce
    PCOPY JO_P0JoyDelay
    PCOPY JO_P0LastFire
    PCOPY JO_P0CurrentFire
    PCOPY JO_GameObjectSkidDirection
    PCOPY JO_GameObjectChargingTimer
    PCOPY JO_GameObjectFootstepAnimTimer
    PCOPY JO_GameObjectFootstepAnimIndex
    PCOPY JO_GameObjectAnimationFrame
    PCOPY JO_GameObjectPlatformSkipState
    ret
.size JoustPreview_Load,.-JoustPreview_Load

.section .text.JoustPreview_Ground,"ax",@progbits
.global JoustPreview_Ground
.type JoustPreview_Ground,@function
JoustPreview_Ground:
    movw r30,r24
    ldd r18,Z+PM_air
    tst r18
    brne .Pdone
    ldd r18,Z+PM_skid
    tst r18
    breq .Pwalk
    ldd r18,Z+PM_charge
    tst r18
    breq .Pdecelerate
    dec r18
    std Z+PM_charge,r18
    ret
.Pdecelerate:
    ldd r18,Z+PM_xv
    sbrc r18,7
    rjmp .Pnegative
    dec r18
    rjmp .Pvelocity
.Pnegative:
    inc r18
.Pvelocity:
    std Z+PM_xv,r18
    tst r18
    breq .Pclear_skid
    ldi r18,4
    std Z+PM_charge,r18
    ret
.Pclear_skid:
    ldd r18,Z+PM_y
    dec r18
    std Z+PM_y,r18
    std Z+PM_skid,r1
    rjmp .Pclear_foot
.Pwalk:
    ldd r18,Z+PM_xv
    tst r18
    breq .Pclear_foot
    ldd r19,Z+PM_foot_timer
    tst r19
    breq .Pstep
    dec r19
    std Z+PM_foot_timer,r19
    ret
.Pstep:
    sbrs r18,7
    neg r18
    subi r18,-2
    ldd r19,Z+PM_foot
    sbrc r18,7
    rjmp .Pfast
    std Z+PM_foot_timer,r18
    inc r19
    rjmp .Pindex
.Pfast:
    std Z+PM_foot_timer,r1
    cpi r18,255
    brne .Ptwo
    inc r19
    cpi r19,2
    brne .Pindex
    inc r19
    rjmp .Pindex
.Ptwo:
    subi r19,-2
.Pindex:
    cpi r19,4
    brsh .Pclear_foot
    std Z+PM_foot,r19
.Pdone:
    ret
.Pclear_foot:
    std Z+PM_foot,r1
    ret
.size JoustPreview_Ground,.-JoustPreview_Ground

/* Local input on disposable motion. Right wins simultaneous left/right, as
 * in the confirmed game. Reads the real type-3 lift tables from flash. */
.section .text.JoustPreview_Input,"ax",@progbits
.global JoustPreview_Input
.type JoustPreview_Input,@function
JoustPreview_Input:
    movw r26,r24
    movw r30,r24
    clr r19
    ldi r18,128
    sbrc r22,2
    clr r18
    ldd r23,Z+PM_last_fire
    cp r18,r23
    breq .Icurrent
    tst r18
    brne .Ilast
.Icurrent:
    std Z+PM_current_fire,r18
.Ilast:
    std Z+PM_last_fire,r18
    ldd r23,Z+PM_current_fire
    ldd r20,Z+PM_fire
    cp r23,r20
    breq .Iafter_fire
    std Z+PM_fire,r23
    tst r23
    brne .Irelease
    ldi r30,lo8(BirdFlapLiftFactorLoLUT+3)
    ldi r31,hi8(BirdFlapLiftFactorLoLUT+3)
    lpm r24,Z
    ldi r30,lo8(BirdFlapLiftFactorHiLUT+3)
    ldi r31,hi8(BirdFlapLiftFactorHiLUT+3)
    lpm r25,Z
    movw r30,r26
    ldd r20,Z+PM_yvlo
    ldd r21,Z+PM_yvhi
    sub r20,r24
    sbc r21,r25
    std Z+PM_yvlo,r20
    std Z+PM_yvhi,r21
    ldd r20,Z+PM_air
    tst r20
    brne .Ilift
    ldd r20,Z+PM_y
    dec r20
    std Z+PM_y,r20
.Ilift:
    ldi r19,1
    std Z+PM_animation,r19
    std Z+PM_air,r19
    std Z+PM_skip,r1
    ldd r20,Z+PM_skid
    tst r20
    breq .Iafter_fire
    ldd r20,Z+PM_y
    dec r20
    std Z+PM_y,r20
    std Z+PM_skid,r1
    std Z+PM_foot,r1
    rjmp .Iafter_fire
.Irelease:
    std Z+PM_animation,r1
.Iafter_fire:
    ldd r23,Z+PM_air
    tst r23
    brne .Isteer
    ldd r18,Z+PM_joydelay
    tst r18
    breq .Ireload
    dec r18
    std Z+PM_joydelay,r18
    ret
.Ireload:
    ldi r18,4
    std Z+PM_joydelay,r18
.Isteer:
    ldi r20,JO_Direction_Right
    ldi r24,1
    sbrc r22,1
    rjmp .Idirection
    ldi r20,JO_Direction_Left
    ldi r24,255
    sbrs r22,0
    ret
.Idirection:
    tst r23
    breq .Iground
    std Z+PM_direction,r20
    tst r19
    brne .Iaccelerate
    ret
.Iground:
    ldd r18,Z+PM_xv
    sbrs r22,1
    rjmp .Ileft
    sbrs r18,7
    rjmp .Iturn
    cpi r18,JO_SKID_VELOCITY_THRESHOLD_LEFT
    brlo .Iskid
    rjmp .Iturn
.Ileft:
    sbrc r18,7
    rjmp .Iturn
    cpi r18,JO_SKID_VELOCITY_THRESHOLD_RIGHT
    brsh .Iskid
.Iturn:
    tst r18
    brne .Iexisting_skid
    ldd r21,Z+PM_direction
    cp r21,r20
    breq .Iexisting_skid
    std Z+PM_direction,r20
    ret
.Iexisting_skid:
    ldd r21,Z+PM_skid
    tst r21
    breq .Iaccelerate
    sbrs r22,1
    rjmp .Ileft_skid
    sbrc r21,7
    ret
    rjmp .Iclear_skid
.Ileft_skid:
    sbrs r21,7
    ret
.Iclear_skid:
    ldd r21,Z+PM_y
    dec r21
    std Z+PM_y,r21
    std Z+PM_skid,r1
    std Z+PM_foot,r1
.Iaccelerate:
    ldd r18,Z+PM_xv
    add r18,r24
    std Z+PM_xv,r18
    ret
.Iskid:
    ldd r21,Z+PM_skid
    tst r21
    breq .Istart_skid
    ret
.Istart_skid:
    ldd r21,Z+PM_y
    inc r21
    std Z+PM_y,r21
    neg r20
    std Z+PM_skid,r20
    ldi r21,JO_SKID_ANIMATION_FRAME
    std Z+PM_foot,r21
    ret
.size JoustPreview_Input,.-JoustPreview_Input

/* Integrate disposable position/velocity, retaining invalid-index fallback,
 * type-3 bounds, byte-wise ceiling rebound and conservative troll cutoff. */
.macro PTABLE reg,table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,r20
    adc r31,r1
    lpm \reg,Z
.endm
.section .text.JoustPreview_Advance,"ax",@progbits
.global JoustPreview_Advance
.type JoustPreview_Advance,@function
JoustPreview_Advance:
    movw r26,r24
    movw r30,r24
    mov r23,r22
    ldd r20,Z+PM_xv
    subi r20,-5
    lds r18,ram+JO_BirdPhysicsIndexMaxByType+3
    lds r19,ram+JO_BirdPhysicsIndexMinByType+3
    sbrc r20,7
    rjmp .Aclamp_max
    cp r20,r18
    brsh .Aclamp_min
.Aclamp_max:
    mov r20,r18
.Aclamp_min:
    cp r19,r20
    brsh .Arange
    mov r20,r19
.Arange:
    cpi r20,11
    brlo .Avalid
    clr r24
    ret
.Avalid:
    mov r18,r20
    subi r18,5
    std Z+PM_xv,r18
    ldd r24,Z+PM_xlo
    ldd r25,Z+PM_x
    PTABLE r18,XPositionIncrementTableLoLUT
    PTABLE r19,XPositionIncrementTableHiLUT
    add r24,r18
    adc r25,r19
    movw r30,r26
    std Z+PM_xlo,r24
    cpi r25,0xbf
    brlo .Aleft
    ldi r25,0x1a
    rjmp .Axpos
.Aleft:
    cpi r25,0x1a
    brsh .Axpos
    ldi r25,0xbe
.Axpos:
    std Z+PM_x,r25
    ldd r18,Z+PM_yvlo
    ldd r19,Z+PM_yvhi
    ldd r20,Z+PM_air
    tst r20
    breq .Aypos
    ldi r30,lo8(BirdWeightByTypeLUT+3)
    ldi r31,hi8(BirdWeightByTypeLUT+3)
    lpm r20,Z
    movw r30,r26
    add r18,r20
    adc r19,r1
    sbrc r19,7
    rjmp .Arise
    ldi r20,4
    cp r20,r19
    brsh .Avelocity
    rjmp .Alimit
.Arise:
    ldi r20,0xfc
    cp r19,r20
    brsh .Avelocity
.Alimit:
    clr r18
    mov r19,r20
.Avelocity:
    std Z+PM_yvlo,r18
    std Z+PM_yvhi,r19
.Aypos:
    ldd r24,Z+PM_ylo
    ldd r25,Z+PM_y
    add r24,r18
    adc r25,r19
    std Z+PM_ylo,r24
    std Z+PM_y,r25
    cpi r25,16
    brsh .Atroll
    sbrs r19,7
    rjmp .Aceiling
    /* Original 6502 negates each byte independently before shifting. */
    neg r18
    neg r19
    lsr r19
    ror r18
    lsr r19
    ror r18
    std Z+PM_yvlo,r18
    std Z+PM_yvhi,r19
.Aceiling:
    ldi r18,16
    std Z+PM_y,r18
    rjmp .Asuccess
.Atroll:
    ldi r30,lo8(TrollGrabHeight)
    ldi r31,hi8(TrollGrabHeight)
    add r30,r23
    adc r31,r1
    lpm r20,Z
    cp r25,r20
    brlo .Asuccess
    clr r24
    ret
.Asuccess:
    ldi r24,1
    ret
.size JoustPreview_Advance,.-JoustPreview_Advance
