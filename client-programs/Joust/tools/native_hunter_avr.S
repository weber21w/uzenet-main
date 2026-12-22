/* Hunter/rider state machine. Preserve wrapped probes, state/write ordering
 * and the prey snapshot across action selection. No permanent scratch. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro HBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro HLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro HSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.macro HPREY reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.section .text.HunterBirdRepositionAfterSlideFail,"ax",@progbits
.global HunterBirdRepositionAfterSlideFail
.type HunterBirdRepositionAfterSlideFail,@function
HunterBirdRepositionAfterSlideFail:
    HBASE
    HLOAD r18,JO_GameObjectDirection
    neg r18
    JP_STORE r18,JO_GameObjectDirection
    HSTORE r1,JO_GameObjectTimerResetValue
    HSTORE r1,JO_GameObjectEventTimer1
    ldi r18,JO_State_BirdSeekingRider
    HSTORE r18,JO_GameObjectState
    ret
.size HunterBirdRepositionAfterSlideFail,.-HunterBirdRepositionAfterSlideFail

.section .text.ClampHunterSeekingVerticalVelocity,"ax",@progbits
.global ClampHunterSeekingVerticalVelocity
.type ClampHunterSeekingVerticalVelocity,@function
ClampHunterSeekingVerticalVelocity:
    HBASE
    HLOAD r18,JO_GameObjectYVelocityHi
    tst r18
    breq 3f
    sbrc r18,7
    rjmp 1f
    ldi r18,JO_HUNTER_SEEKING_DOWNWARD_YVEL_HI
    st Z,r18
    ret
1:  ldi r18,JO_HUNTER_SEEKING_UPWARD_YVEL_HI
    st Z,r18
    HLOAD r18,JO_GameObjectYVelocityLo
    sbrc r18,7
    ret
    ldi r18,JO_HUNTER_SEEKING_UPWARD_YVEL_LO_MIN
    st Z,r18
3:  ret
.size ClampHunterSeekingVerticalVelocity,.-ClampHunterSeekingVerticalVelocity

.section .text.HunterBirdReachedRider,"ax",@progbits
.global HunterBirdReachedRider
.type HunterBirdReachedRider,@function
HunterBirdReachedRider:
    HBASE
    ldi r18,255
    HSTORE r18,JO_GameObjectPreyIndex
    ldi r18,1
    HSTORE r18,JO_GameObjectAlive
    ldi r18,JO_State_Normal
    HSTORE r18,JO_GameObjectState
    ldi r18,JO_HUNTER_SLIDE_EVENT_TIMER_RELOAD
    HSTORE r18,JO_GameObjectEventTimer1
    ldi r18,JO_HUNTER_SLIDE_CHARGE_TIMER_RELOAD
    HSTORE r18,JO_GameObjectTimerResetValue
    HSTORE r1,JO_GameObjectXVelocity
    HSTORE r1,JO_GameObjectAITimerLo
    HSTORE r1,JO_GameObjectAITimerHi
    HPREY r18,JO_GameObjectState,r22
    st Z,r1
    lds r18,ram+JO_EggsPresentCount
    dec r18
    sts ram+JO_EggsPresentCount,r18
    ret
.size HunterBirdReachedRider,.-HunterBirdReachedRider

.section .text.EnemyBirdIsSeekingRider,"ax",@progbits
.global EnemyBirdIsSeekingRider
.type EnemyBirdIsSeekingRider,@function
EnemyBirdIsSeekingRider:
    push r16
    push r17
    mov r16,r24
    HBASE
    HLOAD r17,JO_GameObjectPreyIndex
    cpi r22,JO_State_BirdSeekingRider
    brne 1f
    rjmp .Hseek
1:  cpi r22,JO_State_BirdPrepareSlideForRider
    breq 9f
    rjmp .Hmoving
9:
    HLOAD r18,JO_GameObjectYCoordHi
    HPREY r19,JO_GameObjectYCoordHi,r17
    subi r19,JO_HUNTER_RIDER_Y_OFFSET
    cp r19,r18
    brsh 2f
    rjmp .Hfail
2:  ldi r18,JO_HUNTER_SLIDE_EVENT_TIMER_RELOAD
    HSTORE r18,JO_GameObjectEventTimer1
    HLOAD r18,JO_GameObjectInAir
    tst r18
    breq 3f
    rjmp .Hdone
3:  ldi r18,JO_State_BirdSlidingToRider
    HSTORE r18,JO_GameObjectState
    HLOAD r18,JO_GameObjectDirection
    HSTORE r18,JO_GameObjectSkidDirection
    HLOAD r18,JO_GameObjectYCoordHi
    inc r18
    st Z,r18
    ldi r18,JO_HUNTER_SLIDE_CHARGE_TIMER_RELOAD
    HSTORE r18,JO_GameObjectChargingTimer
    rjmp .Hdone
.Hmoving:
    HLOAD r18,JO_GameObjectYCoordHi
    HPREY r19,JO_GameObjectYCoordHi,r17
    subi r19,JO_HUNTER_RIDER_Y_OFFSET
    cp r19,r18
    brsh 4f
    rjmp .Hfail
4:  ldi r18,JO_HUNTER_SLIDE_EVENT_TIMER_RELOAD
    HSTORE r18,JO_GameObjectEventTimer1
    cpi r22,JO_State_BirdSlidingToRider
    breq 5f
    HLOAD r18,JO_GameObjectDirection
    HSTORE r18,JO_GameObjectXVelocity
5:  HLOAD r18,JO_GameObjectXCoordHi
    HPREY r19,JO_GameObjectXCoordHi,r17
    cp r18,r19
    brne 6f
    rjmp .Hreached
6:  cpi r22,JO_State_BirdSlidingToRider
    breq 7f
    rjmp .Hdone
7:  HLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq 10f
    rjmp .Hdone
10:
    HLOAD r18,JO_GameObjectDirection
    neg r18
    JP_STORE r18,JO_GameObjectDirection
    HSTORE r18,JO_GameObjectXVelocity
    ldi r18,JO_State_BirdFinalApproachToRider
    HSTORE r18,JO_GameObjectState
    rjmp .Hdone
.Hseek:
    HLOAD r18,JO_GameObjectDirection
    HLOAD r19,JO_GameObjectXVelocity
    cp r18,r19
    breq 8f
    lsl r18
    HSTORE r18,JO_GameObjectXVelocity
8:  call DetermineAIActionBasedOnProximity
    mov r24,r16
    call ClampHunterSeekingVerticalVelocity
    /* The clamp leaves X at ram+slot. r17 retains the original prey index. */
    HLOAD r18,JO_GameObjectYCoordHi
    mov r20,r18
    subi r20,lo8(-JO_HUNTER_RIDER_Y_OFFSET)
    HPREY r19,JO_GameObjectYCoordHi,r17
    cp r20,r19
    brlo 9f
    dec r18
    HSTORE r18,JO_GameObjectYCoordHi
9:  HLOAD r18,JO_GameObjectXCoordHi
    HPREY r19,JO_GameObjectXCoordHi,r17
    sub r19,r18
    sbrc r19,7
    neg r19
    cpi r19,JO_HUNTER_SLIDE_CLOSE_X_THRESHOLD
    brsh .Hdone
    ldi r18,JO_State_BirdPrepareSlideForRider
    HSTORE r18,JO_GameObjectState
    ldi r18,JO_HUNTER_SLIDE_EVENT_TIMER_RELOAD
    HSTORE r18,JO_GameObjectEventTimer1
.Hdone:
    pop r17
    pop r16
    ret
.Hfail:
    mov r24,r16
    pop r17
    pop r16
    jmp HunterBirdRepositionAfterSlideFail
.Hreached:
    mov r24,r16
    mov r22,r17
    pop r17
    pop r16
    jmp HunterBirdReachedRider
.size EnemyBirdIsSeekingRider,.-EnemyBirdIsSeekingRider
