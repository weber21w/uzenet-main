/* GPL-3.0-or-later. Hand-written retained-roster command recognizers.
 * One shared saved-register frame, no static scratch or interrupt masks.
 * 2:3=input,4:5=events,6=slot,7=identity,8=relative direction,
 * 9=punch,10=kick,11=combined,12=strength,13=level,Y=Motion.
 * 14/15/17 are path temporaries;16=timeout until final MotionSample calls. */
#include <avr/io.h>
.macro ENGINE name,kind
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
    push r17
    ldi r17,\kind
    jmp CommandsEnter
.endm
ENGINE SequenceCommandFallback,0
ENGINE Command,1
ENGINE NextCommand,2
ENGINE ChargeSampleOnly,3
.macro MTRACK lo,hi,off
    movw \lo,r28
    subi \lo,lo8(-(\off))
    sbci \hi,hi8(-(\off))
.endm
.macro QTRACK lo,hi
.ifc \lo,r24
    call CommandQTrack24
.else
    call CommandQTrack22
.endif
.endm
.macro STRACK off
.if \off == 0
    call CommandSuperTrack0
.else
    call CommandSuperTrack2
.endif
.endm
.macro SUPER which,back,bits
    STRACK (\which*2)
    ldi r22,\back
    mov r20,r8
    mov r18,\bits
    call SuperMotionStep
.endm
.macro NORMAL track,kind,bits
.if \track == 4
    QTRACK r24,r25
.else
    MTRACK r24,r25,\track
.endif
    ldi r22,\kind
    mov r20,r8
    mov r18,\bits
    call OriginalMotionStep
.endm
/* All paths are done with SuperMotionStep before SAMPLE. r16 is disposable. */
.macro SAMPLE track,kind,bits
.if \track == 4
    QTRACK r22,r23
.else
    MTRACK r22,r23,\track
.endif
    movw r24,r28
    ldi r20,\kind
    mov r18,r8
    mov r16,\bits
    call MotionSample
.endm
.macro BASE value
    ldi r24,\value
    add r24,r12
    jmp CommandsReturn
.endm
.macro LEVELRET value
    ldi r24,(\value-1)
    add r24,r13
    jmp CommandsReturn
.endm
.macro ORIGINAL value
    mov r24,r12
    swap r24
    lsl r24
    ori r24,\value
    jmp CommandsReturn
.endm
.macro FLAG reg,value
    ldi r24,\value
    mov \reg,r24
.endm
.section .text.CommandsEnter,"ax",@progbits
.global CommandsEnter
.type CommandsEnter,@function
CommandsEnter:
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
    push r28
    push r29
    mov r6,r24
.Lcommands_pad:
    movw r2,r22
    movw r4,r20
    mov r8,r18
    cpi r17,2
    breq .Lcommands_buttons
    ldi r26,lo8(game)
    ldi r27,hi8(game)
    ldi r30,lo8(game+10)
    ldi r31,hi8(game+10)
    tst r6
    breq 1f
    movw r24,r26
    movw r26,r30
    movw r30,r24
1:  ld r18,X+
    ld r19,X
    ld r20,Z+
    ld r21,Z
    clr r22
    cp r20,r18
    cpc r21,r19
    brge 1f
    ldi r22,1
1:  movw r24,r2
    call DirectionBits
    mov r8,r24
.Lcommands_buttons:
    movw r24,r4
    call AttackBits
    mov r10,r24
    andi r24,7
    mov r9,r24
    lsr r10
    lsr r10
    lsr r10
    mov r24,r6
    call FighterIdentity
    mov r7,r24
.Lcommands_normalized:
    mov r11,r9
    or r11,r10
    mov r24,r11
    call CommandStrength
    ldi r18,5
    mul r6,r18
    ldi r28,lo8(game+39)
    ldi r29,hi8(game+39)
    add r28,r0
    adc r29,r1
    clr r1
    ldi r16,17
    cpi r17,3
    breq .Lcommands_sample_only
    cpi r17,1
    brne 1f
    jmp .Loriginal_command
1:  cpi r17,2
    brne 1f
    jmp .Lnext_command
1:  mov r24,r7
    cpi r24,13
    brlo 1f
    jmp .Lfinal_command
1:  cpi r24,3
    breq .Lcommands_charge
    cpi r24,4
    breq .Lcommands_charge
    cpi r24,8
    brne 1f
.Lcommands_charge:
    movw r24,r2
    call AttackBits
    lsr r24
    lsr r24
    lsr r24
    mov r14,r24
    jmp .Lcharge_command
1:  cpi r24,5
    brsh .Lcommand_far_206
    jmp .Lsequence_early
.Lcommand_far_206:
    jmp .Lsequence_middle

