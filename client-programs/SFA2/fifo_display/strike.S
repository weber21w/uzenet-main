/* GPL-3.0-or-later. Contact resolution in original recovered units.
 * Saved registers: normal2:3,face4,damage5,level6,special7,launch/input-down8,
 * air-block9,blocked10,fall11,crouch12,sound13,chip/recovery/pushed14:15,
 * target16,attacker17,Y=victim. No global or persistent scratch is added.
 * AirInit may use disposable lookup176..184 after the recovery read ends. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "voice_event_ids.h"
.macro SLOT_Z base,slot
    ldi r30,lo8(\base)
    ldi r31,hi8(\base)
    add r30,\slot
    adc r31,r1
.endm
.section .text.Strike,"ax",@progbits
.global Strike
.type Strike,@function
Strike:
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
    movw r2,r12
    mov r4,r22
    mov r5,r20
    mov r6,r16
    mov r7,r10
    mov r15,r14
    mov r14,r18
    mov r16,r24
    ldi r17,1
    eor r17,r24
    call GameActor
    movw r28,r26
    clr r9
    clr r10
    clr r12
    ldd r18,Y+2
    subi r18,10
    cpi r18,4
    brsh 1f
    inc r12
1:  call CustomTimerPointer
    ld r18,Z
    tst r18
    breq .Lstrike_mode_can_guard
    jmp .Lstrike_guard_ready
.Lstrike_mode_can_guard:
    tst r4
    breq .Lstrike_right_guard
    sbrs r15,6
    jmp .Lstrike_guard_ready
    sbrc r15,7
    jmp .Lstrike_guard_ready
    rjmp .Lstrike_air_guard
.Lstrike_right_guard:
    sbrs r15,7
    jmp .Lstrike_guard_ready
    sbrc r15,6
    jmp .Lstrike_guard_ready
.Lstrike_air_guard:
    ldd r18,Y+2
    cpi r18,4
    brne .Lstrike_ground_guard
    ldd r18,Y+6
    tst r18
    breq .Lstrike_ground_guard
    ldd r18,Y+7
    tst r18
    breq 1f
    cpi r18,255
    brne .Lstrike_ground_guard
1:  sbrc r8,7
    rjmp .Lstrike_ground_guard
    mov r18,r6
    cpi r18,3
    breq .Lstrike_air_guard_yes
    call StrikeOtherPointer
    ldd r18,Z+6
    tst r18
    breq .Lstrike_ground_guard
.Lstrike_air_guard_yes:
    inc r9
.Lstrike_ground_guard:
    ldd r18,Y+6
    tst r18
    brne .Lstrike_guard_union
    ldd r18,Y+2
    cpi r18,2
    brlo .Lstrike_guard_level
    cpi r18,10
    breq .Lstrike_guard_level
    cpi r18,6
    breq .Lstrike_guard_level
    cpi r18,13
    brne .Lstrike_guard_union
.Lstrike_guard_level:
    mov r18,r6
    cpi r18,1
    brne 1f
    sbrs r15,5
    rjmp .Lstrike_guard_union
1:  cpi r18,2
    brne 1f
    sbrc r15,5
    rjmp .Lstrike_guard_union
1:  inc r10
.Lstrike_guard_union:
    or r10,r9
.Lstrike_guard_ready:
    movw r30,r2
    ldd r18,Z+4
    cpi r18,3
    brlo 1f
    ldi r18,2
1:  mov r13,r18
    tst r10
    breq .Lstrike_hit_sound
    subi r18,-SFX_BLOCK_LIGHT
    rjmp .Lstrike_sound
.Lstrike_hit_sound:
    cpi r18,2
    brne 1f
    lds r19,game+20
    andi r19,1
    add r18,r19
1:  subi r18,-SFX_HIT_LIGHT
.Lstrike_sound:
    ori r18,SFX_SPARK
    call CombatZ16_game_sfx
    st Z,r18
    clr r11
    tst r10
    breq .Lhit_far_141
    jmp .Lstrike_recoil
.Lhit_far_141:
    mov r18,r6
    cpi r18,4
    breq .Lstrike_fall_yes
    movw r30,r2
    ldd r18,Z+5
    cpi r18,4
    breq .Lstrike_fall_yes
    sbrs r7,0
    rjmp .Lstrike_fall_height
    cpi r18,7
    breq .Lstrike_fall_yes
    cpi r18,11
    breq .Lstrike_fall_yes
    cpi r18,12
    breq .Lstrike_fall_yes
    cpi r18,19
    breq .Lstrike_fall_yes
.Lstrike_fall_height:
    ldd r18,Y+6
    tst r18
    brne .Lstrike_fall_yes
    ldd r18,Y+2
    cpi r18,4
    brne .Lstrike_dizzy
.Lstrike_fall_yes:
    inc r11
.Lstrike_dizzy:
    ldd r18,Y+2
    ldi r24,0
    cpi r18,22
    breq 1f
    call CombatZ16_game_137
    ld r24,Z
1:  clr r25
    movw r30,r2
    ldd r18,Z+7
    add r24,r18
    adc r25,r1
    mov r18,r24
    tst r25
    breq 1f
    ldi r18,255
1:    call CombatZ16_game_137
    st Z,r18
    call CombatZ16_game_139
    ldi r18,210
    st Z,r18
    SLOT_Z game+141,r16
    ld r18,Z
    cp r24,r18
    cpc r25,r1
    brlo .Lstrike_recoil
    ldi r18,1
    tst r16
    breq 1f
    lsl r18
1:  lds r19,game+143
    or r19,r18
    sts game+143,r19
    call CombatZ16_game_137
    st Z,r1
    call CombatZ16_game_139
    st Z,r1
    ldi r18,1
    mov r11,r18
.Lstrike_recoil:
    tst r10
    brne .Lstrike_initial_reaction
    call StrikeOtherPointer
    ldd r18,Z+2
    cpi r18,19
    brne .Lstrike_initial_reaction
    ldi r18,5
    mul r17,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame+3))
    sbci r31,hi8(-(super_frame+3))
    ld r18,Z
    sbrs r18,3
    rjmp .Lstrike_recoil_flip
    call StrikeOtherPointer
    ld r18,Z
    ldd r19,Z+1
    ld r24,Y
    ldd r25,Y+1
    clr r4
    cp r18,r24
    cpc r19,r25
    brlt .Lstrike_initial_reaction
    inc r4
    rjmp .Lstrike_initial_reaction
.Lstrike_recoil_flip:
    sbrs r18,2
    rjmp .Lstrike_initial_reaction
    ldi r18,1
    eor r4,r18
.Lstrike_initial_reaction:
    tst r11
    brne .Lhit_far_241
    jmp .Lstrike_damage
.Lhit_far_241:
    ldd r18,Y+2
    cpi r18,14
    brne .Lstrike_fall_air_height
    call StrikeReactionPointer
    ld r20,Z
    ldd r21,Z+1
    ldd r22,Z+2
    ldd r23,Z+3
    rjmp .Lstrike_fall_arguments
.Lstrike_fall_air_height:
    cpi r18,18
    brne .Lstrike_fall_collision_height
    call StrikeAirPointer
    ld r20,Z
    ldd r21,Z+1
    clr r22
    sbrc r21,7
    com r22
    mov r23,r22
    rjmp .Lstrike_fall_arguments
.Lstrike_fall_collision_height:
    call CombatShared28
    sbrc r25,7
    com r23
.Lstrike_fall_arguments:
    push r12
    movw r30,r2
    ldd r12,Z+5
    ldi r18,1
    tst r16
    breq 1f
    lsl r18
1:  lds r19,game+143
    and r19,r18
    clr r14
    tst r19
    brne .Lstrike_forced
    mov r18,r12
    cpi r18,11
    breq .Lstrike_reaction_launch
    ldd r19,Y+6
    tst r19
    breq .Lstrike_forced
    cpi r18,4
    breq .Lstrike_forced
    sbrs r7,0
    rjmp .Lstrike_reaction_launch
    sbrs r8,6
    rjmp .Lstrike_reaction_launch
.Lstrike_forced:
    inc r14
.Lstrike_reaction_launch:
    clr r18
    sbrs r7,0
    rjmp 1f
    mov r18,r8
    andi r18,63
    rjmp 2f
1:  ldi r19,4
    cp r12,r19
    brne 2f
    ldi r18,7
2:  call StrikeReactionPointer
    movw r24,r30
    push r16
    mov r16,r4
    call ReactionInit
    pop r16
    pop r12
.Lstrike_damage:
    tst r10
    breq 1f
    mov r5,r14
1:  movw r30,r2
    ldd r22,Z+8
    tst r10
    breq 1f
    lsr r22
1:  mov r24,r17
    call GainSuper
    ldi r22,3
    tst r10
    breq 1f
    clr r22
1:  mov r24,r16
    call GainSuper
    ldd r18,Y+5
    clr r24
    cp r5,r18
    brsh 1f
    mov r24,r18
    sub r24,r5
1:  std Y+5,r24
    tst r24
    brne .Lstrike_survived
    mov r18,r6
    cpi r18,3
    brne .Lstrike_melee_super_ko
    ldi r18,1
    tst r17
    breq 1f
    lsl r18
1:  lds r19,shot_super
    and r19,r18
    breq .Lstrike_defeat_voice
    rjmp .Lstrike_super_ko
.Lstrike_melee_super_ko:
    call StrikeOtherPointer
    ldd r18,Z+2
    cpi r18,19
    brne .Lstrike_defeat_voice
    mov r24,r17
    call Charged
    tst r24
    breq .Lstrike_defeat_voice
.Lstrike_super_ko:
    mov r24,r17
    call SuperKO
.Lstrike_defeat_voice:
    mov r24,r16
    ldi r22,VOICE_DEFEAT
    call Voice
    tst r11
    brne .Lstrike_force_death
    call CombatShared28
    sbrc r25,7
    com r23
    call StrikeReactionPointer
    movw r24,r30
    push r12
    push r16
    ldi r18,7
    mov r12,r18
    ldi r18,1
    mov r14,r18
    mov r16,r4
    clr r18
    call ReactionInit
    pop r16
    pop r12
.Lstrike_force_death:
    call StrikeReactionPointer
    ldi r18,1
    std Z+12,r18
    mov r11,r18
    rjmp .Lstrike_push
.Lstrike_survived:
    tst r10
    brne .Lstrike_push
    tst r5
    breq .Lstrike_push
    SLOT_Z hurt_voice_next,r16
    ld r22,Z
    subi r22,-VOICE_HIT1
    mov r24,r16
    call Voice
    SLOT_Z hurt_voice_next,r16
    ld r24,Z
    inc r24
    cpi r24,3
    brne 1f
    clr r24
1:  st Z,r24
.Lstrike_push:
    mov r8,r15
    ld r24,Y
    ldd r25,Y+1
    sbrc r7,0
    rjmp .Lstrike_pushed
    tst r9
    brne .Lstrike_pushed
    tst r4
    breq 1f
    sbiw r24,4
    rjmp .Lstrike_pushed
1:  adiw r24,4
.Lstrike_pushed:
    movw r14,r24
    call Clamp
    st Y,r24
    std Y+1,r25
    tst r11
    brne 1f
    tst r9
    brne 1f
    std Y+6,r1
1:  mov r18,r6
    cpi r18,3
    breq .Lstrike_pause
    sub r14,r24
    sbc r15,r25
    call StrikeOtherPointer
    ld r24,Z
    ldd r25,Z+1
    sub r24,r14
    sbc r25,r15
    call Clamp
    call StrikeOtherPointer
    st Z,r24
    std Z+1,r25
.Lstrike_pause:
    movw r30,r2
    ldd r18,Z+3
    sbrs r7,7
    rjmp .Lstrike_common_pause
    call CustomContactPause
    movw r30,r2
    rjmp .Lstrike_recovery
.Lstrike_common_pause:
    lds r19,game+51
    cp r19,r18
    brsh 1f
    sts game+51,r18
1:
.Lstrike_recovery:
    ldd r24,Z+4
    clr r25
    sbrs r7,0
    rjmp 1f
    subi r24,lo8(-(L_FT_special_recovery))
    sbci r25,hi8(-(L_FT_special_recovery))
    rjmp 2f
1:  subi r24,lo8(-(L_FT_impact_recovery))
    sbci r25,hi8(-(L_FT_impact_recovery))
2:  call ImpactByte
    sub r24,r10
    mov r14,r24
    clr r18
    tst r9
    breq .Lstrike_air_guard_value
    ldd r24,Y+5
    tst r24
    breq .Lstrike_air_guard_value
    ldi r18,23
.Lstrike_air_guard_value:
    call CombatZ16_game_131
    st Z,r18
    tst r18
    breq .Lstrike_enter_state
    mov r24,r16
    call Recoiling
    tst r24
    breq .Lstrike_air_seed
    call StrikeReactionPointer
    ld r20,Z
    ldd r21,Z+1
    ldd r22,Z+2
    ldd r23,Z+3
    rjmp .Lstrike_air_reaction
.Lstrike_air_seed:
    mov r24,r16
    call ProfileId
    subi r24,6
    mov r20,r24
    ldd r22,Y+3
    ldd r18,Y+4
    ldi r24,lo8(walk_cache+176)
    ldi r25,hi8(walk_cache+176)
    push r16
    clr r16
    call AirInit
    pop r16
    lds r20,walk_cache+176
    lds r21,walk_cache+177
    clr r22
    sbrc r21,7
    com r22
    mov r23,r22
.Lstrike_air_reaction:
    call StrikeReactionPointer
    st Z+,r20
    st Z+,r21
    st Z+,r22
    st Z+,r23
    ldi r24,lo8(222)
    clr r25
    st Z+,r24
    st Z+,r25
    ldi r24,lo8(875)
    ldi r25,hi8(875)
    tst r4
    breq 1f
    ldi r24,lo8(-875)
    ldi r25,hi8(-875)
1:  st Z+,r24
    st Z+,r25
    st Z+,r1
    ldi r24,16
    st Z+,r24
    ldi r24,4
    st Z+,r24
    st Z+,r1
    st Z+,r1
    ldi r24,19
    st Z,r24
    std Y+7,r1
.Lstrike_enter_state:
    tst r9
    breq .Lstrike_state_choice
    ldd r18,Y+5
    tst r18
    brne .Lstrike_hit_script
.Lstrike_state_choice:
    ldi r22,7
    ldd r18,Y+5
    tst r18
    breq .Lstrike_state_apply
    ldi r22,14
    tst r11
    brne .Lstrike_state_apply
    ldi r22,5
    tst r10
    breq .Lstrike_state_apply
    ldi r22,6
    sbrc r8,5
    ldi r22,13
.Lstrike_state_apply:
    movw r24,r28
    call State
    mov r18,r14
    tst r11
    breq 1f
    ldi r18,1
1:  std Y+3,r18
.Lstrike_hit_script:
    ldd r18,Y+2
    cpi r18,5
    brne .Lstrike_trackers
    ldi r24,10
    tst r12
    breq 1f
    subi r24,-6
    rjmp 2f
1:  movw r30,r2
    ldd r18,Z+5
    tst r18
    breq .Lstrike_hurt_region
    cpi r18,8
    brne .Lstrike_hurt_middle
.Lstrike_hurt_region:
    sbrs r7,6
    rjmp 2f
.Lstrike_hurt_middle:
    subi r24,-3
2:  add r24,r13
    call StrikeReactionPointer
    std Z+13,r24
    call CombatZ16_game_133
    ldi r24,1
    st Z,r24
.Lstrike_trackers:
    call CustomVictimLatch
    tst r10
    brne .Lstrike_block_contacts
    SLOT_Z game+56,r16
    ld r24,Z
    cpi r24,31
    brsh 1f
    inc r24
    st Z,r24
1:  mov r18,r6
    cpi r18,3
    breq .Lstrike_juggle
    SLOT_Z game+71,r16
    ld r24,Z
    cpi r24,255
    breq .Lstrike_juggle
    inc r24
    st Z,r24
    rjmp .Lstrike_juggle
.Lstrike_block_contacts:
    SLOT_Z game+71,r16
    st Z,r1
.Lstrike_juggle:
    tst r11
    breq .Lstrike_knockdown
    SLOT_Z game+101,r16
    ld r24,Z
    cpi r24,255
    breq 1f
    inc r24
    st Z,r24
1:    call CombatZ16_game_49
    ldi r24,2
    tst r4
    breq 1f
    ldi r24,254
1:  st Z,r24
.Lstrike_knockdown:
    SLOT_Z game+73,r16
    st Z,r1
    clr r24
    sbrs r7,0
    rjmp .Lstrike_special_push
    tst r11
    brne .Lstrike_special_push
    tst r9
    brne .Lstrike_special_push
    movw r30,r2
    ldd r24,Z+4
    inc r24
    tst r4
    breq 1f
    ori r24,128
1:  mov r18,r6
    cpi r18,3
    brne .Lstrike_special_push
    ori r24,64
.Lstrike_special_push:
    SLOT_Z game+75,r16
    st Z,r24
    SLOT_Z game+77,r16
    ldi r24,16
    st Z,r24
    SLOT_Z game+79,r16
    st Z,r10
    clr r24
    sbrs r7,0
    rjmp .Lstrike_special_hurt
    tst r10
    brne .Lstrike_special_hurt
    movw r30,r2
    ldd r18,Z+5
    cpi r18,9
    brne .Lstrike_special_hurt
    ldd r18,Z+4
    ldi r24,1
    cpi r18,3
    brne .Lstrike_special_hurt
    inc r24
.Lstrike_special_hurt:
    SLOT_Z game+81,r16
    st Z,r24
    jmp CombatRestore2
/* Pointer leaves preserve18 and20..25; ReactionInit consumes launch18 and
 * its32-bit height20:23 immediately after forming the destination pointer. */
.type StrikeOtherPointer,@function
StrikeOtherPointer:
    call CombatShared14
    ret
.type StrikeReactionPointer,@function
StrikeReactionPointer:
    ldi r26,14
    mul r16,r26
    call CombatShared2
    ret
.type StrikeAirPointer,@function
StrikeAirPointer:
    ldi r26,9
    mul r16,r26
    call CombatShared12
    ret
