/* Active event actions. r16 holds the scheduler slot across all callbacks.
 * Explicit game carry changes only through the original RNG. No scratch RAM. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
#include "native_packed_flags_avr.inc"
.macro APTR offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
    add r30,\index
    adc r31,r1
.endm
.macro ASET offset,value
    JP_OFFSET \offset
    ldi r19,\value
    sts ram+(\offset),r19
.endm
.macro ASTEP offset,step
    JP_OFFSET \offset
    lds r19,ram+(\offset)
    subi r19,-(\step)
    sts ram+(\offset),r19
.endm
.macro AFLASH dest,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \dest,Z
.endm
.section .text.RunActiveESRoutine,"ax",@progbits
.global RunActiveESRoutine
.type RunActiveESRoutine,@function
RunActiveESRoutine:
    push r16
    mov r16,r24
    cpi r22,0x4f
    brlo .LAvalid
    rjmp .LAcancel
.LAvalid:
    ldi r30,lo8(.LAdispatch)
    ldi r31,hi8(.LAdispatch)
    lsl r22
    add r30,r22
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    movw r30,r18
    ijmp

.LAnext1: ldi r22,1
    rjmp .LAnext
.LAnext2: ldi r22,2
    rjmp .LAnext
.LAnext4: ldi r22,4
    rjmp .LAnext
.LAnext15: ldi r22,15
.LAnext:
    mov r24,r16
    pop r16
    jmp ScheduleNextESRoutine
.LAthis:
    mov r24,r16
    pop r16
    jmp ScheduleThisRoutineAgainAfterDelay
.LAcancel:
    mov r24,r16
    pop r16
    jmp CancelESRoutine
.LAdone:
    pop r16
    ret

/* The pointer is snapped before RNG, matching the retained C. */
.LAsparkle:
    mov r18,r16
    cpi r18,5
    brlo 1f
    ldi r18,4
1:  lsl r18
    ldi r30,lo8(.LAsparkles)
    ldi r31,hi8(.LAsparkles)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    movw r30,r18
    ret
.LA01:
    rcall .LAsparkle
    push r30
    push r31
    clr r24
    call ReturnRandInAWithCarry
    pop r31
    pop r30
.LAclamp:
    cpi r24,0x20
    brlo .LAstore_random
    cpi r24,0x79
    brsh 1f
    subi r24,0x3c
    rjmp .LAclamp
1:  cpi r24,0x99
    brlo .LAstore_random
    subi r24,0x3b
    rjmp .LAclamp
.LAstore_random:
    std Z+3,r24
    ldi r22,8
    rjmp .LAnext
.LA02:
    rcall .LAsparkle
    ld r19,Z
    inc r19
    st Z,r19
    ldi r22,6
    rjmp .LAnext
.LA03:
    rcall .LAsparkle
    ld r19,Z
    dec r19
    st Z,r19
    tst r16
    brne 1f
    ldi r19,0xb0
    std Z+3,r19
1:  ldi r22,5
    rjmp .LAnext
.LA04:
    rcall .LAsparkle
    ldi r19,0xb0
    std Z+3,r19
    APTR JO_ESRoutineIndex,r16
    st Z,r1
    clr r24
    call ReturnRandInAWithCarry
    mov r22,r24
    andi r22,31
    rjmp .LAnext
.LA05:
    ASET JO_LeftFlameAnimationIndex,0x15
    ASET JO_RightFlameAnimationIndex,6
    rjmp .LAnext1
.macro AFLAME index,top,bottom
    lds r18,ram+\index
    cpi r18,22
    brlo 1f
    ldi r18,21
1:  AFLASH r19,TopFlameAnimationGfxLoLUT,r18
    sts ram+\top,r19
    AFLASH r19,BottomFlameAnimationGfxLoLUT,r18
    sts ram+\bottom,r19
.endm
.macro AFLAMESTEP index
    lds r19,ram+\index
    dec r19
    sbrc r19,7
    ldi r19,21
    sts ram+\index,r19