/* Sample charge holds during video/super freeze without consuming a move. */
.Lcommands_sample_only:
    mov r24,r7
    cpi r24,3
    breq .Lcommands_sample_do
    cpi r24,4
    breq .Lcommands_sample_do
    cpi r24,8
    breq .Lcommands_sample_do
    cpi r24,9
    brne .Lcommands_sample_done
.Lcommands_sample_do:
    call CommandSampleHolds
.Lcommands_sample_done:
    clr r24
    jmp CommandsReturn

/* Pointer leaves preserve every canonical register, including Y. */
.global CommandStrength,CommandLevel
.type CommandStrength,@function
CommandStrength:
    mov r18,r24
    clr r24
    sbrc r18,0
    rjmp 1f
    inc r24
    sbrc r18,1
    rjmp 1f
    inc r24
1:  mov r12,r24
    ret
.type CommandLevel,@function
CommandLevel:
    mov r24,r6
    call SuperLevel
    mov r13,r24
    ret
.type CommandMeter,@function
CommandMeter:
    ldi r30,lo8(custom_timer)
    ldi r31,hi8(custom_timer)
    add r30,r6
    adc r31,r1
    ld r24,Z
    tst r24
    breq .Lcommand_meter_ordinary
    clr r24
    cpi r24,48
    ret
.Lcommand_meter_ordinary:
    ldi r30,lo8(game+135)
    ldi r31,hi8(game+135)
    add r30,r6
    adc r31,r1
    ld r24,Z
    cpi r24,48
    ret
.type CommandActor,@function
CommandActor:
    mov r24,r6
    jmp GameActor
.type CommandTimer,@function
/* Z=track; decrement only a nonzero timer and clear step at expiry. */
CommandTimer:
    ldd r24,Z+1
    tst r24
    breq 1f
    dec r24
    std Z+1,r24
    brne 1f
    st Z,r1
1:  ret

.Loriginal_command:
    mov r24,r9
    call CommandStrength
    ldd r24,Y+4
    call MotionTimeout
    mov r16,r24
    mov r18,r9
    tst r7
    breq 1f
    or r18,r10
1:  mov r15,r18
    SUPER 0,0,r15
    mov r15,r24
    SUPER 1,3,r10
    mov r14,r24
    ldi r17,255
    mov r22,r9
    tst r15
    breq 1f
    tst r9
    breq 1f
    clr r17
    rjmp .Loriginal_cpu_super
1:  mov r24,r14
    tst r7
    breq 1f
    mov r24,r15
1:  tst r24
    breq .Loriginal_cpu_super
    tst r10
    breq .Loriginal_cpu_super
    ldi r17,1
    mov r22,r10
.Loriginal_cpu_super:
    sbrs r3,7
    rjmp .Loriginal_super
    mov r18,r5
    and r18,r3
    andi r18,12
    breq .Loriginal_super
    clr r17
    sbrc r3,3
    ldi r17,1
    ldi r22,1
.Loriginal_super:
    cpi r17,255
    breq .Loriginal_cpu_normal
    call CommandMeter
    brlo .Loriginal_cpu_normal
    call CommandLevel
    mov r24,r17
    ldi r18,3
    mul r24,r18
    add r0,r13
    dec r0
    mov r24,r0
    clr r1
    swap r24
    lsl r24
    ori r24,19
    jmp CommandsReturn
.Loriginal_cpu_normal:
    sbrs r3,7
    rjmp .Loriginal_samples
    mov r18,r3
    and r18,r5
    sbrc r18,1
    rjmp .Loriginal_cpu_dp
    mov r18,r2
    and r18,r4
    sbrc r18,1
    rjmp .Loriginal_cpu_qcf
.Loriginal_samples:
    SAMPLE 2,1,r9
    tst r24
    breq 1f
    ORIGINAL 9
1:  SAMPLE 0,0,r9
    tst r24
    breq 1f
    ORIGINAL 8
1:  mov r24,r10
    call CommandStrength
    mov r15,r10
    tst r7
    breq 1f
    or r15,r9
1:  SAMPLE 4,2,r15
    tst r24
    breq .Loriginal_none
    tst r7
    breq 1f
    tst r9
    breq 1f
    mov r24,r9
    call CommandStrength
    ORIGINAL 23
1:  ORIGINAL 17
.Loriginal_cpu_dp:
    ldi r24,9
    jmp CommandsReturn
.Loriginal_cpu_qcf:
    ldi r24,8
    jmp CommandsReturn
.Loriginal_none:
    clr r24
    jmp CommandsReturn

.Lsequence_early:
    ldd r24,Y+4
    call MotionTimeout
    mov r16,r24
    SUPER 0,0,r11
    mov r15,r24
    SUPER 1,1,r10
    mov r14,r24
    or r24,r15
    breq .Lsequence_early_samples
    call CommandMeter
    brlo .Lsequence_early_samples
    mov r22,r11
    call CommandLevel
    tst r14
    breq 1f
    LEVELRET 48
1:  tst r9
    breq 1f
    LEVELRET 42
