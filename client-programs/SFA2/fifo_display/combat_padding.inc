/* Foreground helpers occupy existing alignment space before the decoder
 * tables. No reachable audio lookup byte, index or cycle is changed. */
.section .progmem.sfa_cache,"ax",@progbits
.balign 2
SfaCombatPaddingStart:
.section .progmem.sfa_cache,"ax",@progbits
.global	AirReactionAdvance
	.type	AirReactionAdvance, @function
AirReactionAdvance:
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	movw r28,r24
	ldi r17,lo8(1)
	ldi r24,hi8(game+117)
	cpi r28,lo8(game+117)
	cpc r29,r24
	breq .L179
	ldi r17,0
.L179:
	ldd r24,Y+4
	ldd r25,Y+5
	mov r0,r25
	lsl r0
	sbc r26,r26
	sbc r27,r27
	ld r20,Y
	ldd r21,Y+1
	ldd r22,Y+2
	ldd r23,Y+3
	add r24,r20
	adc r25,r21
	adc r26,r22
	adc r27,r23
	sbrc r27,7
	rjmp .L180
	st Y,r24
	std Y+1,r25
	std Y+2,r26
	std Y+3,r27
.L181:
	ldd r22,Y+6
	ldd r23,Y+7
	movw r24,r28
	adiw r24,8
	call AirDisplace
	ldi r25,lo8(9)
	mul r17,r25
	movw r18,r0
	clr r1
	subi r18,lo8(-(game))
	sbci r19,hi8(-(game))
	movw r30,r18
	subi r30,-87
	sbci r31,-1
	ldd r20,Y+6
	ldd r21,Y+7
	ld r22,Z
	ldd r23,Z+1
	add r20,r22
	adc r21,r23
	std Y+7,r21
	std Y+6,r20
	subi r18,-85
	sbci r19,-1
	ldd r20,Y+4
	ldd r21,Y+5
	movw r30,r18
	ld r18,Z
	ldd r19,Z+1
	add r18,r20
	adc r19,r21
	std Y+5,r19
	std Y+4,r18
/* epilogue start */
	pop r29
	pop r28
	pop r17
	ret
.L180:
	st Y,r1
	std Y+1,r1
	std Y+2,r1
	std Y+3,r1
	rjmp .L181
	.size	AirReactionAdvance, .-AirReactionAdvance
	.ident	"GCC: (GNU) 7.3.0"

/* Context: slot16, identity17, Y=reaction,14:15=air. ABI saved at entry. */
.section .progmem.sfa_cache,"ax",@progbits
.global AirHeightLift
.type AirHeightLift,@function
AirHeightLift:
    cpi r25,178
    brsh .Lair_lift_cap
    subi r24,lo8(-255)
    sbci r25,hi8(-255)
    ldi r22,5
    mul r25,r22
    movw r24,r0
    clr r1
    ldi r22,7
    clr r23
    call __udivmodhi4
    mov r24,r22
    ret
.Lair_lift_cap:
    ldi r24,127
    ret

/* Private slot16 pointer, in the remaining unreachable alignment gap. */
.global CustomInvulnerablePointer
.type CustomInvulnerablePointer,@function
CustomInvulnerablePointer:
    ldi r30,lo8(custom_invulnerable)
    ldi r31,hi8(custom_invulnerable)
    add r30,r16
    adc r31,r1
    ret

/* Raw Custom Combo jumps use this otherwise-zero high age as recovery
 * countdown; their physical jump age remains in Fighter.age. */
.global CustomAirRecoveryPointer
.type CustomAirRecoveryPointer,@function
CustomAirRecoveryPointer:
    ldi r30,lo8(sequence_age_high)
    ldi r31,hi8(sequence_age_high)
    add r30,r16
    adc r31,r1
    ret

.if (.-SfaCombatPaddingStart)>198
.error "Foreground helpers exceeded the existing decoder alignment gap"
.endif