.endm
.LA06:
    AFLAME JO_LeftFlameAnimationIndex,JO_LeftTopFlameGfxLo,JO_LeftBottomFlameGfxLo
    AFLAME JO_RightFlameAnimationIndex,JO_RightTopFlameGfxLo,JO_RightBottomFlameGfxLo
    AFLAMESTEP JO_LeftFlameAnimationIndex
    AFLAMESTEP JO_RightFlameAnimationIndex
    ldi r22,1
    rjmp .LAthis
.LA07:
    ASET JO_BridgeBurningWidth,0x1e
    ASET JO_ESRoutineIndex+8,5
    ASET JO_ESTemp6E,0x1e
    ldi r22,0x14
    rjmp .LAnext
.LA08:
    ASTEP JO_BridgeBurningWidth,1
    ASTEP JO_ESTemp6E,-1
    sbrs r19,7
    rjmp 1f
    ASET JO_ESTemp6E,0x10
    rjmp .LAnext15
1:  ASTEP JO_BridgeLeftGfxByte1,1
    ASTEP JO_BridgeLeftGfxByte3,1
    ASTEP JO_BridgeLeftGfxByte2,1
    ASTEP JO_BridgeRightGfxByte1,-1
    ASTEP JO_BridgeRightGfxByte3,-1
    ASTEP JO_BridgeRightGfxByte2,-1
    ldi r22,15
    rjmp .LAthis
.LA09:
    ASTEP JO_ESTemp6E,-1
    sbrc r19,7
    rjmp .LAcancel
    ASTEP JO_BridgeLeftGfxByte1,-1
    ASTEP JO_BridgeLeftGfxByte3,-1
    ASTEP JO_BridgeRightGfxByte1,1
    ASTEP JO_BridgeRightGfxByte3,1
    ldi r22,15
    rjmp .LAthis
.LA0a:
    ASET JO_ESTemp6ELavaRiseCounter,6
    rjmp .LAnext15
.LA0c:
    ASET JO_LeftLavaLevelWave2+1,0xff
    ASET JO_RightLavaLevelWave2+1,0x7c
    rjmp .LA0a
.LA0e:
    ASET JO_LeftLavaLevelWave3+1,0xff
    ASET JO_RightLavaLevelWave3+1,0x7c
    ASET JO_ESTemp6ELavaRiseCounter,2
    rjmp .LAnext15
.macro ARISE label,left,right,donea,doneb,bridge=0
\label:
    ASTEP \left,-1
    ASTEP \right,-1
    ASTEP JO_ESTemp6ELavaRiseCounter,-1
    sbrc r19,7
    rjmp 1f
    ldi r22,15
    rjmp .LAthis
1:  ASET JO_ESRoutineIndex+\donea,1
    .if \doneb != 255
    ASET JO_ESRoutineIndex+\doneb,1
    .endif
    .if \bridge
    APTR JO_ESRoutineIndex,r16
    st Z,r1
    ld r19,Z
    tst r19
    brne 2f
    ASET JO_ESRoutineIndex+7,7
2:  rjmp .LAdone
    .else
    rjmp .LAcancel
    .endif
.endm
    ARISE .LA0b,JO_LeftLavaLevelWave1,JO_RightLavaLevelWave1,3,4
    ARISE .LA0d,JO_LeftLavaLevelWave2,JO_RightLavaLevelWave2,1,2
    ARISE .LA0f,JO_LeftLavaLevelWave3,JO_RightLavaLevelWave3,0,255,1
.LA10:
    ldi r22,0x46
    rjmp .LAnext
.LA11:
    lds r18,ram+JO_PterryState1
    lds r19,ram+JO_PterryState2
    or r18,r19
    lds r19,ram+JO_PterryState3
    or r18,r19
    breq 1f
    call SetAnyPterrysToLeaving
    ldi r22,5
    rjmp .LAthis
1:  call DisplayLevelStartMsg
    rjmp .LAcancel
.LA12:
    ldi r22,0x1e
    rjmp .LAnext
.LA13:
    ldi r24,2
    call DisplayGameMessage
    rjmp .LAcancel
.LA14:
    ldi r22,0x50
    rjmp .LAnext
.LA15:
    call InitializeWave
    JW_LOAD r19,JO_IsEggWave
    tst r19
    breq 1f
    call SetupEggWave
