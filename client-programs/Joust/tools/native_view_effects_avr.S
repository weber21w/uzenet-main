/* Effects and flames: public ABI frame r25:r24. Shared descriptor emitter
 * takes frame in r11:r10 and descriptor at Y+1. Six saved registers plus a
 * nine-byte descriptor; no permanent scratch. r15 is the current effect slot,
 * r16 is entry mode (0 effects, 1 flames, 2 effects with prefixed flames).
 */
#include "joust_asm_offsets.h"
.macro FXLOAD reg,offset
    ldi r30,lo8(ram+\offset)
    ldi r31,hi8(ram+\offset)
    add r30,r15
    adc r31,r1
    ld \reg,Z
.endm
.section .text.JoustView_Effects,"ax",@progbits
.global JoustView_Effects
.type JoustView_Effects,@function
JoustView_Effects:
    push r10
    push r11
    movw r10,r24
    movw r30,r24
    ldd r18,Z+6
    ldd r19,Z+7
    or r18,r19
    breq .Lfx_prefix_flames
    /* A rejected first room check needs no descriptor/local frame. */
    rcall .Lfx_room
    tst r24
    brne 1f
    pop r11
    pop r10
    ret
1:
    clr r18
    rjmp .Lfx_begin
.Lfx_prefix_flames:
    ldi r18,2
    rjmp .Lfx_begin
.size JoustView_Effects,.-JoustView_Effects
.global JoustView_Flames
.type JoustView_Flames,@function
JoustView_Flames:
    lds r18,ram+JO_BridgeBurningWidth
    cpi r18,30
    brlo .Lfx_no_flames
    lds r18,ram+JO_ESRoutineIndex+7
    tst r18
    brne 2f
.Lfx_no_flames:
    ret
2:  push r10
    push r11
    movw r10,r24
    ldi r18,1
.size JoustView_Flames,.-JoustView_Flames
.Lfx_begin:
    push r15
    push r16
    push r28
    push r29
    mov r16,r18
    .rept 9
    push r1
    .endr
    in r28,0x3d
    in r29,0x3e
    std Y+9,r1
    tst r16
    brne 3f
    rjmp .Lfx_sparkles
3:  cpi r16,1
    breq .Lfx_flame_start
.Lfx_flame_prereq:
    lds r18,ram+JO_BridgeBurningWidth
    cpi r18,30
    brlo .Lfx_flames_end
    lds r18,ram+JO_ESRoutineIndex+7
    tst r18
    breq .Lfx_flames_end
.Lfx_flame_start:
    clr r15
.Lfx_flame_loop:
    rcall .Lfx_room
    tst r24
    breq .Lfx_flames_end
    ldi r30,lo8(ram+JO_LeftTopFlameGfxLo)
    ldi r31,hi8(ram+JO_LeftTopFlameGfxLo)
    tst r15
    breq 2f
    ldi r30,lo8(ram+JO_RightTopFlameGfxLo)
    ldi r31,hi8(ram+JO_RightTopFlameGfxLo)
2:  ld r18,Z
    subi r18,0x20
    cpi r18,27
    brsh .Lfx_flame_next
    ldd r24,Z+3
    cpi r24,160
    brlo 3f
    cpi r24,249
    brlo .Lfx_flame_next
3:  std Y+5,r24
    lsr r18
    subi r18,-0xb0
    std Y+4,r18
    ldi r24,8
    std Y+1,r24
    std Y+2,r15
    std Y+7,r24
    ldi r24,0x90
    std Y+3,r24
    ldi r24,160
    std Y+6,r24
    ldi r24,16
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lfx_flame_next:
    inc r15
    mov r18,r15
    cpi r18,2
    brlo .Lfx_flame_loop
.Lfx_flames_end:
    cpi r16,2
    breq .Lfx_sparkles
    rjmp .Lfx_done
.Lfx_sparkles:
    clr r15
    tst r16
    breq .Lfx_sparkle_checked
.Lfx_sparkle_loop:
    rcall .Lfx_room
    tst r24
    brne 4f
    rjmp .Lfx_done
4:
.Lfx_sparkle_checked:
    ldi r30,lo8(ram+JO_ESLavaSparkle0)
    ldi r31,hi8(ram+JO_ESLavaSparkle0)
    tst r15
    breq .Lfx_sparkle_data
    ldi r30,lo8(ram+JO_ESLavaSparkle1)
    ldi r31,hi8(ram+JO_ESLavaSparkle1)
    mov r18,r15
    cpi r18,1
    breq .Lfx_sparkle_data
    ldi r30,lo8(ram+JO_ESLavaSparkle2)
    ldi r31,hi8(ram+JO_ESLavaSparkle2)
.Lfx_sparkle_data:
    ld r18,Z
    subi r18,0xbe
    cpi r18,6
    brsh .Lfx_sparkle_next
    ldd r24,Z+3
    cpi r24,160
    brsh .Lfx_sparkle_next
    std Y+5,r24
    subi r18,-0xd1
    std Y+4,r18
    ldi r24,10
    std Y+1,r24
    std Y+2,r15
    ldi r24,0x92
    std Y+3,r24
    ldi r24,168
    tst r15
    breq 5f
    ldi r24,176
