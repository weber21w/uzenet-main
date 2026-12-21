/* Original extra mechanics, normal AVR ABI. Foreground-owned state only.
 * Taunts use captured sequence frames and shapes, without an interrupt mask.
 * Their one-per-round bit is canonical rollback state. */
#include <avr/io.h>
#include "combat_scratch.h"
#include "voice_event_ids.h"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro CUSTOM_SLOT base
.ifc \base,custom_timer
    call CustomTimerPointer
.else
.ifc \base,custom_fraction
    call CustomFractionPointer
.else
    ldi r30,lo8(\base)
    ldi r31,hi8(\base)
    add r30,r16
    adc r31,r1
.endif
.endif
.endm
FUNC TauntRead
    mov r19,r18
    ldi r18,COMBAT_SELECTED_BYTES
    mul r24,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(walk_cache+COMBAT_SELECTED_OFFSET))
    sbci r31,hi8(-(walk_cache+COMBAT_SELECTED_OFFSET))
    ldd r26,Z+10
    ldd r27,Z+11
    subi r26,lo8(-(98*6))
    sbci r27,hi8(-(98*6))
    add r22,r26
    adc r23,r27
    mov r18,r19
    jmp SequenceRead
FUNC TauntProfileAt
    clr r22
    clr r23
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,4
    call TauntRead
    ldi r30,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r31,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    call CombatShared18
    ret
FUNC TauntCombatRead
    push r24
    push r20
    push r21
    push r18
    ldi r18,31
    mul r22,r18
    push r0
    push r1
    clr r1
    ldi r22,4
    clr r23
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,2
    call TauntRead
    pop r23
    pop r22
    lds r26,walk_cache+COMBAT_SEQUENCE_OFFSET
    lds r27,walk_cache+COMBAT_SEQUENCE_OFFSET+1
    add r22,r26
    adc r23,r27
    pop r18
    pop r21
    pop r20
    pop r24
    jmp SequenceRead
FUNC TryTaunt
    push r16
    push r28
    push r29
    mov r16,r24
    lds r18,game+26
    lds r19,game+27
    or r18,r19
    brne .Ltaunt_reject
    call GameActor
    movw r28,r26
    ldd r18,Y+5
    tst r18
    breq .Ltaunt_reject
    ldd r18,Y+6
    tst r18
    brne .Ltaunt_reject
    movw r24,r28
    call Ready
    tst r24
    breq .Ltaunt_reject
    ldi r19,1
    sbrc r16,0
    lsl r19
    lds r18,taunt_used
    and r18,r19
    breq .Ltaunt_begin
    mov r24,r16
    call FighterIdentity
    cpi r24,7
    brne .Ltaunt_reject
.Ltaunt_begin:
    ldi r19,1
    sbrc r16,0
    lsl r19
    lds r18,taunt_used
    or r18,r19
    sts taunt_used,r18
    call CombatZ16_sequence_move
    ldi r18,98
    st Z,r18
    ldi r18,3
    mul r16,r18
    ldi r30,lo8(sequence_action)
    ldi r31,hi8(sequence_action)
    add r30,r0
    adc r31,r1
    clr r1
    ldi r18,16
    st Z+,r18
    ldi r18,255
    st Z+,r18
    ldi r18,1
    st Z,r18
    movw r24,r28
    ldi r22,19
    call State
    ldi r24,1
    rjmp .Ltaunt_return
.Ltaunt_reject:
    clr r24
.Ltaunt_return:
    jmp CombatRestore4

/* Parallel Custom Combo playback. Selection is foreground-only derived
 * lookup context. Carry returns the chosen bank; the ordinary directory
 * remains selected when this mode/move does not apply. */
FUNC CustomRead
    call CombatShared25
    add r22,r26
    adc r23,r27
    jmp SequenceRead
FUNC CustomProfileSelect
    mov r20,r22
    lds r18,custom_flags
    sbrc r24,0
    lsr r18
    cpi r22,99
    breq .Lcustom_profile_yes
    cpi r22,96
    brlo .Lcustom_profile_lower
    clc
    ret
