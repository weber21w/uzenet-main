/* Object update order and bird state dispatch. Callback-visible stores and
 * fresh post-callback reads follow retained C. No private SRAM or game carry. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro ODADDR offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-((.JPoffset)-JO_GameObjectState))
    sbci r31,hi8(-((.JPoffset)-JO_GameObjectState))
.endm
.macro ODLOAD reg,offset
    JP_OFFSET \offset
    .if ((\offset)-JO_GameObjectState)>=0 && ((\offset)-JO_GameObjectState)<=63
    ldd \reg,Y+((\offset)-JO_GameObjectState)
    .else
    ODADDR \offset
    JP_LOAD \reg,\offset
    .endif
.endm
.macro ODSTORE reg,offset
    JP_OFFSET \offset
    .if ((\offset)-JO_GameObjectState)>=0 && ((\offset)-JO_GameObjectState)<=63
    std Y+((\offset)-JO_GameObjectState),\reg
    .else
    ODADDR \offset
    JP_STORE \reg,\offset
    .endif
.endm
.macro ODCALL function
    mov r24,r16
    call \function
.endm

.section .text.UpdateAllGameObjects,"ax",@progbits
.global UpdateAllGameObjects
.type UpdateAllGameObjects,@function
UpdateAllGameObjects:
#if JOUST_PACKED_BIRD_FLAGS
    lds r18,ram+JO_ObjectPackedFlags
    lds r19,ram+JO_ObjectPackedFlags+1
    or r18,r19
    andi r18,0x60
#else
    lds r18,ram+JO_GameObjectSkidDirection
    lds r19,ram+JO_GameObjectSkidDirection+1
    or r18,r19
#endif
    brne 1f
    ldi r24,JO_SFX_Skid
    call SilenceSFXIfPlaying
1:  call RunPterryCountdown
    push r16
    ldi r16,24
2:  ODCALL RunEggObjectProcessing
    dec r16
    cpi r16,13
    brsh 2b
    ldi r16,12
3:  ODCALL RunPterryProcessing
    dec r16
    cpi r16,10
    brsh 3b
    ldi r16,9
4:  ODCALL RunAllBirdsProcessing
    subi r16,1
    brcc 4b
    pop r16
    jmp TrollAiLogic
.size UpdateAllGameObjects,.-UpdateAllGameObjects

.section .text.RunAllBirdsProcessing,"ax",@progbits
.global RunAllBirdsProcessing
.type RunAllBirdsProcessing,@function
RunAllBirdsProcessing:
    ldi r30,lo8(ram+JO_GameObjectState)
    ldi r31,hi8(ram+JO_GameObjectState)
    add r30,r24
    adc r31,r1
    ld r18,Z
    tst r18
    brne .ODlive
    ret
.ODlive:
    push r16
    push r28
    push r29
    mov r16,r24
    movw r28,r30
    cpi r18,JO_State_Born1
    brne .ODinvincible
    ODADDR JO_GameObjectCountdownLo
    ld r18,Z
    dec r18
    st Z,r18
    sbrs r18,7
    rjmp .ODreturn
    ldi r18,JO_State_Born2
    ODSTORE r18,JO_GameObjectState
    rjmp .ODreturn
.ODinvincible:
    cpi r18,JO_State_Invincible
    brne .ODborn2
    ODCALL BirdBorn1Processing
    tst r24
    brne 1f
    rjmp .ODreturn
1:  ODLOAD r18,JO_GameObjectState
.ODborn2:
    cpi r18,JO_State_Born2
    brne .ODnormal
    ODCALL BirdBorn2Processing
    rjmp .ODreturn
.ODnormal:
    cpi r16,2
    brlo .ODplayer
    ODCALL AutoPilotBirdLogic
    rjmp .ODcollision
.ODplayer:
    ODLOAD r19,JO_P0Lives
    sbrs r19,7
    rjmp .ODplayer_alive
    /* No callback since state was read: keep its value in r18. */
    cpi r18,JO_State_Hit
    breq .ODplayer_alive
    ODSTORE r1,JO_GameObjectState
    rjmp .ODplayer_done
.ODplayer_alive:
    ODLOAD r18,JO_GameObjectAlive
    tst r18
    breq .ODautopilot
    ODCALL CheckPlayerEggCollision
    lds r18,ram+JO_DemoMode
    tst r18
    brne .ODautopilot
    ODCALL ProcessPlayerInput
    rjmp .ODplayer_done
.ODautopilot:
    ODCALL AutoPilotBirdLogic
.ODplayer_done:
    ODLOAD r18,JO_GameObjectAlive
    tst r18
    breq .ODcollision
    ODCALL HandlePlayerVsPterry
.ODcollision:
    ODLOAD r18,JO_GameObjectAlive
    tst r18
    breq 1f
    ODCALL ProcessBirdToBirdCollisionLoop
1:  ODCALL ProcessBirdPlatformInteraction
    ODCALL UpdateAirborneObjectPhysics
    ODLOAD r18,JO_GameObjectInAir
    tst r18
    brne .ODreturn
    ODLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .ODfootstep
    ODCALL ProcessSkidDeceleration
    rjmp .ODreturn
.ODfootstep:
    ODLOAD r18,JO_GameObjectXVelocity
    tst r18
    breq .ODstationary
    ODCALL ProcessFootstepAnimation
    rjmp .ODreturn
.ODstationary:
    ODSTORE r1,JO_GameObjectFootstepAnimIndex
.ODreturn:
    pop r29
    pop r28
    pop r16
    ret
.size RunAllBirdsProcessing,.-RunAllBirdsProcessing