1:  rjmp .LAcancel
.LAdeath:
    APTR JO_SpawnPlatformDissolved1,r16
    ld r19,Z
    inc r19
    st Z,r19
    rjmp .LAnext4
.LA1b:
    APTR JO_SpawnPlatformDissolved1,r16
    st Z,r1
    rjmp .LAcancel
.LAshake4left:
    ASTEP JO_Platform4XCoordinate,-1
    ASTEP JO_SpawnPoint4XCoordinate,-1
    rjmp .LAnext4
.LAshake4right:
    ASTEP JO_Platform4XCoordinate,1
    ASTEP JO_SpawnPoint4XCoordinate,1
    rjmp .LAnext4
.LAshake56left:
    ASTEP JO_Platform5XCoordinate,-1
    ASTEP JO_Platform6XCoordinate,1
    rjmp .LAnext4
.LAshake56right:
    ASTEP JO_Platform5XCoordinate,1
    ASTEP JO_Platform6XCoordinate,-1
    rjmp .LAnext4
.LAshake0left:
    ASTEP JO_Platform0XCoordinate,-1
    rjmp .LAnext4
.LAshake0right:
    ASTEP JO_Platform0XCoordinate,1
    rjmp .LAnext4
.LAstart4:
    sts ram+JO_Platform4PaletteWidth,r1
    sts ram+JO_Platform4GfxLo,r1
    ldi r18,0
    ldi r20,0x32
    ldi r21,0x3e
    ldi r22,0x41
    rjmp .LAstart
.LAstart56:
    sts ram+JO_Platform56PaletteWidth,r1
    sts ram+JO_Platform56GfxLo,r1
    ldi r18,2
    ldi r20,0x90
    ldi r21,2
    ldi r22,0x39
    rjmp .LAstart
.LAstart0:
    sts ram+JO_Platform0PaletteWidth,r1
    sts ram+JO_Platform0GfxLo,r1
    ldi r18,4
    ldi r20,0x39
    ldi r21,0x45
    ldi r22,0x81
.LAstart:
    APTR JO_PlatformDissolveAnimationFlag0,r18
    ldi r19,1
    st Z,r19
    std Z+1,r19
    APTR JO_PlatformDissolveAnimationXCoord0,r18
    st Z,r20
    std Z+1,r21
    APTR JO_PlatformDissolveAnimationYCoord0,r18
    st Z,r22
    std Z+1,r22
    rjmp .LAnext2
.LAupdate4: ldi r18,0
    rjmp .LAupdate
.LAupdate56: ldi r18,2
    rjmp .LAupdate
.LAupdate0: ldi r18,4
.LAupdate:
    APTR JO_PlatformDissolveAnimationXCoord0,r18
    ld r19,Z
    inc r19
    st Z,r19
    ldd r19,Z+1
    dec r19
    std Z+1,r19
    APTR JO_PlatformDissolveAnimationYCoord0,r18
    ld r19,Z
    inc r19
    st Z,r19
    ldd r19,Z+1
    inc r19
    std Z+1,r19
    rjmp .LAnext2
.LAframe4: ldi r18,0
    rjmp .LAframe
.LAframe56: ldi r18,2
    rjmp .LAframe
.LAframe0: ldi r18,4
.LAframe:
    APTR JO_PlatformDissolveAnimationFlag0,r18
    ld r19,Z
    inc r19
    st Z,r19
    ldd r19,Z+1
    inc r19
    std Z+1,r19
    rjmp .LAnext2
.LAcleanup:
    ldi r30,lo8(ram+JO_PlatformDissolveAnimationFlag0)
    ldi r31,hi8(ram+JO_PlatformDissolveAnimationFlag0)
    ldi r18,6
1:  st Z+,r1
    dec r18
    brne 1b
    rjmp .LAcancel
.size RunActiveESRoutine,.-RunActiveESRoutine

.section .progmem.joust_es_actions,"a",@progbits
.LAsparkles:
    .word ram+JO_ESLavaSparkle0,ram+JO_ESLavaSparkle1,ram+JO_ESLavaSparkle2,ram+JO_ESLavaSparkle3,ram+JO_ESLavaSparkle4