.Lcustom_profile_lower:
    cpi r22,3
    brsh .Lcustom_profile_jump
    clc
    ret
.Lcustom_profile_jump:
    cpi r22,6
    brsh .Lcustom_profile_attack
    sbrs r18,4
    rjmp .Lcustom_profile_no
    cpi r22,5
    brne .Lcustom_profile_yes
    call CustomJumpDirection
    sbrs r19,7
    rjmp .Lcustom_profile_yes
    ldi r22,3
    rjmp .Lcustom_profile_yes
.Lcustom_profile_attack:
    sbrs r18,4
    rjmp .Lcustom_profile_reaction
    sbrc r18,0
    rjmp .Lcustom_profile_reaction
    cpi r22,18
    brlo .Lcustom_profile_reaction
    cpi r22,30
    brsh .Lcustom_profile_reaction
    cpi r22,27
    brsh .Lcustom_profile_air_last
    subi r22,-24
    rjmp .Lcustom_profile_yes
.Lcustom_profile_air_last:
    subi r22,27
    rjmp .Lcustom_profile_yes
.Lcustom_profile_reaction:
    cpi r22,51
    brlo .Lcustom_profile_owner
    cpi r22,72
    brsh .Lcustom_profile_owner
    sbrc r18,2
    rjmp .Lcustom_profile_yes
    rjmp .Lcustom_profile_no
.Lcustom_profile_owner:
    cpi r22,42
    brlo .Lcustom_profile_latch
    cpi r22,72
    brlo .Lcustom_profile_no
.Lcustom_profile_latch:
    sbrs r18,0
    rjmp .Lcustom_profile_no
.Lcustom_profile_yes:
    call CombatShared25
    mov r18,r26
    or r18,r27
    breq .Lcustom_profile_no
    cpi r22,99
    brne .Lcustom_profile_multiply
    lds r18,custom_flags
    sbrc r24,0
    lsr r18
    sbrs r18,4
    rjmp .Lcustom_profile_multiply
    call CustomJumpDirection
    ldi r22,lo8(802)
    ldi r23,hi8(802)
    tst r19
    breq .Lcustom_profile_address
    subi r22,lo8(-4)
    sbci r23,hi8(-4)
    sbrs r19,7
    rjmp .Lcustom_profile_address
    subi r22,lo8(-4)
    sbci r23,hi8(-4)
    rjmp .Lcustom_profile_address
.Lcustom_profile_multiply:
    clr r23
    call CombatShared17
.Lcustom_profile_address:
    add r22,r26
    adc r23,r27
    mov r18,r24
    inc r18
    sts walk_cache+COMBAT_FRAME_CONTEXT,r18
    sec
    ret
.Lcustom_profile_no:
    mov r22,r20
    clc
    ret
FUNC CustomCombatRead
    mov r19,r18
    ldi r18,31
    mul r22,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-818)
    sbci r23,hi8(-818)
    mov r18,r19
    jmp CustomRead
.type CustomJumpDirection,@function
CustomJumpDirection:
    ldi r30,lo8(game+49)
    ldi r31,hi8(game+49)
    add r30,r24
    adc r31,r1
    ld r19,Z
    ret

/* r24=GameSuperPause owner (0=both,1=first,2=second), retained on return.
 * Eligible actors drain their mode during contact pause as well as movement.
 * Round/end presentation and prefight do not run the mode clock. */
FUNC CustomClock
    lds r18,game+26
    lds r19,game+27
    or r18,r19
    brne .Lcustom_clock_return
    ldi r26,lo8(custom_timer)
    ldi r27,hi8(custom_timer)
    ldi r30,lo8(game+135)
    ldi r31,hi8(game+135)
    ldi r20,1
.Lcustom_clock_actor:
    tst r24
    breq .Lcustom_clock_tick
    cp r24,r20
    brne .Lcustom_clock_next