1:  LEVELRET 45
.Lsequence_early_samples:
    SAMPLE 2,1,r11
    tst r24
    breq 1f
    tst r9
    breq 2f
    BASE 36
2:  BASE 39
1:  SAMPLE 0,0,r11
    tst r24
    brne .Lcommand_far_405
    jmp .Lcommand_none
.Lcommand_far_405:
    tst r9
    breq 1f
    BASE 30
1:  BASE 33

.Lsequence_middle:
    SUPER 0,0,r11
    mov r15,r24
    clr r14
    SUPER 1,1,r14
    mov r14,r24
    or r24,r15
    breq .Lsequence_middle_samples
    call CommandMeter
    brlo .Lsequence_middle_samples
    mov r22,r11
    call CommandLevel
    mov r24,r14
    or r24,r10
    breq 1f
    LEVELRET 45
1:  LEVELRET 42
.Lsequence_middle_samples:
    mov r24,r7
    cpi r24,7
    brne 1f
    SAMPLE 2,1,r9
    tst r24
    breq 1f
    BASE 33
1:  SAMPLE 4,2,r11
    tst r24
    breq 1f
    mov r24,r7
    cpi r24,7
    breq 2f
    tst r9
    breq 3f
2:  BASE 36
3:  BASE 39
1:  SAMPLE 0,0,r11
    tst r24
    breq .Lcommand_none
    mov r24,r7
    cpi r24,6
    brne 1f
    tst r9
    breq 2f
    BASE 30
2:  BASE 33
1:  tst r9
    breq .Lcommand_none
    BASE 30
.Lcommand_none:
    ldi r24,255
    jmp CommandsReturn

.global CommandsReturn
.type CommandsReturn,@function
CommandsReturn:
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    pop r17
    ret

.section .text.HornCommand,"ax",@progbits
.global HornCommand
.type HornCommand,@function
/* slot24,input22:r23; charge is sampled BEFORE this tick's increment. */
HornCommand:
    push r16
    push r17
    push r28
    push r29
    ldi r18,6
    mul r24,r18
    ldi r28,lo8(command_motion)
    ldi r29,hi8(command_motion)
    add r28,r0
    adc r29,r1
    clr r1
    movw r24,r22
    call AttackBits
    mov r17,r24
    clr r16
    ldi r20,1
.Lhorn_button:
    ld r18,Y
    cpi r18,33
    brlo 1f
    or r16,r20
1:  mov r19,r17
    and r19,r20
    breq 1f
    cpi r18,33
    brsh 2f
    inc r18
    rjmp 2f
1:  clr r18
2:  st Y+,r18
    lsl r20
    cpi r20,64
    brlo .Lhorn_button
    clr r20
.Lhorn_chord:
    ldi r30,lo8(CommandChords)
    ldi r31,hi8(CommandChords)
    add r30,r20
    adc r31,r1
    lpm r18,Z
    mov r19,r16
    and r19,r18
    cp r19,r18
    brne .Lhorn_next
    mov r19,r17
    and r19,r18
    cp r19,r18
    breq .Lhorn_next
    mov r24,r20
    andi r24,3
    breq 1f
    subi r24,-32
    rjmp .Lhorn_return
1:  ldi r24,72
    rjmp .Lhorn_return
.Lhorn_next:
    inc r20
    cpi r20,8
    brlo .Lhorn_chord
    ldi r24,255
.Lhorn_return:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.section .progmem.command_data,"a",@progbits
CommandChords: .byte 7,3,5,6,56,24,40,48
CommandHalfPath: .byte 2,6,4,5,1
CommandFinalMoves:
.byte 255,30,255,33,255,255,45,42,255,255
.byte 30,255,36,255,255,39,42,48,255,45
.balign 2
.section .text.CommandsEnter,"ax",@progbits
.global CommandsChargeEntry
.type CommandsChargeEntry,@function
CommandsChargeEntry:
.Lcharge_command:
    mov r24,r7
    cpi r24,8
    brne 1f
    QTRACK r24,r25
    MTRACK r22,r23,4
    mov r20,r8
    mov r18,r9
    mov r16,r10
    call WarpCommand
    ldi r16,17
    cpi r24,255
    breq 1f
    jmp CommandsReturn
1:  call CommandSampleHolds
    STRACK 0
    movw r30,r24
    call CommandTimer
    STRACK 2
    movw r30,r24
    call CommandTimer
    ld r24,Y
    cpi r24,60
    brsh .Lcommand_far_595
    jmp .Lcharge_vertical
.Lcommand_far_595:
    STRACK 0
    movw r30,r24
    ldi r18,2
    ldi r20,1
    call CommandChargeTransition
    brcc .Lcharge_vertical