5:  std Y+6,r24
    ldi r24,8
    std Y+7,r24
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lfx_sparkle_next:
    inc r15
    mov r18,r15
    cpi r18,3
    brlo .Lfx_sparkle_loop
    /* Retain the C path's extra room check before explosion traversal. */
    rcall .Lfx_room
    tst r24
    brne 6f
    rjmp .Lfx_done
6:  ldi r18,1
    mov r15,r18
.Lfx_explosion_loop:
    rcall .Lfx_room
    tst r24
    brne 7f
    rjmp .Lfx_done
7:  FXLOAD r18,JO_P0DeathState
    tst r18
    breq .Lfx_explosion_next
    dec r18
    andi r18,3
    subi r18,-0x80
    std Y+4,r18
    ldi r24,5
    std Y+1,r24
    std Y+2,r15
    ldi r24,0x60
    std Y+3,r24
    FXLOAD r24,JO_PlayerExplosionXCoord
    subi r24,32
    std Y+5,r24
    FXLOAD r24,JO_PlayerExplosionYCoord
    subi r24,16
    brsh 8f
    clr r24
8:  std Y+6,r24
    ldi r24,8
    std Y+7,r24
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lfx_explosion_next:
    dec r15
    brpl .Lfx_explosion_loop
    ldi r18,5
    mov r15,r18
.Lfx_particle_loop:
    rcall .Lfx_room
    tst r24
    brne 9f
    rjmp .Lfx_done
9:  FXLOAD r18,JO_PlatformDissolveAnimationFlag0
    tst r18
    breq .Lfx_particle_next
    dec r18
    andi r18,1
    subi r18,-0x90
    std Y+4,r18
    ldi r24,6
    std Y+1,r24
    std Y+2,r15
    ldi r24,0x70
    std Y+3,r24
    FXLOAD r24,JO_PlatformDissolveAnimationXCoord0
    std Y+5,r24
    FXLOAD r24,JO_PlatformDissolveAnimationYCoord0
    subi r24,16
    brsh 10f
    clr r24
10: std Y+6,r24
    ldi r24,16
    std Y+7,r24
    ldi r24,8
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lfx_particle_next:
    dec r15
    brpl .Lfx_particle_loop
    rcall .Lfx_room
    tst r24
    brne 11f
    rjmp .Lfx_done
11: lds r18,ram+JO_TrollState
    tst r18
    breq .Lfx_points
    ldi r24,4
    std Y+1,r24
    std Y+2,r1
    ldi r24,0x50
    std Y+3,r24
    lds r24,ram+JO_TrollGfxOffset
    lsr r24
    andi r24,3
    subi r24,-0x70
    std Y+4,r24
    lds r24,ram+JO_TrollXCoord
    subi r24,32
    std Y+5,r24
    ldi r18,16
    lds r24,ram+JO_TrollTargetIndex
    cpi r24,1
    brne 12f
    ldi r18,18
12: lds r24,ram+JO_TrollYCoord
    sub r24,r18
    brsh 13f
    clr r24
13: std Y+6,r24
    ldi r24,16
    std Y+7,r24
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lfx_points:
    clr r15
.Lfx_point_loop:
    rcall .Lfx_room
    tst r24
    brne 14f
    rjmp .Lfx_done
14: FXLOAD r18,JO_ScorePopup_ActiveTimerBase
    tst r18
    breq .Lfx_point_next
    FXLOAD r24,JO_ScorePopup_CharDataLoBase
    subi r24,0xb3
    mov r18,r24
    andi r18,3
    brne .Lfx_point_zero
    lsr r24
    lsr r24
    cpi r24,6
    brlo .Lfx_point_variant
.Lfx_point_zero:
    clr r24
.Lfx_point_variant:
    subi r24,-0xa0
    std Y+4,r24
    ldi r24,7
    std Y+1,r24
    std Y+2,r15
    ldi r24,0x80
    std Y+3,r24
    FXLOAD r24,JO_ScorePopup_XCoordBase
    std Y+5,r24
    FXLOAD r24,JO_ScorePopup_ZoneIndexBase
    lsl r24
    lsl r24
    lsl r24
    std Y+6,r24
    ldi r24,16
    std Y+7,r24
    ldi r24,8
    std Y+8,r24
    call JoustView_EmitDescriptor
.Lfx_point_next:
    inc r15
    mov r18,r15
    cpi r18,12
    brlo .Lfx_point_loop
.Lfx_done:
    .rept 9
    pop r0
    .endr
    pop r29
    pop r28
    pop r16
    pop r15
    pop r11
    pop r10
    ret
.Lfx_room:
    movw r30,r10
    ldd r18,Z+6
    ldd r19,Z+7
    mov r24,r18
    or r24,r19
    breq .Lfx_room_yes
    ldd r24,Z+4
    ldd r25,Z+5
    movw r30,r18
    icall
    ret
.Lfx_room_yes:
    ldi r24,1
    ret