.Lcustom_clock_tick:
    ld r18,X
    tst r18
    breq .Lcustom_clock_next
    dec r18
    st X,r18
    breq .Lcustom_clock_next
    ld r19,Z
    tst r19
    breq .Lcustom_clock_next
    dec r19
    st Z,r19
.Lcustom_clock_next:
    adiw r26,1
    adiw r30,1
    inc r20
    cpi r20,3
    brlo .Lcustom_clock_actor
.Lcustom_clock_return:
    ret

/* Private foreground ABI: slot24 is retained; C=1 selects a mode-owned jump,
 * and r18 returns its landing phase. No other saved register is touched. */
FUNC CustomAirSelected
    lds r18,custom_flags
    sbrc r24,0
    lsr r18
    sbrs r18,4
    rjmp .Lcustom_air_no
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r24
    adc r31,r1
    ld r18,Z
    subi r18,4
    cpi r18,2
    brsh .Lcustom_air_no
    ldi r18,9
    mul r24,r18
    call CombatShared12
    ldd r18,Z+8
    sec
    ret
.Lcustom_air_no:
    clc
    ret

/* Called only by SuperAdvance with its saved slot16, identity17 and actorY.
 * Flight preserves the last animation/shape until an air attack replaces it.
 * Raw velocity/acceleration survive the activation freeze. The floor starts
 * the original one- or three-update landing tail instead of granting an
 * immediate idle update. */
FUNC CustomAirFrame
    call CustomAirSelected
    brcs .Lcustom_air_owned
    ret
.Lcustom_air_owned:
    tst r18
    brne .Lcustom_air_tail
    mov r24,r16
    call AirIntegrate
    mov r24,r16
    call CustomAirSelected
    ld r18,Z
    ldd r19,Z+1
    sbrc r19,7
    rjmp .Lcustom_air_floor
    or r18,r19
    breq .Lcustom_air_floor
    call FighterLiftFromAir
    call CustomAirRecoveryTick
    ldi r18,5
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame))
    sbci r31,hi8(-(super_frame))
    ld r18,Z
    ldd r19,Y+6
    clr r20
    ldd r21,Z+3
    ldd r22,Z+4
    tst r24
    breq .Lcustom_air_recovery_kept
    mov r18,r10
    mov r22,r14
.Lcustom_air_recovery_kept:
    mov r24,r16
    inc r24
    sts walk_cache+COMBAT_FRAME_CONTEXT,r24
    sec
    ret

.Lcustom_air_floor:
    st Z,r1
    std Z+1,r1
    ldi r18,1
    std Z+8,r18
    call CombatZ16_sequence_move
    ld r22,Z
    mov r24,r16
    call SequenceProfileAt
    cpi r17,4
    breq .Lcustom_air_floor_age
    cpi r17,6
    breq .Lcustom_air_floor_age
    sbiw r24,2
.Lcustom_air_floor_age:
    std Y+3,r24
    ldi r30,lo8(sequence_age_high)
    ldi r31,hi8(sequence_age_high)
    add r30,r16
    adc r31,r1
    st Z,r1
    ldi r30,lo8(game_sfx)
    ldi r31,hi8(game_sfx)
    add r30,r16
    adc r31,r1
    ldi r18,11
    st Z,r18
.Lcustom_air_tail:
    call CombatZ16_sequence_move
    ld r22,Z
    ldd r20,Y+3
    clr r21
    mov r24,r16
    call SequenceFrameAt
    clr r19
    clr r20
    sec
    ret

/* FighterInputPhase private ABI: slot16/Y actor, Ready13. Only its saved
 * temporaries11/15/17 and ordinary call-clobbered registers are used. */