.Lcharge_horizontal_third:
    cpi r24,2
    brne .Lcharge_vertical
    sbrs r8,1
    rjmp .Lcharge_vertical
    sbrc r8,3
    rjmp .Lcharge_vertical
    tst r11
    breq .Lcharge_vertical
    call CommandMeter
    brlo .Lcharge_vertical
    mov r24,r7
    cpi r24,3
    breq 1f
    cpi r24,8
    breq 1f
    tst r10
    breq .Lcharge_vertical
1:  mov r22,r11
    call CommandLevel
    STRACK 0
    movw r30,r24
    st Z,r1
    st Y,r1
    mov r24,r7
    cpi r24,8
    brne 1f
    tst r9
    breq 2f
    LEVELRET 42
1:  cpi r24,3
    brne 2f
    tst r9
    breq 3f
    LEVELRET 42
3:  LEVELRET 48
2:  LEVELRET 45
.Lcharge_vertical:
    ldd r24,Y+2
    cpi r24,60
    brsh .Lcommand_far_656
    jmp .Lcharge_after_vertical
.Lcommand_far_656:
    STRACK 2
    movw r30,r24
    ldi r18,6
    ldi r20,5
    call CommandChargeTransition
    brcc .Lcharge_vertical_normal
.Lcharge_vertical_third:
    cpi r24,2
    brne .Lcharge_vertical_normal
    mov r24,r7
    cpi r24,8
    breq .Lcharge_vertical_normal
    mov r18,r8
    andi r18,10
    cpi r18,10
    brne .Lcharge_vertical_normal
    tst r10
    breq .Lcharge_vertical_normal
    call CommandMeter
    brlo .Lcharge_vertical_normal
    mov r22,r10
    call CommandLevel
    STRACK 2
    movw r30,r24
    st Z,r1
    std Y+2,r1
    mov r24,r7
    cpi r24,3
    brne 1f
    LEVELRET 45
1:  LEVELRET 48
.Lcharge_vertical_normal:
    sbrs r8,3
    rjmp .Lcharge_after_vertical
    tst r10
    brne 1f
    mov r24,r7
    cpi r24,8
    brne .Lcharge_after_vertical
    tst r9
    breq .Lcharge_after_vertical
1:  std Y+2,r1
    mov r24,r7
    cpi r24,8
    brne 1f
    tst r9
    breq 1f
    BASE 39
1:  BASE 36
.Lcharge_after_vertical:
    mov r24,r7
    cpi r24,3
    breq .Lcharge_forward
    cpi r24,8
    brne .Lcharge_chun
.Lcharge_forward:
    ld r24,Y
    cpi r24,60
    brlo .Lcharge_none
    sbrs r8,1
    rjmp .Lcharge_none
    tst r9
    brne 1f
    mov r24,r7
    cpi r24,8
    brne .Lcharge_none
    tst r10
    breq .Lcharge_none
1:  st Y,r1
    tst r9
    breq 1f
    BASE 30
1:  BASE 33
.Lcharge_none:
    ldi r24,255
    jmp CommandsReturn
.Lcharge_chun:
    QTRACK r24,r25
    movw r30,r24
    call CommandTimer
    ld r24,Z
    tst r24
    brne .Lchun_half_state
    ldi r18,1
    mov r19,r8
    cpi r19,1
    breq 1f
    ldi r18,9
    cpi r19,2
    brne .Lchun_half_state
1:  st Z,r18
    ldi r19,17
    std Z+1,r19
    mov r24,r18
.Lchun_half_state:
    mov r15,r24
    andi r24,7
    mov r15,r24
    ld r24,Z
    clr r17
    cpi r24,8
    brlo 1f
    ldi r17,1
1:  mov r19,r15
    ldi r18,2
    tst r17
    breq 1f
    ldi r18,1
1:  cpi r19,1
    brne 1f
    ldi r18,5
    tst r17
    breq .Lchun_half_wanted
    ldi r18,6
    rjmp .Lchun_half_wanted
1:  cpi r19,2
    brne 1f
    ldi r18,4
    rjmp .Lchun_half_wanted
1:  cpi r19,3
    brne .Lchun_half_wanted
    ldi r18,6
    tst r17
    breq .Lchun_half_wanted
    ldi r18,5
.Lchun_half_wanted:
    tst r15
    breq .Lchun_half_finished
    cpi r19,5
    brsh .Lchun_half_finished
    cp r8,r18
    brne .Lchun_half_finished
    ld r24,Z
    inc r24
    st Z,r24
    ldi r24,17
    std Z+1,r24
    inc r15
.Lchun_half_finished:
    mov r24,r15
    cpi r24,5
    brne .Lchun_pending
    tst r17
    breq 1f
    tst r10
    breq .Lchun_pending
    st Z,r1
    BASE 39
1:  tst r9
    breq .Lchun_pending
    st Z,r1
    BASE 30
.Lchun_pending:
    ldi r30,lo8(game+52)
    ldi r31,hi8(game+52)
    add r30,r6
    adc r31,r1
    ld r24,Z
    tst r24
    breq 1f
    dec r24
    st Z,r24
    brne 1f
    adiw r30,7
    st Z,r1
