/* GPL-3.0-or-later. Interruptible recovered combat-table readers.
 * Each nested lookup finishes before scratch176 is reused. Live directory,
 * age and destination fields stay in callee-preserved registers. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro SCRATCH
    ldi r24,lo8(walk_cache+176)
    ldi r25,hi8(walk_cache+176)
.endm
.macro READRET n
    SCRATCH
    ldi r20,\n
    call FighterTableRead
.endm
.macro RET4
    lds r22,walk_cache+176
    lds r23,walk_cache+177
    lds r24,walk_cache+178
    lds r25,walk_cache+179
.endm
.macro RET5
    lds r18,walk_cache+176
    lds r19,walk_cache+177
    lds r20,walk_cache+178
    lds r21,walk_cache+179
    lds r22,walk_cache+180
.endm
FUNC ImpactByte
    movw r22,r24
    READRET 1
    lds r24,walk_cache+176
    ret
FUNC NormalMoveAt
    ldi r18,24
    mul r24,r18
    movw r26,r0
    clr r1
    add r26,r22
    adc r27,r1
    lsl r26
    rol r27
    lsl r26
    rol r27
    movw r22,r26
    subi r22,lo8(-(L_FT_normal_moves))
    sbci r23,hi8(-(L_FT_normal_moves))
    READRET 4
    RET4
    ret
FUNC NormalFrameAt
    call NormalEntryFind
    RET4
    ret
/* Private return: X=current directory entry index, scratch holds that entry.
 * i remains eight-bit; i+1==count is a promoted comparison, never true for0. */
.type NormalEntryFind,@function
NormalEntryFind:
    push r12
    push r14
    push r15
    push r16
    push r17
    mov r16,r20
    tst r16
    breq 1f
    dec r16
1:  call NormalMoveAt
    movw r14,r22
    mov r17,r24
    clr r12
.Lnormal_entry_loop:
    movw r22,r14
    add r22,r12
    adc r23,r1
    lsl r22
    rol r23
    lsl r22
    rol r23
    subi r22,lo8(-(L_FT_normal_entries))
    sbci r23,hi8(-(L_FT_normal_entries))
    READRET 4
    tst r17
    breq 1f
    mov r18,r17
    dec r18
    cp r12,r18
    breq .Lnormal_entry_done
1:  lds r18,walk_cache+176
    cp r16,r18
    brlo .Lnormal_entry_done
    sub r16,r18
    inc r12
    rjmp .Lnormal_entry_loop
.Lnormal_entry_done:
    movw r26,r14
    add r26,r12
    adc r27,r1
    jmp CombatRestore3
FUNC NormalImpactLoad
    push r28
    push r29
    movw r28,r18
    call NormalEntryFind
    movw r24,r26
    subi r24,lo8(-(L_FT_impact_entry_ids))
    sbci r25,hi8(-(L_FT_impact_entry_ids))
    call ImpactByte
    ldi r18,9
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(L_FT_normal_impacts))
    sbci r23,hi8(-(L_FT_normal_impacts))
    movw r24,r28
    ldi r20,9
    pop r29
    pop r28
    jmp FighterTableRead
FUNC NormalNeutralShape
    ldi r18,3
    mul r24,r18
    movw r24,r0
    clr r1
    add r24,r22
    adc r25,r1
    subi r24,lo8(-(L_FT_normal_neutral))
    sbci r25,hi8(-(L_FT_normal_neutral))
    jmp ImpactByte
FUNC NormalSpecialCancelable
    cpi r24,12
    brsh .Lnormal_not_cancel
    push r16
    mov r16,r22
    clr r25
    subi r24,lo8(-(L_FT_normal_special_window))
    sbci r25,hi8(-(L_FT_normal_special_window))
    call ImpactByte
    mov r18,r24
    clr r24
    tst r16
    breq 1f
    cp r18,r16
    brlo 1f
    inc r24
1:  pop r16
    ret
.Lnormal_not_cancel:
    clr r24
    ret
FUNC NormalChainCancelable
    cpi r22,12
    brsh .Lchain_no
    cpi r18,6
    brsh .Lchain_no
    mov r19,r22
1:  cpi r19,3
    brlo 2f
    subi r19,3
    rjmp 1b
2:  cpi r18,3
    brlo 1f
    subi r18,3
1:  cp r18,r19
    brne .Lchain_no
    call NormalFrameAt
    andi r23,192
    cpi r23,64
    brne .Lchain_no
    ldi r24,1
    ret
.Lchain_no:
    clr r24
    ret
FUNC MotionProfileAt
    ldi r18,12
    mul r24,r18
    movw r26,r0
    clr r1
    add r26,r22
    adc r27,r1
    movw r22,r26
    lsl r26
    rol r27
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_motion_profiles))
    sbci r23,hi8(-(L_FT_motion_profiles))
    READRET 3
    lds r22,walk_cache+176
    lds r23,walk_cache+177
    lds r24,walk_cache+178
    ret
/* Private16-bit index in22:23; age16 and byte count24 match AVR promotions. */
.type CombatClampedIndex,@function
CombatClampedIndex:
    mov r18,r16
    tst r18
    breq 1f
    dec r18
1:  cp r18,r24
    brlo 1f
    mov r18,r24
    dec r18
1:  add r22,r18
    adc r23,r1
    ret