FUNC TryCustomContext
    lds r18,game+26
    lds r19,game+27
    or r18,r19
    brne .Lcustom_try_no
    ldd r18,Y+5
    tst r18
    breq .Lcustom_try_no
    CUSTOM_SLOT custom_timer
    ld r18,Z
    tst r18
    brne .Lcustom_try_no
    call CombatZ16_game_135
    ld r18,Z
    cpi r18,48
    brlo .Lcustom_try_no
    ldi r30,lo8(walk_cache+164)
    ldi r31,hi8(walk_cache+164)
    sbrc r16,0
    adiw r30,2
    ld r24,Z
    ldd r25,Z+1
    call AttackBits
    mov r18,r24
    andi r18,7
    breq .Lcustom_try_no
    lsr r24
    lsr r24
    lsr r24
    breq .Lcustom_try_no
    mov r19,r18
    dec r19
    and r19,r18
    brne .Lcustom_try_eligible
    mov r19,r24
    dec r19
    and r19,r24
    breq .Lcustom_try_no
.Lcustom_try_eligible:
    clr r17
    tst r13
    brne .Lcustom_try_begin
    ldd r18,Y+2
    cpi r18,4
    breq .Lcustom_try_seed
    cpi r18,19
    brne .Lcustom_try_no
    call CombatZ16_sequence_move
    ld r18,Z
    subi r18,4
    cpi r18,2
    brsh .Lcustom_try_no
    rjmp .Lcustom_try_seed
.Lcustom_try_no:
    clr r24
    ret
.Lcustom_try_seed:
    call JumpSeedContext
    lds r18,walk_cache+96
    ldd r19,Y+3
    cp r19,r18
    brlo .Lcustom_try_begin
    lds r18,walk_cache+99
    sbrc r18,7
    rjmp .Lcustom_try_begin
    ldd r11,Y+4
    call AirSeedStore
    /* Save the physical jump age through the activation freeze. */
    ldd r18,Y+3
    std Z+8,r18
    mov r18,r24
    or r18,r25
    breq .Lcustom_try_direction
    ldi r18,1
    sbrc r25,7
    ldi r18,255
    tst r11
    breq .Lcustom_try_direction
    neg r18
.Lcustom_try_direction:
    call CombatZ16_game_49
    st Z,r18
    call AirSeedAxesStore
    ldi r17,16
    sbrc r16,0
    lsl r17
.Lcustom_try_begin:
    ldi r18,17
    sbrc r16,0
    lsl r18
    com r18
    lds r19,custom_flags
    and r19,r18
    or r19,r17
    sts custom_flags,r19
    call CombatZ16_sequence_air_bias
    ldd r18,Y+6
    st Z,r18
    call CombatZ16_sequence_move
    ldi r18,99
    st Z,r18
    call CombatShared9
    st Z+,r1
    ldi r18,255
    st Z+,r18
    ldi r18,1
    st Z,r18
    call CombatZ16_game_sfx
    ldi r18,SFX_SUPER_CHARGE
    st Z,r18
    movw r24,r28
    ldi r22,19
    call State
    ldi r24,1
    ret

/* SuperAdvance private ABI. Called after the final source activation frame
 * is committed; the mode clock begins here rather than one update later. */
FUNC CustomInitialize
    call CombatZ16_game_135
    ld r18,Z
    mov r20,r18
    subi r18,-30
    CUSTOM_SLOT custom_timer
    st Z,r18
    swap r20
    andi r20,15
    lds r18,custom_flags
    andi r18,48
    lds r19,game+6
    or r18,r19
    lds r19,game+16
    or r18,r19
    brne .Lcustom_init_nine
    lds r18,game+2
    cpi r18,4
    breq .Lcustom_init_nine
    lds r18,game+12
    cpi r18,4
    breq .Lcustom_init_nine
    cpi r20,9
    brlo .Lcustom_init_invulnerable
.Lcustom_init_nine:
    ldi r20,9
