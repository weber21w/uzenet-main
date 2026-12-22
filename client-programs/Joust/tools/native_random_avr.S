/* Original ROM RNG and difficulty/pterry timers. Carry is explicit game state,
 * independent of incidental AVR flags. No permanent scratch storage. */
#include "joust_asm_offsets.h"
.section .text.ReturnRandInA,"ax",@progbits
.global ReturnRandInA
.type ReturnRandInA,@function
ReturnRandInA:
    lds r24,CpuCarryFlag
    jmp ReturnRandInAWithCarry
.size ReturnRandInA,.-ReturnRandInA

.section .text.ReturnRandInAWithCarry,"ax",@progbits
.global ReturnRandInAWithCarry
.type ReturnRandInAWithCarry,@function
ReturnRandInAWithCarry:
    lds r18,ram+JO_IncrementingRandSeed
    inc r18
    sts ram+JO_IncrementingRandSeed,r18
    ldi r30,lo8(RandB0Page)
    ldi r31,hi8(RandB0Page)
    add r30,r18
    adc r31,r1
    /* Read all four bytes before beginning ADC: pointer arithmetic must not
     * disturb carry. Z advances into the next page for seeds 253..255. */
    lpm r18,Z+
    lpm r19,Z+
    lpm r20,Z+
    lpm r21,Z
    cp r1,r24
    ldi r24,0xb0
    adc r24,r21
    adc r24,r20
    adc r24,r19
    adc r24,r18
    clr r18
    adc r18,r1
    sts CpuCarryFlag,r18
    sts ram+JO_Temp68,r24
    ret
.size ReturnRandInAWithCarry,.-ReturnRandInAWithCarry

.section .text.CalculateLevelDifficultyRandomTimer,"ax",@progbits
.global CalculateLevelDifficultyRandomTimer
.type CalculateLevelDifficultyRandomTimer,@function
CalculateLevelDifficultyRandomTimer:
    push r16
    push r17
    ldi r17,JO_DifficultyLoopCounterBase
    lds r18,ram+JO_Difficulty
    sub r17,r18
    ldi r24,JO_TimerLevelCalcBaseValue
    lds r18,ram+JO_Level
    sub r24,r18
    andi r24,0x20
    ldi r16,JO_InitialTimerHiByteValue
    breq 1f
    inc r16
1:  call ReturnRandInAWithCarry
    lds r18,CpuCarryFlag
    lsr r18
    ldi r22,JO_RandomTimerLoopAddend
2:  adc r24,r22
    brcc 3f
    inc r16
3:  dec r17
    sbrs r17,7
    rjmp 2b
    sts ram+JO_Temp5E,r24
    sts ram+JO_Temp5F,r16
    clr r18
    adc r18,r1
    sts CpuCarryFlag,r18
    pop r17
    pop r16
    ret
.size CalculateLevelDifficultyRandomTimer,.-CalculateLevelDifficultyRandomTimer

.section .text.UpdatePterryRespawnTimer,"ax",@progbits
.global UpdatePterryRespawnTimer
.type UpdatePterryRespawnTimer,@function
UpdatePterryRespawnTimer:
    lds r18,ram+JO_DemoMode
    tst r18
    breq 1f
    ldi r24,0xb0
    ldi r22,1
    sts ram+JO_PterryCountdownLo,r24
    sts ram+JO_PterryCountdownHi,r22
    ret
1:  call CalculateLevelDifficultyRandomTimer
    lds r24,ram+JO_Temp5E
    lds r22,ram+JO_Temp5F
    lds r18,CpuCarryFlag
    lsr r18
    rol r24
    rol r22
    sts ram+JO_Temp5E,r24
    sts ram+JO_Temp5F,r22
    ldi r18,0x80
    adc r24,r18
    adc r22,r1
    sts ram+JO_PterryCountdownLo,r24
    sts ram+JO_PterryCountdownHi,r22
    clr r18
    adc r18,r1
    sts CpuCarryFlag,r18
    ret
.size UpdatePterryRespawnTimer,.-UpdatePterryRespawnTimer
