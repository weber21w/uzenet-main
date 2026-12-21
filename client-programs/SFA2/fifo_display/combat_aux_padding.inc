/* Foreground-only code in the 152 unreachable aux-delta tail bytes.
 * Reachable decoder indices, table addresses and ISR cycles are unchanged. */
.global SfaAuxPaddingStart,SfaAuxPaddingEnd
SfaAuxPaddingStart:
/* Shared original jump seed; private slot16/Y actor, saved facing11. */
.global AirSeedStore
.type AirSeedStore,@function
AirSeedStore:
    ldi r26,9
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+83))
    sbci r31,hi8(-(game+83))
    lds r18,walk_cache+98
    lds r19,walk_cache+99
    st Z,r18
    std Z+1,r19
    lds r18,walk_cache+102
    lds r19,walk_cache+103
    std Z+2,r18
    std Z+3,r19
    lds r24,walk_cache+100
    lds r25,walk_cache+101
    ldd r18,Y+4
    tst r18
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  std Z+4,r24
    std Z+5,r25
    std Z+6,r1
    ldi r19,16
    std Z+7,r19
    std Z+8,r1
    ret

.global AirSeedAxesStore
.type AirSeedAxesStore,@function
AirSeedAxesStore:
    ldi r26,14
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+103))
    sbci r31,hi8(-(game+103))
    lds r24,walk_cache+104
    lds r25,walk_cache+105
    tst r11
    breq .Lseed_accel_ready
    neg r25
    neg r24
    sbci r25,0
.Lseed_accel_ready:
    std Z+4,r24
    std Z+5,r25
    lds r18,walk_cache+106
    lds r19,walk_cache+107
    std Z+6,r18
    std Z+7,r19
    ret

/* Derived pointers/flags use the same foreground slot16 context. */
.global CustomTimerPointer,CustomFractionPointer,CustomFlags16
.type CustomTimerPointer,@function
CustomTimerPointer:
    ldi r30,lo8(custom_timer)
    ldi r31,hi8(custom_timer)
    add r30,r16
    adc r31,r1
    ret
.type CustomFractionPointer,@function
CustomFractionPointer:
    ldi r30,lo8(custom_fraction)
    ldi r31,hi8(custom_fraction)
    add r30,r16
    adc r31,r1
    add r30,r16
    adc r31,r1
    ret
.type CustomFlags16,@function
CustomFlags16:
    lds r18,custom_flags
    sbrc r16,0
    lsr r18
    ret
SfaAuxPaddingEnd:
.if (SfaAuxPaddingEnd-SfaAuxPaddingStart)>152
.error "Foreground helpers exceeded the aux decoder alignment tail"
.endif
.space 152-(SfaAuxPaddingEnd-SfaAuxPaddingStart),0