.Lcustom_init_invulnerable:
    call CustomInvulnerablePointer
    st Z,r20
    call CombatZ16_sequence_air_bias
    st Z,r1
    CUSTOM_SLOT custom_fraction
    st Z+,r1
    ldi r18,16
    st Z,r18
    call CustomFlags16
    sbrs r18,4
    rjmp .Lcustom_init_ground
    ldi r18,9
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+83))
    sbci r31,hi8(-(game+83))
    ldd r18,Z+8
    std Y+3,r18
    std Z+8,r1
    mov r24,r16
    call CustomJumpDirection
    ldi r18,4
    tst r19
    breq .Lcustom_init_jump
    inc r18
.Lcustom_init_jump:
    call CombatZ16_sequence_move
    st Z,r18
    ret
.Lcustom_init_ground:
    movw r24,r28
    clr r22
    jmp State

/* Private slot16 ABI. The frame index is published by SequenceFrameAt;
 * metadata contains the original drift selector, input gates and raw 8.8
 * root motion. These four scratch bytes are consumed before any next read. */
FUNC CustomMetadata
    mov r24,r16
    ldi r22,lo8(402)
    ldi r23,hi8(402)
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,4
    call CustomRead
    lds r22,walk_cache+172
    lds r23,walk_cache+173
    lds r18,walk_cache+176
    lds r19,walk_cache+177
    sub r22,r18
    sbc r23,r19
    call CombatShared17
    lds r18,walk_cache+178
    lds r19,walk_cache+179
    add r22,r18
    adc r23,r19
    mov r24,r16
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,4
    jmp SequenceRead

/* SuperAdvance private ABI: preserve the live pose/flags/combat and replace
 * dx12 with cumulative source motion. Expiry stops drift, while the entered
 * move retains its original intrinsic motion until a new move replaces it. */
FUNC CustomMotion
    mov r24,r16
    call CustomAirSelected
    brcc .Lcustom_motion_context
    ret
.Lcustom_motion_context:
    lds r18,walk_cache+COMBAT_FRAME_CONTEXT
    dec r18
    cp r18,r16
    breq .Lcustom_motion_owner
    ret
.Lcustom_motion_owner:
    call CustomFlags16
    sbrs r18,0
    ret
    call CustomMetadata
    lds r22,walk_cache+176
    sbrc r22,3
    rjmp .Lcustom_motion_intrinsic
    CUSTOM_SLOT custom_timer
    ld r18,Z
    tst r18
    breq .Lcustom_motion_intrinsic
    subi r22,lo8(-406)
    ldi r23,hi8(406)
    call CustomFlags16
    sbrs r18,6
    rjmp .Lcustom_motion_read
    subi r22,lo8(-6)
    sbci r23,hi8(-6)
.Lcustom_motion_read:
    mov r24,r16
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,1
    call CustomRead
    lds r18,walk_cache+176
    clr r19
    ldi r20,16
    mul r18,r20
    movw r18,r0
    clr r1
    rjmp .Lcustom_motion_add
.Lcustom_motion_intrinsic:
    clr r18
    clr r19
.Lcustom_motion_add:
    lds r22,walk_cache+178
    lds r23,walk_cache+179
    add r22,r18
    adc r23,r19
    CUSTOM_SLOT custom_fraction
    movw r24,r30
    call AirDisplace
    mov r12,r24
    ret

/* SequenceControl private ABI, retaining the ordinary motion recognizers.
 * Legacy Ryu/Ken commands are translated only for their mode-owned sequence
 * path. Charge and direction sampling still happen before manual movement. */
FUNC CustomCommand
    call FighterIdentity
    cpi r24,2
    brlo .Lcustom_command_legacy
    mov r24,r16
    jmp SequenceCommand
.Lcustom_command_legacy:
    mov r24,r16
    call Command
    mov r18,r24
    andi r18,31
    ldd r19,Y+6
    tst r19
    breq .Lcustom_command_ground
    cpi r18,17
    brne .Lcustom_command_none