1:  ldi r30,lo8(game+59)
    ldi r31,hi8(game+59)
    add r30,r6
    adc r31,r1
    ld r17,Z
    mov r24,r17
1:  cpi r24,3
    brlo 2f
    subi r24,3
    rjmp 1b
2:  ldi r18,4
    tst r24
    breq 1f
    ldi r18,6
    cpi r24,1
    breq 1f
    ldi r18,2
1:  cpi r17,6
    brsh .Lchun_super_finished
    cp r8,r18
    brne .Lchun_super_finished
    inc r17
    st Z,r17
    sbiw r30,7
    ldi r24,17
    st Z,r24
.Lchun_super_finished:
    cpi r17,6
    brne .Lchun_rapid
    tst r9
    breq .Lchun_rapid
    call CommandMeter
    brlo .Lchun_rapid
    mov r22,r9
    call CommandLevel
    ldi r30,lo8(game+59)
    ldi r31,hi8(game+59)
    add r30,r6
    adc r31,r1
    st Z,r1
    LEVELRET 42
.Lchun_rapid:
    ldd r24,Y+4
    mov r18,r24
    andi r18,31
    breq 1f
    dec r24
    rjmp 2f
1:  clr r24
2:  std Y+4,r24
    mov r18,r10
    and r18,r14
    brne .Lcommand_far_892
    jmp .Lcharge_none
.Lcommand_far_892:
    andi r24,224
    subi r24,-56
    std Y+4,r24
    lsr r24
    lsr r24
    lsr r24
    lsr r24
    lsr r24
    cpi r24,5
    brsh .Lcommand_far_902
    jmp .Lcharge_none
.Lcommand_far_902:
    std Y+4,r1
    BASE 33

.Lnext_command:
    mov r22,r11
    call CommandLevel
    ldi r17,255
    mov r24,r7
    cpi r24,9
    brne 1f
    mov r24,r6
    movw r22,r2
    call HornCommand
    mov r17,r24
1:  mov r24,r7
    cpi r24,12
    breq .Lcommand_far_919
    jmp .Lnext_akuma
.Lcommand_far_919:
    SUPER 0,0,r11
    tst r24
    breq 1f
    tst r13
    breq 1f
    tst r9
    breq 2f
    LEVELRET 42
2:  LEVELRET 45
1:  STRACK 2
    movw r30,r24
    ldi r22,5
    call CommandHalf
    cpi r24,5
    brne 1f
    tst r11
    breq 1f
    st Z,r1
    tst r9
    breq 2f
    BASE 33
2:  BASE 36
1:  MTRACK r24,r25,2
    MTRACK r22,r23,4
    mov r20,r8
    mov r18,r9
    mov r16,r10
    call WarpCommand
    ldi r16,17
    cpi r24,255
    breq 1f
    jmp CommandsReturn
1:  NORMAL 0,0,r9
    tst r24
    brne .Lcommand_far_948
    jmp .Lnext_none
.Lcommand_far_948:
    BASE 30
.Lnext_akuma:
    cpi r24,10
    breq .Lnext_demon
    jmp .Lnext_circles
.Lnext_demon:
    ldi r18,6
    mul r6,r18
    ldi r30,lo8(command_motion)
    ldi r31,hi8(command_motion)
    add r30,r0
    adc r31,r1
    clr r1
    call CommandTimer
    ld r24,Z
    cpi r24,2
    brsh .Ldemon_later
    mov r18,r4
    and r18,r2
    andi r18,1
    rjmp .Ldemon_event
.Ldemon_later:
    brne 1f
    mov r18,r8
    andi r18,2
    rjmp .Ldemon_event
1:  mov r18,r5
    and r18,r3
    cpi r24,3
    brne 1f
    andi r18,1
    rjmp .Ldemon_event
1:  andi r18,4
.Ldemon_event:
    tst r18
    breq .Ldemon_half
    ldi r18,24
    std Z+1,r18
    inc r24
    st Z,r24
    cpi r24,5
    brne .Ldemon_half
    st Z,r1
    call CommandMeter
    cpi r24,144
    brlo .Ldemon_half
    ldi r24,82
    jmp CommandsReturn
.Ldemon_half:
    STRACK 2
    movw r30,r24
    ldi r22,10
    call CommandHalf
    cpi r24,5
    brlo .Ldemon_super
    tst r9
    breq .Ldemon_super
    st Z,r1
    cpi r24,10
    brne 1f
    tst r13
    breq 1f
    LEVELRET 42
1:  BASE 33
.Ldemon_super:
    SUPER 0,0,r9
    tst r24
    breq .Ldemon_dp
    tst r13
    breq .Ldemon_dp
    call CommandActor
    adiw r26,6
    ld r24,X
    tst r24
    breq 1f
    LEVELRET 48