FUNC MotionFrameAt
    push r16
    mov r16,r20
    call MotionProfileAt
    call CombatClampedIndex
    movw r26,r22
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_motion_frames))
    sbci r23,hi8(-(L_FT_motion_frames))
    READRET 5
    RET5
    pop r16
    ret
FUNC SpecialImpactLoad
    movw r26,r22
    ldi r18,13
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(L_FT_special_impacts))
    sbci r23,hi8(-(L_FT_special_impacts))
    movw r24,r26
    ldi r20,13
    jmp FighterTableRead
FUNC SpecialImpactAtLoad
    push r16
    push r28
    push r29
    mov r16,r20
    movw r28,r18
    call MotionProfileAt
    call CombatClampedIndex
    movw r24,r22
    subi r24,lo8(-(L_FT_special_frame_impacts))
    sbci r25,hi8(-(L_FT_special_frame_impacts))
    call ImpactByte
    movw r22,r28
    pop r29
    pop r28
    pop r16
    jmp SpecialImpactLoad
FUNC ShotProfile
    ldi r18,3
    mul r24,r18
    movw r26,r0
    clr r1
    add r26,r22
    adc r27,r1
    movw r22,r26
    lsl r26
    rol r27
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_projectile_profiles))
    sbci r23,hi8(-(L_FT_projectile_profiles))
    READRET 3
    lds r22,walk_cache+176
    lds r23,walk_cache+177
    lds r24,walk_cache+178
    ret
FUNC ShotFrame
    cpi r22,3
    brlo .Lshot_ordinary
    mov r24,r22
    clr r25
    subi r24,lo8(3-L_FT_super_shot_impacts)
    sbci r25,hi8(3-L_FT_super_shot_impacts)
    call ImpactByte
    mov r18,r24
    ldi r19,16
    clr r20
    ldi r21,21
    ldi r22,10
    ret
.Lshot_ordinary:
    push r16
    mov r16,r20
    call ShotProfile
    mov r24,r23
    clr r23
    call CombatClampedIndex
    movw r26,r22
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_projectile_frames))
    sbci r23,hi8(-(L_FT_projectile_frames))
    READRET 5
    RET5
    pop r16
    ret
FUNC AirProfileAt
    ldi r18,3
    mul r24,r18
    movw r26,r0
    clr r1
    add r26,r22
    adc r27,r1
    lsl r26
    rol r27
    lsl r26
    rol r27
    movw r22,r26
    subi r22,lo8(-(L_FT_air_profiles))
    sbci r23,hi8(-(L_FT_air_profiles))
    READRET 4
    RET4
    ret
FUNC AirFrameAt
    push r12
    push r14
    push r15
    push r16
    push r17
    mov r16,r20
    mov r17,r18
    call AirProfileAt
    tst r17
    breq .Lair_frame_flight
    ldi r18,1
    mov r19,r24
    mov r20,r25
    clr r21
    clr r22
    rjmp .Lair_frame_return
.Lair_frame_flight:
    mov r14,r22
    clr r15
    mov r17,r23
    tst r16
    breq 1f
    dec r16
1:  clr r12
.Lair_frame_loop:
    movw r22,r14
    add r22,r12
    adc r23,r1
    movw r26,r22
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_air_frames))
    sbci r23,hi8(-(L_FT_air_frames))
    READRET 5
    tst r17
    breq 1f
    mov r18,r17
    dec r18
    cp r12,r18
    breq .Lair_frame_done
1:  lds r18,walk_cache+176
    cp r16,r18
    brlo .Lair_frame_done
    sub r16,r18
    inc r12
    rjmp .Lair_frame_loop
.Lair_frame_done:
    RET5
.Lair_frame_return:
    jmp CombatRestore3
FUNC ReactionFrameAt
    push r12
    push r14
    push r15
    push r16
    push r17
    mov r16,r20
    cpi r22,20
    brne .Lreaction_profile
    tst r16
    breq .Lreaction_profile
    dec r16
    /* uint8 age-1 modulo12, without losing the fighter/script arguments. */
    mov r18,r16
1:  cpi r18,12
    brlo 2f
    subi r18,12
    rjmp 1b
2:  inc r18
    mov r16,r18
.Lreaction_profile:
    ldi r18,21
    mul r24,r18
    movw r26,r0
    clr r1
    add r26,r22
    adc r27,r1
    lsl r26
    rol r27
    movw r22,r26
    subi r22,lo8(-(L_FT_reaction_profiles))
    sbci r23,hi8(-(L_FT_reaction_profiles))
    READRET 2
    lds r14,walk_cache+176
    clr r15
    lds r17,walk_cache+177
    tst r16
    breq 1f
    dec r16
1:  clr r12
.Lreaction_frame_loop:
    movw r22,r14
    add r22,r12
    adc r23,r1
    movw r26,r22
    lsl r26
    rol r27
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_reaction_frames))
    sbci r23,hi8(-(L_FT_reaction_frames))
    READRET 3
    tst r17
    breq 1f
    mov r18,r17
    dec r18
    cp r12,r18
    breq .Lreaction_frame_done
1:  lds r18,walk_cache+176
    cp r16,r18
    brlo .Lreaction_frame_done
    sub r16,r18
    inc r12
    rjmp .Lreaction_frame_loop
.Lreaction_frame_done:
    lds r22,walk_cache+176
    lds r23,walk_cache+177
    lds r24,walk_cache+178
    jmp CombatRestore3