.Lcustom_command_ground:
    swap r24
    lsr r24
    andi r24,7
    ldi r19,30
    cpi r18,8
    breq .Lcustom_command_result
    ldi r19,36
    cpi r18,9
    breq .Lcustom_command_result
    ldi r19,87
    cpi r18,23
    breq .Lcustom_command_result
    ldi r19,39
    cpi r18,17
    brne .Lcustom_command_none
    ldd r18,Y+6
    tst r18
    breq .Lcustom_command_result
    ldi r19,72
.Lcustom_command_result:
    add r24,r19
    ret
.Lcustom_command_none:
    ldi r24,255
    ret

/* The source calls drift only from the idle manual-input handler. Entry to
 * a normal receives this update; a recognized special or taunt does not. */
FUNC CustomIdle
    CUSTOM_SLOT custom_timer
    ld r18,Z
    tst r18
    breq .Lcustom_idle_return
    ldi r18,47
    and r4,r18
    ldd r18,Y+2
    cpi r18,2
    brsh .Lcustom_idle_return
    CUSTOM_SLOT custom_fraction
    movw r24,r30
    ldi r22,lo8(1024)
    ldi r23,hi8(1024)
    call AirDisplace
    clr r25
    ldd r18,Y+4
    tst r18
    breq .Lcustom_idle_move
    neg r24
    sbc r25,r25
.Lcustom_idle_move:
    ld r18,Y
    call CombatShared7
.Lcustom_idle_return:
    ret

/* New move24, private slot16/input4/Y actor; preserve action fields21..23.
 * The move's mode flag is sampled at entry and survives timer expiry. The
 * original posture survives special cancels and selects the drift row. */
FUNC CustomLatchMove
    mov r20,r24
    CUSTOM_SLOT custom_timer
    ld r24,Z
    lds r18,custom_flags
    ldi r19,1
    sbrc r16,0
    lsl r19
    com r19
    and r18,r19
    com r19
    tst r24
    breq .Lcustom_latch_store
    or r18,r19
    subi r20,6
    cpi r20,12
    brlo .Lcustom_latch_posture
    ldd r24,Y+2
    cpi r24,19
    breq .Lcustom_latch_store
    clr r20
    sbrc r4,5
    ldi r20,6
.Lcustom_latch_posture:
    ldi r25,64
    sbrc r16,0
    lsl r25
    com r25
    and r18,r25
    com r25
    cpi r20,6
    brlo .Lcustom_latch_store
    or r18,r25
.Lcustom_latch_store:
    sts custom_flags,r18
    ret

/* Source-tested normal/special cancel gates for the current mode move.
 * Ground normal contact clears the source's initial input lock. Whiffed
 * ground normals keep it; other scripts retain their captured per-frame gate. */
FUNC CustomGate
    mov r24,r16
    call CustomAirSelected
    brcc .Lcustom_gate_ground
    tst r18
    brne .Lcustom_gate_zero
    ldd r18,Y+7
    tst r18
    brne .Lcustom_gate_zero
    ldi r24,4
    ret
.Lcustom_gate_ground:
    call CustomFlags16
    clr r24
    sbrs r18,0
    ret
    call CombatZ16_sequence_move
    ld r18,Z
    cpi r18,96
    brsh .Lcustom_gate_zero
.Lcustom_gate_metadata:
    mov r24,r16
    call SequenceAge
    movw r20,r24
    call CombatZ16_sequence_move
    ld r22,Z
    mov r24,r16
    call SequenceFrameAt
    call CustomMetadata
    lds r24,walk_cache+177
    call CombatZ16_sequence_move
    ld r18,Z
    subi r18,6
    cpi r18,12
    brsh .Lcustom_gate_none
    ldd r18,Y+8
    tst r18
    breq .Lcustom_gate_none
    ori r24,1
.Lcustom_gate_none:
    ret
.Lcustom_gate_zero:
    clr r24
    ret

/* A normal entered inside a running Custom Combo handler has already spent
 * its first animation tick (C1108C -> F4B8 -> C9FD). Ready-state entries have
 * not. Preserve Ken's one-time MK/HK entry root motion when skipping that
 * tick; the original normal controls prove these are the only such roots. */