1:  LEVELRET 45
.Ldemon_dp:
    ldd r24,Y+2
    ldd r17,Y+4
    tst r24
    brne 1f
    mov r24,r8
    cpi r24,1
    brne 2f
    ori r17,128
    rjmp 3f
2:  cpi r24,2
    brne 1f
    andi r17,127
3:  std Y+4,r17
1:  andi r17,128
    MTRACK r24,r25,2
    ldi r22,1
    mov r20,r8
    tst r17
    breq 1f
    mov r18,r20
    andi r20,12
    sbrc r18,0
    ori r20,2
    sbrc r18,1
    ori r20,1
1:  mov r18,r11
    call OriginalMotionStep
    tst r24
    breq .Ldemon_qcb
    mov r18,r9
    mov r19,r18
    dec r19
    and r18,r19
    brne .Ldemon_warp
    mov r18,r10
    mov r19,r18
    dec r19
    and r18,r19
    brne .Ldemon_warp
    tst r9
    breq .Ldemon_qcb
    tst r17
    brne .Ldemon_qcb
    BASE 36
.Ldemon_warp:
    ldi r24,78
    tst r10
    breq 1f
    ldi r24,80
1:  tst r17
    breq 1f
    inc r24
1:  jmp CommandsReturn
.Ldemon_qcb:
    NORMAL 4,2,r11
    tst r24
    breq .Ldemon_qcf
    tst r9
    breq 1f
    BASE 87
1:  call CommandActor
    adiw r26,6
    ld r24,X
    tst r24
    breq 1f
    BASE 75
1:  BASE 39
.Ldemon_qcf:
    NORMAL 0,0,r9
    tst r24
    brne .Lcommand_far_1097
    jmp .Lnext_none
.Lcommand_far_1097:
    call CommandActor
    adiw r26,6
    ld r24,X
    tst r24
    breq 1f
    BASE 72
1:  sbrs r8,3
    rjmp 1f
    BASE 84
1:  BASE 30
.Lnext_circles:
    QTRACK r24,r25
    mov r22,r8
    call CircleStep
    mov r14,r24
    mov r15,r10
    mov r24,r7
    cpi r24,9
    brne 1f
    mov r15,r11
1:  SUPER 1,0,r15
    tst r24
    breq .Lcircle_acquired
    tst r13
    breq .Lcircle_acquired
    mov r24,r7
    cpi r24,9
    brne 1f
    tst r10
    breq 1f
    LEVELRET 48
1:  LEVELRET 45
.Lcircle_acquired:
    tst r14
    breq .Lcircle_remaining
    tst r11
    breq .Lcircle_remaining
    QTRACK r24,r25
    movw r30,r24
    st Z,r1
    std Z+1,r1
    mov r24,r7
    cpi r24,11
    brne .Lcircle_normal
    mov r24,r14
    cpi r24,2
    brne .Lcircle_normal
    tst r9
    breq .Lcircle_normal
    tst r13
    breq .Lcircle_normal
    LEVELRET 42
.Lcircle_normal:
    mov r24,r7
    cpi r24,9
    brne 1f
    tst r9
    breq 2f
    BASE 36
2:  BASE 39
1:  tst r9
    breq 1f
    BASE 30
1:  BASE 33
.Lcircle_remaining:
    mov r24,r7
    cpi r24,11
    brne .Lbirdie_charge
    mov r18,r9
    mov r19,r18
    dec r19
    and r18,r19
    brne .Llariat
    mov r18,r10
    mov r19,r18
    dec r19
    and r18,r19
    breq 1f
.Llariat:
    ldi r24,36
    tst r10
    breq 2f
    ldi r24,39
2:  jmp CommandsReturn
1:  NORMAL 2,1,r9
    tst r24
    brne .Lcommand_far_1184
    jmp .Lnext_none
.Lcommand_far_1184:
    BASE 72
.Lbirdie_charge:
    call CommandSampleHolds
    STRACK 0
    movw r30,r24
    call CommandTimer
    ld r24,Y
    cpi r24,60
    brlo .Lbirdie_second
    mov r24,r8
    cpi r24,2
    brne .Lbirdie_second
    ld r24,Z
    tst r24
    brne .Lbirdie_second
    ldi r24,1
    st Z,r24
    ldi r24,17
    std Z+1,r24
.Lbirdie_second:
    ld r24,Z
    cpi r24,1
    brne .Lbirdie_third
    mov r24,r8
    cpi r24,1
    brne .Lbirdie_third
    ldi r24,2
    st Z,r24
.Lbirdie_third:
    ld r24,Z
    cpi r24,2
    brne .Lbirdie_finish
    mov r24,r8
    cpi r24,2
    brne .Lbirdie_finish
    ldi r24,3
    st Z,r24