.LAdispatch:
    .word pm(.LAcancel) /* 00 */
    .word pm(.LA01) /* 01 */
    .word pm(.LA02) /* 02 */
    .word pm(.LA03) /* 03 */
    .word pm(.LA04) /* 04 */
    .word pm(.LA05) /* 05 */
    .word pm(.LA06) /* 06 */
    .word pm(.LA07) /* 07 */
    .word pm(.LA08) /* 08 */
    .word pm(.LA09) /* 09 */
    .word pm(.LA0a) /* 0a */
    .word pm(.LA0b) /* 0b */
    .word pm(.LA0c) /* 0c */
    .word pm(.LA0d) /* 0d */
    .word pm(.LA0e) /* 0e */
    .word pm(.LA0f) /* 0f */
    .word pm(.LA10) /* 10 */
    .word pm(.LA11) /* 11 */
    .word pm(.LA12) /* 12 */
    .word pm(.LA13) /* 13 */
    .word pm(.LA14) /* 14 */
    .word pm(.LA15) /* 15 */
    .word pm(.LAdeath) /* 16 */
    .word pm(.LAdeath) /* 17 */
    .word pm(.LAdeath) /* 18 */
    .word pm(.LAdeath) /* 19 */
    .word pm(.LAnext4) /* 1a */
    .word pm(.LA1b) /* 1b */
    .word pm(.LAshake4left) /* 1c */
    .word pm(.LAshake4right) /* 1d */
    .word pm(.LAshake4left) /* 1e */
    .word pm(.LAshake4right) /* 1f */
    .word pm(.LAshake4left) /* 20 */
    .word pm(.LAshake4right) /* 21 */
    .word pm(.LAshake4left) /* 22 */
    .word pm(.LAshake4right) /* 23 */
    .word pm(.LAstart4) /* 24 */
    .word pm(.LAupdate4) /* 25 */
    .word pm(.LAupdate4) /* 26 */
    .word pm(.LAupdate4) /* 27 */
    .word pm(.LAframe4) /* 28 */
    .word pm(.LAupdate4) /* 29 */
    .word pm(.LAupdate4) /* 2a */
    .word pm(.LAupdate4) /* 2b */
    .word pm(.LAcleanup) /* 2c */
    .word pm(.LAshake56left) /* 2d */
    .word pm(.LAshake56right) /* 2e */
    .word pm(.LAshake56left) /* 2f */
    .word pm(.LAshake56right) /* 30 */
    .word pm(.LAshake56left) /* 31 */
    .word pm(.LAshake56right) /* 32 */
    .word pm(.LAshake56left) /* 33 */
    .word pm(.LAshake56right) /* 34 */
    .word pm(.LAstart56) /* 35 */
    .word pm(.LAupdate56) /* 36 */
    .word pm(.LAupdate56) /* 37 */
    .word pm(.LAupdate56) /* 38 */
    .word pm(.LAframe56) /* 39 */
    .word pm(.LAupdate56) /* 3a */
    .word pm(.LAupdate56) /* 3b */
    .word pm(.LAupdate56) /* 3c */
    .word pm(.LAcleanup) /* 3d */
    .word pm(.LAshake0left) /* 3e */
    .word pm(.LAshake0right) /* 3f */
    .word pm(.LAshake0left) /* 40 */
    .word pm(.LAshake0right) /* 41 */
    .word pm(.LAshake0left) /* 42 */
    .word pm(.LAshake0right) /* 43 */
    .word pm(.LAshake0left) /* 44 */
    .word pm(.LAshake0right) /* 45 */
    .word pm(.LAstart0) /* 46 */
    .word pm(.LAupdate0) /* 47 */
    .word pm(.LAupdate0) /* 48 */
    .word pm(.LAupdate0) /* 49 */
    .word pm(.LAframe0) /* 4a */
    .word pm(.LAupdate0) /* 4b */
    .word pm(.LAupdate0) /* 4c */
    .word pm(.LAupdate0) /* 4d */
    .word pm(.LAcleanup) /* 4e */