FUNC CustomNormalStart
    clr r12
    ldd r18,Y+2
    cpi r18,19
    brne .Lcustom_normal_start_return
    mov r18,r10
    subi r18,6
    cpi r18,12
    brsh .Lcustom_normal_start_return
    call CustomTimerPointer
    ld r18,Z
    tst r18
    breq .Lcustom_normal_start_return
    ldi r18,1
    mov r12,r18
    cpi r17,1
    brne .Lcustom_normal_start_return
    mov r18,r10
    subi r18,10
    cpi r18,2
    brsh .Lcustom_normal_start_return
    call CustomFractionPointer
    movw r24,r30
    ldi r22,lo8(3072)
    ldi r23,hi8(3072)
    call AirDisplace
    clr r25
    ldd r18,Y+4
    tst r18
    breq .Lcustom_normal_root_move
    neg r24
    sbc r25,r25
.Lcustom_normal_root_move:
    ld r18,Y
    call CombatShared7
.Lcustom_normal_start_return:
    ret

/* C1:C39E ticks +8F only outside the actor's contact pause. Ground normal
 * animation also calls C1:C381, including the normal's entry update. */
FUNC CustomInvulnerableTick
    call CustomInvulnerablePointer
    ld r18,Z
    tst r18
    breq .Lcustom_invulnerable_return
    dec r18
    st Z,r18
.Lcustom_invulnerable_return:
    ret
FUNC CustomNormalInvulnerable
    ldd r18,Y+2
    cpi r18,19
    brne .Lcustom_invulnerable_return
    call CombatZ16_sequence_move
    ld r18,Z
    subi r18,6
    cpi r18,12
    brsh .Lcustom_invulnerable_return
    rjmp CustomInvulnerableTick

/* Private SuperAdvance frame. r10/r14 change only when recovery reaches its
 * source resume pose/shape. Raw-jump high age is free until landing/new move.
 * Delay+1 allows a resume on the same update as the unlock boundary. */
FUNC CustomAirRecoveryBegin
    call CustomFlags16
    andi r18,17
    cpi r18,17
    brne .Lcustom_recovery_none
    call CombatZ16_game_54
    ld r22,Z
    subi r22,lo8(-(384-18))
    ldi r23,hi8(384-18)
    /* All move IDs18..29 carry into the high byte of366. */
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,1
    mov r24,r16
    call CustomRead
    lds r18,walk_cache+176
    tst r18
    breq .Lcustom_recovery_none
    mov r20,r18
    call CustomTimerPointer
    ld r18,Z
    tst r18
    brne .Lcustom_recovery_count
    lsr r20
    inc r20
.Lcustom_recovery_count:
    call CustomAirRecoveryPointer
    st Z,r20
    rjmp .Lcustom_recovery_decrement
FUNC CustomAirRecoveryTick
    call CustomAirRecoveryPointer
.Lcustom_recovery_decrement:
    ld r18,Z
    tst r18
    breq .Lcustom_recovery_none
    dec r18
    st Z,r18
    brne .Lcustom_recovery_none
    ldi r22,lo8(400)
    ldi r23,hi8(400)
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,2
    mov r24,r16
    call CustomRead
    lds r10,walk_cache+176
    lds r14,walk_cache+177
    ldi r24,1
    ret
.Lcustom_recovery_none:
    clr r24
    ret

/* Complete remaining per-actor contact pauses. game.hitstop is their common
 * minimum, including legacy ordinary contacts. Publish the actors frozen on
 * THIS update before decrementing. Source mode clocks remain independent. */
FUNC CustomPauseTick
    lds r20,game+51
    lds r23,game+2
    lds r25,game+12
    ldi r26,lo8(custom_pause)
    ldi r27,hi8(custom_pause)
    ldi r30,lo8(game+133)
    ldi r31,hi8(game+133)
    clr r24
    ldi r19,1