.Lbirdie_finish:
    ld r24,Z
    cpi r24,3
    brne .Lbirdie_horn
    tst r9
    breq .Lbirdie_horn
    tst r13
    breq .Lbirdie_horn
    st Z,r1
    st Y,r1
    LEVELRET 42
.Lbirdie_horn:
    cpi r17,255
    breq 1f
    mov r24,r17
    jmp CommandsReturn
1:  ld r24,Y
    cpi r24,60
    brlo .Lnext_none
    mov r24,r8
    cpi r24,2
    brne .Lnext_none
    tst r9
    breq .Lnext_none
    st Y,r1
    BASE 30
.Lnext_none:
    ldi r24,255
    jmp CommandsReturn

.type CommandHalf,@function
/* Z=half-circle track, max step22 (5 or10). Return step24 and original Z. */
CommandHalf:
    call CommandTimer
    movw r26,r30
    ld r24,X
    cp r24,r22
    brsh .Lhalf_return
    mov r18,r24
    cpi r18,5
    brlo 1f
    subi r18,5
1:  ldi r30,lo8(CommandHalfPath)
    ldi r31,hi8(CommandHalfPath)
    add r30,r18
    adc r31,r1
    lpm r19,Z
    cp r19,r8
    brne .Lhalf_return
    inc r24
    st X+,r24
    ldi r19,17
    st X,r19
    sbiw r26,1
.Lhalf_return:
    movw r30,r26
    ret

.global CommandsFinalEntry
.type CommandsFinalEntry,@function
CommandsFinalEntry:
.Lfinal_command:
    mov r22,r11
    call CommandLevel
    mov r24,r7
    cpi r24,13
    breq .Lcommand_far_1288
    jmp .Lfinal_supers
.Lcommand_far_1288:
    QTRACK r24,r25
    movw r30,r24
    ldd r24,Z+1
    tst r24
    breq 1f
    dec r24
    std Z+1,r24
    rjmp .Ladon_counters
1:  st Z,r1
.Ladon_counters:
    mov r14,r10
    lsl r14
    lsl r14
    lsl r14
    or r14,r9
    ldi r18,6
    mul r6,r18
    ldi r26,lo8(command_motion)
    ldi r27,hi8(command_motion)
    add r26,r0
    adc r27,r1
    clr r1
    clr r15
    ldi r17,1
.Ladon_counter:
    ld r24,X
    mov r18,r14
    and r18,r17
    breq .Ladon_counter_decay
    swap r24
    andi r24,15
    mov r18,r24
    cpi r24,5
    brlo 1f
    ldi r24,4
1:  inc r24
    swap r24
    mov r19,r24
    mov r20,r15
    cpi r20,3
    brlo 1f
    subi r20,3
1:  ldi r21,15
    ldi r22,3
    mul r20,r22
    sub r21,r0
    clr r1
    add r19,r21
    st X,r19
    cpi r18,5
    brne .Ladon_counter_next
    call CommandActor
    adiw r26,2
    ld r24,X
    cpi r24,19
    brne .Ladon_finisher
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r6
    adc r31,r1
    ld r24,Z
    cpi r24,47
    brne .Ladon_finisher
    QTRACK r24,r25
    movw r30,r24
    ldi r24,1
    mov r18,r15
    cpi r18,3
    brlo 1f
    inc r24
1:  st Z,r24
    ldi r24,24
    std Z+1,r24
    rjmp .Ladon_finisher
.Ladon_counter_decay:
    mov r18,r24
    andi r18,15
    breq .Ladon_counter_next
    cpi r18,1
    brne 1f
    clr r24
    rjmp 2f
1:  dec r24
2:  st X,r24
.Ladon_counter_next:
    adiw r26,1
    inc r15
    lsl r17
    mov r24,r15
    cpi r24,6
    brsh .Lcommand_far_1379
    jmp .Ladon_counter
.Lcommand_far_1379:
.Ladon_finisher:
    call CommandActor
    adiw r26,2
    ld r24,X
    cpi r24,19
    brne .Lfinal_supers
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r6
    adc r31,r1
    ld r24,Z
    cpi r24,47
    brne .Lfinal_supers
    QTRACK r24,r25
    movw r30,r24
    ld r17,Z
    tst r17
    breq .Lfinal_supers
    ldi r18,5
    mul r6,r18
    ldi r30,lo8(super_frame+3)
    ldi r31,hi8(super_frame+3)
    add r30,r0
    adc r31,r1
    clr r1
    ld r24,Z
    sbrs r24,4
    rjmp .Lfinal_supers
    QTRACK r24,r25
    movw r30,r24
    st Z,r1
    std Z+1,r1
    mov r24,r17
    subi r24,-71
    jmp CommandsReturn
.Lfinal_supers:
    FLAG r14,255
    STRACK 0
    clr r22
    mov r18,r7
    cpi r18,13
    brne 1f
    ldi r22,2