.Lcustom_pause_actor:
    ld r18,X
    cp r18,r20
    brsh .Lcustom_pause_merged
    mov r18,r20
.Lcustom_pause_merged:
    /* C1 hurt entry initializes its first pose before its pause begins.
     * hit_age0 is that one update; the actual +2E counter stays unchanged. */
    mov r22,r23
    subi r22,5
    cpi r22,3
    brlo .Lcustom_pause_entry_check
    subi r22,8
    cpi r22,2
    brsh .Lcustom_pause_normal
.Lcustom_pause_entry_check:
    ld r22,Z
    tst r22
    brne .Lcustom_pause_normal
    inc r22
    st Z,r22
    or r24,r19
    /* C1:DA7B spends one stock only when the interrupted mode is active.
     * Its eligible clock already ran before this entry transition. */
    sbiw r26,3
    ld r22,X
    tst r22
    breq .Lcustom_pause_mode_cleared
    st X,r1
    ldd r22,Z+2
    subi r22,48
    brsh 1f
    clr r22
1:  std Z+2,r22
.Lcustom_pause_mode_cleared:
    adiw r26,3
    rjmp .Lcustom_pause_next
.Lcustom_pause_normal:
    tst r18
    breq .Lcustom_pause_next
    or r24,r19
    dec r18
.Lcustom_pause_next:
    st X+,r18
    adiw r30,1
    mov r23,r25
    lsl r19
    cpi r19,4
    brlo .Lcustom_pause_actor
    sts walk_cache+COMBAT_PAUSED_OFFSET,r24
    ret
/* slot24 retained; Z says whether its update is paused. */
FUNC CustomPaused
    lds r18,walk_cache+COMBAT_PAUSED_OFFSET
    sbrc r24,0
    lsr r18
    andi r18,1
    ret
/* Strike private ABI: victim16, level6 (projectile3), raw pause18. Current
 * move/projectile tags were snapshotted before either side of a trade. */
FUNC CustomContactPause
    mov r22,r18
    lsr r18
    lsr r18
    mov r23,r6
    cpi r23,3
    brne .Lcustom_pause_melee
    /* The projectile's own pause is separate from its player's pause. */
    ldi r30,lo8(custom_pause+1)
    ldi r31,hi8(custom_pause+1)
    sub r30,r16
    sbc r31,r1
    ld r18,Z
    lds r20,game+51
    cp r18,r20
    brsh .Lcustom_pause_melee
    mov r18,r20
.Lcustom_pause_melee:
    /* C0:A434/A445 assign both counters. A later trade contact replaces
     * earlier values; taking their maximum would erase asymmetric trades. */
    tst r16
    brne .Lcustom_pause_second_victim
    mov r23,r22
    mov r22,r18
    mov r18,r23
.Lcustom_pause_second_victim:
    sts custom_pause,r18
    sts custom_pause+1,r22
    cp r18,r22
    brlo 1f
    mov r18,r22
1:  sts game+51,r18
    ret

/* Strike private victim16/Y. The source keeps +74 through the complete
 * reaction; a new ordinary hit replaces it. Block entry is audited separately.
 * One entry transition moves from the old recovery allowance into PauseTick. */
FUNC CustomVictimLatch
    sbrs r7,7
    rjmp .Lcustom_victim_entry
    ldi r19,4
    sbrc r16,0
    lsl r19
    lds r18,custom_flags
    or r18,r19
    sts custom_flags,r18
.Lcustom_victim_entry:
    /* +74 is sticky through follow-up hits, including ordinary attacks. */
    call CombatZ16_game_133
    st Z,r1
    ldd r18,Y+2
    cpi r18,5
    breq .Lcustom_victim_duration
    cpi r18,6
    breq .Lcustom_victim_duration
    cpi r18,13
    brne .Lcustom_victim_return
.Lcustom_victim_duration:
    ldd r18,Y+3
    dec r18
    std Y+3,r18
.Lcustom_victim_return:
    ret