1:
    mov r20,r8
    mov r18,r11
    call SuperMotionStep
    tst r24
    breq 1f
    FLAG r14,6
1:  mov r24,r7
    cpi r24,13
    breq .Lfinal_super_lookup
    SUPER 1,1,r11
    tst r24
    breq .Lfinal_super_lookup
    FLAG r14,8
.Lfinal_super_lookup:
    mov r24,r14
    cpi r24,255
    breq .Lfinal_half
    tst r13
    breq .Lfinal_half
    call FinalLookup
    cpi r24,255
    breq .Lfinal_half
    add r24,r13
    dec r24
    jmp CommandsReturn
.Lfinal_half:
    mov r24,r7
    cpi r24,13
    brne .Lfinal_normals
    STRACK 2
    movw r30,r24
    ldi r22,5
    call CommandHalf
    cpi r24,5
    brne .Lfinal_normals
    tst r10
    breq .Lfinal_normals
    st Z,r1
    BASE 36
.Lfinal_normals:
    NORMAL 2,1,r11
    tst r24
    breq 1f
    FLAG r14,2
    rjmp .Lfinal_normal_lookup
1:  mov r24,r7
    cpi r24,13
    breq .Lfinal_qcf
    NORMAL 4,2,r11
    tst r24
    breq .Lfinal_qcf
    FLAG r14,4
    rjmp .Lfinal_normal_lookup
.Lfinal_qcf:
    NORMAL 0,0,r11
    tst r24
    breq .Lfinal_none
    clr r14
.Lfinal_normal_lookup:
    call FinalLookup
    cpi r24,255
    breq .Lfinal_none
    add r24,r12
    jmp CommandsReturn
.Lfinal_none:
    ldi r24,255
    jmp CommandsReturn
.type FinalLookup,@function
/* kind14 + punch/kick column, Dan15 selects the second retained row. */
FinalLookup:
    mov r18,r14
    tst r9
    brne 1f
    inc r18
1:  mov r24,r7
    cpi r24,15
    brne 1f
    subi r18,-10
1:  ldi r30,lo8(CommandFinalMoves)
    ldi r31,hi8(CommandFinalMoves)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    ret

.section .progmem.command_data,"a",@progbits
.balign 2
.global buttons
.type buttons,@object
.size buttons,12
buttons: .word 1,2,1024,256,512,2048

/* Shared pointer-only command setup. These leaves preserve every live
 * argument and SREG exactly as the former inline macro expansions. */
.section .text.CommandTrackers,"ax",@progbits
.type CommandQTrack24,@function
CommandQTrack24:
    ldi r24,lo8(game+63)
    ldi r25,hi8(game+63)
    mov r18,r6
    lsl r18
    add r24,r18
    adc r25,r1
    ret
.type CommandQTrack22,@function
CommandQTrack22:
    ldi r22,lo8(game+63)
    ldi r23,hi8(game+63)
    mov r18,r6
    lsl r18
    add r22,r18
    adc r23,r1
    ret
.type CommandSuperTrack0,@function
CommandSuperTrack0:
    ldi r24,lo8(super_motion)
    ldi r25,hi8(super_motion)
    rjmp CommandSuperTrackSlot
.type CommandSuperTrack2,@function
CommandSuperTrack2:
    ldi r24,lo8(super_motion+2)
    ldi r25,hi8(super_motion+2)
CommandSuperTrackSlot:
    mov r18,r6
    lsl r18
    lsl r18
    add r24,r18
    adc r25,r1
    ret

/* Both charge-super recognizers share their first two transitions. Each
 * requires every bit of its own mask; unrelated direction bits are ignored.
 * C=1 leaves state>=2 for the caller's distinct final command checks. */
.section .text.CommandChargeTransition,"ax",@progbits
.global CommandChargeTransition
.type CommandChargeTransition,@function
CommandChargeTransition:
    ld r24,Z
    cpi r24,2
    brsh .Lcharge_transition_final
    tst r24
    breq .Lcharge_transition_test
    mov r18,r20
.Lcharge_transition_test:
    mov r19,r8
    and r19,r18
    cp r19,r18
    brne .Lcharge_transition_done
    inc r24
    st Z,r24
    ldi r24,16
    std Z+1,r24
.Lcharge_transition_done:
    clc
    ret
.Lcharge_transition_final:
    sec
    ret
.size CommandChargeTransition,.-CommandChargeTransition

/* Shared private CommandsEnter frame: slot6/id7/dir8/Y motion. */
.section .text.CommandSampleHolds,"ax",@progbits
.type CommandSampleHolds,@function
CommandSampleHolds:
    movw r24,r28
    mov r22,r8
    andi r22,1
    call ChargeHold
    mov r24,r7
    cpi r24,9
    breq .Lsample_holds_return
    MTRACK r24,r25,2
    mov r22,r8
    andi r22,4
    jmp ChargeHold
.Lsample_holds_return:
    ret
